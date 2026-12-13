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
#include <QLabel>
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
#EmberShell { background-color: #111115; }
#EmberSide { background-color: #0b0b0e; border-right: 1px solid #1e1e25; }
#EmberWordmark { color: #f4f4f6; font-size: 17px; font-weight: 800; letter-spacing: 3px; }
#EmberVersionTag { color: #6e6e7a; font-size: 10px; letter-spacing: 1px; }
QPushButton#EmberNav { text-align: left; padding: 10px 14px; border: none; border-radius: 10px;
    color: #9d9daa; background: transparent; font-size: 13px; font-weight: 600; }
QPushButton#EmberNav:hover { background-color: #18181e; color: #e9e9ee; }
QPushButton#EmberNav:checked { background-color: #1d1712; color: #ffb27a; border-left: 3px solid #ff8a3d; }
QPushButton#EmberAccount { text-align: left; padding: 10px 12px; border: 1px solid #22222a; border-radius: 12px;
    color: #e9e9ee; background-color: #141419; font-weight: 600; }
QPushButton#EmberAccount:hover { border-color: #ff8a3d; }
#EmberPageTitle { color: #f4f4f6; font-size: 22px; font-weight: 800; }
#EmberPageHint { color: #8a8a96; font-size: 12px; }
#EmberState { color: #ffb27a; font-size: 11px; font-weight: 800; letter-spacing: 2px; }
#EmberName { color: #ffffff; font-size: 30px; font-weight: 800; }
#EmberSub { color: #d6d0cb; font-size: 13px; }
QPushButton#EmberPlay { border: none; border-radius: 26px; padding: 0 34px; min-height: 52px; font-size: 17px;
    font-weight: 800; letter-spacing: 2px; color: #1a0d05;
    background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #ffc067, stop:0.55 #ff8a3d, stop:1 #f25d1c); }
QPushButton#EmberPlay:hover { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #ffd08a, stop:0.55 #ff9c55, stop:1 #ff6c2a); }
QPushButton#EmberPlay:disabled { background: #3a2a20; color: #7d6a5c; }
QPushButton#EmberStop { border: none; border-radius: 26px; padding: 0 26px; min-height: 52px; font-size: 15px;
    font-weight: 800; color: #ffffff; background-color: #c8352b; }
QPushButton#EmberGhost { border: 1px solid rgba(255,255,255,40); border-radius: 22px; padding: 0 18px; min-height: 44px;
    color: #f4f4f6; background-color: rgba(10,10,14,120); font-weight: 600; }
QPushButton#EmberGhost:hover { border-color: #ff8a3d; background-color: rgba(30,18,10,160); }
QPushButton#EmberGhost:disabled { color: #6e6e7a; border-color: rgba(255,255,255,20); }
#EmberSection { color: #c9c9d2; font-size: 12px; font-weight: 800; letter-spacing: 2px; }
QPushButton#EmberCard { border: 1px solid #22222a; border-radius: 16px; background-color: #17171c; color: #e9e9ee;
    padding: 12px; text-align: left; font-weight: 600; }
QPushButton#EmberCard:hover { border-color: #5a3a24; background-color: #1c1a1a; }
QPushButton#EmberCard:checked { border: 2px solid #ff8a3d; background-color: #201813; }
QPushButton#EmberTile { border: 1px solid #22222a; border-radius: 18px; background-color: #16161b; color: #f4f4f6;
    padding: 18px; text-align: left; font-size: 15px; font-weight: 700; }
QPushButton#EmberTile:hover { border-color: #ff8a3d; background-color: #1c1814; }
QPushButton#EmberTile:disabled { color: #6e6e7a; }
QPushButton#EmberSmall { border: 1px solid #2a2a33; border-radius: 16px; padding: 0 16px; min-height: 32px;
    color: #f4f4f6; background-color: #1a1a20; font-weight: 600; }
QPushButton#EmberSmall:hover { border-color: #ff8a3d; }
QPushButton#EmberMods { border: 1px solid rgba(255,138,61,150); border-radius: 18px; padding: 0 14px; min-height: 36px;
    color: #ffcfa8; background-color: rgba(30,18,10,150); font-weight: 700; font-size: 12px; }
