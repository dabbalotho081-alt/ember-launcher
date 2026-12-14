// SPDX-License-Identifier: GPL-3.0-only
#include "ShadersDialog.h"

#include <QComboBox>
#include <QCryptographicHash>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>
#include <QVBoxLayout>
#include <functional>

#include "Application.h"
#include "DesktopServices.h"
#include "HardwareInfo.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"
#include "minecraft/PackProfile.h"

namespace ember::shaders {

namespace {

struct Pack {
    const char* slug;   // Modrinth project
    const char* name;
    int weight;         // 0 very light, 1 light, 2 medium, 3 heavy
    const char* about;
};

const Pack kPacks[] = {
    { "miniature-shader", "Miniature Shader", 0, "Soft lighting and shadows that cost almost no FPS. Works on built-in graphics." },
    { "makeup-ultra-fast-shaders", "MakeUp - Ultra Fast", 1, "Made for speed, with many quality steps. A good first pack on any PC." },
    { "complementary-reimagined", "Complementary Reimagined", 2, "Looks like the game, only better. The most popular pack on Modrinth." },
    { "bsl-shaders", "BSL Shaders", 2, "Bright colours, good water and sky." },
    { "solas-shader", "Solas Shader", 3, "Rich lighting and fog. Needs a fast graphics card." },
    { "photon-shader", "Photon Shaders", 3, "Close to real-life lighting. The heaviest here." },
};

const char* kWeightNames[] = { "Very light", "Light", "Medium", "Heavy" };
const char* kCdn = "https://cdn.modrinth.com/data/";

// Highest pack weight that runs well, from the graphics card the game (or Windows) reports.
int bestWeight()
{
    QString gpu;
    for (int i = 0; i < APPLICATION->instances()->count(); i++) {
        QFile f(QDir(APPLICATION->instances()->at(i)->gameRoot()).filePath("config/ember-gpu.json"));
        if (f.open(QIODevice::ReadOnly)) {
            const QJsonObject o = QJsonDocument::fromJson(f.readAll()).object();
            if (o.value("tier").toString() == "integrated")
                return 1;
            if (o.value("tier").toString() == "mid")
                return 2;
            if (o.value("tier").toString() == "high")
                return 3;
        }
    }
    for (const QString& g : HardwareInfo::gpuInfo()) {
        const QString l = g.toLower();
        if (l.contains("basic render"))
            continue;
        if ((l.contains("intel") && !l.contains("arc")) || (l.contains("radeon") && !l.contains("rx")))
            return 1;
        if (l.contains("gtx") || l.contains("rx 5") || l.contains("rx 64") || l.contains("rx 65"))
            return 2;
        return 3;
    }
    return 2;
}

QNetworkRequest request(const QUrl& url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, "EmberLauncher (github.com/dabbalotho081-alt/ember-launcher)");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return r;
}

QString propsPath(MinecraftInstance* inst)
{
    return QDir(inst->gameRoot()).filePath("config/iris.properties");
}

QMap<QString, QString> readProps(MinecraftInstance* inst)
{
    QMap<QString, QString> m;
    QFile f(propsPath(inst));
    if (f.open(QIODevice::ReadOnly)) {
        for (const QString& line : QString::fromUtf8(f.readAll()).split('\n')) {
            const int eq = line.indexOf('=');
            if (eq > 0 && !line.startsWith('#'))
                m.insert(line.left(eq).trimmed(), line.mid(eq + 1).trimmed());
        }
    }
    return m;
}

// Changes only the given keys, keeps Iris's other settings.
bool writeProps(MinecraftInstance* inst, const QMap<QString, QString>& values)
{
    QStringList lines;
    {
        QFile f(propsPath(inst));
        if (f.open(QIODevice::ReadOnly))
            lines = QString::fromUtf8(f.readAll()).split('\n');
    }
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();
    for (auto it = values.begin(); it != values.end(); ++it) {
        bool found = false;
        for (QString& l : lines) {
            if (l.startsWith(it.key() + "=")) {
                l = it.key() + "=" + it.value();
                found = true;
            }
        }
        if (!found)
            lines << it.key() + "=" + it.value();
    }
    QDir().mkpath(QFileInfo(propsPath(inst)).absolutePath());
    QSaveFile out(propsPath(inst));
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write((lines.join('\n') + '\n').toUtf8());
    return out.commit();
}

bool hasIris(MinecraftInstance* inst)
{
    const QDir mods(QDir(inst->gameRoot()).filePath("mods"));
    return !mods.entryList({ "iris-*.jar", "iris-fabric-*.jar" }, QDir::Files).isEmpty();
}

QString installedFile(MinecraftInstance* inst, const Pack& p)
{
    QFile marker(QDir(inst->gameRoot()).filePath("shaderpacks/.ember-" + QString(p.slug)));
    if (marker.open(QIODevice::ReadOnly)) {
        const QString name = QString::fromUtf8(marker.readAll()).trimmed();
        if (!name.isEmpty() && QFile::exists(QDir(inst->gameRoot()).filePath("shaderpacks/" + name)))
            return name;
    }
    return {};
}

// Downloads the newest version of the pack for this Minecraft version (or the newest at all) from Modrinth.
void download(QWidget* parent, MinecraftInstance* inst, const Pack& pack, std::function<void(QString)> done)
{
    QString mc;
    if (auto* profile = inst->getPackProfile())
        mc = profile->getComponentVersion("net.minecraft");
    QUrl url(QString("https://api.modrinth.com/v2/project/%1/version").arg(pack.slug));
    QUrlQuery q;
    q.addQueryItem("loaders", "[\"iris\"]");
    url.setQuery(q);
    QPointer<QWidget> guard(parent);
    auto* reply = APPLICATION->network()->get(request(url));
    QObject::connect(reply, &QNetworkReply::finished, parent, [=] {
        reply->deleteLater();
        if (!guard)
            return;
        const QJsonArray versions = QJsonDocument::fromJson(reply->readAll()).array();
        if (reply->error() != QNetworkReply::NoError || versions.isEmpty()) {
            QMessageBox::warning(parent, QObject::tr("Shaders"), QObject::tr("Modrinth didn't answer: %1").arg(reply->errorString()));
            return done({});
        }
        QJsonObject pick = versions.first().toObject();
        for (const auto& v : versions) {
            const QJsonArray games = v.toObject().value("game_versions").toArray();
            if (!mc.isEmpty() && games.contains(mc)) {
                pick = v.toObject();
                break;
            }
        }
        QJsonObject file;
        for (const auto& f : pick.value("files").toArray())
            if (file.isEmpty() || f.toObject().value("primary").toBool())
                file = f.toObject();
        const QString link = file.value("url").toString();
        const QString name = QFileInfo(file.value("filename").toString()).fileName();
        const QString sha512 = file.value("hashes").toObject().value("sha512").toString().toLower();
        if (!link.startsWith(kCdn) || name.isEmpty() || name.contains("..") || !name.endsWith(".zip", Qt::CaseInsensitive) ||
            sha512.isEmpty()) {
            QMessageBox::warning(parent, QObject::tr("Shaders"), QObject::tr("Modrinth's answer for %1 didn't look right, so Ember stopped.").arg(pack.name));
            return done({});
        }
        auto* progress = new QProgressDialog(QObject::tr("Downloading %1...").arg(pack.name), QObject::tr("Cancel"), 0, 100, parent);
        progress->setWindowTitle(QObject::tr("Shaders"));
        progress->setAttribute(Qt::WA_DeleteOnClose);
        progress->setMinimumDuration(0);
        progress->show();
        auto* get = APPLICATION->network()->get(request(QUrl(link)));
        QObject::connect(progress, &QProgressDialog::canceled, get, &QNetworkReply::abort);
        QObject::connect(get, &QNetworkReply::downloadProgress, progress, [progress](qint64 got, qint64 total) {
            if (total > 0)
                progress->setValue(int(got * 100 / total));
        });
        QObject::connect(get, &QNetworkReply::finished, parent, [=] {
            get->deleteLater();
            const bool cancelled = progress->wasCanceled();
            progress->close();
            if (cancelled || !guard)
                return done({});
            const QByteArray data = get->readAll();
            if (get->error() != QNetworkReply::NoError || data.isEmpty()) {
                QMessageBox::warning(parent, QObject::tr("Shaders"), QObject::tr("The download didn't finish: %1").arg(get->errorString()));
                return done({});
            }
            if (QCryptographicHash::hash(data, QCryptographicHash::Sha512).toHex() != sha512.toLatin1()) {
                QMessageBox::warning(parent, QObject::tr("Shaders"), QObject::tr("The file doesn't match Modrinth's checksum, so Ember didn't keep it."));
                return done({});
            }
            const QDir dir(QDir(inst->gameRoot()).filePath("shaderpacks"));
            QDir().mkpath(dir.absolutePath());
            QSaveFile out(dir.filePath(name));
            if (!out.open(QIODevice::WriteOnly) || out.write(data) != data.size() || !out.commit()) {
                QMessageBox::warning(parent, QObject::tr("Shaders"), QObject::tr("Ember couldn't save %1.").arg(name));
                return done({});
            }
            QFile marker(dir.filePath(".ember-" + QString(pack.slug)));
            if (marker.open(QIODevice::WriteOnly | QIODevice::Truncate))
                marker.write(name.toUtf8());
            done(name);
        });
    });
}

}  // namespace

