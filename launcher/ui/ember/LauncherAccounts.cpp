// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by any of the
 *  launchers named here. See LauncherAccounts.h for what is and isn't looked at.
 */
#include "LauncherAccounts.h"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSet>
#include <QStandardPaths>
#include <QStringList>

#include "PrismBridge.h"

namespace ember::launchers {

static QString tr(const char* s)
{
    return QCoreApplication::translate("EmberLauncherAccounts", s);
}

static QString appData()
{
#if defined(Q_OS_WIN)
    return qEnvironmentVariable("APPDATA");
#elif defined(Q_OS_MACOS)
    return QDir::homePath() + "/Library/Application Support";
#else
    const QString xdg = qEnvironmentVariable("XDG_DATA_HOME");
    return xdg.isEmpty() ? QDir::homePath() + "/.local/share" : xdg;
#endif
}

static QStringList dirs(const char* envName, const QStringList& defaults)
{
    QStringList out;
    const QString env = qEnvironmentVariable(envName);
    if (!env.isEmpty())
        out << env;
    out << defaults;
    return out;
}

static QByteArray readSmallFile(const QString& path, qint64 limit = 64 * 1024 * 1024)
{
    QFile f(path);
    if (!f.open(QIODevice::ReadOnly) || f.size() > limit)
        return {};
    return f.readAll();
}

// ------------------------------------------------------------------ the official Minecraft Launcher

// launcher_accounts.json (and the Microsoft Store copy) maps each account to its type and its
// Minecraft profile. A Minecraft profile name is only there for an account with Java Edition.
static bool officialLauncher(QString* name)
{
#if defined(Q_OS_WIN)
    const QString def = appData() + "/.minecraft";
#elif defined(Q_OS_MACOS)
    const QString def = appData() + "/minecraft";
#else
    const QString def = QDir::homePath() + "/.minecraft";
#endif
    for (const QString& dir : dirs("EMBER_MC_DIR", { def })) {
        for (const char* file : { "launcher_accounts_microsoft_store.json", "launcher_accounts.json" }) {
            const QJsonObject accounts = QJsonDocument::fromJson(readSmallFile(dir + "/" + file)).object().value("accounts").toObject();
            for (auto it = accounts.begin(); it != accounts.end(); ++it) {
                const QJsonObject a = it.value().toObject();
                if (a.value("type").toString().compare("Mojang", Qt::CaseInsensitive) == 0)
                    continue;  // old Mojang accounts were retired and no longer sign in
                const QString profile = a.value("minecraftProfile").toObject().value("name").toString();
                if (profile.isEmpty())
                    continue;
                if (name)
                    *name = profile;
                return true;
            }
        }
    }
    return false;
}

// ------------------------------------------------------------------ Modrinth App

// A small reader for the SQLite file format, so Ember doesn't need SQLite to ask one question:
// how many rows the Modrinth App's table of signed-in Minecraft accounts has. Rows are counted
// from the b-tree page headers; their contents are never decoded.
namespace {
struct Sqlite {
    const QByteArray& d;
    int pageSize = 0;
    int usable = 0;
    QSet<quint32> seen;

    explicit Sqlite(const QByteArray& data) : d(data) {}

    bool open()
    {
        if (d.size() < 100 || !d.startsWith(QByteArray("SQLite format 3\0", 16)))
            return false;
        pageSize = u16(16);
        if (pageSize == 1)
            pageSize = 65536;
        if (pageSize < 512 || (pageSize & (pageSize - 1)))
            return false;
        usable = pageSize - quint8(d[20]);
        return usable >= 480;
    }
    quint32 u16(qsizetype at) const { return at + 2 <= d.size() ? (quint8(d[at]) << 8) | quint8(d[at + 1]) : 0; }
    quint32 u32(qsizetype at) const { return at + 4 <= d.size() ? (u16(at) << 16) | u16(at + 2) : 0; }
    // reads a SQLite varint at pos, moving pos past it
    bool varint(qsizetype& pos, qsizetype end, quint64& out) const
    {
        out = 0;
        for (int i = 0; i < 9; i++) {
            if (pos >= end || pos >= d.size())
                return false;
            const quint8 b = quint8(d[pos++]);
            if (i == 8) {
                out = (out << 8) | b;
                return true;
            }
            out = (out << 7) | (b & 0x7f);
            if (!(b & 0x80))
                return true;
        }
        return true;
    }
    qsizetype pageStart(quint32 page) const { return qsizetype(page - 1) * pageSize; }
    qsizetype headerAt(quint32 page) const { return pageStart(page) + (page == 1 ? 100 : 0); }

