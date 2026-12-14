// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by it.
 *  "Play with Prism sign-in": finds an installed Prism Launcher, checks only whether it has a
 *  Microsoft account, and starts a profile through Prism's own command line so that Prism
 *  signs in. Ember never reads, copies, reuses or refreshes Prism's sign-in tokens.
 */
#pragma once

#include <QString>

namespace ember::prism {

struct Info {
    QString exe;           // Prism's program, if found
    QString dataDir;       // Prism's data folder, if found
    QString instancesDir;  // where Prism keeps its instances
    bool hasAccount = false;
    QString accountName;   // the Minecraft name of that account, shown in Prism's account list
    bool ready() const { return !exe.isEmpty() && !instancesDir.isEmpty() && hasAccount; }
    QString status() const;  // one line for the home page
};

Info detect();

// True when Prism has a Microsoft account that owns Minecraft, by the same rule Prism uses to
// allow offline accounts. Only the account's type, name and ownership are looked at.
bool unlocksOffline(QString* accountName = nullptr);

// Copies the profile into Prism if Prism has no instance of that name yet, then starts it
// through Prism. Returns an empty string on success, or what went wrong.
QString play(const Info& info, const QString& instanceRoot, const QString& instanceId, bool* copied);

// Shared with the other MultiMC-style launchers (MultiMC itself):
// whether an accounts.json in MultiMC's format lists a Microsoft account that owns Minecraft,
bool listsOwningMicrosoftAccount(const QString& accountsFile, QString* name);
// the instances folder named in a MultiMC-style config file,
QString instancesDirFrom(const QString& dataDir, const QString& cfgName);
// and copying a profile in and starting it with "<exe> --launch <id>".
QString playThrough(const QString& launcherName, const QString& exe, const QString& instancesDir, const QString& instanceRoot,
                    const QString& instanceId, bool* copied);

}  // namespace ember::prism
