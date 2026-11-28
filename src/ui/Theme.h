#pragma once

#include <QColor>
#include <QString>

namespace scc {
namespace theme {

// ---- 色板（苹果深色模式）--------------------------------------------------
// 分层：窗口 #161618 → 栏/标题栏 #1C1C1E → 面板 #1B1B1E → 控件 #2A2A2D
inline QColor windowBg()    { return QColor(QStringLiteral("#161618")); }
inline QColor chromeBg()    { return QColor(QStringLiteral("#1c1c1e")); }
inline QColor panelBg()     { return QColor(QStringLiteral("#1b1b1e")); }
inline QColor logBg()       { return QColor(QStringLiteral("#131315")); }
inline QColor fieldBg()     { return QColor(QStringLiteral("#2a2a2d")); }
inline QColor hairline()    { return QColor(QStringLiteral("#2e2e31")); }
inline QColor textPrimary() { return QColor(QStringLiteral("#f5f5f7")); }
inline QColor textSecondary() { return QColor(QStringLiteral("#a1a1a6")); }
inline QColor textTertiary() { return QColor(QStringLiteral("#6e6e73")); }
inline QColor accent()      { return QColor(QStringLiteral("#0a84ff")); }

// 日志四色语义
inline QColor logTime()     { return QColor(QStringLiteral("#8e8e93")); }
inline QColor logPort()     { return QColor(QStringLiteral("#ffd60a")); }
inline QColor logRecv()     { return QColor(QStringLiteral("#64b5ff")); }
inline QColor logSend()     { return QColor(QStringLiteral("#ffb86b")); }

inline QString uiFontFamily() { return QStringLiteral("Microsoft YaHei UI"); }
inline QString logFontFamily() { return QStringLiteral("Cascadia Mono"); }
inline QString logFontFallback() { return QStringLiteral("Consolas"); }

// ---- 样式表 ---------------------------------------------------------------
inline QString styleSheet()
{
    return QString::fromLatin1(R"QSS(
/* ===== 基础 ===== */
QWidget {
    color: #f5f5f7;
    font-family: "Microsoft YaHei UI";
    font-size: 12px;
    selection-background-color: #0a84ff;
    selection-color: #ffffff;
}
QMainWindow, QDialog {
    background-color: #161618;
}
QToolTip {
    background-color: #2a2a2d;
    color: #f5f5f7;
    border: 1px solid #3a3a3d;
    border-radius: 6px;
    padding: 5px 9px;
    font-size: 11px;
}

/* ===== 自绘标题栏 ===== */
#titleBar {
    background-color: #1c1c1e;
    border-bottom: 1px solid #2e2e31;
}
#titleText {
    color: #f5f5f7;
    font-size: 13px;
    font-weight: 600;
}
#titleSubText {
    color: #6e6e73;
    font-size: 11px;
}
QToolButton#windowButton {
    background: transparent;
    border: none;
    border-radius: 0;
    padding: 0;
}
QToolButton#windowButton:hover {
    background: rgba(255, 255, 255, 0.10);
}
QToolButton#windowButton:pressed {
    background: rgba(255, 255, 255, 0.16);
}
QToolButton#closeButton {
    background: transparent;
    border: none;
    border-radius: 0;
    padding: 0;
}
QToolButton#closeButton:hover {
    background: #e81123;
}
QToolButton#closeButton:pressed {
    background: #f1707a;
}

/* ===== 菜单 ===== */
QMenuBar {
    background-color: #1c1c1e;
    border-bottom: 1px solid #2e2e31;
    padding: 2px 6px;
}
QMenuBar::item {
    background: transparent;
    color: #d8d8dc;
    padding: 4px 10px;
    border-radius: 5px;
}
QMenuBar::item:selected {
    background: rgba(255, 255, 255, 0.10);
    color: #ffffff;
}
QMenuBar::item:pressed {
    background: rgba(255, 255, 255, 0.16);
}
QMenu {
    background-color: #242428;
    border: 1px solid #3a3a3d;
    border-radius: 10px;
    padding: 6px;
}
QMenu::item {
    background: transparent;
    color: #f5f5f7;
    padding: 6px 30px 6px 14px;
    border-radius: 6px;
}
QMenu::item:selected {
    background-color: #0a84ff;
    color: #ffffff;
}
QMenu::item:disabled {
    color: #6e6e73;
}
QMenu::separator {
    height: 1px;
    background: #3a3a3d;
    margin: 5px 8px;
}
QMenu::indicator {
    width: 14px;
    height: 14px;
    left: 6px;
}

