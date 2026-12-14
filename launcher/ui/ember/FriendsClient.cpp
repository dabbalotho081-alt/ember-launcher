// SPDX-License-Identifier: GPL-3.0-only
#include "FriendsClient.h"

#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QSaveFile>
#include <QUrl>
#include <QUrlQuery>

namespace ember::friends {

static const int kFastMs = 4000;
static const int kSlowMs = 30000;
static const int kKeepPerChat = 300;

Client::Client(QNetworkAccessManager* network, const QString& storePath, QObject* parent)
    : QObject(parent), m_network(network), m_storePath(storePath)
{
    m_mojangJoinUrl = qEnvironmentVariable("EMBER_MOJANG_JOIN_URL", "https://sessionserver.mojang.com/session/minecraft/join");
    m_timer.setInterval(kSlowMs);
    connect(&m_timer, &QTimer::timeout, this, &Client::poll);
}

void Client::setServer(const QString& url)
{
    QString u = url.trimmed();
    while (u.endsWith('/'))
        u.chop(1);
    const QUrl parsed(u);
    const bool local = parsed.host() == "127.0.0.1" || parsed.host() == "localhost";
    if (!u.isEmpty() && (!parsed.isValid() || parsed.host().isEmpty() || (parsed.scheme() != "https" && !local)))
        u.clear();
    if (u == m_server)
        return;
    signOut();
    m_server = u;
    emit changed();
}

QString Client::explain(const QString& code)
{
    static const QHash<QString, QString> text{
        { "no_such_player", tr("No one with that name has used Ember friends yet. Offline names need their number, like Name#1234.") },
        { "thats_you", tr("That's you.") },
        { "you_blocked_them", tr("You've blocked them. Unblock them first.") },
        { "too_many_friends", tr("That's the most friends one account can have here.") },
        { "too_many_requests", tr("You have a lot of requests waiting. Cancel some first.") },
        { "not_friends", tr("You can only chat with friends.") },
        { "too_long", tr("That message is too long.") },
        { "bad_address", tr("That world address doesn't look right.") },
        { "bad_name", tr("Names can use letters, numbers and _, 3 to 16 long.") },
        { "slow_down", tr("Slow down a little and try again.") },
        { "not_verified", tr("Mojang didn't confirm this account. Play once with it, then try again.") },
        { "challenge_expired", tr("Sign-in took too long. Try again.") },
        { "sign_in_needed", tr("Your friends sign-in ended. Sign in again.") },
        { "empty", tr("Type a message first.") },
        { "bad_email", tr("That email address doesn't look right.") },
        { "wrong_code", tr("That code isn't right. Check the email and try again.") },
        { "code_expired", tr("That code has run out. Ask for a new one.") },
        { "name_taken", tr("Someone already has that name. Try another.") },
        { "email_not_set_up", tr("Email sign-in isn't set up on this friends service yet. You can sign in with your Minecraft account instead.") },
        { "email_failed", tr("The code email couldn't be sent. Try again in a minute.") },
    };
    return text.value(code, tr("Something went wrong with the friends service (%1).").arg(code));
}

QJsonObject Client::loadStore() const
{
    QFile f(m_storePath);
    if (!f.open(QIODevice::ReadOnly))
        return {};
    return QJsonDocument::fromJson(f.readAll()).object();
}

void Client::saveStore(const QJsonObject& store) const
{
    QSaveFile f(m_storePath);
    if (!f.open(QIODevice::WriteOnly))
        return;
    f.write(QJsonDocument(store).toJson());
    f.commit();
}

void Client::call(const QString& method, const QString& path, const QJsonObject& body, bool auth, Done done)
{
    QNetworkRequest req(QUrl(m_server + path));
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setRawHeader("User-Agent", "EmberLauncher-Friends");
    req.setTransferTimeout(20000);
    if (auth)
        req.setRawHeader("Authorization", "Bearer " + m_token.toLatin1());
    QNetworkReply* reply = method == "GET" ? m_network->get(req) : m_network->post(req, QJsonDocument(body).toJson(QJsonDocument::Compact));
    connect(reply, &QNetworkReply::finished, this, [this, reply, done, auth] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        const QJsonObject obj = QJsonDocument::fromJson(reply->readAll()).object();
        if (status == 0) {
            done(0, QJsonObject{ { "error", "offline" } });
            return;
        }
        if (auth && status == 401 && !m_token.isEmpty()) {
            m_token.clear();
            m_timer.stop();
            emit signedInChanged();
            emit notice(explain("sign_in_needed"));
            return;
        }
        done(status, obj);
    });
}

