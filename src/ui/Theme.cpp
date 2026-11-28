#include "Theme.h"

#include "core/Settings.h"
#include "ui/WindowChrome.h"

#include <QApplication>
#include <QDebug>
#include <QGuiApplication>
#include <QRegularExpression>
#include <QStyleHints>
#include <QTimer>
#include <QWidget>

#include <QFile>
#include <QDir>

namespace scc {
namespace theme {

namespace {

struct TokenDef
{
    const char* name;
    ColorId id;
};

const TokenDef kTokens[] = {
    {"BgWindow", BgWindow},
    {"BgChrome", BgChrome},
    {"BgPanel", BgPanel},
    {"BgLog", BgLog},
    {"BgField", BgField},
    {"BgFieldHover", BgFieldHover},
    {"BgFieldPressed", BgFieldPressed},
    {"BgFieldDisabled", BgFieldDisabled},
    {"BgMenu", BgMenu},
    {"BgMenuBorder", BgMenuBorder},
    {"BorderHairline", BorderHairline},
    {"BorderStrong", BorderStrong},
    {"BorderInput", BorderInput},
    {"BorderBand", BorderBand},
    {"BorderBandSoft", BorderBandSoft},
    {"TextPrimary", TextPrimary},
    {"TextSecondary", TextSecondary},
    {"TextTertiary", TextTertiary},
    {"TextDisabled", TextDisabled},
    {"Accent", Accent},
    {"AccentFill", AccentFill},
    {"AccentFillHover", AccentFillHover},
    {"AccentFillPressed", AccentFillPressed},
    {"OnAccent", OnAccent},
    {"LogTime", LogTime},
    {"LogPort", LogPort},
    {"LogRecv", LogRecv},
    {"LogSend", LogSend},
    {"LogNotice", LogNotice},
    {"StateOk", StateOk},
    {"StateWarn", StateWarn},
    {"StateError", StateError},
    {"GlyphFillHover", GlyphFillHover},
    {"GlyphFillPressed", GlyphFillPressed},
    {"DangerFill", DangerFill},
    {"DangerFillPressed", DangerFillPressed},
    {"OverlayHover", OverlayHover},
    {"OverlayPressed", OverlayPressed},
};

// 样式表模板：颜色全部用 @Token@ 占位，深浅两套主题共用同一份，
// 避免"两套 QSS 各写一遍、改一处漏一处"。
const char* const kStyleTemplate = R"QSS(
/* ===== 基础 ===== */
QWidget {
    color: @TextPrimary@;
    font-family: "Segoe UI Variable Text", "Microsoft YaHei UI", "Segoe UI";
    font-size: 13px;
    selection-background-color: @AccentFill@;
    selection-color: @OnAccent@;
}
QMainWindow, QDialog {
    background-color: @BgWindow@;
}
QToolTip {
    background-color: @BgMenu@;
    color: @TextPrimary@;
    border: 1px solid @BgMenuBorder@;
    border-radius: 8px;
    padding: 6px 10px;
    font-size: 12px;
}

/* ===== 自绘标题栏（44px） ===== */
/* 四条 chrome 同底色，构成"一块工具板"；边界靠明度而非内皮线 */
#titleBar {
    background-color: @BgChrome@;
    border: none;
}
#titleText {
    color: @TextPrimary@;
    font-size: 13px;
    font-weight: 600;
}
#titleCredit {
    color: @TextTertiary@;
    font-size: 11px;
    font-weight: 400;
}
QToolButton#windowButton {
    background: transparent;
    border: none;
    border-radius: 0;
    padding: 0;
}
QToolButton#windowButton:hover {
    background: @OverlayHover@;
}
QToolButton#windowButton:pressed {
    background: @OverlayPressed@;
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

/* ===== 菜单（26px） ===== */
QMenuBar {
    background-color: @BgChrome@;
    border-bottom: 1px solid @BorderBandSoft@;
    padding: 0;
}
QMenuBar::item {
    background: transparent;
    color: @TextSecondary@;
    padding: 5px 10px;
    border-radius: 6px;
    font-size: 12px;
}
QMenuBar::item:selected {
    background: @OverlayHover@;
    color: @TextPrimary@;
}
QMenuBar::item:pressed {
    background: @AccentFill@;
    color: @OnAccent@;
}
QMenu {
    background-color: @BgMenu@;
    border: 1px solid @BgMenuBorder@;
    border-radius: 10px;
    padding: 6px;
}
QMenu::item {
    background: transparent;
    color: @TextPrimary@;
    padding: 6px 30px 6px 12px;
    border-radius: 6px;
    font-size: 12px;
}
QMenu::item:selected {
    background-color: @AccentFill@;
    color: @OnAccent@;
}
QMenu::item:disabled {
    color: @TextDisabled@;
}
QMenu::separator {
    height: 1px;
    background: @BorderStrong@;
    margin: 5px 8px;
}
QMenu::indicator {
    width: 14px;
    height: 14px;
    left: 6px;
}

