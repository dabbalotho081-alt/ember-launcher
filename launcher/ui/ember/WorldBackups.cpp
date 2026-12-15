// SPDX-License-Identifier: GPL-3.0-only
#include "WorldBackups.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QDirIterator>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLocale>
#include <QMessageBox>
#include <QPointer>
#include <QPushButton>
#include <QTreeWidget>
#include <QVBoxLayout>
#include <QtConcurrent>

#include "Application.h"
#include "DesktopServices.h"
#include "InstanceList.h"
#include "MMCZip.h"
#include "archive/ArchiveWriter.h"
#include "minecraft/MinecraftInstance.h"

namespace ember::backups {
namespace {

constexpr int kKeepPerWorld = 5;
const char* kStamp = "yyyy-MM-dd HH-mm-ss";

QString savesDir(MinecraftInstance* inst)
{
    return QDir(inst->gameRoot()).filePath("saves");
}

QString backupRoot(const QString& instanceId)
{
    return QDir(APPLICATION->dataRoot()).filePath("ember-backups/" + instanceId);
}

QFileInfoList backupsOf(const QString& instanceId, const QString& world)
{
    QDir d(QDir(backupRoot(instanceId)).filePath(world));
    return d.entryInfoList({ "*.zip" }, QDir::Files, QDir::Time);  // newest first
}

// Newest change of any file in the world folder.
QDateTime lastChange(const QString& worldDir)
{
    QDateTime newest;
    QDirIterator it(worldDir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        if (it.fileName() == "session.lock")
            continue;
        const auto t = it.fileInfo().lastModified();
        if (!newest.isValid() || t > newest)
            newest = t;
    }
    return newest;
}

// Zips one world. Runs on a worker thread; touches no widgets.
QString backupWorld(const QString& instanceId, const QString& worldDir)
{
    const QString world = QFileInfo(worldDir).fileName();
    QDir out(QDir(backupRoot(instanceId)).filePath(world));
    if (!out.mkpath("."))
        return QObject::tr("Couldn't make the backup folder for %1.").arg(world);
    const QString target = out.filePath(QDateTime::currentDateTime().toString(kStamp) + ".zip");
    const QString partial = target + ".part";

    {
        MMCZip::ArchiveWriter zip(partial);
        if (auto r = zip.open(); !r)
            return QObject::tr("Couldn't write the backup of %1: %2").arg(world, r.error());
        QDir base(worldDir);
        QDirIterator it(worldDir, QDir::Files | QDir::Hidden, QDirIterator::Subdirectories);
        while (it.hasNext()) {
            it.next();
            if (it.fileName() == "session.lock")
                continue;
            if (auto r = zip.addFile(it.filePath(), base.relativeFilePath(it.filePath())); !r) {
                zip.close();
                QFile::remove(partial);
                return QObject::tr("Couldn't back up %1: %2").arg(world, r.error());
            }
        }
        if (auto r = zip.close(); !r) {
            QFile::remove(partial);
            return QObject::tr("Couldn't finish the backup of %1: %2").arg(world, r.error());
        }
    }
    if (!QFile::rename(partial, target)) {
        QFile::remove(partial);
        return QObject::tr("Couldn't save the backup of %1.").arg(world);
    }
    // Keep the newest few; the oldest go.
    const auto all = backupsOf(instanceId, world);
    for (int i = kKeepPerWorld; i < all.size(); i++)
        QFile::remove(all[i].absoluteFilePath());
    return {};
}

// Backs up every world (or only those changed since their newest backup). Returns the errors, if any.
QStringList backupWorlds(const QString& instanceId, const QString& saves, bool onlyChanged)
{
    QStringList errors;
    const auto worlds = QDir(saves).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot);
    for (const auto& w : worlds) {
        if (!QFileInfo::exists(QDir(w.absoluteFilePath()).filePath("level.dat")))
            continue;
        if (onlyChanged) {
            const auto existing = backupsOf(instanceId, w.fileName());
            if (!existing.isEmpty() && lastChange(w.absoluteFilePath()) <= existing.first().lastModified())
                continue;
        }
        const QString err = backupWorld(instanceId, w.absoluteFilePath());
        if (!err.isEmpty())
            errors << err;
    }
    return errors;
}

}  // namespace