void showDialog(QWidget* parent)
{
    QList<MinecraftInstance*> insts;
    for (int i = 0; i < APPLICATION->instances()->count(); i++)
        if (hasIris(APPLICATION->instances()->at(i)))
            insts << APPLICATION->instances()->at(i);
    if (insts.isEmpty()) {
        QMessageBox::information(parent, QObject::tr("Shaders"),
                                 QObject::tr("No profile has Iris, the mod that runs shaders. The Ember 26.2 (Max) profile includes it; "
                                             "for another profile, add Iris from the Mods page."));
        return;
    }
    const int best = bestWeight();

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Shaders"));
    dlg.resize(640, 520);
    auto* layout = new QVBoxLayout(&dlg);
    auto* top = new QHBoxLayout;
    top->addWidget(new QLabel(QObject::tr("Profile:"), &dlg));
    auto* picker = new QComboBox(&dlg);
    for (auto* inst : insts)
        picker->addItem(inst->name());
    for (int i = 0; i < insts.size(); i++)
        if (insts[i]->id() == "Ember-26.2-Max")
            picker->setCurrentIndex(i);
    top->addWidget(picker, 1);
    layout->addLayout(top);

    auto* state = new QLabel(&dlg);
    state->setWordWrap(true);
    layout->addWidget(state);
    auto* note = new QLabel(QObject::tr("Shaders cost FPS. Packs marked as a good fit run well on this PC's graphics. While shaders are on, "
                                        "Ember pauses its own FSR and frame generation. In game, Iris's own menu is in Ember options > Video > Shaders."),
                            &dlg);
    note->setWordWrap(true);
    layout->addWidget(note);

    auto* grid = new QGridLayout;
    QList<QPushButton*> useButtons;
    for (int i = 0; i < int(std::size(kPacks)); i++) {
        const Pack& p = kPacks[i];
        const bool fits = p.weight <= best;
        auto* label = new QLabel(QObject::tr("<b>%1</b> (%2%3)<br>%4")
                                     .arg(p.name, QObject::tr(kWeightNames[p.weight]),
                                          fits ? QObject::tr(", a good fit") : QObject::tr(", may be slow here"), QObject::tr(p.about)),
                                 &dlg);
        label->setWordWrap(true);
        grid->addWidget(label, i, 0);
        auto* page = new QPushButton(QObject::tr("Page"), &dlg);
        page->setToolTip(QObject::tr("Open the pack's page on Modrinth"));
        QObject::connect(page, &QPushButton::clicked, &dlg,
                         [slug = QString(p.slug)] { DesktopServices::openUrl(QUrl("https://modrinth.com/shader/" + slug)); });
        grid->addWidget(page, i, 1);
        auto* use = new QPushButton(&dlg);
        useButtons << use;
        grid->addWidget(use, i, 2);
    }
    grid->setColumnStretch(0, 1);
    layout->addLayout(grid);
    layout->addStretch();

    auto* buttons = new QDialogButtonBox(&dlg);
    auto* off = buttons->addButton(QObject::tr("Turn shaders off"), QDialogButtonBox::ActionRole);
    auto* folder = buttons->addButton(QObject::tr("Open shaderpacks folder"), QDialogButtonBox::ActionRole);
    buttons->addButton(QDialogButtonBox::Close);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);

    auto current = [&]() { return insts[qBound(0, picker->currentIndex(), int(insts.size()) - 1)]; };
    std::function<void()> refresh = [&] {
        auto* inst = current();
        const auto props = readProps(inst);
        const bool on = props.value("enableShaders", "true") == "true" && !props.value("shaderPack").isEmpty();
        state->setText(on ? QObject::tr("<b>Shaders are on</b>: %1").arg(props.value("shaderPack").toHtmlEscaped())
                          : QObject::tr("<b>Shaders are off.</b> Pick a pack to download it and turn it on."));
        for (int i = 0; i < useButtons.size(); i++) {
            const QString file = installedFile(inst, kPacks[i]);
            const bool active = on && !file.isEmpty() && props.value("shaderPack") == file;
            useButtons[i]->setText(active ? QObject::tr("In use") : file.isEmpty() ? QObject::tr("Get and use") : QObject::tr("Use"));
            useButtons[i]->setEnabled(!active);
        }
    };
    for (int i = 0; i < useButtons.size(); i++) {
        QObject::connect(useButtons[i], &QPushButton::clicked, &dlg, [&, i] {
            auto* inst = current();
            if (inst->isRunning()) {
                QMessageBox::information(&dlg, QObject::tr("Shaders"),
                                         QObject::tr("Close the game first. Iris saves its own settings when the game closes, "
                                                     "and would undo this. In game you can switch packs in Ember options > Video > Shaders."));
                return;
            }
            auto turnOn = [&, inst](const QString& file) {
                if (file.isEmpty()) {
                    refresh();
                    return;
                }
                if (!writeProps(inst, { { "enableShaders", "true" }, { "shaderPack", file } }))
                    QMessageBox::warning(&dlg, QObject::tr("Shaders"), QObject::tr("Ember couldn't change Iris's settings."));
                refresh();
            };
            const QString have = installedFile(inst, kPacks[i]);
            if (!have.isEmpty()) {
                turnOn(have);
                return;
            }
            useButtons[i]->setEnabled(false);
            download(&dlg, inst, kPacks[i], turnOn);
        });
    }
    QObject::connect(off, &QPushButton::clicked, &dlg, [&] {
        auto* inst = current();
        if (inst->isRunning()) {
            QMessageBox::information(&dlg, QObject::tr("Shaders"), QObject::tr("Close the game first, or turn shaders off in game."));
            return;
        }
        writeProps(inst, { { "enableShaders", "false" } });
        refresh();
    });
    QObject::connect(folder, &QPushButton::clicked, &dlg,
                     [&] { DesktopServices::openPath(QDir(current()->gameRoot()).filePath("shaderpacks"), true); });
    QObject::connect(picker, &QComboBox::currentIndexChanged, &dlg, [&] { refresh(); });
    refresh();
    dlg.exec();
}

}  // namespace ember::shaders
