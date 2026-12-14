// SPDX-License-Identifier: GPL-3.0-only
#include "LosslessScaling.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QDomDocument>
#include <QFile>
#include <QFileInfo>
#include <QFormLayout>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QProcess>
#include <QRegularExpression>
#include <QSaveFile>
#include <QSettings>
#include <QSpinBox>
#include <QStandardPaths>
#include <QStringList>
#include <QVBoxLayout>

#include "Application.h"
#include "FileSystem.h"
#include "settings/SettingsObject.h"

namespace ember::lossless {

namespace {
const char* kProfileTitle = "Ember (Minecraft)";
// Minecraft runs in javaw.exe. Lossless Scaling matches a profile by the program's name.
const char* kGameExe = "javaw.exe";

struct Options {
    bool start = false;
    bool autoScale = true;
    QString mode = "FIXED";  // FIXED, ADAPTIVE or OFF
    int multiplier = 2;
    int target = 120;
    int flowScale = 100;
    bool performance = false;
    bool drawFps = true;
};

Options load()
{
    auto s = APPLICATION->settings();
    Options o;
    o.start = s->get("EmberLosslessScaling").toBool();
    o.autoScale = s->get("EmberLsAutoScale").toBool();
    o.mode = s->get("EmberLsMode").toString();
    o.multiplier = qBound(2, s->get("EmberLsMultiplier").toInt(), 4);
    o.target = qBound(60, s->get("EmberLsTarget").toInt(), 360);
    o.flowScale = qBound(25, s->get("EmberLsFlowScale").toInt(), 100);
    o.performance = s->get("EmberLsPerformance").toBool();
    o.drawFps = s->get("EmberLsDrawFps").toBool();
    return o;
}

QDomElement child(QDomElement parent, const QString& name)
{
    auto e = parent.firstChildElement(name);
    if (e.isNull()) {
        e = parent.ownerDocument().createElement(name);
        parent.appendChild(e);
    }
    return e;
}

void setText(QDomElement profile, const QString& name, const QString& value)
{
    auto e = child(profile, name);
    while (e.hasChildNodes())
        e.removeChild(e.firstChild());
    e.appendChild(profile.ownerDocument().createTextNode(value));
}

enum class Write { Done, NoFile, Unreadable, Failed };

// Changes only the "Ember (Minecraft)" profile. The first time, it is copied from your Default profile, so your other
// choices (GPU, capture, cursor) stay the same, and a backup of the file is kept next to it.
Write writeProfile(const Options& o)
{
    const QString path = settingsFile();
    QFile in(path);
    if (!in.exists())
        return Write::NoFile;
    if (!in.open(QIODevice::ReadOnly))
        return Write::Unreadable;
    QDomDocument doc;
    if (!doc.setContent(&in))
        return Write::Unreadable;
    in.close();
    auto root = doc.documentElement();
    auto profiles = root.firstChildElement("GameProfiles");
    if (root.tagName() != "Settings" || profiles.isNull() || profiles.firstChildElement("Profile").isNull())
        return Write::Unreadable;

    QDomElement mine;
    for (auto p = profiles.firstChildElement("Profile"); !p.isNull(); p = p.nextSiblingElement("Profile"))
        if (p.firstChildElement("Title").text() == kProfileTitle)
            mine = p;
    if (mine.isNull()) {
        const QString backup = path + ".before-ember";
        if (!QFileInfo::exists(backup))
            QFile::copy(path, backup);
        mine = profiles.firstChildElement("Profile").cloneNode(true).toElement();
        profiles.appendChild(mine);
        // Keep Title first and the program right after it, where Lossless Scaling writes them.
        auto title = child(mine, "Title");
        for (const auto* key : { "Filter", "Path" }) {
            auto e = child(mine, key);
            mine.insertAfter(e, title);
        }
    }

    setText(mine, "Title", kProfileTitle);
    // Versions name this field differently; Lossless Scaling ignores the one it doesn't use.
    setText(mine, "Filter", kGameExe);
    setText(mine, "Path", kGameExe);
    setText(mine, "AutoScale", o.autoScale ? "true" : "false");
    // Ember has its own upscaling (FSR), so this profile only adds frames.
    setText(mine, "ScalingType", "Off");
    setText(mine, "FrameGeneration", o.mode == "OFF" ? "Off" : "LSFG3");
    if (o.mode != "OFF")
        setText(mine, "LSFG3Mode1", o.mode);
    setText(mine, "LSFG3Multiplier", QString::number(o.multiplier));
    setText(mine, "LSFG3Target", QString::number(o.target));
    setText(mine, "LSFGFlowScale", QString::number(o.flowScale));
    setText(mine, "LSFGSize", o.performance ? "PERFORMANCE" : "BALANCED");
    setText(mine, "DrawFps", o.drawFps ? "true" : "false");

    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return Write::Failed;
    out.write(doc.toByteArray(2));
    return out.commit() ? Write::Done : Write::Failed;
}

void tellMod(const QString& gameRoot, bool active)
{
    const QString dir = FS::PathCombine(gameRoot, "config");
    if (!FS::ensureFolderPathExists(dir))
        return;
    QSaveFile f(FS::PathCombine(dir, "ember-lossless.json"));
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QJsonDocument(QJsonObject{ { "active", active } }).toJson());
        f.commit();
    }
}
}  // namespace

