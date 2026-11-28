#include "Theme.h"

#include "core/Settings.h"
#include "ui/UiAssets.h"
#include "ui/WindowChrome.h"

#include <QApplication>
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
    font-size: 12px;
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
    border-radius: 6px;
    padding: 4px 8px;
    font-size: 11px;
}

/* ===== 自绘标题栏（32px） ===== */
/* 四条 chrome 同底色，构成"一块工具板"；边界靠明度而非内皮线 */
#titleBar {
    background-color: @BgChrome@;
    border: none;
}
#titleText {
    color: @TextPrimary@;
    font-size: 12px;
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
    padding: 4px 8px;
    border-radius: 4px;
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
    border-radius: 6px;
    padding: 4px;
}
QMenu::item {
    background: transparent;
    color: @TextPrimary@;
    padding: 5px 28px 5px 12px;
    border-radius: 4px;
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
    margin: 4px 6px;
}
QMenu::indicator {
    width: 14px;
    height: 14px;
    left: 6px;
}

/* ===== 工具栏①（图标行，26px） ===== */
#mainToolBar {
    background-color: @BgChrome@;
    border: none;
    padding: 0 8px;
    spacing: 0;
}
#mainToolBar QToolButton {
    background: transparent;
    border: none;
    border-radius: 4px;
    padding: 0;
    margin: 0 1px;
    width: 22px;
    height: 22px;
}
#mainToolBar QToolButton:hover {
    background: @OverlayHover@;
}
#mainToolBar QToolButton:pressed {
    background: @OverlayPressed@;
}
#mainToolBar QToolButton:checked {
    background: @AccentFill@;
}
#mainToolBar QToolButton:disabled {
    background: transparent;
}
#mainToolBar::separator {
    background: @BorderStrong@;
    width: 1px;
    height: 12px;
    margin: 0 6px;
}
#mainToolBar QToolButton {
    background: transparent;
    border: none;
    border-radius: 4px;
    padding: 0;
    margin: 0 1px;
    min-width: 0;
    min-height: 0;
}

/* ===== 工具栏②（串口参数行，26px，原版无标签） ===== */
#configBar {
    background-color: @BgChrome@;
    border-bottom: 1px solid @BorderBand@;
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
    border-radius: 4px;
    padding: 1px 14px 1px 5px;
    min-height: 16px;
    font-size: 12px;
}
#configBar QComboBox::drop-down {
    width: 14px;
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
    border-radius: 4px;
    padding: 3px 22px 3px 8px;
    min-height: 18px;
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
    width: 20px;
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
    border-radius: 6px;
    padding: 3px;
    outline: none;
    color: @TextPrimary@;
    selection-background-color: @AccentFill@;
    selection-color: @OnAccent@;
}
QComboBox QAbstractItemView::item {
    min-height: 20px;
    padding: 2px 6px;
    border-radius: 4px;
}

/* ===== 输入框 ===== */
QLineEdit, QSpinBox, QDoubleSpinBox {
    background-color: @BgField@;
    border: 1px solid @BorderInput@;
    border-radius: 4px;
    padding: 3px 8px;
    min-height: 18px;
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
    padding-right: 22px;
}
QSpinBox::up-button, QSpinBox::down-button {
    subcontrol-origin: border;
    width: 18px;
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
    border-radius: 4px;
    padding: 4px 14px;
    min-height: 18px;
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
    border-radius: 5px;
    padding: 5px 18px;
}
QPushButton#dialogButton:hover {
    background-color: @BgFieldHover@;
}
QPushButton#dialogButton:pressed {
    background-color: @BgFieldPressed@;
}
QLabel#dlgTitle {
    color: @TextPrimary@;
    font-size: 13px;
    font-weight: 600;
}
QLabel#dlgBody {
    color: @TextSecondary@;
    font-size: 12px;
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
    font-size: 12px;
    font-weight: 600;
}
QLabel#paneMetrics {
    color: @TextTertiary@;
    font-size: 11px;
    font-family: "Cascadia Mono", "Consolas";
}
QToolButton#paneButton {
    background: transparent;
    border: none;
    border-radius: 3px;
    padding: 0;
    width: 18px;
    height: 18px;
    color: @TextTertiary@;
    font-size: 13px;
}
QToolButton#paneButton:hover {
    background: @OverlayHover@;
    color: @TextPrimary@;
}

