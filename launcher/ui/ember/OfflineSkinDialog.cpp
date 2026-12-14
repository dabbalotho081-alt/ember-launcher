#include "OfflineSkinDialog.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVBoxLayout>

#include "Application.h"
#include "FileSystem.h"

namespace ember {

namespace offlineskin {

static QString dir()
{
    return FS::PathCombine(APPLICATION->dataRoot(), "ember-skins");
}

static QString cleanId(const QString& id)
{
    QString s = id;
    s.remove('-');
    return s.toLower();
}

QString pngPath(const QString& profileId)
{
    return FS::PathCombine(dir(), cleanId(profileId) + ".png");
}

static QString jsonPath(const QString& profileId)
{
    return FS::PathCombine(dir(), cleanId(profileId) + ".json");
}

bool has(const QString& profileId)
{
    return !profileId.isEmpty() && QFile::exists(pngPath(profileId));
}

bool slim(const QString& profileId)
{
    QFile f(jsonPath(profileId));
    if (!f.open(QIODevice::ReadOnly))
        return false;
    return QJsonDocument::fromJson(f.readAll()).object().value("slim").toBool();
}

static void writeSlim(const QString& profileId, bool isSlim)
{
    QSaveFile f(jsonPath(profileId));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{ { "slim", isSlim } }).toJson());
        f.commit();
    }
}

void writeForLaunch(const QString& gameRoot, MinecraftAccountPtr account)
{
    const QString cfg = FS::PathCombine(gameRoot, "config");
    const QString png = FS::PathCombine(cfg, "ember-skin.png");
    const QString json = FS::PathCombine(cfg, "ember-skin.json");
    const bool use = account && account->accountType() == AccountType::Offline && has(account->profileId());
    if (!use) {
        QFile::remove(png);
        QFile::remove(json);
        return;
    }
    if (!FS::ensureFolderPathExists(cfg))
        return;
    QFile::remove(png);
    QFile::copy(pngPath(account->profileId()), png);
    QSaveFile f(json);
    if (f.open(QIODevice::WriteOnly)) {
        QJsonObject o{ { "uuid", cleanId(account->profileId()) }, { "slim", slim(account->profileId()) } };
        f.write(QJsonDocument(o).toJson());
        f.commit();
    }
}

}  // namespace offlineskin

OfflineSkinDialog::OfflineSkinDialog(QWidget* parent, MinecraftAccountPtr account)
    : QDialog(parent), m_account(account), m_id(account ? account->profileId() : QString())
{
    setWindowTitle(tr("Skin for %1").arg(account ? account->profileName() : QString()));
    setWindowModality(Qt::WindowModal);
    resize(640, 420);

    auto* root = new QHBoxLayout(this);
    root->setSpacing(18);

    if (SkinOpenGLWindow::hasOpenGL()) {
        m_preview = new SkinOpenGLWindow(this, palette().color(QPalette::Normal, QPalette::Base));
        m_previewBox = QWidget::createWindowContainer(m_preview, this);
        m_previewBox->setMinimumSize(260, 340);
        root->addWidget(m_previewBox, 1);
    }
    m_previewLabel = new QLabel(this);
    m_previewLabel->setAlignment(Qt::AlignCenter);
    m_previewLabel->setMinimumSize(260, 340);
    root->addWidget(m_previewLabel, 1);

    auto* side = new QVBoxLayout;
    side->setSpacing(10);
    auto* title = new QLabel(tr("<b>Skin for your offline account</b>"), this);
    side->addWidget(title);
    auto* about = new QLabel(tr("Pick a skin picture (a 64 by 64 or 64 by 32 PNG). Ember shows it on your player "
                                "in profiles that have the Ember Client mod. Only you see it: other players see "
                                "a default skin, because offline accounts have no skin on Minecraft's servers."),
                             this);
    about->setWordWrap(true);
    side->addWidget(about);

    auto* choose = new QPushButton(tr("Choose a skin file..."), this);
    choose->setDefault(true);
    connect(choose, &QPushButton::clicked, this, &OfflineSkinDialog::choose);
    side->addWidget(choose);

    side->addSpacing(6);
    side->addWidget(new QLabel(tr("Arms"), this));
    m_classic = new QRadioButton(tr("Classic (4 pixels wide)"), this);
    m_slim = new QRadioButton(tr("Slim (3 pixels wide)"), this);
    auto* group = new QButtonGroup(this);
    group->addButton(m_classic);
    group->addButton(m_slim);
    connect(m_slim, &QRadioButton::toggled, this, &OfflineSkinDialog::setSlim);
    side->addWidget(m_classic);
    side->addWidget(m_slim);

    side->addSpacing(6);
    m_remove = new QPushButton(tr("Remove skin"), this);
    connect(m_remove, &QPushButton::clicked, this, &OfflineSkinDialog::remove);
    side->addWidget(m_remove);

    m_status = new QLabel(this);
    m_status->setWordWrap(true);
    side->addWidget(m_status);
    side->addStretch();

    auto* buttons = new QDialogButtonBox(QDialogButtonBox::Close, this);
    connect(buttons, &QDialogButtonBox::rejected, this, &QDialog::reject);
    side->addWidget(buttons);
    root->addLayout(side, 1);

    if (offlineskin::has(m_id)) {
        m_skin = SkinModel(offlineskin::pngPath(m_id));
        m_skin.setModel(offlineskin::slim(m_id) ? SkinModel::SLIM : SkinModel::CLASSIC);
        m_hasSkin = m_skin.isValid();
    }
    refresh();
}