/* ===== 工具栏①（图标 + 文字行） ===== */
#mainToolBar {
    background-color: @BgChrome@;
    border: none;
    padding: 0 10px;
    spacing: 2px;
}
#mainToolBar QToolButton {
    background: transparent;
    border: none;
    border-radius: 6px;
    padding: 4px 10px;
    margin: 0 2px;
    min-height: 28px;
    color: @TextSecondary@;
    font-size: 13px;
}
#mainToolBar QToolButton:hover {
    background: @OverlayHover@;
    color: @TextPrimary@;
}
#mainToolBar QToolButton:pressed {
    background: @OverlayPressed@;
}
#mainToolBar QToolButton:checked {
    background: @AccentFill@;
    color: @OnAccent@;
}
#mainToolBar QToolButton:disabled {
    background: transparent;
    color: @TextDisabled@;
}
#mainToolBar::separator {
    background: @BorderStrong@;
    width: 1px;
    height: 14px;
    margin: 0 6px;
}

/* ===== 工具栏②（串口参数行，26px，原版无标签） ===== */
#configBar {
    background-color: @BgChrome@;
    border-bottom: 1px solid @BorderBand@;
}
/* 图标行与参数行之间的实体分隔条：两行内容性质不同（图标 vs 输入框），
   仅靠 1px 边框在 1.2:1 对比下读不出来，这里用 1px 实心控件 + 更深的描边色 */
QFrame#rowSep {
    background-color: @BorderStrong@;
    border: none;
    min-height: 1px;
    max-height: 1px;
}
#configBar QFrame#vSep {
    background: @BorderStrong@;
    min-width: 1px;
    max-width: 1px;
    margin: 5px 4px;
}
QToolButton#refreshPorts {
    background: transparent;
    border: none;
    border-radius: 4px;
    padding: 0;
}
QToolButton#refreshPorts:hover {
    background: @BgFieldHover@;
}
QToolButton#refreshPorts:pressed {
    background: @BgFieldPressed@;
}
#configBar QComboBox {
    background-color: @BgField@;
    border: 1px solid @BorderInput@;
    border-radius: 6px;
    padding: 2px 16px 2px 8px;
    min-height: 22px;
    font-size: 13px;
}
#configBar QComboBox::drop-down {
    width: 16px;
}
#configBar QComboBox:hover {
    background-color: @BgFieldHover@;
}
#configBar QComboBox:focus, #configBar QComboBox:on {
    border-color: @Accent@;
}
#configBar QComboBox:disabled {
    background-color: @BgFieldDisabled@;
    color: @TextDisabled@;
    border-color: @BorderHairline@;
}
QToolButton#advancePlaceholder {
    background: transparent;
    border: none;
    border-radius: 0;
    padding: 0;
}
QToolButton#advancePlaceholder:disabled {
    border-color: @BorderHairline@;
}

/* ===== 下拉框（对话框内） ===== */
QComboBox {
    background-color: @BgField@;
    border: 1px solid @BorderInput@;
    border-radius: 8px;
    padding: 6px 28px 6px 10px;
    min-height: 20px;
    color: @TextPrimary@;
}
QComboBox:hover {
    background-color: @BgFieldHover@;
}
QComboBox:focus, QComboBox:on {
    border-color: @Accent@;
}
QComboBox:disabled {
    background-color: @BgFieldDisabled@;
    color: @TextSecondary@;
    border-color: @BorderHairline@;
}
QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 24px;
    border: none;
    background: transparent;
}
QComboBox::down-arrow {
    width: 10px;
    height: 6px;
}
QComboBox QAbstractItemView {
    background-color: @BgMenu@;
    border: 1px solid @BgMenuBorder@;
    border-radius: 10px;
    padding: 4px;
    outline: none;
    color: @TextPrimary@;
    selection-background-color: @AccentFill@;
    selection-color: @OnAccent@;
}
QComboBox QAbstractItemView::item {
    min-height: 24px;
    padding: 4px 8px;
    border-radius: 6px;
}

