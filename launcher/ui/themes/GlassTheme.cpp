// SPDX-License-Identifier: GPL-3.0-only
// Ember Launcher: the Liquid Glass theme. Frosted, see-through panels with soft light edges and
// large rounded corners, drawn with Qt style sheets. No Apple artwork, icons or fonts are used.
#include "GlassTheme.h"

#include <QObject>

QString GlassTheme::id()
{
    return "ember-glass";
}

QString GlassTheme::name()
{
    return QObject::tr("Liquid Glass");
}

QString GlassTheme::tooltip()
{
    return QObject::tr("Frosted glass panels with soft light edges and round corners");
}

QPalette GlassTheme::colorScheme()
{
    QPalette p;
    p.setColor(QPalette::Window, QColor(30, 27, 38));
    p.setColor(QPalette::WindowText, QColor(246, 243, 250));
    p.setColor(QPalette::Base, QColor(38, 34, 47));
    p.setColor(QPalette::AlternateBase, QColor(44, 40, 54));
    p.setColor(QPalette::ToolTipBase, QColor(52, 47, 63));
    p.setColor(QPalette::ToolTipText, QColor(246, 243, 250));
    p.setColor(QPalette::Text, QColor(246, 243, 250));
    p.setColor(QPalette::Button, QColor(50, 45, 61));
    p.setColor(QPalette::ButtonText, QColor(246, 243, 250));
    p.setColor(QPalette::BrightText, QColor(255, 110, 100));
    p.setColor(QPalette::Link, QColor(255, 190, 140));
    p.setColor(QPalette::Highlight, QColor(255, 150, 80));
    p.setColor(QPalette::HighlightedText, QColor(25, 20, 28));
    p.setColor(QPalette::PlaceholderText, QColor(160, 152, 175));
    return fadeInactive(p, fadeAmount(), fadeColor());
}

QColor GlassTheme::fadeColor()
{
    return QColor(30, 27, 38);
}

