#include "Theme.h"

#include "core/Settings.h"
#include "ui/UiAssets.h"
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
    font-family: "Microsoft YaHei UI";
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
    padding: 5px 9px;
    font-size: 12px;
}

/* ===== 自绘标题栏（32px） ===== */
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
    font-size: 13px;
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
    border-radius: 8px;
    padding: 5px;
}
QMenu::item {
    background: transparent;
    color: @TextPrimary@;
    padding: 6px 30px 6px 14px;
    border-radius: 6px;
    font-size: 13px;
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
    border-radius: 6px;
    padding: 5px 24px 5px 10px;
    min-height: 22px;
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
    color: @TextDisabled@;
    border-color: @BorderHairline@;
}
QComboBox::drop-down {
    subcontrol-origin: padding;
    subcontrol-position: center right;
    width: 22px;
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
    background-color: @BgMenu@;
    border: 1px solid @BgMenuBorder@;
    border-radius: 8px;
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
    border-radius: 6px;
    padding: 5px 10px;
    min-height: 22px;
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
    width: 20px;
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
    background-color: @OverlayHover@;
    border: 1px solid transparent;
    border-radius: 6px;
    padding: 6px 16px;
    min-height: 24px;
    color: @TextPrimary@;
}
QPushButton:hover {
    background-color: @OverlayPressed@;
}
QPushButton:pressed {
    background-color: @OverlayPressed@;
}
QPushButton:disabled {
    background-color: transparent;
    color: @TextDisabled@;
}
QPushButton:default, QPushButton#primaryButton {
    background-color: @AccentFill@;
    color: @OnAccent@;
    border-color: @AccentFill@;
    font-weight: 600;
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
    border-radius: 6px;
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
    font-size: 14px;
    font-weight: 600;
}
QLabel#dlgBody {
    color: @TextSecondary@;
    font-size: 13px;
}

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
    padding: 4px 8px;
}
QPlainTextEdit#sendPane {
    background-color: @BgPanel@;
    border: none;
    padding: 4px 8px;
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
    // 层次化浅色：窗底/面板/字段逐级提亮，蓝强调只在焦点与选中态出现。
    QColor* l = m_tokens[0];
    l[BgWindow] = QColor(0xf5, 0xf6, 0xf8);
    l[BgChrome] = QColor(0xee, 0xf0, 0xf3);
    l[BgPanel] = QColor(0xfb, 0xfc, 0xfd);
    l[BgLog] = QColor(0xfa, 0xfb, 0xfc);
    l[BgField] = QColor(0xff, 0xff, 0xff);
    l[BgFieldHover] = QColor(0xf3, 0xf5, 0xf8);
    l[BgFieldPressed] = QColor(0xe9, 0xed, 0xf2);
    l[BgFieldDisabled] = QColor(0xf0, 0xf2, 0xf5);
    l[BgMenu] = QColor(0xfd, 0xfe, 0xfe);
    l[BgMenuBorder] = QColor(0xd3, 0xd7, 0xdd);
    l[BorderHairline] = QColor(0xd5, 0xd9, 0xdf);
    l[BorderStrong] = QColor(0xb9, 0xbe, 0xc7);
    l[BorderInput] = QColor(0xb4, 0xba, 0xc3);
    l[BorderBand] = QColor(0xd8, 0xdc, 0xe2);
    l[BorderBandSoft] = QColor(0xe3, 0xe6, 0xea);
    l[TextPrimary] = QColor(0x17, 0x18, 0x1a);
    l[TextSecondary] = QColor(0x3c, 0x3f, 0x46);
    l[TextTertiary] = QColor(0x6b, 0x6f, 0x78);
    l[TextDisabled] = QColor(0xa2, 0xa6, 0xae);
    l[GlyphFillHover] = QColor(0xdf, 0xe3, 0xe9);
    l[GlyphFillPressed] = QColor(0xd3, 0xd8, 0xe0);
    l[DangerFill] = QColor(0xc4, 0x2b, 0x1c);
    l[DangerFillPressed] = QColor(0xa3, 0x20, 0x15);
    l[Accent] = QColor(0x0a, 0x66, 0xd6);
    l[AccentFill] = QColor(0x0a, 0x66, 0xd6);
    l[AccentFillHover] = QColor(0x09, 0x53, 0xb3);
    l[AccentFillPressed] = QColor(0x08, 0x49, 0x99);
    l[OnAccent] = QColor(0xff, 0xff, 0xff);
    l[LogTime] = QColor(0x6e, 0x70, 0x75);
    l[LogPort] = QColor(0x9a, 0x67, 0x00);
    l[LogRecv] = QColor(0x0b, 0x62, 0xc4);
    l[LogSend] = QColor(0xc1, 0x35, 0x1b);
    l[LogNotice] = QColor(0x1e, 0x7f, 0x3c);
    l[StateOk] = QColor(0x1e, 0x7f, 0x3c);
    l[StateWarn] = QColor(0x9a, 0x67, 0x00);
    l[StateError] = QColor(0xc6, 0x28, 0x28);
    l[OverlayHover] = QColor(0, 0, 0, 0x10);
    l[OverlayPressed] = QColor(0, 0, 0, 0x1e);

    // ---- Dark ----
    QColor* d = m_tokens[1];
    d[BgWindow] = QColor(0x0a, 0x0a, 0x0c);
    d[BgChrome] = QColor(0x26, 0x26, 0x2a);
    d[BgPanel] = QColor(0x16, 0x16, 0x1a);
    d[BgLog] = QColor(0x12, 0x12, 0x14);
    d[BgField] = QColor(0x2b, 0x2b, 0x31);
    d[BgFieldHover] = QColor(0x33, 0x33, 0x3a);
    d[BgFieldPressed] = QColor(0x3a, 0x3a, 0x41);
    d[BgFieldDisabled] = QColor(0x24, 0x24, 0x29);
    d[BgMenu] = QColor(0x26, 0x26, 0x2b);
    d[BgMenuBorder] = QColor(0x3d, 0x3d, 0x44);
    d[BorderHairline] = QColor(0x48, 0x48, 0x4f);
    d[BorderStrong] = QColor(0x4d, 0x4d, 0x55);
    d[BorderInput] = QColor(0x5a, 0x5a, 0x64);
    d[BorderBand] = QColor(0x26, 0x26, 0x2a);
    d[BorderBandSoft] = QColor(0x2c, 0x2c, 0x31);
    d[TextPrimary] = QColor(0xf2, 0xf2, 0xf5);
    d[TextSecondary] = QColor(0xc8, 0xc8, 0xd0);
    d[TextTertiary] = QColor(0x9e, 0x9e, 0xa8);
    d[TextDisabled] = QColor(0x5c, 0x5c, 0x63);
    d[GlyphFillHover] = QColor(0x3a, 0x3a, 0x42);
    d[GlyphFillPressed] = QColor(0x47, 0x47, 0x4f);
    d[DangerFill] = QColor(0xc4, 0x2b, 0x1c);
    d[DangerFillPressed] = QColor(0xa3, 0x20, 0x15);
    d[Accent] = QColor(0x0a, 0x84, 0xff);
    d[AccentFill] = QColor(0x0a, 0x6c, 0xd6);
    d[AccentFillHover] = QColor(0x0d, 0x74, 0xe0);
    d[AccentFillPressed] = QColor(0x0a, 0x5a, 0xb5);
    d[OnAccent] = QColor(0xff, 0xff, 0xff);
    d[LogTime] = QColor(0x8e, 0x8e, 0x93);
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

namespace {

} // namespace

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

    self.m_uiFont = QFont(QStringLiteral("Microsoft YaHei UI"), 9.5);
    self.m_monoFont = QFont();
    self.m_monoFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
    self.m_monoFont.setPointSizeF(10.5);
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

    // 0) 字体：Latin 用 Segoe（12px 下 stem 均匀），CJK 逐字回退雅黑 UI；
    //    暗色关闭亚像素抗锯齿，避免 ClearType 彩边把字糊出色晕
    const QFont::StyleStrategy strategy =
        dark ? QFont::NoSubpixelAntialias : QFont::PreferDefault;

    QFont uiFont(QStringLiteral("Microsoft YaHei UI"), 9.5);
    uiFont.setStyleStrategy(strategy);

    QFont monoFont;
    monoFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
    monoFont.setPointSizeF(10.5);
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
    QString sheet = styleSheet();
    sheet.replace(QStringLiteral("@CHEVRON_DOWN_DIM@"), assets::chevronDownDim(dark));
    sheet.replace(QStringLiteral("@CHEVRON_DOWN@"), assets::chevronDown(dark));
    sheet.replace(QStringLiteral("@CHEVRON_UP@"), assets::chevronUp(dark));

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