void Client::failSignIn(const QString& text)
{
    m_busy = false;
    emit notice(text);
    emit signedInChanged();
}

void Client::signIn(const Identity& who)
{
    if (!configured() || !who.valid() || m_busy)
        return;
    if (signedIn() && who.key() == m_who.key())
        return;
    if (signedIn())
        signOut();
    m_who = who;
    m_busy = true;
    emit signedInChanged();

    // A saved session for this account and server is reused.
    QJsonObject store = loadStore();
    const QString sessionKey = m_server + "|" + who.key();
    const QString saved = store.value("sessions").toObject().value(sessionKey).toString();
    if (!saved.isEmpty()) {
        m_token = saved;
        call("GET", "/v1/state?since=0", {}, true, [this, who](int status, const QJsonObject& body) {
            if (status == 200) {
                m_busy = false;
                m_firstState = true;
                applyState(body);
                m_timer.start();
                emit signedInChanged();
                return;
            }
            if (status == 0) {
                m_token.clear();
                failSignIn(tr("Can't reach the friends service. Check your internet."));
                return;
            }
            // The session ended (the 401 handler already cleared it): sign in from the start.
            m_token.clear();
            m_busy = false;
            signIn(who);
        });
        return;
    }

    if (who.name.startsWith('@')) {
        // Email accounts only come back through a saved session; a new sign-in needs a code.
        m_busy = false;
        m_who = Identity{};
        emit signedInChanged();
        return;
    }

    if (!who.microsoft) {
        const QJsonObject key = store.value("offline").toObject().value(who.name.toLower()).toObject();
        if (key.contains("id")) {
            call("POST", "/v1/offline/login", { { "id", key["id"] }, { "secret", key["secret"] } }, false,
                 [this](int status, const QJsonObject& body) {
                     if (status == 200)
                         finishSignIn(body);
                     else
                         failSignIn(status == 0 ? tr("Can't reach the friends service. Check your internet.")
                                                : explain(body.value("error").toString()));
                 });
            return;
        }
        call("POST", "/v1/offline/register", { { "name", who.name } }, false, [this, who](int status, const QJsonObject& body) {
            if (status != 200) {
                failSignIn(status == 0 ? tr("Can't reach the friends service. Check your internet.")
                                       : explain(body.value("error").toString()));
                return;
            }
            QJsonObject s = loadStore();
            QJsonObject off = s.value("offline").toObject();
            off[who.name.toLower()] = QJsonObject{ { "id", body["id"] }, { "secret", body["secret"] } };
            s["offline"] = off;
            saveStore(s);
            finishSignIn(body);
        });
        return;
    }

    // Microsoft: get a one-time id, "join" it at Mojang with Ember's own token, then let the service check.
    call("POST", "/v1/ms/challenge", {}, false, [this, who](int status, const QJsonObject& body) {
        if (status != 200) {
            failSignIn(status == 0 ? tr("Can't reach the friends service. Check your internet.")
                                   : explain(body.value("error").toString()));
            return;
        }
        const QString serverId = body.value("serverId").toString();
        QNetworkRequest req{ QUrl(m_mojangJoinUrl) };
        req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
        req.setTransferTimeout(20000);
        QString profile = who.profileId;
        profile.remove('-');
        const QJsonObject join{ { "accessToken", who.accessToken }, { "selectedProfile", profile }, { "serverId", serverId } };
        auto reply = m_network->post(req, QJsonDocument(join).toJson(QJsonDocument::Compact));
        connect(reply, &QNetworkReply::finished, this, [this, reply, who, serverId] {
            reply->deleteLater();
            const int st = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (st != 204 && st != 200) {
                failSignIn(tr("Mojang didn't accept this account's sign-in. Play once with it, then try again."));
                return;
            }
            call("POST", "/v1/ms/login", { { "name", who.name }, { "serverId", serverId } }, false,
                 [this](int status, const QJsonObject& body) {
                     if (status == 200)
                         finishSignIn(body);
                     else
                         failSignIn(status == 0 ? tr("Can't reach the friends service. Check your internet.")
                                                : explain(body.value("error").toString()));
                 });
        });
    });
}

