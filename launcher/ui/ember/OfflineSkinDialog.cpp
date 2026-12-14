#include "OfflineSkinDialog.h"

#include <QButtonGroup>
#include <QDialogButtonBox>
#include <QDirIterator>
#include <QInputDialog>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrl>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QHBoxLayout>
#include <QImage>
#include <QJsonDocument>
#include <QJsonObject>
#include <QJsonArray>
#include <QDateTime>
#include <QRegularExpression>
#include <QLineEdit>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QSaveFile>
#include <QStandardPaths>
#include <QVBoxLayout>

#include "Application.h"
#include "DesktopServices.h"
#include "FileSystem.h"
#include "SkinCreatorDialog.h"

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
    resize(760, 520);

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
    auto* create = new QPushButton(tr("Make or edit a skin..."), this);
    connect(create, &QPushButton::clicked, this, &OfflineSkinDialog::create);
    side->addWidget(create);

    side->addSpacing(6);
    side->addWidget(new QLabel(tr("<b>Get skins online</b>"), this));
    auto* sites = new QLabel(tr("Download a skin from one of these sites, then press Use newest download."), this);
    sites->setWordWrap(true);
    side->addWidget(sites);
    auto* siteRow = new QHBoxLayout;
    const QPair<QString, QString> siteList[] = { { tr("The Skindex"), "https://www.minecraftskins.com/" },
                                                 { tr("NameMC"), "https://namemc.com/minecraft-skins" },
                                                 { tr("Planet Minecraft"), "https://www.planetminecraft.com/skins/" } };
    for (const auto& [label, url] : siteList) {
        auto* b = new QPushButton(label, this);
        b->setToolTip(url);
        connect(b, &QPushButton::clicked, this, [u = url] { DesktopServices::openUrl(QUrl(u)); });
        siteRow->addWidget(b);
    }
    side->addLayout(siteRow);
    auto* getRow = new QHBoxLayout;
    auto* newest = new QPushButton(tr("Use newest download"), this);
    newest->setToolTip(tr("Uses the newest skin picture in your Downloads folder."));
    connect(newest, &QPushButton::clicked, this, &OfflineSkinDialog::fromDownloads);
    getRow->addWidget(newest);
    auto* player = new QPushButton(tr("Copy a player's skin..."), this);
    player->setToolTip(tr("Uses the skin of a Minecraft player by their name."));
    connect(player, &QPushButton::clicked, this, &OfflineSkinDialog::fromPlayer);
    getRow->addWidget(player);
    side->addLayout(getRow);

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
    useImage(QImage(file));
}

bool OfflineSkinDialog::useImage(const QImage& img, int slimGuess)
{
    if (img.isNull() || img.width() != 64 || (img.height() != 64 && img.height() != 32)) {
        QMessageBox::warning(this, tr("Not a skin"),
                             tr("That picture isn't a Minecraft skin. A skin is a PNG that is 64 pixels wide and "
                                "64 (or 32) pixels tall."));
        return false;
    }
    if (!FS::ensureFolderPathExists(FS::PathCombine(APPLICATION->dataRoot(), "ember-skins")))
        return false;
    // Through SkinModel, so old 64 by 32 skins are saved in the modern 64 by 64 layout the game uses.
    const QString tmp = offlineskin::pngPath(m_id) + ".new.png";
    if (!img.save(tmp, "PNG")) {
        QMessageBox::warning(this, tr("Couldn't save"), tr("Ember couldn't save the skin."));
        return false;
    }
    SkinModel loaded(tmp);
    QFile::remove(tmp);
    if (!loaded.isValid() || !loaded.getTexture().save(offlineskin::pngPath(m_id), "PNG")) {
        QMessageBox::warning(this, tr("Couldn't save"), tr("Ember couldn't save the skin."));
        return false;
    }
    // Slim arms leave the 4th arm column empty; guess the arms from that, the user can change it.
    const QImage t = loaded.getTexture();
    const bool isSlim = slimGuess >= 0 ? slimGuess == 1 : (qAlpha(t.pixel(54, 20)) == 0 && qAlpha(t.pixel(54, 31)) == 0);
    m_skin = SkinModel(offlineskin::pngPath(m_id));
    m_skin.setModel(isSlim ? SkinModel::SLIM : SkinModel::CLASSIC);
    offlineskin::writeSlim(m_id, isSlim);
    m_hasSkin = m_skin.isValid();
    m_status->setText(tr("Saved. It shows the next time you start a profile."));
    refresh();
    return true;
}