/* ===== 顶部配置条 ===== */
#configBar {
    background-color: #1c1c1e;
    border-bottom: 1px solid #2e2e31;
}
QLabel#sectionLabel {
    color: #6e6e73;
    font-size: 11px;
    font-weight: 600;
    padding: 0 2px 0 4px;
}
QLabel#fieldLabel {
    color: #8e8e93;
    font-size: 11px;
    padding: 0 1px 0 8px;
}
QFrame#vSep {
    background: #2e2e31;
    min-width: 1px;
    max-width: 1px;
    margin: 8px 8px;
}

/* ===== 下拉框 ===== */
QComboBox {
    background-color: #2a2a2d;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 3px 24px 3px 10px;
    min-height: 20px;
    color: #f5f5f7;
}
QComboBox:hover {
    background-color: #333336;
}
QComboBox:focus, QComboBox:on {
    border-color: #0a84ff;
}
QComboBox:disabled {
    background-color: #212124;
    color: #5a5a5f;
}
QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 24px;
    border: none;
    background: transparent;
}
QComboBox::down-arrow {
    image: url(@CHEVRON_DOWN@);
    width: 10px;
    height: 6px;
}
QComboBox::down-arrow:disabled {
    image: url(@CHEVRON_DOWN_DIM@);
}
QComboBox QAbstractItemView {
    background-color: #242428;
    border: 1px solid #3a3a3d;
    border-radius: 8px;
    padding: 4px;
    outline: none;
    color: #f5f5f7;
    selection-background-color: #0a84ff;
    selection-color: #ffffff;
}
QComboBox QAbstractItemView::item {
    min-height: 22px;
    padding: 2px 8px;
    border-radius: 5px;
}

/* ===== 输入框 ===== */
QLineEdit, QSpinBox, QDoubleSpinBox {
    background-color: #2a2a2d;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 3px 8px;
    min-height: 20px;
    color: #f5f5f7;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus {
    border-color: #0a84ff;
}
QLineEdit:disabled, QSpinBox:disabled {
    background-color: #212124;
    color: #5a5a5f;
}
QSpinBox {
    padding-right: 24px;
}
QSpinBox::up-button, QSpinBox::down-button {
    subcontrol-origin: border;
    width: 20px;
    background: transparent;
    border: none;
}
QSpinBox::up-button {
    subcontrol-position: top right;
    border-top-right-radius: 6px;
}
QSpinBox::down-button {
    subcontrol-position: bottom right;
    border-bottom-right-radius: 6px;
}
QSpinBox::up-button:hover, QSpinBox::down-button:hover {
    background: #3a3a3d;
}
QSpinBox::up-arrow {
    image: url(@CHEVRON_UP@);
    width: 8px;
    height: 5px;
}
QSpinBox::down-arrow {
    image: url(@CHEVRON_DOWN@);
    width: 8px;
    height: 5px;
}

/* ===== 按钮 ===== */
QPushButton {
    background-color: rgba(255, 255, 255, 0.08);
    border: none;
    border-radius: 6px;
    padding: 4px 16px;
    min-height: 20px;
    color: #f5f5f7;
}
QPushButton:hover {
    background-color: rgba(255, 255, 255, 0.14);
}
QPushButton:pressed {
    background-color: rgba(255, 255, 255, 0.20);
}
QPushButton:disabled {
    background-color: rgba(255, 255, 255, 0.04);
    color: #5a5a5f;
}
QPushButton:default, QPushButton#primaryButton {
    background-color: #0a6cd6;
    color: #ffffff;
    font-weight: 600;
}
QPushButton:default:hover, QPushButton#primaryButton:hover {
    background-color: #0f7bea;
}
QPushButton:disabled#primaryButton {
    background-color: rgba(10, 108, 214, 0.30);
    color: rgba(255, 255, 255, 0.45);
}
QToolButton#primaryAction {
    background-color: #0a6cd6;
    color: #ffffff;
    border-radius: 6px;
    padding: 4px 16px;
    font-weight: 600;
}
QToolButton#primaryAction:hover {
    background-color: #0f7bea;
}
QToolButton#primaryAction:pressed {
    background-color: #0a5ab5;
}
QToolButton#secondaryAction {
    background-color: rgba(255, 255, 255, 0.08);
    color: #f5f5f7;
    border-radius: 6px;
    padding: 4px 14px;
}
QToolButton#secondaryAction:hover {
    background-color: rgba(255, 255, 255, 0.14);
}
QToolButton#secondaryAction:disabled {
    background-color: rgba(255, 255, 255, 0.04);
    color: #5a5a5f;
}
QToolButton#toggleChip {
    background-color: rgba(255, 255, 255, 0.06);
    color: #a1a1a6;
    border-radius: 6px;
    padding: 4px 12px;
}
QToolButton#toggleChip:hover {
    background-color: rgba(255, 255, 255, 0.12);
    color: #f5f5f7;
}
QToolButton#toggleChip:checked {
    background-color: #123a66;
    color: #8fc7ff;
}
QToolButton#toggleChip:checked:hover {
    background-color: #164a80;
    color: #b3d7ff;
}

