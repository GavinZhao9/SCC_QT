#pragma once

#include <QString>

namespace scc {
namespace theme {

// 深色主题。样式内嵌在代码里，避免额外资源文件在部署时丢失。
inline QString darkStyleSheet()
{
    return QString::fromLatin1(R"QSS(
QWidget {
    color: #d6d9de;
}
QMainWindow, QDialog {
    background-color: #1e1f22;
}
QMenuBar {
    background-color: #26282c;
    color: #d6d9de;
    padding: 2px;
}
QMenuBar::item {
    background: transparent;
    padding: 4px 10px;
    border-radius: 4px;
}
QMenuBar::item:selected {
    background: #34373c;
}
QMenu {
    background-color: #26282c;
    border: 1px solid #3a3e44;
    padding: 4px;
}
QMenu::item {
    padding: 5px 26px 5px 22px;
    border-radius: 4px;
}
QMenu::item:selected {
    background: #4c9aff;
    color: #ffffff;
}
QMenu::item:disabled {
    color: #6b7078;
}
QMenu::separator {
    height: 1px;
    background: #3a3e44;
    margin: 4px 8px;
}
QToolBar {
    background-color: #26282c;
    border: none;
    spacing: 4px;
    padding: 4px 6px;
}
QToolBar::separator {
    background: #3a3e44;
    width: 1px;
    margin: 4px 6px;
}
QToolButton {
    color: #d6d9de;
    padding: 4px 9px;
    border-radius: 4px;
    background: transparent;
}
QToolButton:hover {
    background: #34373c;
}
QToolButton:pressed, QToolButton:checked {
    background: #4c9aff;
    color: #ffffff;
}
QComboBox {
    background-color: #2e3136;
    border: 1px solid #3a3e44;
    border-radius: 4px;
    padding: 2px 6px;
    min-height: 20px;
}
QComboBox:hover {
    border-color: #4c9aff;
}
QComboBox::drop-down {
    border: none;
    width: 16px;
}
QComboBox QAbstractItemView {
    background-color: #2e3136;
    border: 1px solid #3a3e44;
    selection-background-color: #4c9aff;
    outline: none;
}
QPlainTextEdit, QTextEdit {
    background-color: #1b1c1f;
    border: 1px solid #2e3136;
    selection-background-color: #3f6fa8;
    selection-color: #ffffff;
}
QTableWidget {
    background-color: #1b1c1f;
    alternate-background-color: #222428;
    gridline-color: #2e3136;
    border: 1px solid #2e3136;
    selection-background-color: #3f6fa8;
}
QHeaderView::section {
    background-color: #26282c;
    color: #b8bdc4;
    padding: 4px;
    border: none;
    border-right: 1px solid #2e3136;
    border-bottom: 1px solid #2e3136;
}
QLineEdit, QSpinBox, QComboBox[editable="true"] {
    background-color: #2e3136;
    border: 1px solid #3a3e44;
    border-radius: 4px;
    padding: 3px 6px;
}
QLineEdit:focus, QSpinBox:focus {
    border-color: #4c9aff;
}
QPushButton {
    background-color: #2e3136;
    border: 1px solid #3a3e44;
    border-radius: 4px;
    padding: 5px 16px;
    min-width: 64px;
}
QPushButton:hover {
    background-color: #3a3e44;
    border-color: #4c9aff;
}
QPushButton:default {
    background-color: #4c9aff;
    border-color: #4c9aff;
    color: #ffffff;
}
QCheckBox, QRadioButton {
    spacing: 6px;
}
QStatusBar {
    background-color: #26282c;
    color: #9aa0a6;
}
QStatusBar::item {
    border: none;
}
QScrollBar:vertical {
    background: #1b1c1f;
    width: 12px;
    margin: 0;
}
QScrollBar::handle:vertical {
    background: #3f4349;
    border-radius: 6px;
    min-height: 28px;
}
QScrollBar::handle:vertical:hover {
    background: #4d5259;
}
QScrollBar:horizontal {
    background: #1b1c1f;
    height: 12px;
    margin: 0;
}
QScrollBar::handle:horizontal {
    background: #3f4349;
    border-radius: 6px;
    min-width: 28px;
}
QScrollBar::add-line, QScrollBar::sub-line,
QScrollBar::add-page, QScrollBar::sub-page {
    background: none;
    border: none;
    height: 0;
    width: 0;
}
QSplitter::handle {
    background: #2e3136;
    height: 3px;
}
QSplitter::handle:hover {
    background: #4c9aff;
}
QGroupBox {
    border: 1px solid #3a3e44;
    border-radius: 6px;
    margin-top: 10px;
    padding-top: 6px;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 10px;
    padding: 0 4px;
    color: #b8bdc4;
}
QToolTip {
    background-color: #2e3136;
    color: #d6d9de;
    border: 1px solid #4c9aff;
    padding: 4px 8px;
}
)QSS");
}

inline QString logFontFamily()
{
    return QStringLiteral("Consolas");
}

inline QString uiFontFamily()
{
    return QStringLiteral("Microsoft YaHei UI");
}

} // namespace theme
} // namespace scc