/* ===== 状态栏（22px） ===== */
QStatusBar {
    background-color: @BgChrome@;
    border-top: 1px solid @BorderBand@;
    min-height: 22px;
    max-height: 22px;
    padding-right: 12px;
}
QStatusBar::item {
    border: none;
}
QLabel#statusText {
    color: @TextSecondary@;
    font-size: 11px;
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
    font-size: 11px;
    padding: 0 8px;
}
QLabel#lockCell {
    color: @TextTertiary@;
    font-size: 11px;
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
    border-radius: 6px;
    margin-top: 14px;
    padding: 12px 10px 10px 10px;
}
QGroupBox::title {
    subcontrol-origin: margin;
    left: 10px;
    padding: 0 4px;
    color: @TextSecondary@;
    font-size: 11px;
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
    border-radius: 6px;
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
    font-size: 11px;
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
    // 刻意不用纯白：日志区占全窗一半以上面积，纯白在暗环境下眩光明显。
    // 这里用一组低眩光中性灰，正文对比仍 ≥13:1。
    QColor* l = m_tokens[0];
    l[BgWindow] = QColor(0xd9, 0xdb, 0xe0);
    l[BgChrome] = QColor(0xe6, 0xe9, 0xee);
    l[BgPanel] = QColor(0xf7, 0xf8, 0xfa);
    l[BgLog] = QColor(0xf3, 0xf4, 0xf6);
    l[BgField] = QColor(0xfd, 0xfd, 0xfe);
    l[BgFieldHover] = QColor(0xf2, 0xf3, 0xf5);
    l[BgFieldPressed] = QColor(0xe8, 0xe9, 0xec);
    l[BgFieldDisabled] = QColor(0xef, 0xf0, 0xf2);
    l[BgMenu] = QColor(0xfb, 0xfb, 0xfc);
    l[BgMenuBorder] = QColor(0xc2, 0xc6, 0xcd);
    l[BorderHairline] = QColor(0xc6, 0xc9, 0xcf);
    l[BorderStrong] = QColor(0xb4, 0xb8, 0xc0);
    l[BorderInput] = QColor(0xa9, 0xae, 0xb8);
    l[BorderBand] = QColor(0xcf, 0xd3, 0xda);
    l[BorderBandSoft] = QColor(0xdc, 0xdf, 0xe5);
    l[TextPrimary] = QColor(0x17, 0x17, 0x1a);
    l[TextSecondary] = QColor(0x3f, 0x3f, 0x49);
    l[TextTertiary] = QColor(0x55, 0x55, 0x5f);
    l[TextDisabled] = QColor(0xa8, 0xa8, 0xb0);
    l[GlyphFillHover] = QColor(0xd5, 0xda, 0xe2);
    l[GlyphFillPressed] = QColor(0xc9, 0xcf, 0xd9);
    l[DangerFill] = QColor(0xc4, 0x2b, 0x1c);
    l[DangerFillPressed] = QColor(0xa3, 0x20, 0x15);
    l[Accent] = QColor(0x00, 0x71, 0xe3);
    l[AccentFill] = QColor(0x00, 0x71, 0xe3);
    l[AccentFillHover] = QColor(0x00, 0x68, 0xd0);
    l[AccentFillPressed] = QColor(0x00, 0x57, 0xb0);
    l[OnAccent] = QColor(0xff, 0xff, 0xff);
    l[LogTime] = QColor(0x6e, 0x6e, 0x73);
    l[LogPort] = QColor(0x8a, 0x53, 0x00);
    l[LogRecv] = QColor(0x00, 0x50, 0xb3);
    l[LogSend] = QColor(0xb3, 0x26, 0x1e);
    l[LogNotice] = QColor(0x1f, 0x7a, 0x33);
    l[StateOk] = QColor(0x1e, 0x7f, 0x3c);
    l[StateWarn] = QColor(0x8a, 0x53, 0x00);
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

// 按百分比缩放样式表里所有 font-size: Npx；内边距/圆角/行高不动，
// 这样调字号只影响文字，不会破坏已经对齐好的间距体系。
QString scaleFontSizes(const QString& sheet, int percent)
{
    if (percent == 100)
        return sheet;
    static const QRegularExpression re(QStringLiteral("font-size:\\s*(\\d+)px"));
    QString out;
    out.reserve(sheet.size() + 128);
    int last = 0;
    auto it = re.globalMatch(sheet);
    while (it.hasNext()) {
        const QRegularExpressionMatch m = it.next();
        out += sheet.mid(last, m.capturedStart() - last);
        const int px = m.captured(1).toInt();
        out += QStringLiteral("font-size: %1px").arg(qMax(8, qRound(px * percent / 100.0)));
        last = m.capturedEnd();
    }
    out += sheet.mid(last);
    return out;
}

} // namespace

int ThemeManager::iconPx() const
{
    const int px = qRound(18.0 * m_fontScale / 100.0);
    return qBound(16, px, 22);
}

void ThemeManager::setFontScale(int percent, bool persist)
{
    // 90~120：再大 26px 的菜单/工具栏行高会被文字挤到贴边，再小中文笔画会糊
    percent = qBound(90, percent, 120);
    if (m_fontScale == percent)
        return;
    m_fontScale = percent;
    if (persist)
        settings::setInt(QStringLiteral("Settings/FontScale"), percent);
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

    self.m_uiFont = QFont(QStringLiteral("Microsoft YaHei UI"), 9);
    self.m_monoFont = QFont();
    self.m_monoFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
    self.m_monoFont.setPointSizeF(10.0);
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

    const bool dark = (variant() == Variant::Dark);

    // 0) 字体：Latin 用 Segoe（12px 下 stem 均匀），CJK 逐字回退雅黑 UI；
    //    暗色关闭亚像素抗锯齿，避免 ClearType 彩边把字糊出色晕
    const QFont::StyleStrategy strategy =
        dark ? QFont::NoSubpixelAntialias : QFont::PreferDefault;

    QFont uiFont(QStringLiteral("Microsoft YaHei UI"), 9);
    uiFont.setPointSizeF(9.0 * m_fontScale / 100.0);
    uiFont.setStyleStrategy(strategy);

    QFont monoFont;
    monoFont.setFamilies({QStringLiteral("Cascadia Mono"), QStringLiteral("Consolas")});
    monoFont.setPointSizeF(10.0 * m_fontScale / 100.0);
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
    m_app->setStyleSheet(scaleFontSizes(sheet, m_fontScale));

    // 4) 顶层窗口的 DWM 标题栏与圆角
    const QWidgetList tops = QApplication::topLevelWidgets();
    for (QWidget* widget : tops) {
        if (widget != nullptr && widget->isWindow())
            windowchrome::apply(widget, dark);
    }

    emit changed();
}

} // namespace theme
} // namespace scc