QPushButton#EmberMods:hover { border-color: #ff8a3d; background-color: rgba(60,30,12,190); }
QPushButton#EmberMods:disabled { color: #6e6e7a; border-color: rgba(255,255,255,30); }
QComboBox#EmberPicker { border: 1px solid rgba(255,255,255,50); border-radius: 18px; padding: 0 34px 0 14px; min-height: 36px;
    color: #f4f4f6; background-color: rgba(10,10,14,170); font-weight: 600; }
QComboBox#EmberPicker:hover { border-color: #ff8a3d; }
QComboBox#EmberPicker::drop-down { border: none; width: 28px; }
QComboBox#EmberPicker QAbstractItemView { background-color: #17171c; color: #f4f4f6; border: 1px solid #2a2a33;
    selection-background-color: #3a2416; selection-color: #ffffff; padding: 4px; }
QMenu { background-color: #17171c; color: #f4f4f6; border: 1px solid #2a2a33; padding: 6px; }
QMenu::item { padding: 8px 22px; border-radius: 8px; }
QMenu::item:selected { background-color: #3a2416; }
QMenu::item:disabled { color: #8a8a96; }
QMenu::separator { height: 1px; background: #2a2a33; margin: 5px 8px; }
QScrollArea { background: transparent; border: none; }
#EmberCards { background: transparent; }
QPushButton#EmberPrism { border: 1px solid #ff8a3d; border-radius: 18px; padding: 0 16px; min-height: 36px;
    color: #ffb27a; background-color: rgba(30,18,10,150); font-weight: 700; }
QPushButton#EmberPrism:hover { background-color: rgba(60,30,12,190); }
QPushButton#EmberPrism:disabled { color: #6e6e7a; border-color: rgba(255,255,255,30); }
#EmberPrismNote { color: #b8b0aa; font-size: 11px; background: transparent; }
#EmberRichTitle { color: #f4f4f6; font-size: 14px; font-weight: 700; background: transparent; }
#EmberRichText { color: #8f8f9c; font-size: 12px; background: transparent; }
#EmberProfiles QAbstractItemView { background-color: #141419; border: 1px solid #22222a; border-radius: 16px; padding: 8px; color: #e9e9ee; }
)";

// Liquid Glass: the same layout, as frosted panels with light edges over a soft coloured backdrop.
static const char* kGlassStyle = R"(
#EmberShell { background: transparent; }
#EmberSide { background-color: rgba(255,255,255,18); border-right: 1px solid rgba(255,255,255,45); }
#EmberVersionTag { color: rgba(255,255,255,140); }
QPushButton#EmberNav { color: #e6e1ee; border-radius: 14px; }
QPushButton#EmberNav:hover { background-color: rgba(255,255,255,26); color: #ffffff; }
QPushButton#EmberNav:checked { background-color: rgba(255,255,255,40); color: #ffffff; border: 1px solid rgba(255,255,255,70);
    border-top-color: rgba(255,255,255,120); }
QPushButton#EmberAccount { background-color: rgba(255,255,255,22); border: 1px solid rgba(255,255,255,60); border-radius: 18px; }
QPushButton#EmberAccount:hover { background-color: rgba(255,255,255,36); border-color: rgba(255,255,255,110); }
#EmberPageHint { color: #d7d1e2; }
#EmberSub { color: #f1ecf6; }
#EmberSection { color: #ece6f4; }
QPushButton#EmberGhost { background-color: rgba(255,255,255,30); border: 1px solid rgba(255,255,255,70);
    border-top-color: rgba(255,255,255,130); }
QPushButton#EmberGhost:hover { background-color: rgba(255,255,255,48); border-color: rgba(255,255,255,140); }
QPushButton#EmberCard { background-color: rgba(255,255,255,22); border: 1px solid rgba(255,255,255,55);
    border-top-color: rgba(255,255,255,110); border-radius: 22px; }
