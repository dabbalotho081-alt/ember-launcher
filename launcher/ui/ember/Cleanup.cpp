// SPDX-License-Identifier: GPL-3.0-only
#include "Cleanup.h"

#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>

#include "Application.h"
#include "InstanceList.h"
#include "minecraft/MinecraftInstance.h"

namespace ember::cleanup {
namespace {

constexpr int kKeepDays = 7;

struct Group {
    QString label;
    QStringList files;
    qint64 bytes = 0;
};

void addOld(Group& g, const QString& dir, const QStringList& patterns, bool recursive)
{
    if (!QDir(dir).exists())
        return;
    const auto cutoff = QDateTime::currentDateTime().addDays(-kKeepDays);
    QDirIterator it(dir, patterns, QDir::Files, recursive ? QDirIterator::Subdirectories : QDirIterator::NoIteratorFlags);
    while (it.hasNext()) {
        it.next();
        const auto info = it.fileInfo();
        if (info.fileName() == "latest.log" || info.lastModified() > cutoff)
            continue;
        g.files << info.absoluteFilePath();
        g.bytes += info.size();
    }
}

QList<Group> scan(QStringList& running)
{
    Group logs{ QObject::tr("Game logs older than %1 days").arg(kKeepDays) };
    Group crashes{ QObject::tr("Crash reports older than %1 days").arg(kKeepDays) };
    Group launcherLogs{ QObject::tr("Launcher logs older than %1 days").arg(kKeepDays) };
    for (int i = 0; i < APPLICATION->instances()->count(); i++) {
        auto* inst = APPLICATION->instances()->at(i);
        if (inst->isRunning()) {
            running << inst->name();
            continue;
        }
        QDir root(inst->gameRoot());
        addOld(logs, root.filePath("logs"), { "*.log", "*.log.gz", "*.txt" }, false);
        addOld(crashes, root.filePath("crash-reports"), { "*.txt" }, false);
    }
    addOld(launcherLogs, QDir(APPLICATION->dataRoot()).filePath("logs"), { "*.log", "*.log.*" }, false);
    return { logs, crashes, launcherLogs };
}

}  // namespace

void showDialog(QWidget* parent)
{
    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("Free up space"));
    dlg.resize(560, 320);
    auto* layout = new QVBoxLayout(&dlg);
    auto* intro = new QLabel(QObject::tr("Ember can delete old logs and crash reports. Worlds, screenshots, mods, "
                                         "resource packs, world backups and settings are never touched."),
                             &dlg);
    intro->setWordWrap(true);
    layout->addWidget(intro);

    auto* tree = new QTreeWidget(&dlg);
    tree->setHeaderLabels({ QObject::tr("What"), QObject::tr("Files"), QObject::tr("Size") });
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    tree->setRootIsDecorated(false);
    layout->addWidget(tree, 1);
    auto* state = new QLabel(&dlg);
    state->setWordWrap(true);
    layout->addWidget(state);

    auto* buttons = new QHBoxLayout;
    auto* clean = new QPushButton(QObject::tr("Delete them"), &dlg);
    auto* close = new QPushButton(QObject::tr("Close"), &dlg);
    buttons->addStretch(1);
    buttons->addWidget(clean);
    buttons->addWidget(close);
    layout->addLayout(buttons);
    QObject::connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);

    QList<Group> groups;
    auto refresh = [&] {
        QStringList running;
        groups = scan(running);
        tree->clear();
        qint64 total = 0;
        int files = 0;
        for (const auto& g : groups) {
            new QTreeWidgetItem(tree, { g.label, QString::number(g.files.size()), QLocale().formattedDataSize(g.bytes) });
            total += g.bytes;
            files += g.files.size();
        }
        QString text = files ? QObject::tr("Deleting these frees %1.").arg(QLocale().formattedDataSize(total))
                             : QObject::tr("Nothing to clean up right now.");
        if (!running.isEmpty())
            text += " " + QObject::tr("Skipped while the game is open: %1.").arg(running.join(", "));
        state->setText(text);
        clean->setEnabled(files > 0);
    };

    QObject::connect(clean, &QPushButton::clicked, &dlg, [&] {
        int failed = 0;
        for (const auto& g : groups)
            for (const auto& f : g.files)
                if (!QFile::remove(f))
                    failed++;
        refresh();
        if (failed)
            QMessageBox::warning(&dlg, QObject::tr("Free up space"),
                                 QObject::tr("%n file(s) couldn't be deleted; they may be in use.", "", failed));
    });

    refresh();
    dlg.exec();
}

}  // namespace ember::cleanup
