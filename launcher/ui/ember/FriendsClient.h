// SPDX-License-Identifier: GPL-3.0-only
// Ember friends and chat: talks to Ember's own friends service (friends-server/ in this repo),
// which the owner of this build hosts on their own Cloudflare account.
//
// A Microsoft account proves its Minecraft profile the way a Minecraft server checks a player:
// Ember asks Mojang's session server to join a random id, then the friends service asks Mojang
// whether that profile joined. Ember's own access token only ever goes to Mojang.
// Offline accounts get a name with a number (Name#1234) and are never shown as verified.
// Email accounts sign in with a code sent to their address, then pick a name of their own.
#pragma once

#include <QHash>
#include <QJsonObject>
#include <QObject>
#include <QTimer>
#include <QVector>
#include <functional>

class QNetworkAccessManager;
class QNetworkReply;

namespace ember::friends {

// The friends service this build of Ember uses unless someone picks another one.
inline constexpr const char* kDefaultServer = "https://ember-friends.dabbalotho081.workers.dev";

struct Identity {
    bool microsoft = false;
    QString name;         // Minecraft name
    QString profileId;    // Microsoft only: Minecraft profile UUID
    QString accessToken;  // Microsoft only: Ember's own Minecraft token, sent to Mojang only
    bool valid() const { return !name.isEmpty() && (!microsoft || (!profileId.isEmpty() && !accessToken.isEmpty())); }
    QString key() const { return (microsoft ? "ms:" + profileId : "off:" + name).toLower(); }
};

struct Person {
    QString id;
    QString handle;
    bool verified = false;
    bool online = false;
    QString status;
};

// A search result: someone you could add, and where things stand with them.
struct Found {
    QString id;
    QString handle;
    bool verified = false;
    QString relation;  // none, friend, sent, incoming
};

struct Message {
    qint64 id = 0;
    QString from;
    QString to;
    QString text;
    QString invite;
    qint64 at = 0;
};

class Client : public QObject {
    Q_OBJECT
   public:
    // storePath: a JSON file where offline sign-in keys and sessions are kept.
    Client(QNetworkAccessManager* network, const QString& storePath, QObject* parent = nullptr);

    void setServer(const QString& url);
    QString server() const { return m_server; }
    bool configured() const { return !m_server.isEmpty(); }

    void signIn(const Identity& who);
    void signOut();

    // Email sign-in: send a code, check it, and for a new address pick a name.
    void emailStart(const QString& email);
    void emailVerify(const QString& code);
    void emailChooseName(const QString& name);
    void emailCancel();
    QString pendingEmail() const { return m_pendingEmail; }
    bool emailNeedsName() const { return !m_ticket.isEmpty(); }
    bool emailCodeSent() const { return !m_pendingEmail.isEmpty() && m_ticket.isEmpty(); }
    // Signs in again with the email account used last on this PC, if its session is still saved.
    bool resumeEmail();
    bool hasSavedEmail() const;
    bool signedInWithEmail() const { return signedIn() && m_who.name.startsWith('@'); }

    void search(const QString& text);
    void addFriendById(const QString& id, const QString& handle);
    bool findable() const { return m_findable; }
    void setFindable(bool on);
    bool hasSavedSignIn(const Identity& who) const;
    bool signedIn() const { return !m_token.isEmpty(); }
    bool busy() const { return m_busy; }
    QString myId() const { return m_me.id; }
    QString myHandle() const { return m_me.handle; }
    bool meVerified() const { return m_me.verified; }

    void setFast(bool fast);  // poll every few seconds while the Friends page is open
    void refreshNow();

    const QVector<Person>& friends() const { return m_friends; }
    const QVector<Person>& incoming() const { return m_incoming; }
    const QVector<Person>& outgoing() const { return m_outgoing; }
    const QVector<Person>& blocked() const { return m_blocked; }
    QVector<Message> conversation(const QString& friendId) const { return m_chats.value(friendId); }
    int unreadFrom(const QString& friendId) const { return m_unread.value(friendId); }
    int unreadTotal() const;
    void markRead(const QString& friendId);
    QString handleOf(const QString& id) const;

    void addFriend(const QString& handle);
    void accept(const QString& id) { act("accept", id); }
    void decline(const QString& id) { act("decline", id); }
    void cancel(const QString& id) { act("cancel", id); }
    void remove(const QString& id) { act("remove", id); }
    void block(const QString& id) { act("block", id); }
    void unblock(const QString& id) { act("unblock", id); }
    void sendMessage(const QString& to, const QString& text);
    void sendInvite(const QString& to, const QString& address, const QString& text = QString());
    void setStatus(const QString& status);
    void sendInviteToAll(const QString& address, const QString& text);
    void deleteAccount();

    static QString explain(const QString& code);

   signals:
    void changed();
    void signedInChanged();
    void notice(const QString& text);  // a short line for the user, e.g. an error or "Request sent"
    void emailStepChanged();
    void searchResults(const QString& text, const QVector<Found>& results);

   private:
    using Done = std::function<void(int status, const QJsonObject& body)>;
    void call(const QString& method, const QString& path, const QJsonObject& body, bool auth, Done done);
    void act(const QString& what, const QString& id);
    void poll();
    void finishSignIn(const QJsonObject& body);
    void applyState(const QJsonObject& state);
    void failSignIn(const QString& text);
    QJsonObject loadStore() const;
    void saveStore(const QJsonObject& store) const;

    QNetworkAccessManager* m_network;
    QString m_storePath;
    QString m_server;
    Identity m_who;
    QString m_token;
    bool m_busy = false;
    bool m_polling = false;
    Person m_me;
    QVector<Person> m_friends, m_incoming, m_outgoing, m_blocked;
    QHash<QString, QVector<Message>> m_chats;
    QHash<QString, int> m_unread;
    qint64 m_lastId = 0;
    bool m_firstState = true;
    QTimer m_timer;
    QString m_mojangJoinUrl;
    QString m_status;
    QString m_pendingEmail;
    QString m_ticket;
    bool m_findable = true;
};

}  // namespace ember::friends