QString findExe()
{
#ifdef Q_OS_WIN
    QStringList libraries;
    QString root = QSettings("HKEY_CURRENT_USER\\Software\\Valve\\Steam", QSettings::NativeFormat).value("SteamPath").toString();
    if (root.isEmpty())
        root = QSettings("HKEY_LOCAL_MACHINE\\SOFTWARE\\WOW6432Node\\Valve\\Steam", QSettings::NativeFormat).value("InstallPath").toString();
    if (!root.isEmpty()) {
        libraries << root;
        // Other Steam library folders, for games installed on another drive.
        QFile vdf(QDir(root).filePath("steamapps/libraryfolders.vdf"));
        if (vdf.open(QIODevice::ReadOnly)) {
            static const QRegularExpression pathLine("\"path\"\\s+\"([^\"]+)\"");
            auto it = pathLine.globalMatch(QString::fromUtf8(vdf.readAll()));
            while (it.hasNext())
                libraries << it.next().captured(1).replace("\\\\", "\\");
        }
    }
    for (const auto& lib : libraries) {
        const QString exe = QDir(lib).filePath("steamapps/common/Lossless Scaling/LosslessScaling.exe");
        if (QFileInfo::exists(exe))
            return QDir::toNativeSeparators(exe);
    }
#endif
    return {};
}

QString settingsFile()
{
    const QString local = qEnvironmentVariable("LOCALAPPDATA");
    if (local.isEmpty())
        return {};
    return QDir(local).filePath("Lossless Scaling/Settings.xml");
}

bool isRunning()
{
#ifdef Q_OS_WIN
    QProcess p;
    p.start("tasklist", { "/FI", "IMAGENAME eq LosslessScaling.exe", "/NH" });
    if (!p.waitForFinished(3000))
        return false;
    return QString::fromLocal8Bit(p.readAllStandardOutput()).contains("LosslessScaling.exe", Qt::CaseInsensitive);
#else
    return false;
#endif
}

void prepareLaunch(const QString& gameRoot)
{
    const Options o = load();
    const QString exe = o.start ? findExe() : QString();
    const bool active = !exe.isEmpty();
    if (active && !isRunning()) {
        writeProfile(o);
        QProcess::startDetached(exe, {}, QFileInfo(exe).absolutePath());
    }
    tellMod(gameRoot, active && o.mode != "OFF");
}

