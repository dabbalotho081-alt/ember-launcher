// SPDX-License-Identifier: GPL-3.0-only
#include "OptimizeDialog.h"

#include <QButtonGroup>
#include <QDateTime>
#include <QDialog>
#include <QDialogButtonBox>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLabel>
#include <QListWidget>
#include <QMap>
#include <QMessageBox>
#include <QPushButton>
#include <QRadioButton>
#include <QRegularExpression>
#include <QSaveFile>
#include <QThread>
#include <QVBoxLayout>

#include "Application.h"
#include "HardwareInfo.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"

namespace ember::optimize {

namespace {

enum class Tier { Integrated, Mid, High };
enum Goal { MostFps = 0, Balanced = 1, BestLooks = 2 };

struct Preset {
    int render;
    int simulation;
    int graphics;       // 0 fast, 1 fancy
    int particles;      // 0 all, 1 decreased, 2 minimal
    int mipmaps;
    int biomeBlend;
    double entityDistance;
    const char* clouds;  // "true", "fast" or "false"
    bool entityShadows;
    bool fsr;
    int fsrQuality;      // percent of screen resolution
    const char* frameGen;  // "OFF", "X1_5" or "X2"
    bool antiLag;
};

// Rows: tier. Columns: most FPS, balanced, best looks. Frame generation is always "only when needed", so it adds
// frames only while the game can't keep up with the monitor.
const Preset kPresets[3][3] = {
    // Built-in graphics (Intel Iris Xe and UHD, AMD Radeon Graphics in a Ryzen laptop): share the PC's memory.
    { { 8, 6, 0, 2, 0, 0, 0.75, "false", false, true, 59, "X2", false },
      { 10, 8, 0, 1, 2, 1, 1.0, "fast", false, true, 77, "X2", false },
      { 12, 8, 1, 0, 4, 2, 1.0, "true", true, true, 87, "OFF", false } },
    // Mid-range cards (GTX 10 and 16 series, RX 500 and 5000, RX 6400/6500, Arc A3xx).
    { { 12, 8, 0, 1, 2, 1, 1.0, "fast", false, true, 77, "X2", true },
      { 16, 10, 1, 0, 4, 2, 1.25, "true", true, false, 87, "OFF", true },
      { 20, 12, 1, 0, 4, 3, 1.5, "true", true, false, 87, "X2", true } },
    // Fast cards (RTX, RX 6600 and up, Arc A5xx and up).
    { { 16, 10, 0, 1, 4, 1, 1.0, "fast", false, false, 87, "OFF", true },
      { 24, 12, 1, 0, 4, 2, 1.5, "true", true, false, 87, "OFF", true },
      { 32, 12, 1, 0, 4, 5, 2.0, "true", true, false, 87, "X2", true } },
};

// The same sorting as the Ember Client mod (GpuInfo.java), so the launcher and the game agree.
Tier classify(const QString& vendor, const QString& renderer)
{
    const QString v = vendor.toLower();
    const QString r = renderer.toLower();
    const bool intel = v.contains("intel") || r.contains("intel");
    const bool amd = v.contains("amd") || v.startsWith("ati ") || r.contains("radeon");
    static const QRegularExpression intelDiscrete(".*arc.*\\b[ab]\\d{3}.*");
    static const QRegularExpression amdDiscrete(".*\\b(rx|pro|vii|fury)\\b.*");
    static const QRegularExpression midCards(
        ".*(gtx 16\\d\\d|gtx 10\\d\\d|\\bmx\\d|rx 5\\d\\d\\b|rx 5\\d00|rx 6400|rx 6500|arc.*a3\\d\\d).*");
    if (intel && !intelDiscrete.match(r).hasMatch())
        return Tier::Integrated;
    if (amd && !amdDiscrete.match(r).hasMatch())
        return Tier::Integrated;
    if (midCards.match(r).hasMatch())
        return Tier::Mid;
    return Tier::High;
}

QString tierText(Tier t)
{
    switch (t) {
        case Tier::Integrated:
            return QObject::tr("built-in graphics");
        case Tier::Mid:
            return QObject::tr("mid-range graphics card");
        default:
            return QObject::tr("fast graphics card");
    }
}

struct Pc {
    QString cpu;
    QString gpu;
    QString vendor;
    quint64 ramMiB = 0;
    int threads = 0;
    Tier tier = Tier::High;
};

QJsonObject readJson(const QString& path)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

Pc detect()
{
    Pc pc;
    pc.cpu = HardwareInfo::cpuInfo().trimmed();
    pc.ramMiB = HardwareInfo::totalRamMiB();
    pc.threads = QThread::idealThreadCount();
    // The game's own reading (written by the Ember Client mod) names the card the game really runs on.
    QDateTime newest;
    for (int i = 0; i < APPLICATION->instances()->count(); i++) {
        const QString path = QDir(APPLICATION->instances()->at(i)->gameRoot()).filePath("config/ember-gpu.json");
        const QFileInfo fi(path);
        if (!fi.isFile() || (newest.isValid() && fi.lastModified() <= newest))
            continue;
        const QJsonObject o = readJson(path);
        if (o.value("renderer").toString().isEmpty())
            continue;
        newest = fi.lastModified();
        pc.gpu = o.value("renderer").toString();
        pc.vendor = o.value("vendor").toString();
    }
    if (pc.gpu.isEmpty()) {
        for (QString g : HardwareInfo::gpuInfo()) {
            g.remove(QRegularExpression("^GPU:\\s*"));
            if (g.contains("Basic Render", Qt::CaseInsensitive) || g.contains("discovery failed", Qt::CaseInsensitive))
                continue;
            pc.gpu = g;
            break;
        }
    }
    pc.gpu.remove(QRegularExpression("/PCIe.*|/SSE2|\\(TM\\)|\\(R\\)"));
    pc.gpu = pc.gpu.simplified();
    pc.tier = classify(pc.vendor, pc.gpu);
    return pc;
}

QString describe(const Preset& p)
{
    QStringList parts;
    parts << QObject::tr("render distance %1 chunks").arg(p.render);
    parts << (p.graphics == 0 ? QObject::tr("fast graphics") : QObject::tr("fancy graphics"));
    if (p.particles == 2)
        parts << QObject::tr("fewest particles");
    else if (p.particles == 1)
        parts << QObject::tr("fewer particles");
    parts << (p.fsr ? QObject::tr("FSR upscaling at %1%").arg(p.fsrQuality) : QObject::tr("FSR off"));
    if (QString(p.frameGen) == "X2")
        parts << QObject::tr("frame generation 2x when the game can't keep up");
    else
        parts << QObject::tr("frame generation off");
    parts << (p.antiLag ? QObject::tr("anti-lag on") : QObject::tr("anti-lag off"));
    return parts.join(", ") + ".";
}

bool isLegacy(MinecraftInstance* inst)
{
    QFile f(QDir(inst->gameRoot()).filePath("options.txt"));
    if (f.open(QIODevice::ReadOnly))
        return f.readAll().contains("fancyGraphics:");
    return QFile::exists(QDir(inst->instanceRoot()).filePath("patches/net.minecraftforge.json")) ||
           inst->name().contains("1.8");
}

// Changes only the given keys in options.txt and keeps everything else (key bindings, sound and so on).
bool writeOptions(const QString& path, const QList<QPair<QString, QString>>& values)
{
    QStringList lines;
    {
        QFile f(path);
        if (f.open(QIODevice::ReadOnly))
            lines = QString::fromUtf8(f.readAll()).split('\n');
    }
    while (!lines.isEmpty() && lines.last().trimmed().isEmpty())
        lines.removeLast();
    for (const auto& [key, value] : values) {
        bool found = false;
        for (QString& line : lines) {
            if (line.startsWith(key + ":")) {
                line = key + ":" + value;
                found = true;
            }
        }
        if (!found)
            lines << key + ":" + value;
    }
    QDir().mkpath(QFileInfo(path).absolutePath());
    QSaveFile out(path);
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write((lines.join('\n') + '\n').toUtf8());
    return out.commit();
}

bool apply(MinecraftInstance* inst, const Preset& p)
{
    const QDir root(inst->gameRoot());
    if (isLegacy(inst)) {
        return writeOptions(root.filePath("options.txt"), {
            { "renderDistance", QString::number(qMin(p.render, 16)) },
            { "maxFps", "260" },
            { "enableVsync", "false" },
            { "fancyGraphics", p.graphics > 0 ? "true" : "false" },
            { "particles", QString::number(p.particles) },
            { "mipmapLevels", QString::number(p.mipmaps) },
            { "ao", p.graphics > 0 ? "2" : "0" },
        });
    }
    const bool ok = writeOptions(root.filePath("options.txt"), {
        { "renderDistance", QString::number(p.render) },
        { "simulationDistance", QString::number(p.simulation) },
        { "maxFps", "260" },
        { "enableVsync", "false" },
        { "graphicsMode", QString::number(p.graphics) },
        { "particles", QString::number(p.particles) },
        { "mipmapLevels", QString::number(p.mipmaps) },
        { "biomeBlendRadius", QString::number(p.biomeBlend) },
        { "entityDistanceScaling", QString::number(p.entityDistance) },
        { "renderClouds", QString("\"%1\"").arg(p.clouds) },
        { "entityShadows", p.entityShadows ? "true" : "false" },
    });
    QJsonObject mod{
        { "fsr", p.fsr },
        { "fsrQuality", p.fsrQuality },
        { "frameGen", QString(p.frameGen) },
        { "onlyWhenNeeded", true },
        { "antiLag", p.antiLag },
    };
    root.mkpath("config");
    QSaveFile out(root.filePath("config/ember-optimize.json"));
    if (!out.open(QIODevice::WriteOnly))
        return false;
    out.write(QJsonDocument(mod).toJson());
    return out.commit() && ok;
}

QString benchmarks(MinecraftInstance* inst)
{
    const QJsonArray runs = readJson(QDir(inst->gameRoot()).filePath("config/ember-benchmarks.json")).value("runs").toArray();
    if (runs.isEmpty())
        return {};
    QStringList out;
    for (int i = 0; i < qMin(3, static_cast<int>(runs.size())); i++) {
        const QJsonObject r = runs.at(i).toObject();
        out << QObject::tr("%1: %2 FPS average, %3 at the 1% low (render distance %4, FSR %5)")
                   .arg(r.value("when").toString().replace('T', ' '))
                   .arg(r.value("average").toInt())
                   .arg(r.value("low1").toInt())
                   .arg(r.value("renderDistance").toInt())
                   .arg(r.value("fsr").toString());
    }
    return out.join('\n');
}

}  // namespace

void showDialog(QWidget* parent)
{
    const Pc pc = detect();

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Optimize for my PC"));
    dlg.resize(620, 560);
    auto* layout = new QVBoxLayout(&dlg);

    auto* pcLabel = new QLabel(&dlg);
    pcLabel->setWordWrap(true);
    pcLabel->setText(QObject::tr("<b>Your PC</b><br>Graphics: %1 (%2)<br>Processor: %3, %4 threads<br>Memory: %5 GB")
                         .arg(pc.gpu.isEmpty() ? QObject::tr("unknown") : pc.gpu.toHtmlEscaped(), tierText(pc.tier),
                              pc.cpu.isEmpty() ? QObject::tr("unknown") : pc.cpu.toHtmlEscaped())
                         .arg(pc.threads)
                         .arg(qRound(pc.ramMiB / 1024.0)));
    layout->addWidget(pcLabel);

    layout->addWidget(new QLabel(QObject::tr("<b>What matters most to you?</b>"), &dlg));
    auto* goals = new QButtonGroup(&dlg);
    const QStringList names = { QObject::tr("Most FPS"), QObject::tr("Balanced (suggested)"), QObject::tr("Best looks") };
    for (int i = 0; i < 3; i++) {
        auto* b = new QRadioButton(names[i], &dlg);
        goals->addButton(b, i);
        layout->addWidget(b);
    }
    goals->button(Balanced)->setChecked(true);
    auto* what = new QLabel(&dlg);
    what->setWordWrap(true);
    layout->addWidget(what);
    const int tierRow = static_cast<int>(pc.tier);
    auto refresh = [what, goals, tierRow] {
        what->setText(QObject::tr("This sets: %1").arg(describe(kPresets[tierRow][goals->checkedId()])));
    };
    QObject::connect(goals, &QButtonGroup::idClicked, &dlg, refresh);
    refresh();

    layout->addWidget(new QLabel(QObject::tr("<b>Profiles to change</b>"), &dlg));
    auto* list = new QListWidget(&dlg);
    QList<MinecraftInstance*> insts;
    for (int i = 0; i < APPLICATION->instances()->count(); i++) {
        auto* inst = APPLICATION->instances()->at(i);
        insts << inst;
        auto* item = new QListWidgetItem(inst->name(), list);
        item->setFlags(item->flags() | Qt::ItemIsUserCheckable);
        item->setCheckState(inst->id().startsWith("Ember") ? Qt::Checked : Qt::Unchecked);
    }
    layout->addWidget(list, 1);

    auto* bench = new QLabel(&dlg);
    bench->setWordWrap(true);
    layout->addWidget(bench);
    auto showBench = [bench, list, insts] {
        const int row = qMax(0, list->currentRow());
        if (row >= insts.size()) {
            bench->clear();
            return;
        }
        const QString b = benchmarks(insts[row]);
        bench->setText(b.isEmpty() ? QObject::tr("No benchmark for %1 yet. In game, open Ember options (Right Shift) > Video > "
                                                 "Run FPS benchmark to measure before and after.")
                                         .arg(insts[row]->name())
                                   : QObject::tr("Benchmarks for %1:\n%2").arg(insts[row]->name(), b));
    };
    QObject::connect(list, &QListWidget::currentRowChanged, &dlg, showBench);
    list->setCurrentRow(0);
    showBench();

    auto* buttons = new QDialogButtonBox(&dlg);
    auto* applyButton = buttons->addButton(QObject::tr("Apply"), QDialogButtonBox::AcceptRole);
    buttons->addButton(QDialogButtonBox::Close);
    layout->addWidget(buttons);
    QObject::connect(buttons, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    QObject::connect(applyButton, &QPushButton::clicked, &dlg, [&] {
        const Preset& p = kPresets[tierRow][goals->checkedId()];
        QStringList done, running, failed;
        for (int i = 0; i < list->count(); i++) {
            if (list->item(i)->checkState() != Qt::Checked)
                continue;
            auto* inst = insts[i];
            if (inst->isRunning()) {
                running << inst->name();
                continue;
            }
            (apply(inst, p) ? done : failed) << inst->name();
        }
        QString msg;
        if (!done.isEmpty())
            msg += QObject::tr("Changed: %1. FSR, frame generation and anti-lag are set the next time each one starts.\n")
                       .arg(done.join(", "));
        if (!running.isEmpty())
            msg += QObject::tr("Not changed while running: %1. Close the game and press Apply again.\n").arg(running.join(", "));
        if (!failed.isEmpty())
            msg += QObject::tr("Couldn't write the settings for: %1.\n").arg(failed.join(", "));
        if (msg.isEmpty())
            msg = QObject::tr("Pick at least one profile.");
        QMessageBox::information(&dlg, QObject::tr("Optimize for my PC"), msg.trimmed());
    });
    dlg.exec();
}

}  // namespace ember::optimize