void OfflineSkinDialog::create()
{
    const QImage current = m_hasSkin ? m_skin.getTexture() : QImage();
    SkinCreatorDialog dlg(this, current, m_hasSkin && m_skin.getModel() == SkinModel::SLIM, tr("Use this skin"));
    if (dlg.exec() == QDialog::Accepted)
        useImage(dlg.result(), dlg.slim() ? 1 : 0);
}

void OfflineSkinDialog::fromDownloads()
{
    const QString downloads = QStandardPaths::writableLocation(QStandardPaths::DownloadLocation);
    QString best;
    QDateTime bestTime;
    QDirIterator it(downloads, { "*.png" }, QDir::Files);
    while (it.hasNext()) {
        it.next();
        const QFileInfo info = it.fileInfo();
        if (info.size() > 64 * 1024 || (!best.isEmpty() && info.lastModified() <= bestTime))
            continue;
        const QImage img(info.absoluteFilePath());
        if (img.width() == 64 && (img.height() == 64 || img.height() == 32)) {
            best = info.absoluteFilePath();
            bestTime = info.lastModified();
        }
    }
    if (best.isEmpty()) {
        QMessageBox::information(this, tr("No skin found"),
                                 tr("There's no skin picture in your Downloads folder yet. Download one from a skin site, "
                                    "then press this again."));
        return;
    }
    if (useImage(QImage(best)))
        m_status->setText(tr("Saved %1. It shows the next time you start a profile.").arg(QFileInfo(best).fileName()));
}

void OfflineSkinDialog::fromPlayer()
{
    bool ok = false;
    const QString name = QInputDialog::getText(this, tr("Copy a player's skin"), tr("Minecraft player name:"), QLineEdit::Normal, {}, &ok).trimmed();
    static const QRegularExpression valid("^[A-Za-z0-9_]{3,16}$");
    if (!ok || name.isEmpty())
        return;
    if (!valid.match(name).hasMatch()) {
        QMessageBox::warning(this, tr("Copy a player's skin"), tr("Player names are 3 to 16 letters, numbers or _."));
        return;
    }
    m_status->setText(tr("Looking up %1...").arg(name));
    // Mojang's public profile service: the name gives the player's ID, the ID gives the skin's address.
    auto get = [](const QUrl& url) {
        QNetworkRequest r(url);
        r.setHeader(QNetworkRequest::UserAgentHeader, "EmberLauncher");
        return APPLICATION->network()->get(r);
    };
    auto fail = [this](const QString& why) { m_status->setText(why); };
    auto r1 = get(QUrl("https://api.mojang.com/users/profiles/minecraft/" + name));
    connect(r1, &QNetworkReply::finished, this, [=] {
        r1->deleteLater();
        const QString id = QJsonDocument::fromJson(r1->readAll()).object().value("id").toString();
        if (id.isEmpty())
            return fail(tr("There's no Minecraft player called %1.").arg(name));
        auto r2 = get(QUrl("https://sessionserver.mojang.com/session/minecraft/profile/" + id));
        connect(r2, &QNetworkReply::finished, this, [=] {
            r2->deleteLater();
            QString skinUrl;
            bool slimArms = false;
            for (const auto& p : QJsonDocument::fromJson(r2->readAll()).object().value("properties").toArray()) {
                if (p.toObject().value("name").toString() != "textures")
                    continue;
                const auto tex = QJsonDocument::fromJson(QByteArray::fromBase64(p.toObject().value("value").toString().toLatin1()))
                                     .object()
                                     .value("textures")
                                     .toObject()
                                     .value("SKIN")
                                     .toObject();
                skinUrl = tex.value("url").toString();
                slimArms = tex.value("metadata").toObject().value("model").toString() == "slim";
            }
            const QUrl url(skinUrl);
            // Skin pictures come only from Minecraft's own texture server.
            if (!url.isValid() || !url.host().endsWith("minecraft.net"))
                return fail(tr("%1 uses the default skin.").arg(name));
            auto r3 = get(QUrl(QString(skinUrl).replace("http://", "https://")));
            connect(r3, &QNetworkReply::finished, this, [=] {
                r3->deleteLater();
                QImage img;
                img.loadFromData(r3->readAll(), "PNG");
                if (useImage(img, slimArms ? 1 : 0))
                    m_status->setText(tr("Saved %1's skin. It shows the next time you start a profile.").arg(name));
            });
        });
    });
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