/* ===== 输入框 ===== */
QLineEdit, QSpinBox, QDoubleSpinBox {
    background-color: @BgField@;
    border: 1px solid @BorderInput@;
    border-radius: 8px;
    padding: 6px 10px;
    min-height: 20px;
    color: @TextPrimary@;
}
QLineEdit:focus, QSpinBox:focus, QDoubleSpinBox:focus {
    border-color: @Accent@;
}
QLineEdit:disabled, QSpinBox:disabled {
    background-color: @BgFieldDisabled@;
    color: @TextDisabled@;
    border-color: @BorderHairline@;
}
QSpinBox {
    padding-right: 24px;
}
QSpinBox::up-button, QSpinBox::down-button {
    subcontrol-origin: border;
    width: 22px;
    background: transparent;
    border: none;
}
QSpinBox::up-button {
    subcontrol-position: top right;
}
QSpinBox::down-button {
    subcontrol-position: bottom right;
}
QSpinBox::up-button:hover, QSpinBox::down-button:hover {
    background: @OverlayHover@;
}
QSpinBox::up-arrow {
    width: 8px;
    height: 5px;
}
QSpinBox::down-arrow {
    width: 8px;
    height: 5px;
}

/* ===== 按钮 ===== */
QPushButton {
    background-color: @BgField@;
    border: 1px solid @BorderInput@;
    border-radius: 8px;
    padding: 6px 14px;
    min-height: 22px;
    color: @TextPrimary@;
}
QPushButton:hover {
    background-color: @BgFieldHover@;
}
QPushButton:pressed {
    background-color: @BgFieldPressed@;
}
QPushButton:disabled {
    background-color: @BgFieldDisabled@;
    color: @TextDisabled@;
    border-color: @BorderHairline@;
}
QPushButton:default, QPushButton#primaryButton {
    background-color: @AccentFill@;
    color: @OnAccent@;
    border-color: @AccentFill@;
    font-weight: 600;
    min-height: 24px;
}
QPushButton:default:hover, QPushButton#primaryButton:hover {
    background-color: @AccentFillHover@;
    border-color: @AccentFillHover@;
}
QPushButton:disabled#primaryButton {
    background-color: @BgFieldDisabled@;
    color: @TextDisabled@;
    border-color: @BorderHairline@;
}
QPushButton#dialogButton {
    background-color: @BgField@;
    color: @TextPrimary@;
    border: 1px solid @BorderInput@;
    border-radius: 8px;
    padding: 7px 20px;
}
QPushButton#dialogButton:hover {
    background-color: @BgFieldHover@;
}
QPushButton#dialogButton:pressed {
    background-color: @BgFieldPressed@;
}
QLabel#dlgTitle {
    color: @TextPrimary@;
    font-size: 15px;
    font-weight: 600;
}
QLabel#dlgBody {
    color: @TextSecondary@;
    font-size: 13px;
}

)QSS"
R"QSS(
/* ===== 文本区 ===== */
#centralRoot {
    background-color: @BgWindow@;
}
#sendPaneWrap {
    background-color: @BgPanel@;
}
QPlainTextEdit#logView {
    background-color: @BgLog@;
    border: none;
    padding: 8px 12px;
    border-bottom-left-radius: 8px;
    border-bottom-right-radius: 8px;
}
QPlainTextEdit#sendPane {
    background-color: @BgPanel@;
    border: none;
    padding: 8px 12px;
    border-bottom-right-radius: 8px;
}

/* ===== 发报窗标题条（24px） ===== */
#paneCaption {
    background-color: @BgChrome@;
    border: none;
}
QLabel#paneTitle {
    color: @TextSecondary@;
    font-size: 13px;
    font-weight: 600;
}
QLabel#paneMetrics {
    color: @TextTertiary@;
    font-size: 12px;
    font-family: "Cascadia Mono", "Consolas";
}
QToolButton#paneButton {
    background: transparent;
    border: none;
    border-radius: 4px;
    padding: 0;
    width: 22px;
    height: 22px;
}
QToolButton#paneButton:hover {
    background: @OverlayHover@;
}

/* ===== 状态栏（22px） ===== */
QStatusBar {
    background-color: @BgChrome@;
    border-top: 1px solid @BorderBand@;
    min-height: 26px;
    padding-right: 12px;
}
QStatusBar::item {
    border: none;
}
QLabel#statusText {
    color: @TextSecondary@;
    font-size: 12px;
    font-weight: 600;
    padding-left: 8px;
}
QLabel#statusText[state="open"] {
    color: @StateOk@;
}
QLabel#statusText[state="paused"] {
    color: @StateWarn@;
}
QLabel#statusText[state="error"] {
    color: @StateError@;
}
QLabel#countCell {
    color: @TextSecondary@;
    font-size: 12px;
    padding: 0 8px;
}
QLabel#lockCell {
    color: @TextTertiary@;
    font-size: 12px;
    min-width: 36px;
    max-width: 36px;
    margin: 0 4px;
    padding: 0;
}
QLabel#lockCell[on="true"] {
    color: @TextPrimary@;
    font-weight: 600;
}
QLabel#aiChip {
    color: @Accent@;
    font-size: 11px;
    font-weight: 600;
    padding: 0 8px;
}