void Client::finishSignIn(const QJsonObject& body)
{
    m_token = body.value("token").toString();
    QJsonObject s = loadStore();
    QJsonObject sessions = s.value("sessions").toObject();
    sessions[m_server + "|" + m_who.key()] = m_token;
    s["sessions"] = sessions;
    if (m_who.name.startsWith('@')) {
        QJsonObject last = s.value("lastEmail").toObject();
        last[m_server] = m_who.name.mid(1);
        s["lastEmail"] = last;
    }
    saveStore(s);
    m_me.id = body.value("id").toString();
    m_me.handle = body.value("handle").toString();
    m_me.verified = body.value("verified").toBool();
    m_busy = false;
    m_lastId = 0;
    m_firstState = true;
    if (!m_status.isEmpty())
        call("POST", "/v1/presence", { { "status", m_status } }, true, [](int, const QJsonObject&) {});
    m_chats.clear();
    m_unread.clear();
    m_timer.start();
    emit signedInChanged();
    poll();
}

void Client::emailStart(const QString& email)
{
    const QString e = email.trimmed();
    if (!configured() || m_busy || e.isEmpty())
        return;
    m_busy = true;
    emit signedInChanged();
    call("POST", "/v1/email/start", { { "email", e } }, false, [this, e](int status, const QJsonObject& body) {
        m_busy = false;
        if (status == 200) {
            m_pendingEmail = e;
            m_ticket.clear();
            emit notice(body.contains("devCode") ? tr("Test code: %1").arg(body["devCode"].toString())
                                                 : tr("We sent a 6-digit code to %1. Check your spam folder too.").arg(e));
        } else {
            emit notice(status == 0 ? tr("Can't reach the friends service. Check your internet.") : explain(body["error"].toString()));
        }
        emit emailStepChanged();
        emit signedInChanged();
    });
}

void Client::emailVerify(const QString& code)
{
    if (m_pendingEmail.isEmpty() || m_busy)
        return;
    m_busy = true;
    emit signedInChanged();
    const QString e = m_pendingEmail;
    call("POST", "/v1/email/verify", { { "email", e }, { "code", code.trimmed() } }, false, [this, e](int status, const QJsonObject& body) {
        m_busy = false;
        if (status != 200) {
            const QString err = body["error"].toString();
            if (err == "code_expired")
                m_pendingEmail.clear();
            emit notice(status == 0 ? tr("Can't reach the friends service. Check your internet.") : explain(err));
            emit emailStepChanged();
            emit signedInChanged();
            return;
        }
        if (body["needName"].toBool()) {
            m_ticket = body["ticket"].toString();
            emit emailStepChanged();
            emit signedInChanged();
            return;
        }
        m_who = Identity{};
        m_who.name = "@" + e.toLower();
        m_pendingEmail.clear();
        m_ticket.clear();
        emit emailStepChanged();
        finishSignIn(body);
    });
}

void Client::emailChooseName(const QString& name)
{
    if (m_ticket.isEmpty() || m_busy)
        return;
    m_busy = true;
    emit signedInChanged();
    const QString e = m_pendingEmail;
    call("POST", "/v1/email/name", { { "ticket", m_ticket }, { "name", name.trimmed() } }, false,
         [this, e](int status, const QJsonObject& body) {
             m_busy = false;
             if (status != 200) {
                 const QString err = body["error"].toString();
                 if (err == "code_expired") {
                     m_pendingEmail.clear();
                     m_ticket.clear();
                 }
                 emit notice(status == 0 ? tr("Can't reach the friends service. Check your internet.") : explain(err));
                 emit emailStepChanged();
                 emit signedInChanged();
                 return;
             }
             m_who = Identity{};
             m_who.name = "@" + e.toLower();
             m_pendingEmail.clear();
             m_ticket.clear();
             emit emailStepChanged();
             finishSignIn(body);
         });
}

void Client::emailCancel()
{
    m_pendingEmail.clear();
    m_ticket.clear();
    emit emailStepChanged();
    emit signedInChanged();
}

bool Client::hasSavedEmail() const
{
    const QJsonObject s = loadStore();
    const QString e = s.value("lastEmail").toObject().value(m_server).toString();
    return !e.isEmpty() && s.value("sessions").toObject().contains(m_server + "|off:@" + e);
}

bool Client::resumeEmail()
{
    if (!hasSavedEmail() || signedIn() || m_busy)
        return false;
    Identity who;
    who.name = "@" + loadStore().value("lastEmail").toObject().value(m_server).toString();
    signIn(who);
    return true;
}