void afterGame(MinecraftInstance* inst)
{
    if (!inst || !APPLICATION->settings()->get("EmberAutoBackup").toBool())
        return;
    const QString id = inst->id();
    const QString saves = savesDir(inst);
    if (!QDir(saves).exists())
        return;
    auto future = QtConcurrent::run([id, saves] { return backupWorlds(id, saves, true); });
    auto* watcher = new QFutureWatcher<QStringList>(APPLICATION);
    QObject::connect(watcher, &QFutureWatcher<QStringList>::finished, watcher, [watcher] {
        for (const auto& e : watcher->result())
            qWarning() << "Ember world backup:" << e;
        watcher->deleteLater();
    });
    watcher->setFuture(future);
}

void showDialog(QWidget* parent)
{
    QList<MinecraftInstance*> insts;
    for (int i = 0; i < APPLICATION->instances()->count(); i++)
        insts << APPLICATION->instances()->at(i);
    if (insts.isEmpty()) {
        QMessageBox::information(parent, QObject::tr("World backups"), QObject::tr("There are no profiles yet."));
        return;
    }

    QDialog dlg(parent);
    dlg.setWindowTitle(QObject::tr("World backups"));
    dlg.resize(620, 480);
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

    auto* tree = new QTreeWidget(&dlg);
    tree->setHeaderLabels({ QObject::tr("World and backup"), QObject::tr("Size") });
    tree->header()->setSectionResizeMode(0, QHeaderView::Stretch);
    layout->addWidget(tree, 1);

    auto* state = new QLabel(&dlg);
    state->setWordWrap(true);
    layout->addWidget(state);

    auto* autoBox = new QCheckBox(
        QObject::tr("Back up worlds automatically when you close the game (only worlds that changed; keeps the newest %1 of each)")
            .arg(kKeepPerWorld),
        &dlg);
    autoBox->setChecked(APPLICATION->settings()->get("EmberAutoBackup").toBool());
    QObject::connect(autoBox, &QCheckBox::toggled, &dlg, [](bool on) { APPLICATION->settings()->set("EmberAutoBackup", on); });
    layout->addWidget(autoBox);

    auto* buttons = new QHBoxLayout;
    auto* backupNow = new QPushButton(QObject::tr("Back up now"), &dlg);
    auto* restore = new QPushButton(QObject::tr("Restore as a copy"), &dlg);
    auto* openFolder = new QPushButton(QObject::tr("Open backups folder"), &dlg);
    auto* close = new QPushButton(QObject::tr("Close"), &dlg);
    buttons->addWidget(backupNow);
    buttons->addWidget(restore);
    buttons->addWidget(openFolder);
    buttons->addStretch(1);
    buttons->addWidget(close);
    layout->addLayout(buttons);
    QObject::connect(close, &QPushButton::clicked, &dlg, &QDialog::accept);

    auto current = [&]() -> MinecraftInstance* {
        int i = picker->currentIndex();
        return i >= 0 && i < insts.size() ? insts[i] : nullptr;
    };

    auto refresh = [&] {
        tree->clear();
        auto* inst = current();
        if (!inst)
            return;
        QDir root(backupRoot(inst->id()));
        QStringList worlds = QDir(savesDir(inst)).entryList(QDir::Dirs | QDir::NoDotAndDotDot);
        for (const auto& w : root.entryList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (!worlds.contains(w))
                worlds << w;
        worlds.sort(Qt::CaseInsensitive);
        int count = 0;
        for (const auto& w : worlds) {
            auto* item = new QTreeWidgetItem(tree, { w });
            const auto files = backupsOf(inst->id(), w);
            for (const auto& f : files) {
                const auto when = QDateTime::fromString(f.completeBaseName(), kStamp);
                auto* b = new QTreeWidgetItem(
                    item, { when.isValid() ? QLocale().toString(when, QLocale::ShortFormat) : f.completeBaseName(),
                            QLocale().formattedDataSize(f.size()) });
                b->setData(0, Qt::UserRole, f.absoluteFilePath());
                b->setData(0, Qt::UserRole + 1, w);
                count++;
            }
            if (files.isEmpty())
                new QTreeWidgetItem(item, { QObject::tr("No backups yet") });
            item->setExpanded(true);
        }
        state->setText(worlds.isEmpty() ? QObject::tr("This profile has no worlds yet.")
                                         : QObject::tr("%n backup(s). Restoring makes a new world next to the old one; nothing is overwritten.",
                                                       "", count));
    };

    QObject::connect(picker, &QComboBox::currentIndexChanged, &dlg, [&] { refresh(); });

    QObject::connect(backupNow, &QPushButton::clicked, &dlg, [&] {
        auto* inst = current();
        if (!inst)
            return;
        if (inst->isRunning()) {
            QMessageBox::information(&dlg, QObject::tr("World backups"),
                                     QObject::tr("Close the game first, so the worlds aren't being saved while Ember copies them."));
            return;
        }
        backupNow->setEnabled(false);
        restore->setEnabled(false);
        state->setText(QObject::tr("Backing up..."));
        const QString id = inst->id();
        const QString saves = savesDir(inst);
        QPointer<QDialog> guard(&dlg);
        auto* watcher = new QFutureWatcher<QStringList>(&dlg);
        QObject::connect(watcher, &QFutureWatcher<QStringList>::finished, &dlg, [&, watcher, guard] {
            if (!guard)
                return;
            const auto errors = watcher->result();
            watcher->deleteLater();
            backupNow->setEnabled(true);
            restore->setEnabled(true);
            refresh();
            if (!errors.isEmpty())
                QMessageBox::warning(&dlg, QObject::tr("World backups"), errors.join("\n"));
        });
        watcher->setFuture(QtConcurrent::run([id, saves] { return backupWorlds(id, saves, false); }));
    });

    QObject::connect(restore, &QPushButton::clicked, &dlg, [&] {
        auto* inst = current();
        auto* item = tree->currentItem();
        const QString zip = item ? item->data(0, Qt::UserRole).toString() : QString();
        if (!inst || zip.isEmpty()) {
            QMessageBox::information(&dlg, QObject::tr("World backups"), QObject::tr("Pick a backup under a world first."));
            return;
        }
        if (inst->isRunning()) {
            QMessageBox::information(&dlg, QObject::tr("World backups"), QObject::tr("Close the game first."));
            return;
        }
        const QString world = item->data(0, Qt::UserRole + 1).toString();
        QDir saves(savesDir(inst));
        saves.mkpath(".");
        const QString base = QObject::tr("%1 (backup %2)").arg(world, item->text(0)).replace('/', '-').replace(':', '-');
        QString name = base;
        for (int n = 2; saves.exists(name); n++)
            name = QString("%1 %2").arg(base).arg(n);
        const QString target = saves.filePath(name);
        if (auto r = MMCZip::extractDir(zip, target); !r) {
            QDir(target).removeRecursively();
            QMessageBox::warning(&dlg, QObject::tr("World backups"), QObject::tr("Couldn't restore the backup: %1").arg(r.error()));
            return;
        }
        QMessageBox::information(&dlg, QObject::tr("World backups"),
                                 QObject::tr("Restored as the world \"%1\". It's in the profile's world list; your other worlds are unchanged.")
                                     .arg(name));
        refresh();
    });

    QObject::connect(openFolder, &QPushButton::clicked, &dlg, [&] {
        if (auto* inst = current())
            DesktopServices::openPath(backupRoot(inst->id()), true);
    });

    refresh();
    dlg.exec();
}

}  // namespace ember::backups