/* ===== 文本区 ===== */
#centralRoot, #sendPaneWrap {
    background-color: #1b1b1e;
}
QPlainTextEdit#logView {
    background-color: #131315;
    border: none;
    padding: 8px 12px;
}
QPlainTextEdit#sendPane {
    background-color: #1b1b1e;
    border: none;
    padding: 8px 12px;
}
#sendHeader {
    background-color: #1b1b1e;
    border-top: 1px solid #2e2e31;
    border-bottom: 1px solid #2e2e31;
}
QLabel#sendTitle {
    color: #a1a1a6;
    font-size: 11px;
    font-weight: 600;
}
QLabel#sendMetrics {
    color: #6e6e73;
    font-size: 11px;
}

/* ===== 状态栏 ===== */
QStatusBar {
    background-color: #1c1c1e;
    border-top: 1px solid #2e2e31;
    min-height: 28px;
}
QStatusBar::item {
    border: none;
}
QStatusBar QLabel {
    color: #8e8e93;
    font-size: 11px;
    padding: 0 10px;
}
QLabel#stateChip {
    color: #8e8e93;
}
QLabel#stateChip[state="open"] {
    color: #32d74b;
}
QLabel#stateChip[state="paused"] {
    color: #ffd60a;
}
QLabel#countChip {
    color: #a1a1a6;
    font-family: "Cascadia Mono", "Consolas";
}
QLabel#lockChip {
    color: #6e6e73;
}
QLabel#lockChip[on="true"] {
    color: #f5f5f7;
}

/* ===== 分隔条 ===== */
QSplitter::handle:vertical {
    background-color: #131315;
    height: 7px;
}
QSplitter::handle:vertical:hover {
    background-color: rgba(255, 255, 255, 0.12);
}
QSplitter::handle:horizontal {
    background-color: #131315;
    width: 7px;
}

/* ===== 滚动条（细、无箭头）===== */
QScrollBar:vertical {
    background: transparent;
    width: 11px;
    margin: 2px 2px 2px 0;
}
QScrollBar::handle:vertical {
    background: rgba(255, 255, 255, 0.20);
    border-radius: 4px;
    min-height: 34px;
}
QScrollBar::handle:vertical:hover {
    background: rgba(255, 255, 255, 0.34);
}
QScrollBar:horizontal {
    background: transparent;
    height: 11px;
    margin: 0 2px 2px 2px;
}
QScrollBar::handle:horizontal {
    background: rgba(255, 255, 255, 0.20);
    border-radius: 4px;
    min-width: 34px;
}
QScrollBar::add-line, QScrollBar::sub-line {
    width: 0;
    height: 0;
    background: none;
    border: none;
}
QScrollBar::add-page, QScrollBar::sub-page {
    background: transparent;
}

/* ===== 对话框 ===== */
QGroupBox {
    border: 1px solid #2e2e31;
    border-radius: 10px;
    margin-top: 16px;
    padding: 14px 12px 12px 12px;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 12px;
    padding: 0 4px;
    color: #a1a1a6;
    font-size: 11px;
    font-weight: 600;
}
QCheckBox, QRadioButton {
    color: #f5f5f7;
    spacing: 8px;
}
QCheckBox:disabled, QRadioButton:disabled {
    color: #5a5a5f;
}
QTableWidget {
    background-color: #1b1b1e;
    alternate-background-color: #1f1f22;
    border: 1px solid #2e2e31;
    border-radius: 8px;
    gridline-color: transparent;
    outline: none;
}
QTableWidget::item {
    padding: 4px 8px;
    border: none;
}
QTableWidget::item:selected {
    background-color: #0a84ff;
    color: #ffffff;
}
QHeaderView::section {
    background-color: #242428;
    color: #8e8e93;
    border: none;
    border-bottom: 1px solid #2e2e31;
    padding: 6px 8px;
    font-size: 11px;
    font-weight: 600;
}
QTableCornerButton::section {
    background-color: #242428;
    border: none;
}
)QSS");
}

} // namespace theme
} // namespace scc
