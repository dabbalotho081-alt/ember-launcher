// SPDX-License-Identifier: GPL-3.0-only
#include "CrashHelper.h"

#include <QClipboard>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QMessageBox>
#include <QPushButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScrollArea>
#include <QSet>
#include <QUrl>
#include <QVBoxLayout>
#include <functional>

#include "Application.h"
#include "DesktopServices.h"
#include "HardwareInfo.h"
#include "SysInfo.h"
#include "archive/ArchiveReader.h"
#include "launch/LaunchTask.h"
#include "minecraft/MinecraftInstance.h"
#include "settings/SettingsObject.h"

namespace ember::crash {

namespace {

struct Fix {
    QString label;
    std::function<QString()> run;  // returns what happened, for the user
};

struct Finding {
    QString what;  // plain words: what went wrong
    QList<Fix> fixes;
};

QString readTail(const QString& path, qint64 maxBytes)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    if (f.size() > maxBytes)
        f.seek(f.size() - maxBytes);
    return QString::fromUtf8(f.readAll());
}

// The mod file whose fabric.mod.json has this id, so it can be turned off.
QString jarForMod(MinecraftInstance* inst, const QString& id)
{
    const QDir mods(QDir(inst->gameRoot()).filePath("mods"));
    for (const QFileInfo& fi : mods.entryInfoList({ "*.jar" }, QDir::Files)) {
        MMCZip::ArchiveReader zip(fi.absoluteFilePath());
        if (auto data = zip.readFile("fabric.mod.json"); data) {
            const QJsonObject o = QJsonDocument::fromJson(data.value()).object();
            if (o.value("id").toString() == id)
                return fi.absoluteFilePath();
        }
    }
    return {};
}

Fix turnOffMod(MinecraftInstance* inst, const QString& name, const QString& id)
{
    return { QObject::tr("Turn off %1").arg(name), [inst, name, id] {
                const QString jar = jarForMod(inst, id);
                if (jar.isEmpty())
                    return QObject::tr("Ember couldn't find the file for %1 in the mods folder.").arg(name);
                if (!QFile::rename(jar, jar + ".disabled"))
                    return QObject::tr("Ember couldn't rename %1. Is the game still open?").arg(QFileInfo(jar).fileName());
                return QObject::tr("%1 is off. You can turn it back on in the profile's Mods page.").arg(name);
            } };
}

Fix openMods(MinecraftInstance* inst, const QString& label)
{
    return { label, [inst] {
                APPLICATION->showInstanceWindow(inst, "mods");
                return QString();
            } };
}

QString driverPage()
{
    QString gpu;
    for (const QString& g : HardwareInfo::gpuInfo())
        gpu += g.toLower() + " ";
    if (gpu.contains("nvidia") || gpu.contains("geforce"))
        return "https://www.nvidia.com/en-us/drivers/";
    if (gpu.contains("amd") || gpu.contains("radeon"))
        return "https://www.amd.com/en/support/download/drivers.html";
    if (gpu.contains("intel"))
        return "https://www.intel.com/content/www/us/en/support/detect.html";
    return {};
}

QList<Finding> analyse(MinecraftInstance* inst, const QString& text)
{
    QList<Finding> out;
    QSet<QString> seen;
    auto add = [&](const QString& key, Finding f) {
        if (!seen.contains(key)) {
            seen.insert(key);
            out << f;
        }
    };

    // Fabric Loader: "- Mod 'Iris' (iris) 1.11.4 requires version 0.9.x of 'Sodium' (sodium), which is missing!"
    static const QRegularExpression missing(
        "Mod '([^']+)' \\(([\\w.\\-]+)\\)[^\\n]*? requires [^\\n']*?'([^']+)' \\(([\\w.\\-]+)\\)[^\\n]*?which is missing");
    for (auto it = missing.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        add("missing:" + m.captured(4),
            { QObject::tr("%1 needs %2, which isn't installed.").arg(m.captured(1), m.captured(3).trimmed()),
              { openMods(inst, QObject::tr("Find %1 in the mod repository").arg(m.captured(3).trimmed())),
                turnOffMod(inst, m.captured(1), m.captured(2)) } });
    }
    // "... requires version X of 'Y' (y), but only the wrong version is present: Z!"
    static const QRegularExpression wrong(
        "Mod '([^']+)' \\(([\\w.\\-]+)\\)[^\\n]*? requires ([^\\n']*?) of (?:mod )?'([^']+)' \\(([\\w.\\-]+)\\)[^\\n]*?wrong version is present: ([^!\\n]+)");
    for (auto it = wrong.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        const QString dep = m.captured(5);
        if (dep == "fabricloader") {
            add("wrong:" + m.captured(2),
                { QObject::tr("%1 needs a newer Fabric Loader (%2) than this profile has (%3).")
                      .arg(m.captured(1), m.captured(3), m.captured(6).trimmed()),
                  { openMods(inst, QObject::tr("Open the Mods page to update or remove it")), turnOffMod(inst, m.captured(1), m.captured(2)) } });
        } else if (dep == "minecraft") {
            add("wrong:" + m.captured(2),
                { QObject::tr("%1 was made for a different Minecraft version (%2).").arg(m.captured(1), m.captured(3)),
                  { turnOffMod(inst, m.captured(1), m.captured(2)), openMods(inst, QObject::tr("Find a matching version")) } });
        } else {
            add("wrong:" + m.captured(2) + dep,
                { QObject::tr("%1 needs %2 %3, but %4 is installed.").arg(m.captured(1), m.captured(4), m.captured(3), m.captured(6).trimmed()),
                  { openMods(inst, QObject::tr("Update %1 in the Mods page").arg(m.captured(4))),
                    turnOffMod(inst, m.captured(1), m.captured(2)) } });
        }
    }
    // "Mod 'A' (a) ... is incompatible with ... 'B' (b)"
    static const QRegularExpression clash(
        "Mod '([^']+)' \\(([\\w.\\-]+)\\)[^\\n]*? is incompatible with [^\\n]*?'([^']+)' \\(([\\w.\\-]+)\\)");
    for (auto it = clash.globalMatch(text); it.hasNext();) {
        const auto m = it.next();
        add("clash:" + m.captured(2) + m.captured(4),
            { QObject::tr("%1 and %2 can't run together.").arg(m.captured(1), m.captured(3)),
              { turnOffMod(inst, m.captured(3), m.captured(4)), turnOffMod(inst, m.captured(1), m.captured(2)) } });
    }
    // "Mod ID 'x' from mod files: a.jar, b.jar" (two copies of one mod)
    static const QRegularExpression dup("[Dd]uplicate mod[^\\n]*?['\"]?([\\w.\\-]+)['\"]?[^\\n]*");
    if (auto m = dup.match(text); m.hasMatch()) {
        add("dup", { QObject::tr("Two copies of the same mod are in the mods folder (%1). Keep the newest one.").arg(m.captured(0).trimmed().left(160)),
                     { openMods(inst, QObject::tr("Open the Mods page")) } });
    }
    // A mod that failed to patch the game: "[iris.mixins.json:SomeMixin from mod iris]"
    static const QRegularExpression mixin("(?:Mixin|mixin)[^\\n]*?(?:failed|error|Error)[^\\n]*?from mod ([\\w.\\-]+)");
    if (auto m = mixin.match(text); m.hasMatch() && m.captured(1) != "emberclient") {
        add("mixin:" + m.captured(1), { QObject::tr("The mod \"%1\" failed to load into the game. Its version may not match this Minecraft.").arg(m.captured(1)),
                                        { turnOffMod(inst, m.captured(1), m.captured(1)), openMods(inst, QObject::tr("Update it in the Mods page")) } });
    }
    // Minecraft's own crash report: "Suspected Mods: Iris (iris), Sodium (sodium)"
    static const QRegularExpression suspected("Suspected Mods?: ([^\\n]+)");
    if (auto m = suspected.match(text); m.hasMatch() && !m.captured(1).contains("NONE", Qt::CaseInsensitive) &&
                                        !m.captured(1).contains("Unknown", Qt::CaseInsensitive)) {
        static const QRegularExpression one("([^,(]+)\\(([\\w.\\-]+)\\)");
        Finding f{ QObject::tr("The crash report points at: %1.").arg(m.captured(1).trimmed()), {} };
        for (auto it = one.globalMatch(m.captured(1)); it.hasNext();) {
            const auto s = it.next();
            if (s.captured(2) != "minecraft" && s.captured(2) != "fabricloader" && f.fixes.size() < 2)
                f.fixes << turnOffMod(inst, s.captured(1).trimmed(), s.captured(2));
        }
        add("suspected", f);
    }
    if (text.contains("java.lang.OutOfMemoryError")) {
        add("oom", { QObject::tr("The game ran out of memory."),
                     { { QObject::tr("Give this profile 2 GB more"), [inst] {
                            auto s = inst->settings();
                            int now = s->get("MaxMemAlloc").toInt();
                            if (APPLICATION->settings()->get("EmberAutoMemory").toBool() && !s->get("OverrideMemory").toBool() &&
                                SysInfo::emberAutoMaxMemMiB() > 0)
                                now = SysInfo::emberAutoMaxMemMiB();
                            const int cap = static_cast<int>(HardwareInfo::totalRamMiB() * 6 / 10);
                            const int want = cap > 0 ? qMin(now + 2048, cap) : now + 2048;
                            if (want <= now)
                                return QObject::tr("This profile already has as much memory as the PC can spare. Close other apps "
                                                   "or lower render distance.");
                            s->set("OverrideMemory", true);
                            s->set("MaxMemAlloc", want);
                            return QObject::tr("This profile now gets up to %1 GB.").arg(want / 1024.0, 0, 'f', 1);
                        } } } });
    }
    if (text.contains("UnsupportedClassVersionError") || text.contains("compiled by a more recent version of the Java Runtime")) {
        add("java", { QObject::tr("The game was started with a Java version that's too old for it."),
                      { { QObject::tr("Let Ember pick and download the right Java"), [inst] {
                             APPLICATION->settings()->set("AutomaticJavaSwitch", true);
                             APPLICATION->settings()->set("AutomaticJavaDownload", true);
                             inst->settings()->set("OverrideJavaLocation", false);
                             return QObject::tr("Done. Ember picks the Java this version needs on the next start.");
                         } } } });
    }
    static const QRegularExpression driver(
        "Pixel format not accelerated|GLFW error 65542|driver does not appear to support OpenGL|atio6axx\\.dll|atioglxx\\.dll|nvoglv64\\.dll|ig\\w*icd64\\.dll");
    if (driver.match(text).hasMatch()) {
        const QString page = driverPage();
        Finding f{ QObject::tr("The crash came from the graphics driver. Updating it usually fixes this."), {} };
        if (!page.isEmpty())
            f.fixes << Fix{ QObject::tr("Open the driver download page"), [page] {
                               DesktopServices::openUrl(QUrl(page));
                               return QString();
                           } };
        add("driver", f);
    }
    if (text.contains("net.irisshaders") && (text.contains("shader", Qt::CaseInsensitive))) {
        add("shaders", { QObject::tr("The shader pack may have caused this."),
                         { { QObject::tr("Turn shaders off"), [inst] {
                                const QString path = QDir(inst->gameRoot()).filePath("config/iris.properties");
                                QStringList lines = readTail(path, 1 << 20).split('\n');
                                bool found = false;
                                for (QString& l : lines)
                                    if (l.startsWith("enableShaders=")) {
                                        l = "enableShaders=false";
                                        found = true;
                                    }
                                if (!found)
                                    lines.prepend("enableShaders=false");
                                QSaveFile f(path);
                                if (!f.open(QIODevice::WriteOnly))
                                    return QObject::tr("Ember couldn't change the shader settings.");
                                f.write(lines.join('\n').toUtf8());
                                return f.commit() ? QObject::tr("Shaders are off. You can turn them back on in the Shaders window.")
                                                  : QObject::tr("Ember couldn't change the shader settings.");
                            } } } });
    }
    return out;
}

}  // namespace

