// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by it.
 *  Ember's own main window layout, written for Ember Launcher.
 */
#include "EmberShell.h"

#include <QAction>
#include <QButtonGroup>
#include <QFrame>
#include <QHBoxLayout>
#include <QCheckBox>
#include <QLabel>
#include <QLineEdit>
#include <QComboBox>
#include <QMenu>
#include <QResizeEvent>
#include <QStyleOption>
#include <QPropertyAnimation>
#include <QGraphicsDropShadowEffect>
#include <QSignalBlocker>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>
#include <QPushButton>
#include <QRadialGradient>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QStackedWidget>
#include <QTimerEvent>
#include <QVBoxLayout>
#include <QtMath>

namespace ember {

static const char* kShellStyle = R"(
QCheckBox { color: #d4d4d8; spacing: 8px; }
QCheckBox::indicator { width: 15px; height: 15px; border: 1px solid #45454d; border-radius: 4px; background-color: #1c1c1f; }
QCheckBox::indicator:checked { background-color: #d9622b; border-color: #d9622b; }
QCheckBox::indicator:disabled { background-color: #27272a; }
QCheckBox:disabled, QLineEdit:disabled { color: #6b6b73; }
QListWidget#EmberFriendList { background-color: #1c1c1f; border: 1px solid #2a2a2f; border-radius: 6px; padding: 4px; color: #e4e4e7; outline: none; }
QListWidget#EmberFriendList::item { padding: 6px 6px; border-radius: 4px; }
QListWidget#EmberFriendList::item:selected { background-color: #2c2c32; color: #ffffff; }
QListWidget#EmberFriendList::item:hover:!selected { background-color: #232327; }
QTextBrowser#EmberChat { background-color: #1c1c1f; border: 1px solid #2a2a2f; border-radius: 6px; padding: 8px; color: #e4e4e7; }
QLineEdit#EmberAddress { background-color: #1c1c1f; border: 1px solid #303036; border-radius: 6px; padding: 0 10px; color: #f4f4f5; }
QLineEdit#EmberAddress:focus { border-color: #d9622b; }
QPushButton#EmberAccount::menu-indicator { image: none; width: 0; }
#EmberShell { background-color: #18181b; }
#EmberSide { background-color: #131316; border-right: 1px solid #232327; }
#EmberWordmark { color: #f4f4f5; font-size: 16px; font-weight: 700; letter-spacing: 1px; }
#EmberVersionTag { color: #71717a; font-size: 11px; }
QPushButton#EmberNav { text-align: left; padding: 8px 12px; border: none; border-radius: 6px;
    color: #a1a1aa; background: transparent; font-size: 13px; font-weight: 500; }
QPushButton#EmberNav:hover { background-color: #1f1f23; color: #e4e4e7; }
QPushButton#EmberNav:checked { background-color: #232327; color: #fafafa; border-left: 2px solid #d9622b;
    border-top-left-radius: 0; border-bottom-left-radius: 0; }
QPushButton#EmberAccount { text-align: left; padding: 8px 10px; border: 1px solid #27272a; border-radius: 6px;
    color: #e4e4e7; background-color: #18181b; font-weight: 500; }
QPushButton#EmberAccount:hover { background-color: #1f1f23; border-color: #3a3a41; }
#EmberPageTitle { color: #f4f4f5; font-size: 20px; font-weight: 700; }
#EmberPageHint { color: #8b8b93; font-size: 12px; }
#EmberState { color: #a1a1aa; font-size: 12px; font-weight: 600; }
#EmberName { color: #fafafa; font-size: 26px; font-weight: 700; }
#EmberSub { color: #b4b4bb; font-size: 13px; }
QPushButton#EmberPlay { border: 1px solid #b44f20; border-bottom: 2px solid #8f3f18; border-radius: 6px; padding: 0 30px;
    min-height: 42px; font-size: 15px; font-weight: 700; color: #ffffff; background-color: #d9622b; }
QPushButton#EmberPlay:hover { background-color: #e5703a; }
QPushButton#EmberPlay:pressed { background-color: #c45722; border-bottom-width: 1px; }
QPushButton#EmberPlay:disabled { background-color: #33291f; color: #85766b; border-color: #3d3127; }
QPushButton#EmberStop { border: 1px solid #962e27; border-bottom: 2px solid #78241e; border-radius: 6px; padding: 0 24px;
    min-height: 42px; font-size: 15px; font-weight: 700; color: #ffffff; background-color: #b93a32; }
QPushButton#EmberStop:hover { background-color: #c8473f; }
QPushButton#EmberGhost { border: 1px solid #303036; border-radius: 6px; padding: 0 14px; min-height: 34px;
    color: #e4e4e7; background-color: #232327; font-weight: 500; }
QPushButton#EmberGhost:hover { background-color: #2a2a2f; border-color: #3c3c43; }
QPushButton#EmberGhost:pressed { background-color: #1f1f23; }
QPushButton#EmberGhost:disabled { color: #6b6b73; background-color: #1d1d20; border-color: #26262a; }
#EmberSection { color: #d4d4d8; font-size: 14px; font-weight: 600; }
QPushButton#EmberCard { border: 1px solid #26262a; border-radius: 8px; background-color: #1c1c1f; color: #e4e4e7;
    padding: 12px; text-align: left; font-weight: 500; }
QPushButton#EmberCard:hover { border-color: #33333a; background-color: #212125; }
QPushButton#EmberCard:checked { border: 1px solid #d9622b; background-color: #231d1a; }
QPushButton#EmberTile { border: 1px solid #26262a; border-radius: 8px; background-color: #1c1c1f; color: #f4f4f5;
    padding: 16px; text-align: left; font-size: 14px; font-weight: 600; }
QPushButton#EmberTile:hover { border-color: #3a3a41; background-color: #212125; }
QPushButton#EmberTile:disabled { color: #6b6b73; }
QPushButton#EmberSmall { border: 1px solid #303036; border-radius: 6px; padding: 0 12px; min-height: 30px;
    color: #e4e4e7; background-color: #232327; font-weight: 500; }
QPushButton#EmberSmall:hover { background-color: #2a2a2f; }
QPushButton#EmberMods { border: 1px solid #303036; border-radius: 6px; padding: 0 12px; min-height: 34px;
    color: #e4e4e7; background-color: #232327; font-weight: 500; }
QPushButton#EmberMods:hover { background-color: #2a2a2f; border-color: #3c3c43; }
QPushButton#EmberMods:disabled { color: #6b6b73; background-color: #1d1d20; border-color: #26262a; }
QComboBox#EmberPicker { border: 1px solid #303036; border-radius: 6px; padding: 0 30px 0 10px; min-height: 34px;
    color: #e4e4e7; background-color: #1c1c1f; font-weight: 500; }
QComboBox#EmberPicker:hover { border-color: #3c3c43; }
QComboBox#EmberPicker::drop-down { border: none; width: 26px; }
QComboBox#EmberPicker QAbstractItemView { background-color: #1c1c1f; color: #e4e4e7; border: 1px solid #2e2e33;
    selection-background-color: #2e2e34; selection-color: #ffffff; padding: 2px; outline: none; }
QMenu { background-color: #1c1c1f; color: #e4e4e7; border: 1px solid #2e2e33; border-radius: 6px; padding: 4px; }
QMenu::item { padding: 6px 18px; border-radius: 4px; }
QMenu::item:selected { background-color: #2a2a2f; }
QMenu::item:disabled { color: #71717a; }
QMenu::separator { height: 1px; background: #2a2a2f; margin: 4px 6px; }
QScrollArea { background: transparent; border: none; }
#EmberCards { background: transparent; }
QPushButton#EmberPrism { border: none; border-radius: 4px; padding: 0 6px; min-height: 26px;
    color: #e0a27f; background: transparent; font-weight: 600; }
QPushButton#EmberPrism:hover { color: #f2b996; background-color: rgba(255,255,255,12); }
QPushButton#EmberPrism:disabled { color: #6b6b73; }
#EmberPrismNote { color: #8b8b93; font-size: 12px; background: transparent; }
#EmberRichTitle { color: #f4f4f5; font-size: 14px; font-weight: 600; background: transparent; }
#EmberRichText { color: #8b8b93; font-size: 12px; background: transparent; }
#EmberProfiles QAbstractItemView { background-color: #1c1c1f; border: 1px solid #26262a; border-radius: 8px; padding: 6px; color: #e4e4e7; }
)";

// Liquid Glass: the same layout, as frosted panels with light edges over a soft coloured backdrop.
static const char* kGlassStyle = R"(
QListWidget#EmberFriendList, QTextBrowser#EmberChat { background-color: rgba(255,255,255,12); border: 1px solid rgba(255,255,255,30); }
QListWidget#EmberFriendList::item:selected { background-color: rgba(255,255,255,26); }
QLineEdit#EmberAddress { background-color: rgba(255,255,255,16); border: 1px solid rgba(255,255,255,40); }
#EmberShell { background: transparent; }
#EmberSide { background-color: rgba(10,12,16,110); border-right: 1px solid rgba(255,255,255,28); }
#EmberVersionTag { color: rgba(255,255,255,120); }
QPushButton#EmberNav { color: #d6d9de; border-radius: 6px; }
QPushButton#EmberNav:hover { background-color: rgba(255,255,255,16); color: #ffffff; }
QPushButton#EmberNav:checked { background-color: rgba(255,255,255,26); color: #ffffff; border: none;
    border-left: 2px solid #e8743a; border-radius: 6px; }
QPushButton#EmberAccount { background-color: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,36); border-radius: 8px; }
QPushButton#EmberAccount:hover { background-color: rgba(255,255,255,24); }
#EmberPageHint { color: #b9bec6; }
#EmberSub { color: #e4e7eb; }
#EmberSection { color: #ffffff; }
QPushButton#EmberGhost { background-color: rgba(255,255,255,16); border: 1px solid rgba(255,255,255,40); border-radius: 6px; }
QPushButton#EmberGhost:hover { background-color: rgba(255,255,255,28); border-color: rgba(255,255,255,70); }
QPushButton#EmberPlay { background-color: #d9622b; border: none; border-bottom: 2px solid #a8461b; border-radius: 6px; color: #ffffff; }
QPushButton#EmberPlay:hover { background-color: #e8743a; }
QPushButton#EmberPlay:pressed { background-color: #c0551f; border-bottom-width: 0; }
QPushButton#EmberStop { background-color: #b93a32; border: none; border-bottom: 2px solid #8c2a24; border-radius: 6px; }
QPushButton#EmberCard { background-color: rgba(255,255,255,12); border: 1px solid rgba(255,255,255,34); border-radius: 8px; }
QPushButton#EmberCard:hover { background-color: rgba(255,255,255,22); border-color: rgba(255,255,255,60); }
QPushButton#EmberCard:checked { background-color: rgba(255,255,255,22); border: 1px solid #e8743a; }
QPushButton#EmberTile { background-color: rgba(255,255,255,12); border: 1px solid rgba(255,255,255,34); border-radius: 8px; }
QPushButton#EmberTile:hover { background-color: rgba(255,255,255,22); border-color: rgba(255,255,255,60); }
QPushButton#EmberSmall { background-color: rgba(255,255,255,16); border: 1px solid rgba(255,255,255,40); border-radius: 6px; }
QPushButton#EmberSmall:hover { background-color: rgba(255,255,255,28); }
QPushButton#EmberMods { background-color: rgba(255,255,255,16); border: 1px solid rgba(255,255,255,40); color: #ffffff; border-radius: 6px; }
QPushButton#EmberMods:hover { background-color: rgba(255,255,255,28); }
QComboBox#EmberPicker { background-color: rgba(255,255,255,16); border: 1px solid rgba(255,255,255,40); border-radius: 6px; padding-left: 12px; }
QComboBox#EmberPicker QAbstractItemView { background-color: #23262c; border: 1px solid rgba(255,255,255,45); }
QPushButton#EmberPrism { background: transparent; border: none; color: #f0a070; padding: 0 4px; }
QPushButton#EmberPrism:hover { color: #ffbe94; text-decoration: underline; }
#EmberPrismNote { color: #c3c8cf; }
#EmberState { color: rgba(255,255,255,190); }
#EmberRichText { color: rgba(255,255,255,170); }
QMenu { background-color: #23262c; border: 1px solid rgba(255,255,255,45); border-radius: 8px; padding: 4px; }
QMenu::item { border-radius: 4px; padding: 6px 18px; }
QMenu::item:selected { background-color: rgba(255,255,255,26); }
#EmberProfiles QAbstractItemView { background-color: rgba(255,255,255,10); border: 1px solid rgba(255,255,255,34);
    border-radius: 8px; color: #ffffff; }
)";

// ------------------------------------------------------------------ line icons

QIcon lineIcon(int kind, const QColor& colour)
{
    const int S = 48;
    QPixmap pm(S, S);
    pm.fill(Qt::transparent);
    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing);
    QPen pen(colour, 3.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);
    QPainterPath path;
    switch (kind) {
        case HomeIcon:
            path.moveTo(8, 23);
            path.lineTo(24, 9);
            path.lineTo(40, 23);
            p.drawPath(path);
            p.drawRoundedRect(QRectF(13, 21, 22, 19), 3, 3);
            p.drawLine(QPointF(24, 40), QPointF(24, 31));
            break;
        case GridIcon:
            for (int i = 0; i < 2; i++)
                for (int j = 0; j < 2; j++)
                    p.drawRoundedRect(QRectF(9 + i * 16, 9 + j * 16, 13, 13), 3.5, 3.5);
            break;
        case PuzzleIcon:
            path.moveTo(10, 14);
            path.lineTo(19, 14);
            path.cubicTo(17, 6, 29, 6, 27, 14);
            path.lineTo(36, 14);
            path.lineTo(36, 22);
            path.cubicTo(44, 20, 44, 32, 36, 30);
            path.lineTo(36, 39);
            path.lineTo(10, 39);
            path.closeSubpath();
            p.drawPath(path);
            break;
        case GearIcon:
            p.drawEllipse(QPointF(24, 24), 6, 6);
            for (int i = 0; i < 8; i++) {
                double a = i * M_PI / 4;
                p.drawLine(QPointF(24 + 11 * qCos(a), 24 + 11 * qSin(a)), QPointF(24 + 16 * qCos(a), 24 + 16 * qSin(a)));
            }
            p.drawEllipse(QPointF(24, 24), 11, 11);
            break;
        case UserIcon:
            p.drawEllipse(QPointF(24, 17), 7, 7);
            path.moveTo(10, 40);
            path.cubicTo(12, 28, 36, 28, 38, 40);
            p.drawPath(path);
            break;
        case ShirtIcon:
            path.moveTo(18, 9);
            path.lineTo(8, 15);
            path.lineTo(12, 23);
            path.lineTo(15, 21);
            path.lineTo(15, 39);
            path.lineTo(33, 39);
            path.lineTo(33, 21);
            path.lineTo(36, 23);
            path.lineTo(40, 15);
            path.lineTo(30, 9);
            path.cubicTo(28, 14, 20, 14, 18, 9);
            p.drawPath(path);
            break;
        case PlayIcon:
            p.setBrush(colour);
            path.moveTo(16, 10);
            path.lineTo(38, 24);
            path.lineTo(16, 38);
            path.closeSubpath();
            p.drawPath(path);
            break;
        case StopIcon:
            p.setBrush(colour);
            p.drawRoundedRect(QRectF(13, 13, 22, 22), 4, 4);
            break;
        case PenIcon:
            path.moveTo(10, 38);
            path.lineTo(12, 30);
            path.lineTo(31, 11);
            path.lineTo(37, 17);
            path.lineTo(18, 36);
            path.closeSubpath();
            p.drawPath(path);
            break;
        case FolderIcon:
            path.moveTo(8, 14);
            path.lineTo(19, 14);
            path.lineTo(23, 18);
            path.lineTo(40, 18);
            path.lineTo(40, 37);
            path.lineTo(8, 37);
            path.closeSubpath();
            p.drawPath(path);
            break;
        case PlusIcon:
            p.drawLine(QPointF(24, 11), QPointF(24, 37));
            p.drawLine(QPointF(11, 24), QPointF(37, 24));
            break;
        case BrushIcon:
            p.drawRoundedRect(QRectF(9, 9, 30, 30), 6, 6);
            path.moveTo(9, 31);
            path.lineTo(19, 21);
            path.lineTo(26, 28);
            path.lineTo(31, 23);
            path.lineTo(39, 31);
            p.drawPath(path);
            p.drawEllipse(QPointF(30, 16), 2.5, 2.5);
            break;
        case SunIcon:
            p.drawEllipse(QPointF(24, 24), 7, 7);
            for (int i = 0; i < 8; i++) {
                double a = i * M_PI / 4;
                p.drawLine(QPointF(24 + 12 * qCos(a), 24 + 12 * qSin(a)), QPointF(24 + 16 * qCos(a), 24 + 16 * qSin(a)));
            }
            break;
        case ChatIcon:
            path.moveTo(10, 12);
            path.lineTo(38, 12);
            path.quadTo(41, 12, 41, 15);
            path.lineTo(41, 29);
            path.quadTo(41, 32, 38, 32);
            path.lineTo(21, 32);
            path.lineTo(13, 39);
            path.lineTo(14, 32);
            path.lineTo(10, 32);
            path.quadTo(7, 32, 7, 29);
            path.lineTo(7, 15);
            path.quadTo(7, 12, 10, 12);
            p.drawPath(path);
            break;
        case PeopleIcon:
            p.drawEllipse(QPointF(18, 17), 6, 6);
            path.moveTo(7, 38);
            path.cubicTo(7, 29, 12, 26, 18, 26);
            path.cubicTo(24, 26, 29, 29, 29, 38);
            p.drawPath(path);
            p.drawEllipse(QPointF(32, 15), 5, 5);
            p.drawArc(QRectF(26, 23, 16, 18), 30 * 16, 120 * 16);
            break;
        case SparkIcon:
        default:
            path.moveTo(24, 6);
            path.cubicTo(26, 18, 30, 22, 42, 24);
            path.cubicTo(30, 26, 26, 30, 24, 42);
            path.cubicTo(22, 30, 18, 26, 6, 24);
            path.cubicTo(18, 22, 22, 18, 24, 6);
            p.drawPath(path);
            break;
    }
    p.end();
    return QIcon(pm);
}

// ------------------------------------------------------------------ hero banner

Hero::Hero(QWidget* parent) : QWidget(parent)
{
    setAttribute(Qt::WA_OpaquePaintEvent);
    QRandomGenerator rng(7);
    for (int i = 0; i < 46; i++) {
        Spark s;
        s.x = rng.generateDouble();
        s.y = rng.generateDouble();
        s.r = 0.8f + rng.generateDouble() * 2.6f;
        s.speed = 0.010f + rng.generateDouble() * 0.03f;
        s.phase = rng.generateDouble() * 6.28f;
        m_sparks.append(s);
    }
    setMinimumHeight(300);
}

void Hero::setRunning(bool running)
{
    m_running = running;
    update();
}

void Hero::showEvent(QShowEvent*)
{
    // the banner is still, so no timer is needed
}

void Hero::hideEvent(QHideEvent*)
{
    if (m_timer) {
        killTimer(m_timer);
        m_timer = 0;
    }
}

void Hero::timerEvent(QTimerEvent* e)
{
    if (e->timerId() != m_timer)
        return;
    m_t += 0.066f;
    update();
}

void Hero::setGlass(bool glass)
{
    m_glass = glass;
    // the glass pane lets the backdrop show through, so it isn't opaque any more
    setAttribute(Qt::WA_OpaquePaintEvent, !glass);
    if (!glass && m_timer) {
        killTimer(m_timer);
        m_timer = 0;
    }
    update();
}

void Hero::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect();
    QPainterPath clip;
    clip.addRoundedRect(r, m_glass ? 10 : 8, m_glass ? 10 : 8);
    if (m_glass) {
        // a frosted pane: a light wash, a faint lighter top, a thin edge, the ember mark resting on the right
        p.setClipPath(clip);
        p.fillRect(r, QColor(255, 255, 255, 18));
        QLinearGradient sheen(r.topLeft(), r.bottomLeft());
        sheen.setColorAt(0, QColor(255, 255, 255, 22));
        sheen.setColorAt(0.4, QColor(255, 255, 255, 0));
        p.fillRect(r, sheen);
        if (!m_art.isNull()) {
            const qreal side = qMin<qreal>(r.height() * 0.6, m_art.width());
            const QRectF at(r.width() - side - r.height() * 0.12, (r.height() - side) / 2 - 10, side, side);
            p.setOpacity(0.16);
            p.drawPixmap(at.toRect(), m_art);
            p.setOpacity(1);
        }
        p.setClipping(false);
        p.setPen(QPen(m_running ? QColor(232, 116, 58) : QColor(255, 255, 255, 46), 1));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 10, 10);
        return;
    }
    // A calm banner: dark slate that warms towards the right, with the ember mark resting there.
    p.setClipPath(clip);
    QLinearGradient base(r.topLeft(), r.topRight());
    base.setColorAt(0, QColor(29, 29, 33));
    base.setColorAt(0.55, QColor(33, 29, 29));
    base.setColorAt(1, QColor(52, 34, 26));
    p.fillRect(r, base);
    QRadialGradient warm(QPointF(r.width() * 0.86, r.height() * 0.62), r.height() * 0.85);
    warm.setColorAt(0, QColor(217, 98, 43, 55));
    warm.setColorAt(1, QColor(217, 98, 43, 0));
    p.fillRect(r, warm);
    if (!m_art.isNull()) {
        const qreal side = qMin<qreal>(r.height() * 0.6, m_art.width());
        const QRectF at(r.width() - side - r.height() * 0.12, (r.height() - side) / 2 - 10, side, side);
        p.setOpacity(0.2);
        p.drawPixmap(at.toRect(), m_art);
        p.setOpacity(1);
    }
    p.setClipping(false);
    p.setPen(QPen(m_running ? QColor(217, 98, 43) : QColor(42, 42, 47), 1));
    p.setBrush(Qt::NoBrush);
    p.drawRoundedRect(r.adjusted(0.5, 0.5, -0.5, -0.5), 8, 8);
}

void Hero::setArt(const QPixmap& art)
{
    m_art = art;
    update();
}

// ------------------------------------------------------------------ shell

Shell::Shell(QWidget* instanceView, const ShellActions& actions, const QIcon& logo, QWidget* parent)
    : QWidget(parent), m_actions(actions)
{
    setObjectName("EmberShell");
    setAttribute(Qt::WA_StyledBackground);
    setStyleSheet(kShellStyle);

    auto row = new QHBoxLayout(this);
    row->setContentsMargins(0, 0, 0, 0);
    row->setSpacing(0);
    m_nav = new QButtonGroup(this);
    m_nav->setExclusive(true);
    m_stack = new QStackedWidget(this);
    row->addWidget(makeSideBar(logo));
    row->addWidget(m_stack, 1);
    m_stack->addWidget(makeHome());
    m_hero->setArt(logo.pixmap(512, 512));
    m_stack->addWidget(makeProfilesPage(instanceView));
    m_stack->addWidget(makeAddonsPage());
    m_stack->addWidget(makeMultiplayerPage());
    if (m_actions.friendsPage)
        m_stack->addWidget(m_actions.friendsPage);
    else
        m_stack->addWidget(new QWidget);
    showPage(0);

    for (QAction* a : { m_actions.launch, m_actions.kill, m_actions.edit, m_actions.folder })
        if (a)
            connect(a, &QAction::changed, this, &Shell::syncActions);
    syncActions();
}

QPushButton* Shell::navButton(const QString& text, int iconKind, int page)
{
    auto b = new QPushButton(lineIcon(iconKind, QColor(200, 200, 210)), "  " + text);
    b->setObjectName("EmberNav");
    b->setIconSize(QSize(18, 18));
    b->setCursor(Qt::PointingHandCursor);
    if (page >= 0) {
        b->setCheckable(true);
        m_nav->addButton(b, page);
        connect(b, &QPushButton::clicked, this, [this, page] { showPage(page); });
    }
    return b;
}

QWidget* Shell::makeSideBar(const QIcon& logo)
{
    auto side = new QWidget;
    side->setObjectName("EmberSide");
    side->setAttribute(Qt::WA_StyledBackground);
    side->setFixedWidth(208);
    auto col = new QVBoxLayout(side);
    col->setContentsMargins(14, 18, 14, 16);
    col->setSpacing(4);

    auto brand = new QHBoxLayout;
    auto mark = new QLabel;
    mark->setPixmap(logo.pixmap(34, 34));
    auto words = new QVBoxLayout;
    words->setSpacing(0);
    auto word = new QLabel("Ember");
    word->setObjectName("EmberWordmark");
    auto tag = new QLabel(tr("Launcher"));
    tag->setObjectName("EmberVersionTag");
    words->addWidget(word);
    words->addWidget(tag);
    brand->addWidget(mark);
    brand->addSpacing(6);
    brand->addLayout(words);
    brand->addStretch();
    col->addLayout(brand);
    col->addSpacing(22);

    col->addWidget(navButton(tr("Home"), HomeIcon, 0));
    col->addWidget(navButton(tr("Profiles"), GridIcon, 1));
    col->addWidget(navButton(tr("Add-ons"), PuzzleIcon, 2));
    col->addWidget(navButton(tr("Multiplayer"), PeopleIcon, 3));
    m_friendsNav = navButton(tr("Friends"), ChatIcon, 4);
    col->addWidget(m_friendsNav);
    col->addStretch();

    if (m_actions.skins) {
        auto skins = navButton(tr("Skins"), ShirtIcon, -1);
        connect(skins, &QPushButton::clicked, m_actions.skins, &QAction::trigger);
        col->addWidget(skins);
    }
    if (m_actions.settings) {
        auto settings = navButton(tr("Settings"), GearIcon, -1);
        connect(settings, &QPushButton::clicked, m_actions.settings, &QAction::trigger);
        col->addWidget(settings);
    }
    if (m_actions.more) {
        auto more = navButton(tr("More"), SparkIcon, -1);
        connect(more, &QPushButton::clicked, this, [this, more] { m_actions.more->exec(more->mapToGlobal(QPoint(more->width(), 0))); });
        col->addWidget(more);
    }
    col->addSpacing(8);
    m_account = new QPushButton(lineIcon(UserIcon, QColor(255, 178, 122)), "  " + tr("Sign in"));
    m_account->setObjectName("EmberAccount");
    m_account->setIconSize(QSize(20, 20));
    m_account->setCursor(Qt::PointingHandCursor);
    if (m_actions.accountMenu)
        m_account->setMenu(m_actions.accountMenu);
    else if (m_actions.accounts)
        connect(m_account, &QPushButton::clicked, m_actions.accounts, &QAction::trigger);
    col->addWidget(m_account);
    return side;
}

// The profile picker beside PLAY, with its own drawn chevron.
class Picker : public QComboBox {
   public:
    using QComboBox::QComboBox;

   protected:
    void paintEvent(QPaintEvent* e) override
    {
        QComboBox::paintEvent(e);
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.setPen(QPen(QColor(190, 190, 198), 1.6, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
        const QPointF c(width() - 18, height() / 2.0 + 1);
        p.drawPolyline(QPolygonF({ c + QPointF(-4.5, -2.5), c + QPointF(0, 2), c + QPointF(4.5, -2.5) }));
    }
};

static QPushButton* ghost(const QString& text, int kind)
{
    auto b = new QPushButton(lineIcon(kind, QColor(240, 240, 244)), " " + text);
    b->setObjectName("EmberGhost");
    b->setIconSize(QSize(16, 16));
    b->setCursor(Qt::PointingHandCursor);
    return b;
}

QWidget* Shell::makeHome()
{
    auto page = new QWidget;
    auto col = new QVBoxLayout(page);
    col->setContentsMargins(26, 24, 26, 20);
    col->setSpacing(18);

    m_hero = new Hero;
    auto hl = new QVBoxLayout(m_hero);
    hl->setContentsMargins(34, 30, 34, 30);
    hl->setSpacing(6);
    auto top = new QHBoxLayout;
    m_bigIcon = new QLabel;
    m_bigIcon->setFixedSize(64, 64);
    auto names = new QVBoxLayout;
    names->setSpacing(2);
    m_state = new QLabel;
    m_state->setObjectName("EmberState");
    m_name = new QLabel;
    m_name->setObjectName("EmberName");
    m_sub = new QLabel;
    m_sub->setObjectName("EmberSub");
    m_sub->setWordWrap(true);
    names->addWidget(m_state);
    names->addWidget(m_name);
    names->addWidget(m_sub);
    top->addWidget(m_bigIcon, 0, Qt::AlignTop);
    top->addSpacing(14);
    top->addLayout(names, 1);
    hl->addLayout(top);
    hl->addStretch();

    auto buttons = new QHBoxLayout;
    buttons->setSpacing(10);
    m_play = new QPushButton(lineIcon(PlayIcon, Qt::white), " " + tr("Play"));
    m_play->setObjectName("EmberPlay");
    m_play->setIconSize(QSize(18, 18));
    m_play->setCursor(Qt::PointingHandCursor);
    m_stop = new QPushButton(lineIcon(StopIcon, Qt::white), " " + tr("Stop"));
    m_stop->setObjectName("EmberStop");
    m_stop->setIconSize(QSize(16, 16));
    m_editBtn = ghost(tr("Edit"), PenIcon);
    m_modsBtn = ghost(tr("Mods"), PuzzleIcon);
    m_modsBtn->setObjectName("EmberMods");
    m_modsBtn->setText(" " + tr("Mods") + "  " + QChar(0x25BE));
    m_modsBtn->setToolTip(tr("Get mods from Modrinth and CurseForge, see installed mods, or open the mods folder"));
    m_picker = new Picker;
    m_picker->setObjectName("EmberPicker");
    m_picker->setToolTip(tr("Choose the profile, and with it the Minecraft version, that PLAY starts"));
    m_picker->setCursor(Qt::PointingHandCursor);
    m_picker->setMinimumWidth(220);
    m_picker->setSizeAdjustPolicy(QComboBox::AdjustToContents);
    connect(m_picker, &QComboBox::activated, this, [this](int i) {
        const QString id = m_picker->itemData(i).toString();
        if (id == "__new") {
            if (m_actions.add)
                m_actions.add->trigger();
        } else if (!id.isEmpty()) {
            emit profileChosen(id);
        }
    });
    m_folderBtn = ghost(tr("Folder"), FolderIcon);
    if (m_actions.launch)
        connect(m_play, &QPushButton::clicked, m_actions.launch, &QAction::trigger);
    if (m_actions.kill)
        connect(m_stop, &QPushButton::clicked, m_actions.kill, &QAction::trigger);
    if (m_actions.edit)
        connect(m_editBtn, &QPushButton::clicked, m_actions.edit, &QAction::trigger);
    if (m_actions.folder)
        connect(m_folderBtn, &QPushButton::clicked, m_actions.folder, &QAction::trigger);
    connect(m_modsBtn, &QPushButton::clicked, this, [this] {
        if (m_modsMenu)
            m_modsMenu->exec(m_modsBtn->mapToGlobal(QPoint(0, m_modsBtn->height() + 4)));
        else
            emit instancePageRequested("mods");
    });
    buttons->addWidget(m_play);
    buttons->addWidget(m_stop);
    buttons->addSpacing(4);
    buttons->addWidget(m_picker);
    buttons->addWidget(m_modsBtn);
    buttons->addSpacing(10);
    buttons->addWidget(m_editBtn);
    buttons->addWidget(m_folderBtn);
    buttons->addStretch();
    hl->addLayout(buttons);
    auto prismRow = new QHBoxLayout;
    m_prismBtn = ghost(tr("Play with Prism sign-in"), PlayIcon);
    m_prismBtn->setObjectName("EmberPrism");
    m_prismNote = new QLabel;
    m_prismNote->setObjectName("EmberPrismNote");
    m_prismNote->setWordWrap(true);
    connect(m_prismBtn, &QPushButton::clicked, this, &Shell::playWithPrismRequested);
    prismRow->addWidget(m_prismBtn);
    prismRow->addSpacing(8);
    prismRow->addWidget(m_prismNote, 1);
    hl->addSpacing(8);
    hl->addLayout(prismRow);
    col->addWidget(m_hero, 3);

    auto head = new QHBoxLayout;
    auto section = new QLabel(tr("Your profiles"));
    section->setObjectName("EmberSection");
    head->addWidget(section);
    head->addStretch();
    auto all = new QPushButton(tr("See all"));
    all->setObjectName("EmberSmall");
    all->setCursor(Qt::PointingHandCursor);
    connect(all, &QPushButton::clicked, this, [this] { showPage(1); });
    head->addWidget(all);
    col->addLayout(head);

    auto scroll = new QScrollArea;
    scroll->setWidgetResizable(true);
    scroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    scroll->setVerticalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    scroll->setFixedHeight(140);
    scroll->setFrameShape(QFrame::NoFrame);
    m_cards = new QWidget;
    m_cards->setObjectName("EmberCards");
    m_cards->setAttribute(Qt::WA_StyledBackground);
    m_cardsLayout = new QHBoxLayout(m_cards);
    m_cardsLayout->setContentsMargins(0, 0, 0, 0);
    m_cardsLayout->setSpacing(12);
    scroll->setWidget(m_cards);
    scroll->viewport()->setStyleSheet("background: transparent;");
    col->addWidget(scroll);
    rebuildCards();
    return page;
}

QWidget* Shell::makeProfilesPage(QWidget* instanceView)
{
    auto page = new QWidget;
    page->setObjectName("EmberProfiles");
    auto col = new QVBoxLayout(page);
    col->setContentsMargins(26, 24, 26, 20);
    col->setSpacing(12);
    auto head = new QHBoxLayout;
    auto titles = new QVBoxLayout;
    auto title = new QLabel(tr("Profiles"));
    title->setObjectName("EmberPageTitle");
    auto hint = new QLabel(tr("Double-click a profile to play. Right-click for more."));
    hint->setObjectName("EmberPageHint");
    titles->addWidget(title);
    titles->addWidget(hint);
    head->addLayout(titles);
    head->addStretch();
    auto add = new QPushButton(lineIcon(PlusIcon, QColor(240, 240, 244)), " " + tr("New profile"));
    add->setObjectName("EmberSmall");
    add->setCursor(Qt::PointingHandCursor);
    if (m_actions.add)
        connect(add, &QPushButton::clicked, m_actions.add, &QAction::trigger);
    head->addWidget(add);
    col->addLayout(head);
    if (instanceView) {
        instanceView->setParent(page);
        col->addWidget(instanceView, 1);
    }
    return page;
}

// A button that shows an icon, a title and a quieter second line.
static QPushButton* richButton(const QString& object, const QPixmap& icon, const QString& title, const QString& text)
{
    auto b = new QPushButton;
    b->setObjectName(object);
    b->setCursor(Qt::PointingHandCursor);
    auto row = new QHBoxLayout(b);
    row->setContentsMargins(16, 12, 16, 12);
    row->setSpacing(12);
    auto ic = new QLabel;
    ic->setPixmap(icon);
    ic->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto col = new QVBoxLayout;
    col->setSpacing(2);
    auto t = new QLabel(title);
    t->setObjectName("EmberRichTitle");
    t->setAttribute(Qt::WA_TransparentForMouseEvents);
    auto d = new QLabel(text);
    d->setObjectName("EmberRichText");
    d->setAttribute(Qt::WA_TransparentForMouseEvents);
    t->setTextInteractionFlags(Qt::NoTextInteraction);
    d->setTextInteractionFlags(Qt::NoTextInteraction);
    col->addStretch();
    col->addWidget(t);
    if (!text.isEmpty())
        col->addWidget(d);
    col->addStretch();
    row->addWidget(ic, 0, Qt::AlignVCenter);
    row->addLayout(col, 1);
    return b;
}

static QPushButton* tile(const QString& title, const QString& text, int kind)
{
    auto b = richButton("EmberTile", lineIcon(kind, QColor(255, 160, 96)).pixmap(34, 34), title, text);
    b->setMinimumHeight(96);
    return b;
}

QWidget* Shell::makeAddonsPage()
{
    auto page = new QWidget;
    auto col = new QVBoxLayout(page);
    col->setContentsMargins(26, 24, 26, 20);
    col->setSpacing(14);
    auto title = new QLabel(tr("Add-ons"));
    title->setObjectName("EmberPageTitle");
    auto hint = new QLabel(tr("For the profile you have selected. Mods, packs and shaders come from Modrinth and CurseForge."));
    hint->setObjectName("EmberPageHint");
    hint->setWordWrap(true);
    col->addWidget(title);
    col->addWidget(hint);
    col->addSpacing(6);

    auto grid = new QVBoxLayout;
    grid->setSpacing(12);
    auto r1 = new QHBoxLayout;
    auto r2 = new QHBoxLayout;
    r1->setSpacing(12);
    r2->setSpacing(12);
    auto mods = tile(tr("Mods"), tr("Browse and add mods"), PuzzleIcon);
    auto packs = tile(tr("Resource packs"), tr("Change how the game looks"), BrushIcon);
    auto shaders = tile(tr("Shaders"), tr("Light and shadows"), SunIcon);
    auto textures = tile(tr("Ember textures"), tr("Get the five Ember packs"), SparkIcon);
    connect(mods, &QPushButton::clicked, this, [this] { emit instancePageRequested("mods"); });
    connect(packs, &QPushButton::clicked, this, [this] { emit instancePageRequested("resourcepacks"); });
    connect(shaders, &QPushButton::clicked, this, [this] { emit instancePageRequested("shaderpacks"); });
    if (m_actions.textures)
        connect(textures, &QPushButton::clicked, m_actions.textures, &QAction::trigger);
    r1->addWidget(mods);
    r1->addWidget(packs);
    r2->addWidget(shaders);
    r2->addWidget(textures);
    grid->addLayout(r1);
    grid->addLayout(r2);
    col->addLayout(grid);
    col->addStretch();
    return page;
}

// Multiplayer: join a friend's world by its address, and how to host one with the e4mc mod.
// Friends and chat need an online service of Ember's own, which isn't set up yet.
QWidget* Shell::makeMultiplayerPage()
{
    auto page = new QWidget;
    auto col = new QVBoxLayout(page);
    col->setContentsMargins(26, 24, 26, 20);
    col->setSpacing(10);
    auto title = new QLabel(tr("Multiplayer"));
    title->setObjectName("EmberPageTitle");
    auto hint = new QLabel(tr("Play in a friend's world, or let friends into yours. Uses the profile you have selected, "
                              "with your Microsoft account or an offline account. Demo mode can't join."));
    hint->setObjectName("EmberPageHint");
    hint->setWordWrap(true);
    col->addWidget(title);
    col->addWidget(hint);
    col->addSpacing(10);

    auto joinTitle = new QLabel(tr("Join a friend's world"));
    joinTitle->setObjectName("EmberSection");
    col->addWidget(joinTitle);
    auto joinRow = new QHBoxLayout;
    joinRow->setSpacing(8);
    auto address = new QLineEdit;
    address->setObjectName("EmberAddress");
    address->setPlaceholderText(tr("The world address your friend sent you"));
    address->setFixedHeight(40);
    auto join = new QPushButton(lineIcon(PlayIcon, Qt::white), " " + tr("Join"));
    join->setObjectName("EmberPlay");
    join->setFixedHeight(40);
    join->setMinimumWidth(110);
    join->setCursor(Qt::PointingHandCursor);
    auto doJoin = [this, address] {
        const QString a = address->text().trimmed();
        if (!a.isEmpty())
            emit joinWorldRequested(a);
    };
    connect(join, &QPushButton::clicked, this, doJoin);
    connect(address, &QLineEdit::returnPressed, this, doJoin);
    joinRow->addWidget(address, 1);
    joinRow->addWidget(join);
    col->addLayout(joinRow);
    col->addSpacing(16);

    auto hostTitle = new QLabel(tr("Let friends into your world"));
    hostTitle->setObjectName("EmberSection");
    col->addWidget(hostTitle);
    auto steps = new QLabel(tr("1. Add the free e4mc mod to this profile: Get mods, then search for e4mc.\n"
                               "2. In the game, open your world, press Esc, choose Open to LAN, then Start LAN World.\n"
                               "3. e4mc puts a public address in the chat. Ember sends it to your friends if you're signed in "
                               "to Friends; otherwise click it to copy it and send it yourself."));
    steps->setObjectName("EmberPageHint");
    steps->setWordWrap(true);
    col->addWidget(steps);
    auto getMods = ghost(tr("Get mods..."), PuzzleIcon);
    connect(getMods, &QPushButton::clicked, this, &Shell::getModsRequested);
    auto modsRow = new QHBoxLayout;
    modsRow->addWidget(getMods);
    modsRow->addStretch();
    col->addLayout(modsRow);
    col->addSpacing(16);

    auto optTitle = new QLabel(tr("When you host"));
    optTitle->setObjectName("EmberSection");
    col->addWidget(optTitle);
    m_tellFriends = new QCheckBox(tr("Tell all my friends when my world is open (needs Friends and e4mc)"));
    m_offlineJoin = new QCheckBox(tr("Let offline accounts join my world"));
    m_offlineNames = new QLineEdit;
    m_offlineNames->setObjectName("EmberAddress");
    m_offlineNames->setPlaceholderText(tr("Names allowed in, separated by commas"));
    m_offlineNames->setFixedHeight(34);
    auto warn = new QLabel(tr("Offline names can't be checked, so anyone using an allowed name could join while your world is open. "
                              "Only your own open world changes; servers you join still check sign-ins. Changes apply the next "
                              "time you press Play."));
    warn->setObjectName("EmberPageHint");
    warn->setWordWrap(true);
    col->addWidget(m_tellFriends);
    col->addWidget(m_offlineJoin);
    col->addWidget(m_offlineNames);
    col->addWidget(warn);
    m_offlineNames->setEnabled(false);
    connect(m_tellFriends, &QCheckBox::toggled, this, &Shell::emitHosting);
    connect(m_offlineJoin, &QCheckBox::toggled, this, [this](bool on) {
        m_offlineNames->setEnabled(on);
        emitHosting();
    });
    connect(m_offlineNames, &QLineEdit::editingFinished, this, &Shell::emitHosting);
    col->addStretch();
    return page;
}

void Shell::showPage(int page)
{
    m_stack->setCurrentIndex(page);
    if (auto b = m_nav->button(page))
        b->setChecked(true);
    emit pageShown(page);
}

void Shell::emitHosting()
{
    emit hostingOptionsChanged(m_tellFriends->isChecked(), m_offlineJoin->isChecked(), m_offlineNames->text().trimmed());
}

void Shell::setHostingOptions(bool tellFriends, bool offlineJoin, const QString& names)
{
    const QSignalBlocker a(m_tellFriends), b(m_offlineJoin), c(m_offlineNames);
    m_tellFriends->setChecked(tellFriends);
    m_offlineJoin->setChecked(offlineJoin);
    m_offlineNames->setText(names);
    m_offlineNames->setEnabled(offlineJoin);
}

void Shell::setFriendsBadge(int unread)
{
    if (m_friendsNav)
        m_friendsNav->setText("  " + (unread > 0 ? tr("Friends (%1)").arg(unread) : tr("Friends")));
}

void Shell::setInstance(const Profile& profile, bool running)
{
    m_current = profile.id;
    const bool has = !profile.id.isEmpty();
    m_state->setText(has ? (running ? tr("Running") : tr("Ready to play")) : tr("No profile selected"));
    m_name->setText(has ? profile.name : tr("Pick a profile"));
    m_sub->setText(has ? profile.subtitle : tr("Choose one below, or make a new one on the Profiles page."));
    m_bigIcon->setPixmap(has ? profile.icon.pixmap(64, 64) : lineIcon(SparkIcon, QColor(255, 160, 96)).pixmap(64, 64));
    m_hero->setRunning(running);
    m_modsBtn->setEnabled(has);
    if (m_picker) {
        QSignalBlocker block(m_picker);
        m_picker->setCurrentIndex(qMax(0, m_picker->findData(m_current)));
    }
    for (auto b : m_cards->findChildren<QPushButton*>())
        b->setChecked(b->property("profileId").toString() == m_current && has);
    syncActions();
}

void Shell::setProfiles(const QList<Profile>& profiles)
{
    m_profiles = profiles;
    rebuildCards();
}

void Shell::setPrismState(bool ready, const QString& note)
{
    m_prismReady = ready;
    m_prismNote->setText(note);
    syncActions();
}

void Shell::setPlayThroughName(const QString& launcher)
{
    m_prismBtn->setText(tr("Play with %1 sign-in").arg(launcher));
}

void Shell::setAccountName(const QString& name)
{
    m_account->setText("  " + (name.isEmpty() ? tr("Sign in") : name));
}

void Shell::rebuildCards()
{
    if (!m_cardsLayout)
        return;
    while (auto item = m_cardsLayout->takeAt(0)) {
        delete item->widget();
        delete item;
    }
    if (m_picker) {
        QSignalBlocker block(m_picker);
        m_picker->clear();
        for (const Profile& pr : m_profiles)
            m_picker->addItem(pr.icon, pr.name + "   " + pr.subtitle.section(',', 0, 0), pr.id);
        m_picker->insertSeparator(m_picker->count());
        m_picker->addItem(lineIcon(PlusIcon, QColor(255, 160, 96)), tr("New profile or version..."), QString("__new"));
        m_picker->setCurrentIndex(qMax(0, m_picker->findData(m_current)));
    }
    int shown = 0;
    for (const Profile& pr : m_profiles) {
        if (shown++ >= 8)
            break;
        auto c = richButton("EmberCard", pr.icon.pixmap(40, 40), pr.name, pr.subtitle.section(',', 0, 0));
        c->setCheckable(true);
        c->setChecked(pr.id == m_current);
        c->setFixedSize(230, 112);
        c->setCursor(Qt::PointingHandCursor);
        c->setProperty("profileId", pr.id);
        c->setToolTip(pr.name);
        const QString id = pr.id;
        connect(c, &QPushButton::clicked, this, [this, id] { emit profileChosen(id); });
        m_cardsLayout->addWidget(c);
    }
    auto add = richButton("EmberCard", lineIcon(PlusIcon, QColor(255, 160, 96)).pixmap(28, 28), tr("New profile"), QString());
    add->setFixedSize(170, 112);
    add->setCursor(Qt::PointingHandCursor);
    if (m_actions.add)
        connect(add, &QPushButton::clicked, m_actions.add, &QAction::trigger);
    m_cardsLayout->addWidget(add);
    m_cardsLayout->addStretch();
}

void Shell::syncActions()
{
    auto on = [](QAction* a) { return a && a->isEnabled(); };
    const bool running = m_actions.kill && m_actions.kill->isEnabled();
    m_play->setEnabled(on(m_actions.launch) && !running);
    m_stop->setVisible(running);
    m_play->setVisible(!running);
    m_editBtn->setEnabled(on(m_actions.edit));
    m_folderBtn->setEnabled(on(m_actions.folder));
    // Clickable when Prism isn't ready too, so it can say what's missing.
    m_prismBtn->setEnabled(!m_current.isEmpty() && !running);
}

void Shell::setModsMenu(QMenu* menu)
{
    m_modsMenu = menu;
}

void Shell::setGlass(bool glass)
{
    if (glass == m_glass)
        return;
    m_glass = glass;
    setStyleSheet(glass ? QString(kShellStyle) + kGlassStyle : QString(kShellStyle));
    m_hero->setGlass(glass);
    m_backdrop = QPixmap();
    update();
}

void Shell::resizeEvent(QResizeEvent* e)
{
    m_backdrop = QPixmap();
    QWidget::resizeEvent(e);
}

void Shell::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    if (!m_glass) {
        QStyleOption opt;
        opt.initFrom(this);
        style()->drawPrimitive(QStyle::PE_Widget, &opt, &p, this);
        return;
    }
    if (m_backdrop.size() != size()) {
        // Ember's own backdrop for the glass: dark slate with one warm and one cool glow behind the panes.
        m_backdrop = QPixmap(size());
        QPainter b(&m_backdrop);
        b.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();
        QLinearGradient base(r.topLeft(), r.bottomRight());
        base.setColorAt(0, QColor(26, 31, 40));
        base.setColorAt(1, QColor(34, 28, 26));
        b.fillRect(r, base);
        auto blob = [&](double fx, double fy, double fr, QColor c) {
            QRadialGradient g(QPointF(r.width() * fx, r.height() * fy), qMax(r.width(), r.height()) * fr);
            g.setColorAt(0, c);
            c.setAlpha(0);
            g.setColorAt(1, c);
            b.fillRect(r, g);
        };
        blob(0.15, 1.00, 0.60, QColor(217, 98, 43, 95));
        blob(0.90, 0.05, 0.55, QColor(70, 110, 160, 80));
    }
    p.drawPixmap(0, 0, m_backdrop);
}

}  // namespace ember
