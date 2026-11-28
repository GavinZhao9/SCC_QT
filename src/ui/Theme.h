#pragma once

#include <QColor>
#include <QFont>
#include <QObject>
#include <QPalette>
#include <QString>

class QApplication;
class QTimer;

namespace scc {
namespace theme {

// 用户意图：自动（跟随系统）/ 浅色 / 深色
enum class Mode { Auto, Light, Dark };

// 实际生效的外观
enum class Variant { Light, Dark };

// 全部设计 token。颜色只在这张表里出现一次，
// QSS 与 QPalette 都由它生成，避免"两套主题各写一遍样式"。
enum ColorId {
    BgWindow,
    BgChrome,
    BgPanel,
    BgLog,
    BgField,
    BgFieldHover,
    BgFieldPressed,
    BgFieldDisabled,
    BgMenu,
    BgMenuBorder,
    BorderHairline,
    BorderStrong,
    BorderInput,
    BorderBand,
    BorderBandSoft,
    TextPrimary,
    TextSecondary,
    TextTertiary,
    TextDisabled,
    Accent,
    AccentFill,
    AccentFillHover,
    AccentFillPressed,
    OnAccent,
    LogTime,
    LogPort,
    LogRecv,
    LogSend,
    LogNotice,
    StateOk,
    StateWarn,
    StateError,
    GlyphFillHover,
    GlyphFillPressed,
    DangerFill,
    DangerFillPressed,
    OverlayHover,
    OverlayPressed,
    ColorIdCount
};

class ThemeManager : public QObject
{
    Q_OBJECT

public:
    static ThemeManager& instance();

    // 唯一入口：安装调色板、样式表、字体，并接上系统主题变化
    static void install(QApplication* app);

    void setMode(Mode mode, bool persist = true);
    Mode mode() const { return m_mode; }

    // Auto 时实时查询系统
    Variant variant() const;

    QColor color(ColorId id) const;
    QString styleSheet() const;
    QPalette palette() const;

    QFont uiFont() const { return m_uiFont; }
    QFont monoFont() const { return m_monoFont; }

    // 整窗 UI 比例：90 / 100 / 110 / 120。QSS 像素、
    // UI/等宽字体、图标和程序设置的固定尺寸共同缩放。
    int uiScale() const { return m_uiScale; }
    void setUiScale(int percent, bool persist = false);
    int scaled(int px) const;
    qreal scaled(qreal px) const;

    // 操作栏图标边长：20px 基准，随整窗比例变化。
    int iconPx() const { return scaled(kIconPx); }
    static constexpr int kIconPx = 20;

    void applyNow();

signals:
    void changed();

private slots:
    void onSystemColorSchemeChanged(Qt::ColorScheme scheme);
    void onDebounceTimeout();

private:
    ThemeManager();
    void buildTokens();
    void apply();

    QApplication* m_app = nullptr;
    Mode m_mode = Mode::Auto;
    int m_uiScale = 100;
    QColor m_tokens[2][ColorIdCount]; // [0]=Light [1]=Dark
    QFont m_uiFont;
    QFont m_monoFont;
    QTimer* m_debounce = nullptr;
};

// ---- 兼容旧调用点的转发壳（只转发，不存值）----
inline QColor windowBg() { return ThemeManager::instance().color(BgWindow); }
inline QColor chromeBg() { return ThemeManager::instance().color(BgChrome); }
inline QColor panelBg() { return ThemeManager::instance().color(BgPanel); }
inline QColor logBg() { return ThemeManager::instance().color(BgLog); }
inline QColor fieldBg() { return ThemeManager::instance().color(BgField); }
inline QColor hairline() { return ThemeManager::instance().color(BorderHairline); }
inline QColor textPrimary() { return ThemeManager::instance().color(TextPrimary); }
inline QColor textSecondary() { return ThemeManager::instance().color(TextSecondary); }
inline QColor textTertiary() { return ThemeManager::instance().color(TextTertiary); }
inline QColor accent() { return ThemeManager::instance().color(Accent); }
inline QColor logTime() { return ThemeManager::instance().color(LogTime); }
inline QColor logPort() { return ThemeManager::instance().color(LogPort); }
inline QColor logRecv() { return ThemeManager::instance().color(LogRecv); }
inline QColor logSend() { return ThemeManager::instance().color(LogSend); }
inline QColor logNotice() { return ThemeManager::instance().color(LogNotice); }

inline QString uiFontFamily() { return QStringLiteral("Segoe UI Variable Text"); }
inline QString logFontFamily() { return QStringLiteral("Cascadia Mono"); }
inline QString logFontFallback() { return QStringLiteral("Consolas"); }

} // namespace theme
} // namespace scc