QPushButton#EmberCard:hover { background-color: rgba(255,255,255,36); border-color: rgba(255,255,255,120); }
QPushButton#EmberCard:checked { background-color: rgba(255,255,255,42); border: 2px solid rgba(255,200,150,230); }
QPushButton#EmberTile { background-color: rgba(255,255,255,22); border: 1px solid rgba(255,255,255,55);
    border-top-color: rgba(255,255,255,110); border-radius: 24px; }
QPushButton#EmberTile:hover { background-color: rgba(255,255,255,36); border-color: rgba(255,255,255,120); }
QPushButton#EmberSmall { background-color: rgba(255,255,255,26); border: 1px solid rgba(255,255,255,65); border-radius: 16px; }
QPushButton#EmberSmall:hover { background-color: rgba(255,255,255,42); }
QPushButton#EmberMods { background-color: rgba(255,255,255,30); border: 1px solid rgba(255,220,190,150);
    border-top-color: rgba(255,240,225,210); color: #fff1e4; }
QPushButton#EmberMods:hover { background-color: rgba(255,255,255,48); }
QComboBox#EmberPicker { background-color: rgba(255,255,255,30); border: 1px solid rgba(255,255,255,75);
    border-top-color: rgba(255,255,255,140); }
QComboBox#EmberPicker QAbstractItemView { background-color: #352f42; border: 1px solid rgba(255,255,255,70); }
QPushButton#EmberPrism { background-color: rgba(255,255,255,24); border: 1px solid rgba(255,210,170,190); color: #ffe2c8; }
QPushButton#EmberPrism:hover { background-color: rgba(255,255,255,40); }
#EmberPrismNote { color: #efe9f5; }
#EmberRichText { color: rgba(255,255,255,175); }
QMenu { background-color: #352f42; border: 1px solid rgba(255,255,255,75); border-radius: 16px; }
QMenu::item:selected { background-color: rgba(255,255,255,40); }
#EmberProfiles QAbstractItemView { background-color: rgba(255,255,255,16); border: 1px solid rgba(255,255,255,55);
    border-radius: 22px; color: #ffffff; }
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
    if (!m_timer)
        m_timer = startTimer(66);  // about 15 frames a second, and only while visible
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
    update();
}

