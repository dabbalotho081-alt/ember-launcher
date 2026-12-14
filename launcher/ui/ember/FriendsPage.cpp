// SPDX-License-Identifier: GPL-3.0-only
#include "FriendsPage.h"
#include "FriendsClient.h"

#include <QApplication>
#include <QClipboard>
#include <QDesktopServices>
#include <QDateTime>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMessageBox>
#include <QPushButton>
#include <QScrollBar>
#include <QStackedWidget>
#include <QTextBrowser>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

namespace ember::friends {

namespace {
enum Role { IdRole = Qt::UserRole + 1, KindRole };

QLabel* label(const QString& text, const char* name)
{
    auto l = new QLabel(text);
    l->setObjectName(name);
    l->setWordWrap(true);
    return l;
}

QPushButton* button(const QString& text, const char* name = "EmberGhost")
{
    auto b = new QPushButton(text);
    b->setObjectName(name);
    b->setCursor(Qt::PointingHandCursor);
    b->setMinimumHeight(34);
    return b;
}
}  // namespace

FriendsPage::FriendsPage(Client* client, QWidget* parent) : QWidget(parent), m_client(client)
{
    auto col = new QVBoxLayout(this);
    col->setContentsMargins(26, 24, 26, 16);
    col->setSpacing(8);
    col->addWidget(label(tr("Friends"), "EmberPageTitle"));
    m_views = new QStackedWidget;
    m_views->addWidget(makeSetup());
    m_views->addWidget(makeSignIn());
    m_views->addWidget(makeMain());
    col->addWidget(m_views, 1);
    m_notice = label(QString(), "EmberPageHint");
    m_notice->hide();
    col->addWidget(m_notice);
    m_noticeTimer = new QTimer(this);
    m_noticeTimer->setSingleShot(true);
    connect(m_noticeTimer, &QTimer::timeout, m_notice, &QLabel::hide);

    connect(m_client, &Client::changed, this, &FriendsPage::rebuild);
    connect(m_client, &Client::signedInChanged, this, &FriendsPage::rebuild);
    connect(m_client, &Client::notice, this, &FriendsPage::showNotice);
    rebuild();
}

QWidget* FriendsPage::makeSetup()
{
    auto w = new QWidget;
    auto col = new QVBoxLayout(w);
    col->setContentsMargins(0, 4, 0, 0);
    col->setSpacing(10);
    col->addWidget(label(tr("Friends and chat use a small online service that you run on your own free Cloudflare account. "
                            "If a friend already set one up, paste their address below instead."),
                         "EmberPageHint"));
    col->addWidget(label(tr("Set it up once"), "EmberSection"));
    col->addWidget(label(tr("1. Press the button, then sign in to Cloudflare (or make a free account) and connect GitHub when it asks.\n"
                            "2. Press Create and Deploy, and wait for it to finish.\n"
                            "3. Copy the workers.dev address it shows and paste it below."),
                         "EmberPageHint"));
    auto deploy = button(tr("Set up on Cloudflare..."), "EmberPlay");
    deploy->setFixedHeight(38);
    connect(deploy, &QPushButton::clicked, this, [] {
        QDesktopServices::openUrl(QUrl(QStringLiteral(
            "https://deploy.workers.cloudflare.com/?url=https://github.com/dabbalotho081-alt/ember-launcher/tree/main/friends-server")));
    });
    auto deployRow = new QHBoxLayout;
    deployRow->addWidget(deploy);
    deployRow->addStretch();
    col->addLayout(deployRow);
    col->addSpacing(8);
    col->addWidget(label(tr("Service address"), "EmberSection"));
    auto row = new QHBoxLayout;
    m_serverEdit = new QLineEdit;
    m_serverEdit->setObjectName("EmberAddress");
    m_serverEdit->setPlaceholderText("https://ember-friends.your-name.workers.dev");
    m_serverEdit->setFixedHeight(38);
    auto save = button(tr("Save"));
    save->setFixedHeight(38);
    auto choose = [this] {
        m_editingServer = false;
        emit serverChosen(m_serverEdit->text());
        rebuild();
    };
    connect(save, &QPushButton::clicked, this, choose);
    connect(m_serverEdit, &QLineEdit::returnPressed, this, choose);
    row->addWidget(m_serverEdit, 1);
    row->addWidget(save);
    col->addLayout(row);
    col->addWidget(label(tr("Friends get the same address in their Ember. Only https addresses work."), "EmberPageHint"));
    col->addStretch();
    return w;
}

QWidget* FriendsPage::makeSignIn()
{
    auto w = new QWidget;
    auto col = new QVBoxLayout(w);
    col->setContentsMargins(0, 4, 0, 0);
    col->setSpacing(10);
    col->addWidget(label(tr("Sign in to chat with friends and send them your world."), "EmberPageHint"));
    m_accountLabel = label(QString(), "EmberSection");
    col->addWidget(m_accountLabel);
    m_signInBtn = button(tr("Sign in to friends"), "EmberPlay");
    m_signInBtn->setFixedWidth(200);
    connect(m_signInBtn, &QPushButton::clicked, this, &FriendsPage::signInRequested);
    col->addWidget(m_signInBtn);
    m_whyNot = label(QString(), "EmberPageHint");
    col->addWidget(m_whyNot);
    col->addWidget(label(tr("Microsoft accounts are checked with Mojang and show a tick. Offline accounts get a number after "
                            "their name, like ember_player#1234, because their names can't be checked."),
                         "EmberPageHint"));
    auto change = button(tr("Change service address"));
    change->setFixedWidth(200);
    connect(change, &QPushButton::clicked, this, [this] {
        m_editingServer = true;
        m_views->setCurrentIndex(0);
    });
    col->addWidget(change);
    col->addStretch();
    return w;
}

QWidget* FriendsPage::makeMain()
{
    auto w = new QWidget;
    auto row = new QHBoxLayout(w);
    row->setContentsMargins(0, 4, 0, 0);
    row->setSpacing(16);

    // Left: me, add a friend, the list.
    auto left = new QVBoxLayout;
    left->setSpacing(8);
    auto meRow = new QHBoxLayout;
    m_me = label(QString(), "EmberSection");
    m_me->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto copy = button(tr("Copy"));
    copy->setToolTip(tr("Copy your name to send to friends"));
    connect(copy, &QPushButton::clicked, this, [this] {
        QApplication::clipboard()->setText(m_client->myHandle());
        showNotice(tr("Your name is copied."));
    });
    meRow->addWidget(m_me, 1);
    meRow->addWidget(copy);
    left->addLayout(meRow);
    auto addRow = new QHBoxLayout;
    m_addEdit = new QLineEdit;
    m_addEdit->setObjectName("EmberAddress");
    m_addEdit->setPlaceholderText(tr("Name, or Name#1234"));
    m_addEdit->setFixedHeight(34);
    auto add = button(tr("Add"));
    auto doAdd = [this] {
        m_client->addFriend(m_addEdit->text());
        m_addEdit->clear();
    };
    connect(add, &QPushButton::clicked, this, doAdd);
    connect(m_addEdit, &QLineEdit::returnPressed, this, doAdd);
    addRow->addWidget(m_addEdit, 1);
    addRow->addWidget(add);
    left->addLayout(addRow);
    m_list = new QListWidget;
    m_list->setObjectName("EmberFriendList");
    m_list->setFrameShape(QFrame::NoFrame);
    connect(m_list, &QListWidget::currentItemChanged, this, [this](QListWidgetItem* item) {
        if (!item || item->data(KindRole).toString().isEmpty())
            return;
        m_selectedId = item->data(IdRole).toString();
        m_selectedKind = item->data(KindRole).toString();
        showSelected();
    });
    left->addWidget(m_list, 1);
    auto signOut = button(tr("Sign out of friends"));
    connect(signOut, &QPushButton::clicked, m_client, &Client::signOut);
    left->addWidget(signOut);
    auto leftBox = new QWidget;
    leftBox->setLayout(left);
    leftBox->setFixedWidth(270);
    row->addWidget(leftBox);

    // Right: chat with a friend, or what to do with a request or a blocked player.
    m_right = new QStackedWidget;
    auto empty = new QWidget;
    auto ec = new QVBoxLayout(empty);
    ec->addWidget(label(tr("Pick a friend to chat. Add friends with their name; offline names need their number."),
                        "EmberPageHint"));
    ec->addStretch();
    m_right->addWidget(empty);

    auto chat = new QWidget;
    auto cc = new QVBoxLayout(chat);
    cc->setContentsMargins(0, 0, 0, 0);
    cc->setSpacing(8);
    auto head = new QHBoxLayout;
    auto titles = new QVBoxLayout;
    titles->setSpacing(0);
    m_chatTitle = label(QString(), "EmberSection");
    m_chatStatus = label(QString(), "EmberPageHint");
    titles->addWidget(m_chatTitle);
    titles->addWidget(m_chatStatus);
    head->addLayout(titles, 1);
    auto inviteBtn = button(tr("Invite to my world"));
    connect(inviteBtn, &QPushButton::clicked, this, &FriendsPage::invite);
    auto removeBtn = button(tr("Remove"));
    connect(removeBtn, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Remove friend"), tr("Remove %1 from your friends?").arg(m_client->handleOf(m_selectedId))) ==
            QMessageBox::Yes)
            m_client->remove(m_selectedId);
    });
    auto blockBtn = button(tr("Block"));
    connect(blockBtn, &QPushButton::clicked, this, [this] {
        if (QMessageBox::question(this, tr("Block player"),
                                  tr("Block %1? They stop being your friend, can't message you or send you requests, "
                                     "and aren't told.")
                                      .arg(m_client->handleOf(m_selectedId))) == QMessageBox::Yes)
            m_client->block(m_selectedId);
    });
    head->addWidget(inviteBtn);
    head->addWidget(removeBtn);
    head->addWidget(blockBtn);
    cc->addLayout(head);
    m_chat = new QTextBrowser;
    m_chat->setObjectName("EmberChat");
    m_chat->setOpenLinks(false);
    m_chat->setOpenExternalLinks(false);
    connect(m_chat, &QTextBrowser::anchorClicked, this, [this](const QUrl& url) {
        if (url.scheme() != "ember-join")
            return;
        const auto msgs = m_client->conversation(m_selectedId);
        const int i = url.path().toInt();
        if (i >= 0 && i < msgs.size() && !msgs[i].invite.isEmpty())
            emit joinWorldRequested(msgs[i].invite);
    });
    cc->addWidget(m_chat, 1);
    auto inRow = new QHBoxLayout;
    m_input = new QLineEdit;
    m_input->setObjectName("EmberAddress");
    m_input->setPlaceholderText(tr("Message"));
    m_input->setMaxLength(500);
    m_input->setFixedHeight(40);
    auto sendBtn = button(tr("Send"), "EmberPlay");
    sendBtn->setFixedHeight(40);
    connect(sendBtn, &QPushButton::clicked, this, &FriendsPage::send);
    connect(m_input, &QLineEdit::returnPressed, this, &FriendsPage::send);
    inRow->addWidget(m_input, 1);
    inRow->addWidget(sendBtn);
    cc->addLayout(inRow);
    m_right->addWidget(chat);

    auto actions = new QWidget;
    auto ac = new QVBoxLayout(actions);
    ac->setContentsMargins(0, 0, 0, 0);
    m_actionText = label(QString(), "EmberSection");
    ac->addWidget(m_actionText);
    auto abtns = new QHBoxLayout;
    m_actA = button(QString(), "EmberPlay");
    m_actB = button(QString());
    m_actC = button(QString());
    abtns->addWidget(m_actA);
    abtns->addWidget(m_actB);
    abtns->addWidget(m_actC);
    abtns->addStretch();
    ac->addLayout(abtns);
    ac->addStretch();
    connect(m_actA, &QPushButton::clicked, this, [this] {
        if (m_selectedKind == "incoming")
            m_client->accept(m_selectedId);
        else if (m_selectedKind == "outgoing")
            m_client->cancel(m_selectedId);
        else if (m_selectedKind == "blocked")
            m_client->unblock(m_selectedId);
    });
    connect(m_actB, &QPushButton::clicked, this, [this] {
        if (m_selectedKind == "incoming")
            m_client->decline(m_selectedId);
    });
    connect(m_actC, &QPushButton::clicked, this, [this] {
        if (m_selectedKind == "incoming")
            m_client->block(m_selectedId);
    });
    m_right->addWidget(actions);
    row->addWidget(m_right, 1);
    return w;
}

