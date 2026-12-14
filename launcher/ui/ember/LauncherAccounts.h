// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by any of the
 *  launchers named here.
 *
 *  Looks at other Minecraft launchers on this PC, the way PrismBridge looks at Prism, only to
 *  see whether one of them lists a Microsoft account with Minecraft. That is the same rule Prism
 *  uses before it allows an offline account. Only an account's type, Minecraft name and, where
 *  the launcher keeps it, whether it owns the game are looked at. Sign-in tokens are never
 *  read out, copied, kept, reused or refreshed, and no other launcher's app ID is used.
 */
#pragma once

#include <QByteArray>
#include <QList>
#include <QString>

namespace ember::launchers {

struct Found {
    QString launcher;     // "Prism Launcher", "Minecraft Launcher", "Modrinth App", "ATLauncher" or "MultiMC"
    QString accountName;  // the Minecraft name, when the launcher's list shows it
};

// Every launcher on this PC that lists a Microsoft account with Minecraft, Prism first.
QList<Found> scan();

// True when any of them does. Fills in the first one found.
bool unlocksOffline(QString* launcher = nullptr, QString* accountName = nullptr);

// MultiMC can start a profile itself ("MultiMC --launch <id>"), like Prism.
struct MultiMC {
    QString exe;
    QString dataDir;
    QString instancesDir;
    bool hasAccount = false;
    bool found() const { return !dataDir.isEmpty(); }
    bool ready() const { return !exe.isEmpty() && !instancesDir.isEmpty() && hasAccount; }
    QString status() const;
};
MultiMC detectMultiMC();

// Exposed for tests: the number of rows in a table of an SQLite file, read without SQLite and
// without opening any row. Returns -1 when the file or the table can't be read.
int sqliteRowCount(const QByteArray& db, const QString& table);

}  // namespace ember::launchers