/* ===== 分隔条 ===== */
QSplitter::handle:vertical {
    background-color: @BgWindow@;
    height: 4px;
    border: none;
}
QSplitter::handle:vertical:hover {
    background-color: @BorderStrong@;
}
QSplitter::handle:horizontal {
    background-color: @BgWindow@;
    width: 4px;
}

/* ===== 滚动条 ===== */
QScrollBar:vertical {
    background: transparent;
    width: 11px;
    margin: 2px 2px 2px 0;
}
QScrollBar::handle:vertical {
    background: @BorderInput@;
    border-radius: 4px;
    min-height: 30px;
}
QScrollBar::handle:vertical:hover {
    background: @TextTertiary@;
}
QScrollBar:horizontal {
    background: transparent;
    height: 11px;
    margin: 0 2px 2px 2px;
}
QScrollBar::handle:horizontal {
    background: @BorderInput@;
    border-radius: 4px;
    min-width: 30px;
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
    border: 1px solid @BorderHairline@;
    border-radius: 8px;
    margin-top: 14px;
    padding: 14px 12px 12px 12px;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 10px;
    padding: 0 4px;
    color: @TextSecondary@;
    font-size: 12px;
    font-weight: 600;
}
QCheckBox, QRadioButton {
    color: @TextPrimary@;
    spacing: 8px;
}
QCheckBox:disabled, QRadioButton:disabled {
    color: @TextDisabled@;
}
QTableWidget {
    background-color: @BgPanel@;
    alternate-background-color: @BgField@;
    border: 1px solid @BorderHairline@;
    border-radius: 8px;
    gridline-color: transparent;
    outline: none;
}
QTableWidget::item {
    padding: 4px 8px;
    border: none;
}
QTableWidget::item:selected {
    background-color: @AccentFill@;
    color: @OnAccent@;
}
QHeaderView::section {
    background-color: @BgChrome@;
    color: @TextSecondary@;
    border: none;
    border-bottom: 1px solid @BorderHairline@;
    padding: 5px 8px;
    font-size: 12px;
    font-weight: 600;
}
QTableCornerButton::section {
    background-color: @BgChrome@;
    border: none;
}

/* ===== Apple 风操作栏与卡片 ===== */
#actionBar {
    background-color: @BgChrome@;
    border: none;
    border-bottom: 1px solid @BorderHairline@;
}
QToolButton#railButton {
    background: transparent;
    border: none;
    border-radius: 10px;
    padding: 0;
    margin: 0;
}
QToolButton#railButton:hover {
    background: @OverlayHover@;
}
QToolButton#railButton:pressed {
    background: @OverlayPressed@;
}
QToolButton#railButton:checked {
    background: @OverlayPressed@;
}
QToolButton#railButton:disabled {
    background: transparent;
}
#railSeparator {
    background-color: @BorderHairline@;
    border: none;
    min-width: 1px;
    max-width: 1px;
    min-height: 20px;
    max-height: 20px;
    margin: 0 6px;
}

#connectionBar {
    background-color: @BgWindow@;
    border: none;
    border-bottom: 1px solid @BorderHairline@;
}
#inlineFieldLabel {
    color: @TextSecondary@;
    font-size: 11px;
    font-weight: 500;
}
#connectionBar QComboBox {
    min-height: 16px;
    padding: 1px 17px 1px 6px;
    border-radius: 6px;
    font-size: 13px;
}
#connectionBar QComboBox::drop-down {
    width: 16px;
}
QToolButton#refreshPorts {
    background: transparent;
    border: none;
    border-radius: 8px;
    padding: 0;
}
QToolButton#refreshPorts:hover {
    background: @BgFieldHover@;
}
QToolButton#refreshPorts:pressed {
    background: @BgFieldPressed@;
}
QPushButton#openPortButton {
    background-color: @AccentFill@;
    color: @OnAccent@;
    border: 1px solid @AccentFill@;
    border-radius: 8px;
    min-height: 30px;
    padding: 4px 14px;
    font-size: 12px;
    font-weight: 600;
}
QPushButton#openPortButton:hover {
    background-color: @AccentFillHover@;
    border-color: @AccentFillHover@;
}
QPushButton#openPortButton:pressed {
    background-color: @AccentFillPressed@;
    border-color: @AccentFillPressed@;
}
QPushButton#openPortButton:disabled {
    background-color: @BgFieldDisabled@;
    color: @TextDisabled@;
    border-color: @BorderHairline@;
}