void Hero::paintEvent(QPaintEvent*)
{
    QPainter p(this);
    p.setRenderHint(QPainter::Antialiasing);
    const QRectF r = rect();
    QPainterPath clip;
    clip.addRoundedRect(r, m_glass ? 30 : 22, m_glass ? 30 : 22);
    if (m_glass) {
        // a frosted pane: a light wash, a bright sheen across the top, a thin lit edge
        p.setClipPath(clip);
        p.fillRect(r, QColor(255, 255, 255, 26));
        QLinearGradient sheen(r.topLeft(), r.bottomLeft());
        sheen.setColorAt(0, QColor(255, 255, 255, 70));
        sheen.setColorAt(0.28, QColor(255, 255, 255, 14));
        sheen.setColorAt(1, QColor(255, 255, 255, 0));
        p.fillRect(r, sheen);
        const float breathe = 0.85f + 0.15f * qSin(m_t * 0.9f);
        QRadialGradient warm(QPointF(r.width() * 0.2, r.height() * 1.1), r.width() * 0.6);
        warm.setColorAt(0, QColor(255, 150, 70, int(90 * breathe)));
        warm.setColorAt(1, QColor(255, 150, 70, 0));
        p.fillRect(r, warm);
        p.setPen(Qt::NoPen);
        for (const Spark& s : m_sparks) {
            float y = s.y - m_t * s.speed * 0.6f;
            y = y - qFloor(y);
            const float x = s.x + 0.02f * qSin(m_t * 0.8f + s.phase);
            const QPointF c(x * r.width(), y * r.height());
            const int a = qBound(0, int(150 * y * (0.6 + 0.4 * qSin(m_t * 3 + s.phase))), 255);
            QRadialGradient g(c, s.r * 3.5);
            g.setColorAt(0, QColor(255, 245, 230, a));
            g.setColorAt(1, QColor(255, 200, 150, 0));
            p.setBrush(g);
            p.drawEllipse(c, s.r * 3.5, s.r * 3.5);
        }
        p.setClipping(false);
        QLinearGradient edge(r.topLeft(), r.bottomLeft());
        edge.setColorAt(0, QColor(255, 255, 255, 150));
        edge.setColorAt(0.5, QColor(255, 255, 255, 50));
        edge.setColorAt(1, QColor(255, 255, 255, 90));
        p.setPen(QPen(QBrush(edge), m_running ? 2.0 : 1.2));
        if (m_running)
            p.setPen(QPen(QColor(255, 190, 140, 230), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(0.8, 0.8, -0.8, -0.8), 30, 30);
        return;
    }
    p.fillRect(r, QColor(17, 17, 21));
    p.setClipPath(clip);

    QLinearGradient base(r.topLeft(), r.bottomRight());
    base.setColorAt(0, QColor(24, 14, 12));
    base.setColorAt(0.6, QColor(14, 12, 16));
    base.setColorAt(1, QColor(10, 10, 14));
    p.fillRect(r, base);

    // the glow of a fire bed, bottom left, gently breathing
    const float breathe = 0.85f + 0.15f * qSin(m_t * 0.9f);
    QRadialGradient glow(QPointF(r.width() * 0.22, r.height() * 1.05), r.width() * 0.75);
    glow.setColorAt(0, QColor(255, 120, 40, int(190 * breathe)));
    glow.setColorAt(0.35, QColor(200, 60, 20, int(110 * breathe)));
    glow.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(r, glow);
    QRadialGradient glow2(QPointF(r.width() * 0.95, r.height() * 0.05), r.width() * 0.5);
    glow2.setColorAt(0, QColor(255, 170, 90, 40));
    glow2.setColorAt(1, QColor(0, 0, 0, 0));
    p.fillRect(r, glow2);

    // drifting embers
    p.setPen(Qt::NoPen);
    for (const Spark& s : m_sparks) {
        float y = s.y - m_t * s.speed;
        y = y - qFloor(y);
        float x = s.x + 0.02f * qSin(m_t * 0.8f + s.phase);
        const float life = y;  // fade as they rise
        QPointF c(x * r.width(), y * r.height());
        const int a = int(220 * life * (0.6 + 0.4 * qSin(m_t * 3 + s.phase)));
        QRadialGradient g(c, s.r * 4);
        g.setColorAt(0, QColor(255, 210, 140, qBound(0, a, 255)));
        g.setColorAt(0.3, QColor(255, 130, 50, qBound(0, a / 2, 255)));
        g.setColorAt(1, QColor(255, 80, 20, 0));
        p.setBrush(g);
        p.drawEllipse(c, s.r * 4, s.r * 4);
    }

    // a dark fade on the left keeps the text easy to read
    QLinearGradient shade(r.topLeft(), r.topRight());
    shade.setColorAt(0, QColor(8, 8, 10, 170));
    shade.setColorAt(0.55, QColor(8, 8, 10, 40));
    shade.setColorAt(1, QColor(8, 8, 10, 0));
    p.fillRect(r, shade);

    if (m_running) {
        p.setClipping(false);
        p.setPen(QPen(QColor(255, 138, 61, 160), 2));
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(r.adjusted(1, 1, -1, -1), 22, 22);
    }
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
    m_stack->addWidget(makeProfilesPage(instanceView));
    m_stack->addWidget(makeAddonsPage());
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
    auto word = new QLabel("EMBER");
    word->setObjectName("EmberWordmark");
    auto tag = new QLabel(tr("LAUNCHER"));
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
    if (m_actions.accounts)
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
        p.setPen(QPen(QColor(255, 190, 140), 1.8, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin));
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
    m_play = new QPushButton(lineIcon(PlayIcon, QColor(26, 13, 5)), " " + tr("PLAY"));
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
    auto section = new QLabel(tr("YOUR PROFILES"));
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

void Shell::showPage(int page)
{
    m_stack->setCurrentIndex(page);
    if (auto b = m_nav->button(page))
        b->setChecked(true);
}

void Shell::setInstance(const Profile& profile, bool running)
{
    m_current = profile.id;
    const bool has = !profile.id.isEmpty();
    m_state->setText(has ? (running ? tr("RUNNING") : tr("READY TO PLAY")) : tr("NO PROFILE SELECTED"));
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
        applyGlow(c);
        m_cardsLayout->addWidget(c);
    }
    auto add = richButton("EmberCard", lineIcon(PlusIcon, QColor(255, 160, 96)).pixmap(28, 28), tr("New profile"), QString());
    add->setFixedSize(170, 112);
    add->setCursor(Qt::PointingHandCursor);
    if (m_actions.add)
        connect(add, &QPushButton::clicked, m_actions.add, &QAction::trigger);
    applyGlow(add);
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
    for (auto w : findChildren<QPushButton*>()) {
        const QString n = w->objectName();
        if (n == "EmberCard" || n == "EmberTile" || n == "EmberPlay")
            applyGlow(w);
    }
    m_backdrop = QPixmap();
    update();
}

// In the glass look, cards, tiles and PLAY light up with a soft glow that fades in on hover.
void Shell::applyGlow(QWidget* w)
{
    if (!m_glass) {
        if (w->property("emberGlow").toBool()) {
            w->removeEventFilter(this);
            w->setGraphicsEffect(nullptr);
            w->setProperty("emberGlow", false);
        }
        return;
    }
    if (w->property("emberGlow").toBool())
        return;
    auto glow = new QGraphicsDropShadowEffect(w);
    glow->setOffset(0, 0);
    glow->setBlurRadius(0);
    glow->setColor(QColor(255, 200, 160, 0));
    w->setGraphicsEffect(glow);
    w->setProperty("emberGlow", true);
    w->installEventFilter(this);
}

bool Shell::eventFilter(QObject* obj, QEvent* event)
{
    if ((event->type() == QEvent::Enter || event->type() == QEvent::Leave) && obj->property("emberGlow").toBool()) {
        auto w = static_cast<QWidget*>(obj);
        if (auto glow = qobject_cast<QGraphicsDropShadowEffect*>(w->graphicsEffect())) {
            const bool in = event->type() == QEvent::Enter;
            auto blur = new QPropertyAnimation(glow, "blurRadius", glow);
            blur->setDuration(220);
            blur->setEasingCurve(QEasingCurve::OutCubic);
            blur->setEndValue(in ? 34.0 : 0.0);
            auto colour = new QPropertyAnimation(glow, "color", glow);
            colour->setDuration(220);
            colour->setEasingCurve(QEasingCurve::OutCubic);
            colour->setEndValue(QColor(255, 200, 160, in ? 150 : 0));
            blur->start(QAbstractAnimation::DeleteWhenStopped);
            colour->start(QAbstractAnimation::DeleteWhenStopped);
        }
    }
    return QWidget::eventFilter(obj, event);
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
        // Ember's own backdrop for the glass: deep dusk colours with large soft glows behind the panes.
        m_backdrop = QPixmap(size());
        QPainter b(&m_backdrop);
        b.setRenderHint(QPainter::Antialiasing);
        const QRectF r = rect();
        QLinearGradient base(r.topLeft(), r.bottomRight());
        base.setColorAt(0, QColor(38, 30, 62));
        base.setColorAt(0.5, QColor(46, 30, 44));
        base.setColorAt(1, QColor(58, 32, 22));
        b.fillRect(r, base);
        auto blob = [&](double fx, double fy, double fr, QColor c) {
            QRadialGradient g(QPointF(r.width() * fx, r.height() * fy), qMax(r.width(), r.height()) * fr);
            g.setColorAt(0, c);
            c.setAlpha(0);
            g.setColorAt(1, c);
            b.fillRect(r, g);
        };
        blob(0.18, 0.95, 0.55, QColor(255, 128, 50, 150));
        blob(0.85, 0.10, 0.45, QColor(255, 196, 120, 95));
        blob(0.78, 0.70, 0.50, QColor(150, 96, 230, 95));
        blob(0.05, 0.05, 0.40, QColor(70, 130, 220, 80));
        blob(0.50, 0.45, 0.35, QColor(255, 120, 160, 40));
    }
    p.drawPixmap(0, 0, m_backdrop);
}

}  // namespace ember