    // Walks a table b-tree. For each leaf cell calls onCell(cellOffset, cellEnd); returns false on damage.
    template <typename F>
    bool walk(quint32 page, F onCell, int depth = 0)
    {
        if (page == 0 || depth > 32 || seen.contains(page) || pageStart(page) + pageSize > d.size())
            return false;
        seen.insert(page);
        const qsizetype h = headerAt(page);
        const quint8 type = quint8(d[h]);
        const quint32 cells = u16(h + 3);
        const qsizetype end = pageStart(page) + pageSize;
        if (type == 0x0D) {
            for (quint32 i = 0; i < cells; i++) {
                const qsizetype cell = pageStart(page) + u16(h + 8 + 2 * i);
                if (cell <= h || cell >= end)
                    return false;
                if (!onCell(cell, end))
                    return false;
            }
            return true;
        }
        if (type == 0x05) {
            for (quint32 i = 0; i < cells; i++) {
                const qsizetype cell = pageStart(page) + u16(h + 12 + 2 * i);
                if (cell <= h || cell + 4 > end || !walk(u32(cell), onCell, depth + 1))
                    return false;
            }
            return walk(u32(h + 8), onCell, depth + 1);
        }
        return false;
    }

    // The root page of a table, read from the type, name and rootpage columns of sqlite_master.
    quint32 rootOf(const QString& table)
    {
        quint32 root = 0;
        const QByteArray want = table.toUtf8();
        seen.clear();
        walk(1, [&](qsizetype cell, qsizetype end) {
            qsizetype pos = cell;
            quint64 payload = 0, rowid = 0;
            if (!varint(pos, end, payload) || !varint(pos, end, rowid))
                return false;
            // only the part of the record stored on this page is looked at
            const qsizetype x = usable - 35;
            qsizetype local = qsizetype(payload);
            if (local > x) {
                const qsizetype m = ((usable - 12) * 32 / 255) - 23;
                const qsizetype k = m + qsizetype((payload - m) % (usable - 4));
                local = k <= x ? k : m;
            }
            const qsizetype recEnd = qMin(end, pos + local);
            const qsizetype rec = pos;
            quint64 headerSize = 0;
            if (!varint(pos, recEnd, headerSize))
                return true;
            const qsizetype headerEnd = rec + qsizetype(headerSize);
            QList<quint64> types;
            while (pos < headerEnd && types.size() < 4) {
                quint64 t = 0;
                if (!varint(pos, headerEnd, t))
                    return true;
                types << t;
            }
            if (types.size() < 4)
                return true;
            qsizetype at = headerEnd;
            QByteArray texts[3];
            for (int c = 0; c < 3; c++) {
                if (types[c] < 13 || !(types[c] & 1))
                    return true;
                const qsizetype len = qsizetype((types[c] - 13) / 2);
                if (at + len > recEnd)
                    return true;
                texts[c] = d.mid(at, len);
                at += len;
            }
            static const int intSize[] = { 0, 1, 2, 3, 4, 6, 8 };
            if (texts[0] == "table" && texts[1] == want && types[3] >= 1 && types[3] <= 6) {
                const int n = intSize[types[3]];
                if (at + n > recEnd)
                    return true;
                quint64 v = 0;
                for (int i = 0; i < n; i++)
                    v = (v << 8) | quint8(d[at + i]);
                root = quint32(v);
                return false;  // found: stop walking
            }
            return true;
        });
        return root;
    }

