// SPDX-License-Identifier: GPL-3.0-only
#include "EmberUpdater.h"

#include <QApplication>
#include <QCoreApplication>
#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QMessageBox>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QPointer>
#include <QProcess>
#include <QProgressDialog>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QUrl>

#include "Application.h"
#include "settings/SettingsObject.h"

#ifndef EMBER_BUILD
#define EMBER_BUILD 0
#endif

namespace ember::updater {

namespace {
const char* kReleaseApi = "https://api.github.com/repos/dabbalotho081-alt/ember-launcher/releases/tags/latest";
const char* kDownloadPrefix = "https://github.com/dabbalotho081-alt/ember-launcher/releases/download/";

bool s_busy = false;

bool portableCopy()
{
    return QFile::exists(QDir(QCoreApplication::applicationDirPath()).filePath("portable.txt"));
}

QNetworkRequest request(const QUrl& url)
{
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader, "EmberLauncher-updater");
    r.setRawHeader("Accept", "application/vnd.github+json");
    r.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::NoLessSafeRedirectPolicy);
    return r;
}

// Writes a small script that waits for Ember to close, installs the update and opens Ember again, then runs it
// hidden and closes Ember.
void installAndRestart(QWidget* parent, const QString& file, bool portable)
{
    const QString appDir = QDir::toNativeSeparators(QCoreApplication::applicationDirPath());
    const QString exe = QDir::toNativeSeparators(QCoreApplication::applicationFilePath());
    const QString work = QFileInfo(file).absolutePath();
    const QString pid = QString::number(QCoreApplication::applicationPid());
    const QString f = QDir::toNativeSeparators(file);

    QStringList lines = {
        "@echo off",
        "chcp 65001 >nul",
        ":wait",
        QString("tasklist /FI \"PID eq %1\" /NH | find \"%1\" >nul && (timeout /t 1 /nobreak >nul & goto wait)").arg(pid),
    };
    if (portable) {
        const QString unpacked = QDir::toNativeSeparators(QDir(work).filePath("unpacked"));
        lines << QString("rmdir /s /q \"%1\" 2>nul").arg(unpacked) << QString("mkdir \"%1\"").arg(unpacked)
              << QString("tar -xf \"%1\" -C \"%2\"").arg(f, unpacked)
              // Copies only the program's files; your instances, accounts and settings aren't in the zip.
              << QString("robocopy \"%1\" \"%2\" /E /R:5 /W:1 /NFL /NDL /NJH /NJS >nul").arg(unpacked, appDir);
    } else {
        // The installer keeps Ember's folder and your data in %APPDATA%.
        lines << QString("start \"\" /wait \"%1\" /S").arg(f);
    }
    lines << QString("start \"\" \"%1\"").arg(exe);

    const QString script = QDir(work).filePath("ember-update.cmd");
    QFile out(script);
    if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        QMessageBox::warning(parent, QObject::tr("Ember update"), QObject::tr("Ember couldn't prepare the update."));
        return;
    }
    out.write(lines.join("\r\n").toUtf8() + "\r\n");
    out.close();

    QProcess p;
    p.setProgram("cmd.exe");
    p.setArguments({ "/c", QDir::toNativeSeparators(script) });
#ifdef Q_OS_WIN
    p.setCreateProcessArgumentsModifier([](QProcess::CreateProcessArguments* args) { args->flags |= 0x08000000; /* no window */ });
#endif
    if (!p.startDetached()) {
        QMessageBox::warning(parent, QObject::tr("Ember update"), QObject::tr("Ember couldn't start the update."));
        return;
    }
    QApplication::quit();
}

void download(QWidget* parent, const QUrl& url, const QString& sha256, int build, bool portable)
{
    const QString work = QDir(QStandardPaths::writableLocation(QStandardPaths::TempLocation)).filePath("ember-update");
    QDir().mkpath(work);
    const QString file = QDir(work).filePath(portable ? "EmberLauncher-Windows-Portable.zip" : "EmberLauncher-Setup.exe");

    auto progress = new QProgressDialog(QObject::tr("Downloading Ember build %1...").arg(build), QObject::tr("Cancel"), 0, 100, parent);
    progress->setWindowTitle(QObject::tr("Ember update"));
    progress->setAttribute(Qt::WA_DeleteOnClose);
    progress->setMinimumDuration(0);
    progress->show();

    auto reply = APPLICATION->network()->get(request(url));
    QObject::connect(progress, &QProgressDialog::canceled, reply, &QNetworkReply::abort);
    QObject::connect(reply, &QNetworkReply::downloadProgress, progress, [progress](qint64 got, qint64 total) {
        if (total > 0)
            progress->setValue(int(got * 100 / total));
    });
    QObject::connect(reply, &QNetworkReply::finished, parent, [=] {
        reply->deleteLater();
        const bool cancelled = progress->wasCanceled();
        progress->close();
        s_busy = false;
        if (cancelled)
            return;
        const QByteArray data = reply->readAll();
        if (reply->error() != QNetworkReply::NoError || data.isEmpty()) {
            QMessageBox::warning(parent, QObject::tr("Ember update"),
                                 QObject::tr("The download didn't finish: %1. Try again later from Check for updates.").arg(reply->errorString()));
            return;
        }
        // GitHub lists a SHA-256 for each file in the release; a file that doesn't match isn't installed.
        if (!sha256.isEmpty() && QCryptographicHash::hash(data, QCryptographicHash::Sha256).toHex() != sha256.toLower()) {
            QMessageBox::warning(parent, QObject::tr("Ember update"),
                                 QObject::tr("The downloaded file doesn't match the release, so Ember didn't install it."));
            return;
        }
        QFile out(file);
        if (!out.open(QIODevice::WriteOnly | QIODevice::Truncate) || out.write(data) != data.size()) {
            QMessageBox::warning(parent, QObject::tr("Ember update"), QObject::tr("Ember couldn't save the update."));
            return;
        }
        out.close();
        installAndRestart(parent, file, portable);
    });
}