#logCard, #sendCard {
    background-color: @BgPanel@;
    border: 1px solid @BorderHairline@;
    border-radius: 8px;
}
#cardHeader {
    background-color: transparent;
    border: none;
    border-bottom: 1px solid @BorderHairline@;
}
#logTitle, #paneTitle {
    color: @TextPrimary@;
    font-size: 13px;
    font-weight: 600;
}
#logMeta, #paneMetrics {
    color: @TextTertiary@;
    font-size: 11px;
    font-family: "Cascadia Mono", "Consolas";
}
#legendSend {
    color: @LogSend@;
    font-size: 11px;
    font-weight: 600;
}
#legendRecv {
    color: @LogRecv@;
    font-size: 11px;
    font-weight: 600;
}
QLabel#sendUtilityLabel {
    color: @TextTertiary@;
    font-size: 11px;
}
QComboBox#sendUtilityCombo {
    min-height: 18px;
    padding: 3px 20px 3px 7px;
    border-radius: 6px;
    font-size: 11px;
}
QComboBox#sendUtilityCombo::drop-down {
    width: 18px;
}
QSpinBox#sendUtilitySpin {
    min-height: 18px;
    padding: 3px 4px 3px 7px;
    border-radius: 6px;
    font-size: 11px;
}
QToolButton#sendUtilityButton {
    background: transparent;
    border: 1px solid @BorderHairline@;
    border-radius: 6px;
    padding: 3px 8px;
    min-height: 20px;
    color: @TextSecondary@;
    font-size: 11px;
}
QToolButton#sendUtilityButton:hover {
    background: @BgFieldHover@;
    color: @TextPrimary@;
}
QToolButton#sendUtilityButton:pressed {
    background: @BgFieldPressed@;
}
QToolButton#sendChecksumButton {
    background: transparent;
    border: 1px solid @BorderHairline@;
    border-radius: 6px;
    padding: 3px 22px 3px 8px;
    min-height: 20px;
    color: @TextSecondary@;
    font-size: 11px;
}
QToolButton#sendChecksumButton:hover {
    background: @BgFieldHover@;
    color: @TextPrimary@;
}
QToolButton#sendChecksumButton:pressed {
    background: @BgFieldPressed@;
}
QToolButton#sendChecksumButton::menu-indicator {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    right: 7px;
    width: 8px;
    height: 8px;
}
QToolButton#paneButton {
    width: 28px;
    height: 28px;
    border-radius: 8px;
}

QStatusBar {
    background-color: @BgWindow@;
    border-top: 1px solid @BorderHairline@;
    min-height: 26px;
    padding-right: 12px;
}
QLabel#statusText, QLabel#countCell, QLabel#lockCell {
    font-size: 11px;
}
QLabel#statusDot {
    min-width: 6px;
    max-width: 6px;
    min-height: 6px;
    max-height: 6px;
    border-radius: 3px;
    background-color: @TextDisabled@;
    margin: 0 6px 0 10px;
}
QLabel#statusDot[state="open"] {
    background-color: @StateOk@;
}
QLabel#statusDot[state="paused"] {
    background-color: @StateWarn@;
}
QLabel#statusDot[state="error"] {
    background-color: @StateError@;
}

QSplitter::handle:vertical {
    background-color: @BgWindow@;
    height: 8px;
    border: none;
}
QSplitter::handle:vertical:hover {
    background-color: @OverlayHover@;
}
QScrollBar:vertical {
    width: 10px;
}
QScrollBar:horizontal {
    height: 10px;
}
QScrollBar::handle:vertical, QScrollBar::handle:horizontal {
    border-radius: 5px;
}
QGroupBox {
    border-radius: 10px;
}
QTableWidget {
    border-radius: 10px;
}
)QSS";

} // namespace

// ---------------------------------------------------------------------------

ThemeManager& ThemeManager::instance()
{
    static ThemeManager manager;
    return manager;
}

ThemeManager::ThemeManager()
    : QObject(nullptr)
{
    buildTokens();
}