OfflineSkinDialog::~OfflineSkinDialog()
{
    delete m_preview;
}

SkinModel* OfflineSkinDialog::getSelectedSkin()
{
    return m_hasSkin ? &m_skin : nullptr;
}

void OfflineSkinDialog::choose()
{
    const QString start = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    const QString file = QFileDialog::getOpenFileName(this, tr("Choose a skin"), start, tr("Skin pictures (*.png)"));
    if (file.isEmpty())
        return;
    QImage img(file);
    if (img.isNull() || img.width() != 64 || (img.height() != 64 && img.height() != 32)) {
        QMessageBox::warning(this, tr("Not a skin"),
                             tr("That picture isn't a Minecraft skin. A skin is a PNG that is 64 pixels wide and "
                                "64 (or 32) pixels tall."));
        return;
    }
    SkinModel loaded(file);
    if (!loaded.isValid()) {
        QMessageBox::warning(this, tr("Not a skin"), tr("Ember couldn't read that picture."));
        return;
    }
    if (!FS::ensureFolderPathExists(FS::PathCombine(APPLICATION->dataRoot(), "ember-skins")))
        return;
    // Saved in the modern 64 by 64 layout, which is what the game uses.
    if (!loaded.getTexture().save(offlineskin::pngPath(m_id), "PNG")) {
        QMessageBox::warning(this, tr("Couldn't save"), tr("Ember couldn't save the skin."));
        return;
    }
    // Slim arms leave the 4th arm column empty; guess the arms from that, the user can change it.
    const QImage t = loaded.getTexture();
    const bool guessSlim = qAlpha(t.pixel(54, 20)) == 0 && qAlpha(t.pixel(54, 31)) == 0;
    m_skin = SkinModel(offlineskin::pngPath(m_id));
    m_skin.setModel(guessSlim ? SkinModel::SLIM : SkinModel::CLASSIC);
    offlineskin::writeSlim(m_id, guessSlim);
    m_hasSkin = m_skin.isValid();
    m_status->setText(tr("Saved. It shows the next time you start a profile."));
    refresh();
}

void OfflineSkinDialog::remove()
{
    QFile::remove(offlineskin::pngPath(m_id));
    QFile::remove(offlineskin::jsonPath(m_id));
    m_hasSkin = false;
    m_skin = SkinModel();
    m_status->setText(tr("Removed. You'll have a default skin next time."));
    refresh();
}

void OfflineSkinDialog::setSlim(bool isSlim)
{
    if (!m_hasSkin)
        return;
    m_skin.setModel(isSlim ? SkinModel::SLIM : SkinModel::CLASSIC);
    offlineskin::writeSlim(m_id, isSlim);
    refresh();
}

void OfflineSkinDialog::refresh()
{
    const bool isSlim = m_hasSkin && m_skin.getModel() == SkinModel::SLIM;
    {
        QSignalBlocker b1(m_classic), b2(m_slim);
        m_classic->setChecked(!isSlim);
        m_slim->setChecked(isSlim);
    }
    m_classic->setEnabled(m_hasSkin);
    m_slim->setEnabled(m_hasSkin);
    m_remove->setEnabled(m_hasSkin);
    const bool gl = m_preview && m_hasSkin;
    if (m_previewBox)
        m_previewBox->setVisible(gl);
    m_previewLabel->setVisible(!gl);
    if (gl) {
        m_preview->updateScene(&m_skin);
    } else if (m_hasSkin) {
        m_previewLabel->setPixmap(QPixmap::fromImage(m_skin.getPreview()).scaled(216, 216, Qt::KeepAspectRatio, Qt::FastTransformation));
    } else {
        m_previewLabel->setPixmap({});
        m_previewLabel->setText(tr("No skin yet"));
    }
}

}  // namespace ember