void check(MinecraftInstance* inst, QWidget* parent)
{
    if (!inst)
        return;
    const QDir root(inst->gameRoot());
    QString text;
    if (auto* task = inst->getLaunchTask(); task && task->getLogModel())
        text += task->getLogModel()->toPlainText().right(400000);
    text += "\n" + readTail(root.filePath("logs/latest.log"), 400000);
    QString report;
    const QFileInfoList reports = QDir(root.filePath("crash-reports")).entryInfoList({ "crash-*.txt" }, QDir::Files, QDir::Time);
    if (!reports.isEmpty() && reports.first().lastModified().secsTo(QDateTime::currentDateTime()) < 300) {
        report = reports.first().absoluteFilePath();
        text += "\n" + readTail(report, 400000);
    }

    const QList<Finding> found = analyse(inst, text);

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("The game crashed"));
    dlg.resize(560, 420);
    auto* layout = new QVBoxLayout(&dlg);
    auto* head = new QLabel(found.isEmpty()
                                ? QObject::tr("<b>%1 crashed.</b> Ember didn't find a cause it knows. The crash report and the "
                                              "log below can tell you more.")
                                      .arg(inst->name().toHtmlEscaped())
                                : QObject::tr("<b>%1 crashed.</b> Here is what Ember found, with a fix where there is a safe one.")
                                      .arg(inst->name().toHtmlEscaped()),
                            &dlg);
    head->setWordWrap(true);
    layout->addWidget(head);

    auto* area = new QScrollArea(&dlg);
    area->setWidgetResizable(true);
    auto* inner = new QWidget(area);
    auto* list = new QVBoxLayout(inner);
    for (const Finding& f : found) {
        auto* what = new QLabel(QString::fromUtf8("• ") + f.what, inner);
        what->setWordWrap(true);
        list->addWidget(what);
        auto* row = new QHBoxLayout;
        for (const Fix& fix : f.fixes) {
            auto* b = new QPushButton(fix.label, inner);
            QObject::connect(b, &QPushButton::clicked, &dlg, [b, fix, &dlg] {
                const QString result = fix.run();
                b->setEnabled(false);
                if (!result.isEmpty())
                    QMessageBox::information(&dlg, QObject::tr("Crash helper"), result);
            });
            row->addWidget(b);
        }
        row->addStretch();
        list->addLayout(row);
    }
    list->addStretch();
    area->setWidget(inner);
    layout->addWidget(area, 1);

    auto* buttons = new QDialogButtonBox(&dlg);
    if (!report.isEmpty()) {
        auto* open = buttons->addButton(QObject::tr("Open crash report"), QDialogButtonBox::ActionRole);
        QObject::connect(open, &QPushButton::clicked, &dlg, [report] { DesktopServices::openPath(report); });
    }
    auto* log = buttons->addButton(QObject::tr("Show the log"), QDialogButtonBox::ActionRole);
    QObject::connect(log, &QPushButton::clicked, &dlg, [inst, &dlg] {
        APPLICATION->showInstanceWindow(inst, "console");
        dlg.accept();
    });
    buttons->addButton(QDialogButtonBox::Close);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    layout->addWidget(buttons);
    dlg.exec();
}

}  // namespace ember::crash