void FriendsPage::setAccount(const QString& labelText, const QString& whyNot)
{
    m_accountLabel->setText(labelText);
    m_whyNot->setText(whyNot);
    m_whyNot->setVisible(!whyNot.isEmpty());
    m_signInBtn->setEnabled(whyNot.isEmpty() && !m_client->busy());
}

void FriendsPage::showNotice(const QString& text)
{
    m_notice->setText(text);
    m_notice->show();
    m_noticeTimer->start(8000);
}

void FriendsPage::rebuild()
{
    if (!m_client->configured()) {
        m_views->setCurrentIndex(0);
        return;
    }
    m_serverEdit->setText(m_client->server());
    if (!m_client->signedIn()) {
        m_views->setCurrentIndex(m_editingServer ? 0 : 1);
        m_signInBtn->setText(m_client->busy() ? tr("Signing in...") : tr("Sign in to friends"));
        m_signInBtn->setEnabled(!m_client->busy() && m_whyNot->text().isEmpty());
        m_selectedId.clear();
        m_renderedId.clear();
        return;
    }
    m_views->setCurrentIndex(2);
    m_me->setText(tr("You: %1%2").arg(m_client->myHandle(), m_client->meVerified() ? QString::fromUtf8(" ✓") : QString()));

    const QSignalBlocker block(m_list);
    m_list->clear();
    QListWidgetItem* keep = nullptr;
    auto section = [this](const QString& text) {
        auto it = new QListWidgetItem(text, m_list);
        it->setFlags(Qt::NoItemFlags);
        QFont f = it->font();
        f.setBold(true);
        it->setFont(f);
    };
    auto person = [&](const Person& p, const QString& kind, const QString& extra) {
        QString t = p.handle;
        if (p.verified)
            t += QString::fromUtf8(" ✓");
        if (!extra.isEmpty())
            t += "  " + extra;
        auto it = new QListWidgetItem(t, m_list);
        it->setData(IdRole, p.id);
        it->setData(KindRole, kind);
        if (p.id == m_selectedId && kind == m_selectedKind)
            keep = it;
        return it;
    };
    if (!m_client->incoming().isEmpty()) {
        section(tr("Requests"));
        for (const auto& p : m_client->incoming())
            person(p, "incoming", tr("wants to be friends"));
    }
    section(m_client->friends().isEmpty() ? tr("Friends (none yet)") : tr("Friends"));
    for (const auto& p : m_client->friends()) {
        const int unread = m_client->unreadFrom(p.id);
        QString extra = p.online ? QString::fromUtf8("● ") + (p.status.isEmpty() ? tr("online") : p.status) : tr("offline");
        if (unread)
            extra += tr("  (%1 new)").arg(unread);
        auto it = person(p, "friend", extra);
        if (!p.online)
            it->setForeground(QColor(140, 140, 150));
    }
    if (!m_client->outgoing().isEmpty()) {
        section(tr("Sent requests"));
        for (const auto& p : m_client->outgoing())
            person(p, "outgoing", tr("waiting"));
    }
    if (!m_client->blocked().isEmpty()) {
        section(tr("Blocked"));
        for (const auto& p : m_client->blocked())
            person(p, "blocked", QString());
    }
    if (keep) {
        m_list->setCurrentItem(keep);
        showSelected();
    } else {
        m_selectedId.clear();
        m_renderedId.clear();
        m_right->setCurrentIndex(0);
    }
}