void Client::search(const QString& text)
{
    const QString q = text.trimmed();
    if (!signedIn() || q.size() < 2) {
        emit searchResults(q, {});
        return;
    }
    QUrlQuery query;
    query.addQueryItem("q", q);
    call("GET", "/v1/users/search?" + query.toString(QUrl::FullyEncoded), {}, true, [this, q](int status, const QJsonObject& body) {
        QVector<Found> out;
        if (status == 200)
            for (const auto& v : body["results"].toArray()) {
                const QJsonObject o = v.toObject();
                out.push_back(Found{ o["id"].toString(), o["handle"].toString(), o["verified"].toBool(), o["relation"].toString() });
            }
        emit searchResults(q, out);
    });
}

void Client::addFriendById(const QString& id, const QString& handle)
{
    if (!signedIn() || id.isEmpty())
        return;
    call("POST", "/v1/friends/request", { { "id", id } }, true, [this, handle](int status, const QJsonObject& body) {
        if (status == 200) {
            const QString r = body["result"].toString();
            emit notice(r == "friends" ? tr("You and %1 are now friends.").arg(handle)
                        : r == "already_friends" ? tr("You're already friends with %1.").arg(handle)
                                                 : tr("Friend request sent to %1.").arg(handle));
            poll();
        } else {
            emit notice(status == 0 ? tr("Can't reach the friends service.") : explain(body["error"].toString()));
        }
    });
}

void Client::setFindable(bool on)
{
    if (!signedIn() || on == m_findable)
        return;
    m_findable = on;
    call("POST", "/v1/account/findable", { { "findable", on } }, true, [this](int status, const QJsonObject& body) {
        if (status != 200)
            emit notice(explain(body["error"].toString()));
        poll();
    });
}

bool Client::hasSavedSignIn(const Identity& who) const
{
    const QJsonObject s = loadStore();
    return s.value("sessions").toObject().contains(m_server + "|" + who.key()) ||
           (!who.microsoft && s.value("offline").toObject().contains(who.name.toLower()));
}

void Client::signOut()
{
    m_timer.stop();
    if (!m_token.isEmpty()) {
        call("POST", "/v1/logout", {}, true, [](int, const QJsonObject&) {});
        QJsonObject s = loadStore();
        QJsonObject sessions = s.value("sessions").toObject();
        sessions.remove(m_server + "|" + m_who.key());
        s["sessions"] = sessions;
        if (m_who.name.startsWith('@')) {
            QJsonObject last = s.value("lastEmail").toObject();
            last.remove(m_server);
            s["lastEmail"] = last;
        }
        saveStore(s);
    }
    m_token.clear();
    m_me = Person{};
    m_who = Identity{};
    m_friends.clear();
    m_incoming.clear();
    m_outgoing.clear();
    m_blocked.clear();
    m_chats.clear();
    m_unread.clear();
    m_lastId = 0;
    emit signedInChanged();
    emit changed();
}

void Client::deleteAccount()
{
    if (!signedIn())
        return;
    const Identity who = m_who;
    call("POST", "/v1/account/delete", {}, true, [this, who](int status, const QJsonObject& body) {
        if (status != 200) {
            emit notice(explain(body.value("error").toString()));
            return;
        }
        QJsonObject s = loadStore();
        QJsonObject off = s.value("offline").toObject();
        if (!who.microsoft && !who.name.startsWith('@'))
            off.remove(who.name.toLower());
        s["offline"] = off;
        saveStore(s);
        signOut();
        emit notice(tr("Your friends account and its messages are deleted."));
    });
}

void Client::setFast(bool fast)
{
    m_timer.setInterval(fast ? kFastMs : kSlowMs);
    if (fast && signedIn())
        poll();
}

void Client::refreshNow()
{
    if (signedIn())
        poll();
}

void Client::poll()
{
    if (!signedIn() || m_polling)
        return;
    m_polling = true;
    call("GET", "/v1/state?since=" + QString::number(m_lastId), {}, true, [this](int status, const QJsonObject& body) {
        m_polling = false;
        if (status == 200)
            applyState(body);
    });
}

static QVector<Person> people(const QJsonArray& a)
{
    QVector<Person> out;
    for (const auto& v : a) {
        const QJsonObject o = v.toObject();
        out.push_back(Person{ o["id"].toString(), o["handle"].toString(), o["verified"].toBool(), o["online"].toBool(),
                              o["status"].toString() });
    }
    return out;
}