void ThemeManager::buildTokens()
{
    for (int i = 0; i < ColorIdCount; ++i) {
        m_tokens[0][i] = Qt::black;
        m_tokens[1][i] = Qt::black;
    }

    // ---- Light ----
    // 冷调苹果灰：大面积保持低眩光，卡片只比背景亮一档，避免纯白刺眼。
    QColor* l = m_tokens[0];
    l[BgWindow] = QColor(0xe9, 0xeb, 0xef);
    l[BgChrome] = QColor(0xe6, 0xe8, 0xec);
    l[BgPanel] = QColor(0xf3, 0xf4, 0xf6);
    l[BgLog] = QColor(0xf1, 0xf2, 0xf5);
    l[BgField] = QColor(0xf8, 0xf9, 0xfb);
    l[BgFieldHover] = QColor(0xee, 0xf0, 0xf3);
    l[BgFieldPressed] = QColor(0xe5, 0xe7, 0xeb);
    l[BgFieldDisabled] = QColor(0xeb, 0xed, 0xf0);
    l[BgMenu] = QColor(0xfa, 0xfa, 0xfc);
    l[BgMenuBorder] = QColor(0xd3, 0xd5, 0xda);
    l[BorderHairline] = QColor(0xd6, 0xd8, 0xdd);
    l[BorderStrong] = QColor(0xb9, 0xbc, 0xc3);
    l[BorderInput] = QColor(0xb7, 0xba, 0xc1);
    l[BorderBand] = QColor(0xdd, 0xe0, 0xe4);
    l[BorderBandSoft] = QColor(0xe4, 0xe6, 0xea);
    l[TextPrimary] = QColor(0x1d, 0x1d, 0x1f);
    l[TextSecondary] = QColor(0x5c, 0x5e, 0x64);
    l[TextTertiary] = QColor(0x69, 0x6b, 0x72);
    l[TextDisabled] = QColor(0xa9, 0xab, 0xb1);
    l[GlyphFillHover] = QColor(0xe1, 0xe3, 0xe7);
    l[GlyphFillPressed] = QColor(0xd7, 0xda, 0xde);
    l[DangerFill] = QColor(0xd7, 0x00, 0x15);
    l[DangerFillPressed] = QColor(0xb0, 0x00, 0x12);
    l[Accent] = QColor(0x00, 0x7a, 0xff);
    l[AccentFill] = QColor(0x00, 0x66, 0xd6);
    l[AccentFillHover] = QColor(0x00, 0x57, 0xb8);
    l[AccentFillPressed] = QColor(0x00, 0x4a, 0x9e);
    l[OnAccent] = QColor(0xff, 0xff, 0xff);
    l[LogTime] = QColor(0x8a, 0x8c, 0x92);
    l[LogPort] = QColor(0x8a, 0x5a, 0x00);
    l[LogRecv] = QColor(0x00, 0x66, 0xcc);
    l[LogSend] = QColor(0xb5, 0x47, 0x08);
    l[LogNotice] = QColor(0x1f, 0x7a, 0x3a);
    l[StateOk] = QColor(0x1f, 0x7a, 0x3a);
    l[StateWarn] = QColor(0x8a, 0x5a, 0x00);
    l[StateError] = QColor(0xc6, 0x28, 0x28);
    l[OverlayHover] = QColor(0, 0, 0, 0x0a);
    l[OverlayPressed] = QColor(0, 0, 0, 0x14);

    // ---- Dark ----
    // 苹果系统深色：非纯黑，层次靠表面明度而不是重描边。
    QColor* d = m_tokens[1];
    d[BgWindow] = QColor(0x11, 0x11, 0x13);
    d[BgChrome] = QColor(0x1c, 0x1c, 0x1e);
    d[BgPanel] = QColor(0x24, 0x24, 0x26);
    d[BgLog] = QColor(0x1a, 0x1a, 0x1c);
    d[BgField] = QColor(0x2c, 0x2c, 0x2e);
    d[BgFieldHover] = QColor(0x33, 0x33, 0x36);
    d[BgFieldPressed] = QColor(0x3a, 0x3a, 0x3d);
    d[BgFieldDisabled] = QColor(0x23, 0x23, 0x25);
    d[BgMenu] = QColor(0x2a, 0x2a, 0x2c);
    d[BgMenuBorder] = QColor(0x3a, 0x3a, 0x3c);
    d[BorderHairline] = QColor(0x3a, 0x3a, 0x3c);
    d[BorderStrong] = QColor(0x48, 0x48, 0x4a);
    d[BorderInput] = QColor(0x54, 0x54, 0x56);
    d[BorderBand] = QColor(0x2a, 0x2a, 0x2c);
    d[BorderBandSoft] = QColor(0x30, 0x30, 0x32);
    d[TextPrimary] = QColor(0xf5, 0xf5, 0xf7);
    d[TextSecondary] = QColor(0xc7, 0xc7, 0xcc);
    d[TextTertiary] = QColor(0x98, 0x98, 0x9d);
    d[TextDisabled] = QColor(0x63, 0x63, 0x66);
    d[GlyphFillHover] = QColor(0x3a, 0x3a, 0x3c);
    d[GlyphFillPressed] = QColor(0x48, 0x48, 0x4a);
    d[DangerFill] = QColor(0xff, 0x45, 0x3a);
    d[DangerFillPressed] = QColor(0xd7, 0x00, 0x15);
    d[Accent] = QColor(0x0a, 0x84, 0xff);
    d[AccentFill] = QColor(0x0a, 0x6c, 0xd6);
    d[AccentFillHover] = QColor(0x0d, 0x74, 0xe0);
    d[AccentFillPressed] = QColor(0x0a, 0x5a, 0xb5);
    d[OnAccent] = QColor(0xff, 0xff, 0xff);
    d[LogTime] = QColor(0x98, 0x98, 0x9d);
    d[LogPort] = QColor(0xff, 0xd6, 0x0a);
    d[LogRecv] = QColor(0x64, 0xb5, 0xff);
    d[LogSend] = QColor(0xff, 0xb8, 0x6b);
    d[LogNotice] = QColor(0x7c, 0xd0, 0x8a);
    d[StateOk] = QColor(0x32, 0xd7, 0x4b);
    d[StateWarn] = QColor(0xff, 0xd6, 0x0a);
    d[StateError] = QColor(0xff, 0x45, 0x3a);
    d[OverlayHover] = QColor(255, 255, 255, 0x1a);
    d[OverlayPressed] = QColor(255, 255, 255, 0x2a);
}