void FriendsPage::showSelected()
{
    const QString who = m_client->handleOf(m_selectedId);
    if (m_selectedKind == "friend") {
        m_right->setCurrentIndex(1);
        m_chatTitle->setText(who);
        for (const auto& p : m_client->friends())
            if (p.id == m_selectedId)
                m_chatStatus->setText(p.online ? (p.status.isEmpty() ? tr("Online") : p.status) : tr("Offline"));
        m_client->markRead(m_selectedId);
        renderChat();
        return;
    }
    m_right->setCurrentIndex(2);
    m_actB->setVisible(m_selectedKind == "incoming");
    m_actC->setVisible(m_selectedKind == "incoming");
    if (m_selectedKind == "incoming") {
        m_actionText->setText(tr("%1 wants to be your friend.").arg(who));
        m_actA->setText(tr("Accept"));
        m_actB->setText(tr("Decline"));
        m_actC->setText(tr("Block"));
    } else if (m_selectedKind == "outgoing") {
        m_actionText->setText(tr("You asked %1 to be friends. They haven't answered yet.").arg(who));
        m_actA->setText(tr("Cancel request"));
    } else {
        m_actionText->setText(tr("You blocked %1. They can't message you or send requests.").arg(who));
        m_actA->setText(tr("Unblock"));
    }
}