void showSettings(QWidget* parent)
{
    const QString exe = findExe();
    Options o = load();

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Lossless Scaling"));
    auto box = new QVBoxLayout(&dlg);
    auto intro = new QLabel(exe.isEmpty()
                                ? QObject::tr("Lossless Scaling isn't installed through Steam on this PC. It's a separate paid app; "
                                              "once it's installed, these settings turn on.")
                                : QObject::tr("Ember keeps a profile called \"%1\" in Lossless Scaling with these settings and starts it "
                                              "with the game. Ember's own frame generation turns off while it runs.")
                                      .arg(kProfileTitle),
                            &dlg);
    intro->setWordWrap(true);
    box->addWidget(intro);

    auto form = new QFormLayout;
    auto start = new QCheckBox(QObject::tr("Start Lossless Scaling with the game"), &dlg);
    start->setChecked(o.start);
    auto autoScale = new QCheckBox(QObject::tr("Start scaling by itself when the game opens"), &dlg);
    autoScale->setChecked(o.autoScale);
    auto mode = new QComboBox(&dlg);
    mode->addItem(QObject::tr("Fixed multiplier"), "FIXED");
    mode->addItem(QObject::tr("Adaptive (aim for a frame rate)"), "ADAPTIVE");
    mode->addItem(QObject::tr("Off"), "OFF");
    mode->setCurrentIndex(qMax(0, mode->findData(o.mode)));
    auto multiplier = new QComboBox(&dlg);
    for (int m = 2; m <= 4; ++m)
        multiplier->addItem(QStringLiteral("%1x").arg(m), m);
    multiplier->setCurrentIndex(qMax(0, multiplier->findData(o.multiplier)));
    auto target = new QSpinBox(&dlg);
    target->setRange(60, 360);
    target->setSingleStep(10);
    target->setSuffix(QObject::tr(" FPS"));
    target->setValue(o.target);
    auto flow = new QSpinBox(&dlg);
    flow->setRange(25, 100);
    flow->setSingleStep(5);
    flow->setSuffix("%");
    flow->setValue(o.flowScale);
    flow->setToolTip(QObject::tr("Lower is faster and a little less sharp. 50-75% suits 1440p and laptops."));
    auto performance = new QCheckBox(QObject::tr("Performance mode (lighter on the graphics card)"), &dlg);
    performance->setChecked(o.performance);
    auto drawFps = new QCheckBox(QObject::tr("Show Lossless Scaling's frame counter"), &dlg);
    drawFps->setChecked(o.drawFps);

    form->addRow(start);
    form->addRow(autoScale);
    form->addRow(QObject::tr("Frame generation"), mode);
    form->addRow(QObject::tr("Multiplier"), multiplier);
    form->addRow(QObject::tr("Target"), target);
    form->addRow(QObject::tr("Flow scale"), flow);
    form->addRow(performance);
    form->addRow(drawFps);
    box->addLayout(form);

    auto note = new QLabel(QObject::tr("Lossless Scaling reads these when it starts, so close it before you launch if it's open. "
                                       "Play in windowed or borderless mode: Ember switches the game out of fullscreen for you."),
                           &dlg);
    note->setWordWrap(true);
    box->addWidget(note);

    auto update = [&] {
        const bool on = !exe.isEmpty() && start->isChecked();
        start->setEnabled(!exe.isEmpty());
        for (QWidget* w : { static_cast<QWidget*>(autoScale), static_cast<QWidget*>(mode), static_cast<QWidget*>(performance),
                            static_cast<QWidget*>(drawFps) })
            w->setEnabled(on);
        const QString m = mode->currentData().toString();
        multiplier->setEnabled(on && m == "FIXED");
        target->setEnabled(on && m == "ADAPTIVE");
        flow->setEnabled(on && m != "OFF");
    };
    QObject::connect(start, &QCheckBox::toggled, &dlg, update);
    QObject::connect(mode, &QComboBox::currentIndexChanged, &dlg, update);
    update();

    auto buttons = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel, &dlg);
    QObject::connect(buttons, &QDialogButtonBox::accepted, &dlg, &QDialog::accept);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    box->addWidget(buttons);
    if (dlg.exec() != QDialog::Accepted)
        return;

    auto s = APPLICATION->settings();
    s->set("EmberLosslessScaling", start->isChecked());
    s->set("EmberLsAutoScale", autoScale->isChecked());
    s->set("EmberLsMode", mode->currentData().toString());
    s->set("EmberLsMultiplier", multiplier->currentData().toInt());
    s->set("EmberLsTarget", target->value());
    s->set("EmberLsFlowScale", flow->value());
    s->set("EmberLsPerformance", performance->isChecked());
    s->set("EmberLsDrawFps", drawFps->isChecked());
}

}  // namespace ember::lossless
