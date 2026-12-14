// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by it.
 *  Ember's own main window layout: a side bar, a home page with a large Play button and
 *  profile cards, a profiles page and an add-ons page. Written for Ember Launcher.
 */
#pragma once

#include <QIcon>
#include <QList>
#include <QPointer>
#include <QWidget>

class QAction;
class QButtonGroup;
class QHBoxLayout;
class QLabel;
class QPushButton;
class QStackedWidget;
class QVBoxLayout;

class QMenu;
class QComboBox;
class QCheckBox;
class QLineEdit;

namespace ember {

struct Profile {
    QString id;
    QString name;
    QString subtitle;
    QIcon icon;
};

struct ShellActions {
    QAction* launch = nullptr;
    QAction* kill = nullptr;
    QAction* edit = nullptr;
    QAction* folder = nullptr;
    QAction* add = nullptr;
    QAction* settings = nullptr;
    QAction* accounts = nullptr;
    QAction* skins = nullptr;
    QAction* textures = nullptr;
    QMenu* more = nullptr;  // folders, help and the rest of the classic menus
    QMenu* accountMenu = nullptr;  // sign in, switch account, manage accounts
    QWidget* friendsPage = nullptr;  // the Friends page, made by the main window
};

// The glowing banner behind the selected profile.
class Hero : public QWidget {
    Q_OBJECT
   public:
    explicit Hero(QWidget* parent = nullptr);
    void setRunning(bool running);
    void setGlass(bool glass);
    void setArt(const QPixmap& art);

   protected:
    void paintEvent(QPaintEvent*) override;
    void showEvent(QShowEvent*) override;
    void hideEvent(QHideEvent*) override;
    void timerEvent(QTimerEvent*) override;

   private:
    struct Spark {
        float x, y, r, speed, phase;
    };
    QList<Spark> m_sparks;
    int m_timer = 0;
    float m_t = 0;
    bool m_running = false;
    bool m_glass = false;
    QPixmap m_art;
};

class Shell : public QWidget {
    Q_OBJECT
   public:
    Shell(QWidget* instanceView, const ShellActions& actions, const QIcon& logo, QWidget* parent = nullptr);

    void setInstance(const Profile& profile, bool running);  // empty id: nothing selected
    void setProfiles(const QList<Profile>& profiles);
    void setAccountName(const QString& name);
    void showPage(int page);
    void setPrismState(bool ready, const QString& note);
    void setFriendsBadge(int unread);
    void setHostingOptions(bool tellFriends, bool offlineJoin, const QString& names);
    void setPlayThroughName(const QString& launcher);  // "Prism" or "MultiMC"
    // The menu behind the small Mods button beside PLAY.
    void setModsMenu(QMenu* menu);
    // The Liquid Glass look: frosted panels over a soft coloured backdrop.
    void setGlass(bool glass);

   protected:
    void paintEvent(QPaintEvent*) override;
    void resizeEvent(QResizeEvent*) override;

   signals:
    void joinWorldRequested(const QString& address);
    void getModsRequested();
    void profileChosen(const QString& id);
    void instancePageRequested(const QString& page);  // "mods", "resourcepacks", "shaderpacks"
    void playWithPrismRequested();
    void pageShown(int page);
    void hostingOptionsChanged(bool tellFriends, bool offlineJoin, const QString& names);

   private:
    QWidget* makeSideBar(const QIcon& logo);
    QWidget* makeHome();
    QWidget* makeProfilesPage(QWidget* instanceView);
    QWidget* makeAddonsPage();
    QWidget* makeMultiplayerPage();
    QPushButton* navButton(const QString& text, int iconKind, int page);
    void rebuildCards();
    void syncActions();

    ShellActions m_actions;
    QStackedWidget* m_stack = nullptr;
    QButtonGroup* m_nav = nullptr;
    Hero* m_hero = nullptr;
    QLabel* m_state = nullptr;
    QLabel* m_name = nullptr;
    QLabel* m_sub = nullptr;
    QLabel* m_bigIcon = nullptr;
    QPushButton* m_play = nullptr;
    QComboBox* m_picker = nullptr;
    QMenu* m_modsMenu = nullptr;
    bool m_glass = false;
    QPixmap m_backdrop;
    QPushButton* m_stop = nullptr;
    QPushButton* m_editBtn = nullptr;
    QPushButton* m_folderBtn = nullptr;
    QPushButton* m_modsBtn = nullptr;
    QPushButton* m_account = nullptr;
    QPushButton* m_prismBtn = nullptr;
    QPushButton* m_friendsNav = nullptr;
    QCheckBox* m_tellFriends = nullptr;
    QCheckBox* m_offlineJoin = nullptr;
    QLineEdit* m_offlineNames = nullptr;
    void emitHosting();
    QLabel* m_prismNote = nullptr;
    bool m_prismReady = false;
    QWidget* m_cards = nullptr;
    QHBoxLayout* m_cardsLayout = nullptr;
    QList<Profile> m_profiles;
    QString m_current;
};

// Ember's own line icons, drawn in code.
QIcon lineIcon(int kind, const QColor& colour);
enum IconKind { HomeIcon, GridIcon, PuzzleIcon, GearIcon, UserIcon, ShirtIcon, PlayIcon, StopIcon, PenIcon, FolderIcon, PlusIcon, BrushIcon, SparkIcon, SunIcon, PeopleIcon, ChatIcon };

}  // namespace ember