Variant ThemeManager::variant() const
{
    switch (m_mode) {
    case Mode::Light:
        return Variant::Light;
    case Mode::Dark:
        return Variant::Dark;
    case Mode::Auto:
    default:
        break;
    }
    // Auto：读系统。风格提示在极早期可能尚未就绪，做空保护。
    if (QGuiApplication::instance() == nullptr)
        return Variant::Dark;
    const QStyleHints* hints = QGuiApplication::styleHints();
    if (hints == nullptr)
        return Variant::Dark;
    const Qt::ColorScheme scheme = hints->colorScheme();
    if (scheme == Qt::ColorScheme::Light)
        return Variant::Light;
    // Unknown（平台不支持）时沿用深色，保持与历史观感一致
    return Variant::Dark;
}

QColor ThemeManager::color(ColorId id) const
{
    const int idx = (variant() == Variant::Dark) ? 1 : 0;
    return m_tokens[idx][id];
}

QString ThemeManager::styleSheet() const
{
    QString sheet = QString::fromLatin1(kStyleTemplate);
    for (const TokenDef& token : kTokens) {
        const QColor c = color(token.id);
        const QString hex = (c.alpha() < 255) ? c.name(QColor::HexArgb) : c.name(QColor::HexRgb);
        sheet.replace(QLatin1Char('@') + QLatin1String(token.name) + QLatin1Char('@'), hex);
    }
    if (m_uiScale != 100) {
        static const QRegularExpression pxRe(QStringLiteral("\\b(\\d+)px\\b"));
        QString scaledSheet;
        scaledSheet.reserve(sheet.size() + 256);
        int last = 0;
        auto it = pxRe.globalMatch(sheet);
        while (it.hasNext()) {
            const QRegularExpressionMatch match = it.next();
            scaledSheet += sheet.mid(last, match.capturedStart() - last);
            const int px = match.captured(1).toInt();
            scaledSheet += QStringLiteral("%1px").arg(px == 0 ? 0 : qMax(1, scaled(px)));
            last = match.capturedEnd();
        }
        scaledSheet += sheet.mid(last);
        sheet = scaledSheet;
    }
    return sheet;
}

QPalette ThemeManager::palette() const
{
    QPalette pal;
    pal.setColor(QPalette::Window, color(BgWindow));
    pal.setColor(QPalette::WindowText, color(TextPrimary));
    pal.setColor(QPalette::Base, color(BgLog));
    pal.setColor(QPalette::AlternateBase, color(BgField));
    pal.setColor(QPalette::Text, color(TextPrimary));
    pal.setColor(QPalette::Button, color(BgField));
    pal.setColor(QPalette::ButtonText, color(TextPrimary));
    pal.setColor(QPalette::BrightText, Qt::white);
    pal.setColor(QPalette::Highlight, color(AccentFill));
    pal.setColor(QPalette::HighlightedText, color(OnAccent));
    pal.setColor(QPalette::ToolTipBase, color(BgMenu));
    pal.setColor(QPalette::ToolTipText, color(TextPrimary));
    pal.setColor(QPalette::PlaceholderText, color(TextTertiary));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, color(TextDisabled));
    pal.setColor(QPalette::Disabled, QPalette::Text, color(TextDisabled));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, color(TextDisabled));
    pal.setColor(QPalette::Disabled, QPalette::Highlight, color(BgFieldDisabled));
    return pal;
}

int ThemeManager::scaled(int px) const
{
    return qRound(px * m_uiScale / 100.0);
}

qreal ThemeManager::scaled(qreal px) const
{
    return px * m_uiScale / 100.0;
}

void ThemeManager::setUiScale(int percent, bool persist)
{
    percent = qBound(90, percent, 120);
    if (m_uiScale == percent)
        return;
    m_uiScale = percent;
    if (persist) {
        settings::setInt(QStringLiteral("Settings/UiScale"), percent);
        settings::sync();
    }
    apply();
}