    int rows(const QString& table)
    {
        const quint32 root = rootOf(table);
        if (!root)
            return -1;
        seen.clear();
        int count = 0;
        if (!walk(root, [&](qsizetype, qsizetype) {
                count++;
                return true;
            }))
            return -1;
        return count;
    }
};
}  // namespace

int sqliteRowCount(const QByteArray& db, const QString& table)
{
    Sqlite s(db);
    if (!s.open())
        return -1;
    return s.rows(table);
}

// The Modrinth App keeps its signed-in Minecraft accounts in the minecraft_users table of
// app.db, and only adds one after Microsoft and Minecraft accept the sign-in.
static bool modrinthApp()
{
    for (const QString& dir : dirs("EMBER_MODRINTH_DIR", { appData() + "/ModrinthApp" })) {
        const QByteArray db = readSmallFile(dir + "/app.db");
        if (db.isEmpty())
            continue;
        if (sqliteRowCount(db, "minecraft_users") > 0)
            return true;
    }
    return false;
}

// ------------------------------------------------------------------ ATLauncher

// ATLauncher keeps its accounts in configs/accounts.json. A Microsoft account there has the
// type "microsoft" and its Minecraft name.
static bool atLauncher(QString* name)
{
    QStringList defaults;
#if defined(Q_OS_WIN)
    defaults << appData() + "/ATLauncher" << qEnvironmentVariable("LOCALAPPDATA") + "/Programs/ATLauncher"
             << QDir::homePath() + "/ATLauncher";
#elif defined(Q_OS_MACOS)
    defaults << appData() + "/ATLauncher";
#else
    defaults << appData() + "/atlauncher" << QDir::homePath() + "/.var/app/com.atlauncher.ATLauncher/data";
#endif
    for (const QString& dir : dirs("EMBER_ATL_DIR", defaults)) {
        const QJsonDocument doc = QJsonDocument::fromJson(readSmallFile(dir + "/configs/accounts.json"));
        const QJsonArray list = doc.isArray() ? doc.array() : doc.object().value("accounts").toArray();
        for (const QJsonValue& v : list) {
            const QJsonObject a = v.toObject();
            if (a.value("type").toString().compare("microsoft", Qt::CaseInsensitive) != 0)
                continue;
            const QString mc = a.value("minecraftUsername").toString();
            if (mc.isEmpty())
                continue;
            if (name)
                *name = mc;
            return true;
        }
    }
    return false;
}

// ------------------------------------------------------------------ MultiMC

QString MultiMC::status() const
{
    if (!found())
        return tr("MultiMC isn't on this PC.");
    if (exe.isEmpty())
        return tr("Found MultiMC's folder, but not the MultiMC app itself.");
    if (!hasAccount)
        return tr("MultiMC has no Microsoft account signed in.");
    return tr("MultiMC is signed in. Play with MultiMC starts this profile through MultiMC.");
}

MultiMC detectMultiMC()
{
    // MultiMC is portable: its data sits beside its program, wherever the zip was unpacked.
    QStringList defaults;
#if defined(Q_OS_WIN)
    const QString home = QDir::homePath();
    defaults << home + "/MultiMC" << home + "/Desktop/MultiMC" << home + "/Downloads/MultiMC" << home + "/Documents/MultiMC"
             << "C:/MultiMC" << qEnvironmentVariable("LOCALAPPDATA") + "/Programs/MultiMC";
    const QString exeName = "MultiMC.exe";
#elif defined(Q_OS_MACOS)
    defaults << "/Applications/MultiMC.app/Data";
    const QString exeName = "../MacOS/MultiMC";
#else
    defaults << appData() + "/multimc" << QDir::homePath() + "/MultiMC";
    const QString exeName = "MultiMC";
#endif
    MultiMC m;
    for (const QString& dir : dirs("EMBER_MULTIMC_DIR", defaults)) {
        if (!QFileInfo(dir + "/accounts.json").exists() && !QFileInfo(dir + "/multimc.cfg").exists())
            continue;
        m.dataDir = dir;
        const QString exe = QDir::cleanPath(dir + "/" + exeName);
        if (QFileInfo(exe).isExecutable())
            m.exe = exe;
#if !defined(Q_OS_WIN) && !defined(Q_OS_MACOS)
        if (m.exe.isEmpty())
            m.exe = QStandardPaths::findExecutable("multimc");
#endif
        m.hasAccount = prism::listsOwningMicrosoftAccount(dir + "/accounts.json", nullptr);
        m.instancesDir = prism::instancesDirFrom(dir, "multimc.cfg");
        break;
    }
    return m;
}

static bool multiMC(QString* name)
{
    const MultiMC m = detectMultiMC();
    return m.found() && prism::listsOwningMicrosoftAccount(m.dataDir + "/accounts.json", name);
}

// ------------------------------------------------------------------ all of them

QList<Found> scan()
{
    QList<Found> out;
    QString name;
    if (prism::unlocksOffline(&name))
        out << Found{ "Prism Launcher", name };
    name.clear();
    if (officialLauncher(&name))
        out << Found{ "Minecraft Launcher", name };
    if (modrinthApp())
        out << Found{ "Modrinth App", QString() };
    name.clear();
    if (atLauncher(&name))
        out << Found{ "ATLauncher", name };
    name.clear();
    if (multiMC(&name))
        out << Found{ "MultiMC", name };
    return out;
}

bool unlocksOffline(QString* launcher, QString* accountName)
{
    const QList<Found> found = scan();
    if (found.isEmpty())
        return false;
    if (launcher)
        *launcher = found.first().launcher;
    if (accountName)
        *accountName = found.first().accountName;
    return true;
}

}  // namespace ember::launchers