void offer(QWidget* parent, const QJsonObject& release, int build, bool manual)
{
    const bool portable = portableCopy();
    const QString assetName = portable ? "EmberLauncher-Windows-Portable.zip" : "EmberLauncher-Setup.exe";
    QUrl url;
    QString sha256;
    for (const auto& a : release.value("assets").toArray()) {
        const auto asset = a.toObject();
        if (asset.value("name").toString() != assetName)
            continue;
        const QString link = asset.value("browser_download_url").toString();
        // Only Ember's own release files.
        if (link.startsWith(kDownloadPrefix))
            url = QUrl(link);
        const QString digest = asset.value("digest").toString();
        if (digest.startsWith("sha256:"))
            sha256 = digest.mid(7);
    }
    if (!url.isValid()) {
        if (manual)
            QMessageBox::information(parent, QObject::tr("Ember update"),
                                     QObject::tr("A new build is being published right now. Try again in a few minutes."));
        return;
    }

    QMessageBox box(parent);
    box.setWindowTitle(QObject::tr("Ember update"));
    box.setIcon(QMessageBox::Information);
    box.setText(QObject::tr("Ember build %1 is ready (you have build %2).").arg(build).arg(currentBuild()));
    box.setInformativeText(QObject::tr("Ember will download it, close, install it and open again. Your accounts, profiles, "
                                       "worlds and settings stay as they are."));
    auto now = box.addButton(QObject::tr("Update now"), QMessageBox::AcceptRole);
    box.addButton(QObject::tr("Later"), QMessageBox::RejectRole);
    auto skip = manual ? nullptr : box.addButton(QObject::tr("Skip this build"), QMessageBox::DestructiveRole);
    box.setDefaultButton(now);
    box.exec();
    if (skip && box.clickedButton() == skip) {
        APPLICATION->settings()->set("EmberSkippedBuild", build);
        return;
    }
    if (box.clickedButton() != now)
        return;
    if (APPLICATION->runningInstances() > 0) {
        QMessageBox::information(parent, QObject::tr("Ember update"),
                                 QObject::tr("Close Minecraft first, then choose Check for updates in the ... menu."));
        return;
    }
    s_busy = true;
    download(parent, url, sha256, build, portable);
}
}  // namespace

int currentBuild()
{
    return EMBER_BUILD;
}

void check(QWidget* parent, bool manual)
{
#ifndef Q_OS_WIN
    if (manual)
        QMessageBox::information(parent, QObject::tr("Ember update"), QObject::tr("Ember updates itself on Windows only."));
    return;
#endif
    if (s_busy)
        return;
    if (!manual && !APPLICATION->settings()->get("EmberAutoUpdate").toBool())
        return;
    if (currentBuild() <= 0) {
        if (manual)
            QMessageBox::information(parent, QObject::tr("Ember update"),
                                     QObject::tr("This copy of Ember was built by hand, so it doesn't update itself."));
        return;
    }
    QPointer<QWidget> guard(parent);
    auto reply = APPLICATION->network()->get(request(QUrl(kReleaseApi)));
    QObject::connect(reply, &QNetworkReply::finished, reply, [reply, guard, manual] {
        reply->deleteLater();
        if (!guard)
            return;
        if (reply->error() != QNetworkReply::NoError) {
            if (manual)
                QMessageBox::warning(guard, QObject::tr("Ember update"),
                                     QObject::tr("Ember couldn't reach GitHub to check for updates: %1").arg(reply->errorString()));
            return;
        }
        const auto release = QJsonDocument::fromJson(reply->readAll()).object();
        // The release title carries the build number, e.g. "Ember Launcher build 123".
        static const QRegularExpression buildRe("build (\\d+)", QRegularExpression::CaseInsensitiveOption);
        const auto m = buildRe.match(release.value("name").toString());
        const int build = m.hasMatch() ? m.captured(1).toInt() : 0;
        if (build <= currentBuild() || (!manual && build == APPLICATION->settings()->get("EmberSkippedBuild").toInt())) {
            if (manual)
                QMessageBox::information(guard, QObject::tr("Ember update"),
                                         QObject::tr("Ember is up to date (build %1).").arg(currentBuild()));
            return;
        }
        offer(guard, release, build, manual);
    });
}

}  // namespace ember::updater
