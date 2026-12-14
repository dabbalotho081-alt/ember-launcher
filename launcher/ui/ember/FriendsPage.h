// SPDX-License-Identifier: GPL-3.0-only
// The Friends page: friends list, requests, blocking and chat with world invites.
#pragma once

#include <QVector>
#include <QWidget>

class QCheckBox;
class QLabel;
class QLineEdit;
class QListWidget;
class QPushButton;
class QStackedWidget;
class QTextBrowser;
class QTimer;

namespace ember::friends {

class Client;
struct Found;

class FriendsPage : public QWidget {
    Q_OBJECT
   public:
    explicit FriendsPage(Client* client, QWidget* parent = nullptr);

    // What the sign-in button says, and why it can't be used (empty when it can).
    void setAccount(const QString& label, const QString& whyNot);
    void showNotice(const QString& text);
    void setLastInvite(const QString& address) { m_lastInvite = address; }

   signals:
    void signInRequested();
    void serverChosen(const QString& url);
    void joinWorldRequested(const QString& address);

   private:
    void rebuild();
    void showSelected();
    void renderChat();
    void send();
    void invite();
    QWidget* makeSetup();
    QWidget* makeSignIn();
    QWidget* makeMain();
    void showResults(const QString& text, const QVector<Found>& results);
    void addFromSearch();

    Client* m_client;
    QStackedWidget* m_views;
    QLineEdit* m_serverEdit;
    QLabel* m_accountLabel;
    QLabel* m_whyNot;
    QPushButton* m_signInBtn;
    QLabel* m_me;
    QLineEdit* m_addEdit;
    QListWidget* m_results;
    QPushButton* m_addBtn;
    QTimer* m_searchTimer;
    QCheckBox* m_findable;
    QStackedWidget* m_emailSteps;
    QLineEdit* m_emailEdit;
    QLineEdit* m_codeEdit;
    QLineEdit* m_nameEdit;
    QLabel* m_codeSentTo;
    QPushButton* m_sendCodeBtn;
    QPushButton* m_codeBtn;
    QPushButton* m_nameBtn;
    QListWidget* m_list;
    QStackedWidget* m_right;
    QLabel* m_chatTitle;
    QLabel* m_chatStatus;
    QTextBrowser* m_chat;
    QLineEdit* m_input;
    QLabel* m_actionText;
    QPushButton* m_actA;
    QPushButton* m_actB;
    QPushButton* m_actC;
    QLabel* m_notice;
    QTimer* m_noticeTimer;
    QString m_selectedId;
    QString m_selectedKind;
    QString m_lastInvite;
    int m_renderedCount = -1;
    bool m_editingServer = false;
    QString m_renderedId;
};

}  // namespace ember::friends