void Client::applyState(const QJsonObject& st)
{
    const QJsonObject me = st["me"].toObject();
    m_me.id = me["id"].toString();
    m_me.handle = me["handle"].toString();
    m_me.verified = me["verified"].toBool();
    m_findable = me["findable"].toBool(true);
    m_friends = people(st["friends"].toArray());
    m_incoming = people(st["incoming"].toArray());
    m_outgoing = people(st["outgoing"].toArray());
    m_blocked = people(st["blocked"].toArray());
    for (const auto& v : st["messages"].toArray()) {
        const QJsonObject o = v.toObject();
        Message m{ o["id"].toInteger(), o["from"].toString(), o["to"].toString(), o["text"].toString(), o["invite"].toString(),
                   o["at"].toInteger() };
        if (m.id <= m_lastId && !m_firstState)
            continue;
        const QString other = m.from == m_me.id ? m.to : m.from;
        auto& chat = m_chats[other];
        chat.push_back(m);
        if (chat.size() > kKeepPerChat)
            chat.remove(0, chat.size() - kKeepPerChat);
        if (m.from != m_me.id && !m_firstState) {
            m_unread[other]++;
        }
    }
    m_lastId = qMax(m_lastId, st["lastId"].toInteger());
    m_firstState = false;
    emit changed();
}

int Client::unreadTotal() const
{
    int n = 0;
    for (int v : m_unread)
        n += v;
    return n;
}

void Client::markRead(const QString& friendId)
{
    if (m_unread.remove(friendId))
        emit changed();
}

QString Client::handleOf(const QString& id) const
{
    for (const auto* list : { &m_friends, &m_incoming, &m_outgoing, &m_blocked })
        for (const auto& p : *list)
            if (p.id == id)
                return p.handle;
    return id == m_me.id ? m_me.handle : QString();
}

void Client::addFriend(const QString& handle)
{
    const QString h = handle.trimmed();
    if (h.isEmpty() || !signedIn())
        return;
    call("POST", "/v1/friends/request", { { "handle", h } }, true, [this, h](int status, const QJsonObject& body) {
        if (status == 200) {
            const QString r = body["result"].toString();
            emit notice(r == "friends" ? tr("You and %1 are now friends.").arg(h)
                        : r == "already_friends" ? tr("You're already friends with %1.").arg(h)
                                                 : tr("Friend request sent to %1.").arg(h));
            poll();
        } else {
            emit notice(status == 0 ? tr("Can't reach the friends service.") : explain(body["error"].toString()));
        }
    });
}

void Client::act(const QString& what, const QString& id)
{
    if (!signedIn())
        return;
    call("POST", "/v1/friends/" + what, { { "id", id } }, true, [this](int status, const QJsonObject& body) {
        if (status != 200)
            emit notice(status == 0 ? tr("Can't reach the friends service.") : explain(body["error"].toString()));
        poll();
    });
}

void Client::sendMessage(const QString& to, const QString& text)
{
    if (!signedIn() || text.trimmed().isEmpty())
        return;
    call("POST", "/v1/messages", { { "to", to }, { "text", text.trimmed() } }, true, [this](int status, const QJsonObject& body) {
        if (status != 200)
            emit notice(status == 0 ? tr("Can't reach the friends service.") : explain(body["error"].toString()));
        poll();
    });
}

void Client::sendInvite(const QString& to, const QString& address, const QString& text)
{
    if (!signedIn())
        return;
    QJsonObject b{ { "to", to }, { "invite", address.trimmed() } };
    if (!text.isEmpty())
        b["text"] = text;
    call("POST", "/v1/messages", b, true, [this](int status, const QJsonObject& body) {
        if (status != 200)
            emit notice(status == 0 ? tr("Can't reach the friends service.") : explain(body["error"].toString()));
        poll();
    });
}

void Client::sendInviteToAll(const QString& address, const QString& text)
{
    if (!signedIn() || m_friends.isEmpty())
        return;
    call("POST", "/v1/messages/all", { { "invite", address.trimmed() }, { "text", text } }, true,
         [this](int status, const QJsonObject& body) {
             if (status == 200)
                 emit notice(tr("Told %n friend(s) your world is open.", "", body["sent"].toInt()));
             else
                 emit notice(status == 0 ? tr("Can't reach the friends service.") : explain(body["error"].toString()));
             poll();
         });
}

void Client::setStatus(const QString& status)
{
    if (status == m_status)
        return;
    m_status = status;
    if (signedIn())
        call("POST", "/v1/presence", { { "status", status.left(60) } }, true, [](int, const QJsonObject&) {});
}

}  // namespace ember::friends
