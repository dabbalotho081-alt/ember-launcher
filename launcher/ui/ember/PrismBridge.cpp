// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by it.
 */
#include "PrismBridge.h"

#include <QCoreApplication>
#include <QDir>
#include <QDirIterator>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QStringList>
#include <QTextStream>

namespace ember::prism {

static QString tr(const char* s)
{
    return QCoreApplication::translate("EmberPrismBridge", s);
}

QString Info::status() const
{
    if (exe.isEmpty() && dataDir.isEmpty())
        return tr("Prism Launcher isn't installed on this PC.");
    if (exe.isEmpty())
        return tr("Found Prism's data folder, but not the Prism app itself.");
    if (!hasAccount)
        return tr("Prism is installed but has no Microsoft account signed in.");
    return tr("Prism is signed in. Play with Prism starts this profile through Prism.");
}

static QStringList dataCandidates()
{
    QStringList out;
    const QString env = qEnvironmentVariable("EMBER_PRISM_DATA");  // for a portable Prism
    if (!env.isEmpty())
        out << env;
#if defined(Q_OS_WIN)
    out << qEnvironmentVariable("APPDATA") + "/PrismLauncher";
#elif defined(Q_OS_MACOS)
    out << QDir::homePath() + "/Library/Application Support/PrismLauncher";
#else
    out << QDir::homePath() + "/.local/share/PrismLauncher";
    out << QDir::homePath() + "/.var/app/org.prismlauncher.PrismLauncher/data/PrismLauncher";
#endif
    return out;
}

static QStringList exeCandidates(const QString& dataDir)
{
    QStringList out;
    const QString env = qEnvironmentVariable("EMBER_PRISM_EXE");
    if (!env.isEmpty())
        out << env;
#if defined(Q_OS_WIN)
    out << qEnvironmentVariable("LOCALAPPDATA") + "/Programs/PrismLauncher/prismlauncher.exe";
    out << qEnvironmentVariable("ProgramFiles") + "/PrismLauncher/prismlauncher.exe";
    out << qEnvironmentVariable("ProgramFiles(x86)") + "/PrismLauncher/prismlauncher.exe";
    out << QDir::homePath() + "/scoop/apps/prismlauncher/current/prismlauncher.exe";
    if (!dataDir.isEmpty())
        out << dataDir + "/prismlauncher.exe";  // a portable copy keeps its data beside the program
#else
    Q_UNUSED(dataDir)
    const QString onPath = QStandardPaths::findExecutable("prismlauncher");
    if (!onPath.isEmpty())
        out << onPath;
    out << "/Applications/Prism Launcher.app/Contents/MacOS/prismlauncher";
#endif
    return out;
}

// Only asks whether a Microsoft account with a game profile is listed. Nothing else in the
// file is looked at or kept.
// Looks only at each account's type, Minecraft name and whether it owns the game, the same
// things Prism checks before it allows an offline account. Nothing else is kept.
bool listsOwningMicrosoftAccount(const QString& accountsFile, QString* name)
{
    QFile f(accountsFile);
    if (!f.open(QIODevice::ReadOnly))
        return false;
    const QJsonDocument doc = QJsonDocument::fromJson(f.readAll());
    f.close();
    const QJsonArray accounts = doc.object().value("accounts").toArray();
    for (const QJsonValue& v : accounts) {
        const QJsonObject a = v.toObject();
        if (a.value("type").toString() != "MSA")
            continue;
        const QString profileName = a.value("profile").toObject().value("name").toString();
        if (profileName.isEmpty())
            continue;
        // Prism treats an account saved before it stored ownership as owning the game.
        const QJsonValue owns = a.value("entitlement").toObject().value("ownsMinecraft");
        if (owns.isBool() && !owns.toBool())
            continue;
        if (name)
            *name = profileName;
        return true;
    }
    return false;
}

static bool hasMicrosoftAccount(const QString& dataDir, QString* name)
{
    return listsOwningMicrosoftAccount(dataDir + "/accounts.json", name);
}

QString instancesDirFrom(const QString& dataDir, const QString& cfgName)
{
    QString dir = "instances";
    QFile cfg(dataDir + "/" + cfgName);
    if (cfg.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QTextStream in(&cfg);
        while (!in.atEnd()) {
            const QString line = in.readLine().trimmed();
            if (line.startsWith("InstanceDir=")) {
                dir = line.mid(12).trimmed();
                break;
            }
        }
    }
    if (dir.isEmpty())
        dir = "instances";
    return QDir::isAbsolutePath(dir) ? QDir::cleanPath(dir) : QDir::cleanPath(dataDir + "/" + dir);
}

static QString instancesDirOf(const QString& dataDir)
{
    return instancesDirFrom(dataDir, "prismlauncher.cfg");
}

Info detect()
{
    Info info;
    for (const QString& d : dataCandidates()) {
        if (QFileInfo(d).isDir()) {
            info.dataDir = d;
            break;
        }
    }
    for (const QString& e : exeCandidates(info.dataDir)) {
        if (!e.isEmpty() && QFileInfo(e).isExecutable()) {
            info.exe = e;
            break;
        }
    }
    if (!info.dataDir.isEmpty()) {
        info.hasAccount = hasMicrosoftAccount(info.dataDir, &info.accountName);
        info.instancesDir = instancesDirOf(info.dataDir);
    }
    return info;
}

static bool copyTree(const QString& from, const QString& to)
{
    QDir src(from);
    if (!QDir().mkpath(to))
        return false;
    QDirIterator it(from, QDir::AllEntries | QDir::Hidden | QDir::System | QDir::NoDotAndDotDot, QDirIterator::Subdirectories);
    while (it.hasNext()) {
        it.next();
        const QFileInfo fi = it.fileInfo();
        if (fi.isSymLink())
            continue;
        const QString target = to + "/" + src.relativeFilePath(fi.filePath());
        if (fi.isDir()) {
            if (!QDir().mkpath(target))
                return false;
        } else if (!QFile::copy(fi.filePath(), target)) {
            return false;
        }
    }
    return true;
}

QString play(const Info& info, const QString& instanceRoot, const QString& instanceId, bool* copied)
{
    if (copied)
        *copied = false;
    if (!info.ready())
        return info.status();
    return playThrough("Prism Launcher", info.exe, info.instancesDir, instanceRoot, instanceId, copied);
}

QString playThrough(const QString& launcherName, const QString& exe, const QString& instancesDir, const QString& instanceRoot,
                    const QString& instanceId, bool* copied)
{
    if (copied)
        *copied = false;
    if (instanceId.isEmpty() || instanceId.contains('/') || instanceId.contains('\\') || instanceId.startsWith('.'))
        return tr("This profile's folder name can't be used in %1.").arg(launcherName);
    const QString target = instancesDir + "/" + instanceId;
    if (!QFileInfo(target).exists()) {
        if (!QFileInfo(instanceRoot + "/instance.cfg").exists())
            return tr("Couldn't find this profile's files.");
        if (!copyTree(instanceRoot, target)) {
            QDir(target).removeRecursively();
            return tr("Couldn't copy the profile into %1's instances folder.").arg(launcherName);
        }
        if (copied)
            *copied = true;
    }
    if (!QProcess::startDetached(exe, { "--launch", instanceId }))
        return tr("Couldn't start %1.").arg(launcherName);
    return QString();
}

bool unlocksOffline(QString* accountName)
{
    const Info info = detect();
    if (accountName)
        *accountName = info.accountName;
    return info.hasAccount;
}

}  // namespace ember::prism