void FriendsPage::renderChat()
{
    const auto msgs = m_client->conversation(m_selectedId);
    if (m_renderedId == m_selectedId && m_renderedCount == msgs.size())
        return;
    m_renderedId = m_selectedId;
    m_renderedCount = msgs.size();
    const QString them = m_client->handleOf(m_selectedId).toHtmlEscaped();
    QString html;
    for (int i = 0; i < msgs.size(); i++) {
        const auto& m = msgs[i];
        const bool mine = m.from == m_client->myId();
        const QString when = QDateTime::fromMSecsSinceEpoch(m.at).toString("HH:mm");
        html += QString("<p style='margin:0 0 8px 0'><b style='color:%1'>%2</b> <span style='color:#7d7d86'>%3</span><br>")
                    .arg(mine ? "#e8875a" : "#e4e4e7", mine ? tr("You") : them, when);
        if (!m.text.isEmpty())
            html += m.text.toHtmlEscaped().replace("\n", "<br>");
        if (!m.invite.isEmpty()) {
            if (!m.text.isEmpty())
                html += "<br>";
            html += mine ? tr("You sent your world: %1").arg(m.invite.toHtmlEscaped())
                         : tr("Invited you to their world: %1 &nbsp;<a href='ember-join:%2' style='color:#e8875a'><b>Join</b></a>")
                               .arg(m.invite.toHtmlEscaped())
                               .arg(i);
        }
        html += "</p>";
    }
    if (msgs.isEmpty())
        html = "<p style='color:#7d7d86'>" + tr("No messages yet. Say hi, or invite them to your world.") + "</p>";
    m_chat->setHtml(html);
    m_chat->verticalScrollBar()->setValue(m_chat->verticalScrollBar()->maximum());
}

void FriendsPage::send()
{
    if (m_selectedKind != "friend" || m_selectedId.isEmpty())
        return;
    m_client->sendMessage(m_selectedId, m_input->text());
    m_input->clear();
}

void FriendsPage::invite()
{
    if (m_selectedKind != "friend")
        return;
    bool ok = false;
    const QString address = QInputDialog::getText(
        this, tr("Invite to my world"),
        tr("Open your world to LAN in the game. With the e4mc mod, it puts a public address in the chat; click it to copy, "
           "then paste it here."),
        QLineEdit::Normal, m_lastInvite, &ok);
    if (!ok || address.trimmed().isEmpty())
        return;
    m_lastInvite = address.trimmed();
    m_client->sendInvite(m_selectedId, m_lastInvite);
}

}  // namespace ember::friends