QString GlassTheme::appStyleSheet()
{
    return QStringLiteral(R"(
QToolTip { color: #f6f3fa; background-color: #3a3446; border: 1px solid rgba(255,255,255,70); border-radius: 10px; padding: 6px 9px; }
QMainWindow, QDialog { background: qlineargradient(x1:0, y1:0, x2:1, y2:1, stop:0 #2a2236, stop:0.5 #251f2c, stop:1 #2d2019); }
QToolBar { background: transparent; border: none; padding: 6px; spacing: 6px; }
QToolButton { background: transparent; border: 1px solid transparent; border-radius: 12px; padding: 7px 10px; color: #f6f3fa; }
QToolButton:hover { background-color: rgba(255,255,255,26); border-color: rgba(255,255,255,45); }
QToolButton:pressed, QToolButton:checked { background-color: rgba(255,255,255,40); }
QPushButton { background-color: rgba(255,255,255,24); color: #f6f3fa; border: 1px solid rgba(255,255,255,60);
    border-top-color: rgba(255,255,255,110); border-radius: 14px; padding: 8px 18px; }
QPushButton:hover { background-color: rgba(255,255,255,40); border-color: rgba(255,255,255,90); }
QPushButton:pressed { background-color: rgba(255,255,255,55); }
QPushButton:default { background: qlineargradient(x1:0, y1:0, x2:0, y2:1, stop:0 #ffc690, stop:1 #ff8a3d); color: #22140a;
    border: 1px solid rgba(255,230,200,200); font-weight: bold; }
QPushButton:disabled { color: rgba(246,243,250,90); background-color: rgba(255,255,255,10); border-color: rgba(255,255,255,25); }
QLineEdit, QSpinBox, QDoubleSpinBox, QComboBox, QPlainTextEdit, QTextEdit { background-color: rgba(255,255,255,20);
    border: 1px solid rgba(255,255,255,55); border-radius: 12px; padding: 6px 10px; color: #f6f3fa;
    selection-background-color: #ff9650; selection-color: #22140a; }
QLineEdit:focus, QSpinBox:focus, QComboBox:focus, QPlainTextEdit:focus, QTextEdit:focus { border: 1px solid rgba(255,190,140,220); background-color: rgba(255,255,255,30); }
QComboBox::drop-down { border: none; width: 24px; }
QComboBox QAbstractItemView { background-color: #342e40; border: 1px solid rgba(255,255,255,60); border-radius: 12px; padding: 4px;
    selection-background-color: rgba(255,150,80,120); }
QListView, QTreeView, QTableView { background-color: rgba(255,255,255,14); border: 1px solid rgba(255,255,255,40);
    border-radius: 16px; outline: none; padding: 4px; }
QListView::item, QTreeView::item { border-radius: 10px; padding: 2px; }
QListView::item:selected, QTreeView::item:selected, QTableView::item:selected { background-color: rgba(255,150,80,90); color: #ffffff; }
QListView::item:hover, QTreeView::item:hover { background-color: rgba(255,255,255,26); }
QHeaderView::section { background-color: transparent; color: #cfc8dc; border: none; border-bottom: 1px solid rgba(255,255,255,40); padding: 6px 8px; }
QTabWidget::pane { border: 1px solid rgba(255,255,255,45); border-radius: 16px; background-color: rgba(255,255,255,10); top: -1px; }
QTabBar::tab { background: transparent; color: #cfc8dc; padding: 7px 14px; margin: 2px; border: 1px solid transparent; border-radius: 12px; }
QTabBar::tab:selected { color: #ffffff; background-color: rgba(255,255,255,34); border-color: rgba(255,255,255,70); }
QTabBar::tab:hover { color: #ffffff; background-color: rgba(255,255,255,20); }
QGroupBox { background-color: rgba(255,255,255,12); border: 1px solid rgba(255,255,255,45); border-top-color: rgba(255,255,255,85);
    border-radius: 18px; margin-top: 16px; padding: 10px 6px 6px 6px; }
QGroupBox::title { subcontrol-origin: margin; left: 14px; padding: 0 6px; color: #ffcfa8; }
QMenuBar { background: transparent; }
QMenuBar::item:selected { background-color: rgba(255,255,255,30); border-radius: 8px; }
QMenu { background-color: #322c3d; border: 1px solid rgba(255,255,255,70); border-radius: 14px; padding: 6px; }
QMenu::item { padding: 7px 20px; border-radius: 9px; }
QMenu::item:selected { background-color: rgba(255,255,255,40); color: #ffffff; }
QMenu::separator { height: 1px; background: rgba(255,255,255,40); margin: 5px 10px; }
QStatusBar { background: transparent; color: #cfc8dc; }
QStatusBar::item { border: none; }
QScrollBar:vertical { background: transparent; width: 10px; margin: 3px; }
QScrollBar:horizontal { background: transparent; height: 10px; margin: 3px; }
QScrollBar::handle { background-color: rgba(255,255,255,60); border-radius: 4px; min-height: 28px; min-width: 28px; }
QScrollBar::handle:hover { background-color: rgba(255,190,140,200); }
QScrollBar::add-line, QScrollBar::sub-line { width: 0; height: 0; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QProgressBar { background-color: rgba(255,255,255,18); border: 1px solid rgba(255,255,255,50); border-radius: 9px; text-align: center; color: #f6f3fa; }
QProgressBar::chunk { background: qlineargradient(x1:0, y1:0, x2:1, y2:0, stop:0 #ffc690, stop:1 #ff8a3d); border-radius: 8px; }
QCheckBox::indicator, QRadioButton::indicator { width: 16px; height: 16px; border: 1px solid rgba(255,255,255,90); background-color: rgba(255,255,255,20); }
QCheckBox::indicator { border-radius: 5px; }
QRadioButton::indicator { border-radius: 8px; }
QCheckBox::indicator:checked, QRadioButton::indicator:checked { background-color: #ff9650; border-color: rgba(255,230,200,220); }
QSlider::groove:horizontal { height: 6px; border-radius: 3px; background: rgba(255,255,255,40); }
QSlider::handle:horizontal { width: 18px; margin: -7px 0; border-radius: 9px; background: #f6f3fa; border: 1px solid rgba(255,255,255,140); }
)");
}
