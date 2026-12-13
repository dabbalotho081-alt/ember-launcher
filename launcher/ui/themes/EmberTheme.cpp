// SPDX-License-Identifier: GPL-3.0-only
/*
 *  Ember Launcher - a fork of Prism Launcher, not affiliated with or endorsed by it.
 *  Ember's own theme, written for Ember Launcher.
 */
#include "EmberTheme.h"

#include <QObject>

QString EmberTheme::id()
{
    return "ember";
}

QString EmberTheme::name()
{
    return QObject::tr("Ember");
}

QPalette EmberTheme::colorScheme()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor(20, 20, 24));
    p.setColor(QPalette::WindowText, QColor(236, 236, 241));
    p.setColor(QPalette::Base, QColor(27, 27, 33));
    p.setColor(QPalette::AlternateBase, QColor(32, 32, 39));
    p.setColor(QPalette::ToolTipBase, QColor(36, 36, 44));
    p.setColor(QPalette::ToolTipText, QColor(236, 236, 241));
    p.setColor(QPalette::Text, QColor(236, 236, 241));
    p.setColor(QPalette::Button, QColor(36, 36, 44));
    p.setColor(QPalette::ButtonText, QColor(236, 236, 241));
    p.setColor(QPalette::BrightText, QColor(255, 92, 84));
    p.setColor(QPalette::Link, QColor(255, 174, 115));
    p.setColor(QPalette::Highlight, QColor(255, 138, 61));
    p.setColor(QPalette::HighlightedText, QColor(20, 20, 24));
    p.setColor(QPalette::PlaceholderText, QColor(128, 128, 140));
    return fadeInactive(p, fadeAmount(), fadeColor());
}

double EmberTheme::fadeAmount()
{
    return 0.5;
}

QColor EmberTheme::fadeColor()
{
    return QColor(20, 20, 24);
}

bool EmberTheme::hasStyleSheet()
{
    return true;
}

QString EmberTheme::appStyleSheet()
{
    // Flat, rounded and roomy. Colours match colorScheme().
    return QStringLiteral(R"(
QToolTip { color: #ececf1; background-color: #24242c; border: 1px solid #ff8a3d; border-radius: 4px; padding: 4px 6px; }
QMainWindow, QDialog { background-color: #141418; }
QToolBar { background-color: #141418; border: none; padding: 4px; spacing: 4px; }
QToolBar::separator { background-color: #2a2a33; width: 1px; margin: 6px 4px; }
QToolButton { background: transparent; border: none; border-radius: 6px; padding: 6px 8px; color: #ececf1; }
QToolButton:hover { background-color: #24242c; }
QToolButton:pressed, QToolButton:checked { background-color: #2e2e38; }
QPushButton { background-color: #24242c; color: #ececf1; border: 1px solid #2e2e38; border-radius: 6px; padding: 6px 14px; }
QPushButton:hover { background-color: #2e2e38; border-color: #3a3a46; }
QPushButton:pressed { background-color: #34343f; }
QPushButton:default { background-color: #ff8a3d; color: #141418; border-color: #ff8a3d; font-weight: bold; }
QPushButton:default:hover { background-color: #ff9d5c; }
QPushButton:disabled { color: #6c6c78; background-color: #1d1d23; border-color: #24242c; }
QLineEdit, QSpinBox, QComboBox, QPlainTextEdit, QTextEdit { background-color: #1b1b21; border: 1px solid #2e2e38; border-radius: 6px; padding: 4px 6px; selection-background-color: #ff8a3d; selection-color: #141418; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus, QTextEdit:focus { border-color: #ff8a3d; }
QComboBox::drop-down { border: none; width: 20px; }
QListView, QTreeView, QTableView { background-color: #1b1b21; border: 1px solid #24242c; border-radius: 8px; outline: none; }
QListView::item:selected, QTreeView::item:selected, QTableView::item:selected { background-color: rgba(255, 138, 61, 70); color: #ffffff; border-radius: 6px; }
QListView::item:hover, QTreeView::item:hover { background-color: #24242c; border-radius: 6px; }
QHeaderView::section { background-color: #1b1b21; color: #a8a8b4; border: none; border-bottom: 1px solid #2a2a33; padding: 4px 6px; }
QTabWidget::pane { border: 1px solid #24242c; border-radius: 8px; top: -1px; }
QTabBar::tab { background: transparent; color: #a8a8b4; padding: 6px 12px; border: none; border-bottom: 2px solid transparent; }
QTabBar::tab:selected { color: #ececf1; border-bottom: 2px solid #ff8a3d; }
QTabBar::tab:hover { color: #ececf1; }
QGroupBox { border: 1px solid #24242c; border-radius: 8px; margin-top: 14px; padding-top: 6px; }
QGroupBox::title { subcontrol-origin: margin; left: 10px; padding: 0 4px; color: #ffae73; }
QMenuBar { background-color: #141418; }
QMenu { background-color: #1b1b21; border: 1px solid #2a2a33; border-radius: 6px; padding: 4px; }
QMenu::item { padding: 5px 18px; border-radius: 4px; }
QMenu::item:selected { background-color: #ff8a3d; color: #141418; }
QStatusBar { background-color: #141418; color: #a8a8b4; }
QStatusBar::item { border: none; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 2px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 2px; }
QScrollBar::handle { background-color: #34343f; border-radius: 4px; min-height: 24px; min-width: 24px; }
QScrollBar::handle:hover { background-color: #ff8a3d; }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QProgressBar { background-color: #1b1b21; border: 1px solid #2e2e38; border-radius: 6px; text-align: center; color: #ececf1; }
QProgressBar::chunk { background-color: #ff8a3d; border-radius: 5px; }
QCheckBox::indicator, QRadioButton::indicator { width: 14px; height: 14px; border: 1px solid #4a4a56; background-color: #1b1b21; }
QCheckBox::indicator { border-radius: 3px; }
QRadioButton::indicator { border-radius: 7px; }
QCheckBox::indicator:checked, QRadioButton::indicator:checked { background-color: #ff8a3d; border-color: #ff8a3d; }
)");
}

QString EmberTheme::tooltip()
{
    return QObject::tr("Ember Launcher's dark theme");
}