void ThemeManager::setMode(Mode mode, bool persist)
{
    if (m_mode == mode)
        return;
    m_mode = mode;
    if (persist) {
        QString value = QStringLiteral("auto");
        if (mode == Mode::Light)
            value = QStringLiteral("light");
        else if (mode == Mode::Dark)
            value = QStringLiteral("dark");
        settings::setStr(QStringLiteral("Settings/Theme"), value);
        settings::sync();
    }
    if (m_debounce != nullptr)
        m_debounce->start(0);
}

void ThemeManager::onSystemColorSchemeChanged(Qt::ColorScheme scheme)
{
    Q_UNUSED(scheme);
    if (m_mode != Mode::Auto)
        return;
    // 系统切换会连发多条通知，合并成一次应用
    if (m_debounce != nullptr)
        m_debounce->start(0);
}

void ThemeManager::onDebounceTimeout()
{
    applyNow();
}

void ThemeManager::applyNow()
{
    apply();
}

void ThemeManager::install(QApplication* app)
{
    Q_ASSERT(app != nullptr);
    ThemeManager& self = instance();
    self.m_app = app;

    self.m_uiFont = QFont();
    self.m_uiFont.setFamilies({QStringLiteral("Segoe UI Variable Text"),
                               QStringLiteral("Microsoft YaHei UI"),
                               QStringLiteral("Segoe UI")});
    self.m_uiFont.setPixelSize(13);
    self.m_uiFont.setStyleHint(QFont::SansSerif);
    self.m_monoFont = QFont();
    self.m_monoFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
    self.m_monoFont.setPixelSize(13);
    self.m_monoFont.setStyleHint(QFont::Monospace);
    self.m_monoFont.setFixedPitch(true);
    app->setFont(self.m_uiFont);

    self.m_debounce = new QTimer(&self);
    self.m_debounce->setSingleShot(true);
    self.m_debounce->setInterval(0);
    QObject::connect(self.m_debounce, &QTimer::timeout, &self,
                     &ThemeManager::onDebounceTimeout);

    QObject::connect(QGuiApplication::styleHints(), &QStyleHints::colorSchemeChanged, &self,
                     &ThemeManager::onSystemColorSchemeChanged);

    self.apply();
    windowchrome::installGlobalChrome(*app);
}

void ThemeManager::apply()
{
    if (m_app == nullptr)
        return;

    qInfo("theme: apply start");
    const bool dark = (variant() == Variant::Dark);

    // 0) 字体：Latin 走 Segoe UI Variable，CJK 回退微软雅黑 UI。
    //    全部用整数像素尺寸，避免 9.5pt/10.5pt 这类分数尺寸产生半像素模糊。
    const QFont::StyleStrategy strategy =
        dark ? QFont::NoSubpixelAntialias : QFont::PreferAntialias;

    QFont uiFont;
    uiFont.setFamilies({QStringLiteral("Segoe UI Variable Text"),
                        QStringLiteral("Microsoft YaHei UI"),
                        QStringLiteral("Segoe UI")});
    uiFont.setPixelSize(qMax(11, scaled(13)));
    uiFont.setStyleHint(QFont::SansSerif);
    uiFont.setStyleStrategy(strategy);

    QFont monoFont;
    monoFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
    monoFont.setPixelSize(qMax(11, scaled(13)));
    monoFont.setStyleHint(QFont::Monospace);
    monoFont.setFixedPitch(true);
    monoFont.setStyleStrategy(strategy);

    m_uiFont = uiFont;
    m_monoFont = monoFont;
    m_app->setFont(uiFont);

    // 1) 让 Qt 自身（原生滚动条、原生弹窗）跟随
    QStyleHints* hints = QGuiApplication::styleHints();
    if (hints != nullptr) {
        switch (m_mode) {
        case Mode::Dark:
            hints->setColorScheme(Qt::ColorScheme::Dark);
            break;
        case Mode::Light:
            hints->setColorScheme(Qt::ColorScheme::Light);
            break;
        case Mode::Auto:
        default:
            hints->setColorScheme(Qt::ColorScheme::Unknown);
            break;
        }
    }

    // 2) 生成主题相关的箭头图片（文件名带主题后缀）
    const QString sheet = styleSheet();

    // 3) 先调色板再样式表：QSS 只覆盖显式项，顺序反了会闪一帧亮色
    m_app->setPalette(palette());
    qInfo("theme: palette set");
    m_app->setStyleSheet(sheet);
    qInfo("theme: stylesheet set");

    // 4) 顶层窗口的 DWM 标题栏与圆角
    const QWidgetList tops = QApplication::topLevelWidgets();
    for (QWidget* widget : tops) {
        if (widget != nullptr && widget->isWindow())
            windowchrome::apply(widget, dark);
    }

    emit changed();
    qInfo("theme: apply done");
}

} // namespace theme
} // namespace scc
