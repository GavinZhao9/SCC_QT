#include <QApplication>
#include <QColor>
#include <QCoreApplication>
#include <QImage>
#include <QPixmap>
#include <QRadioButton>
#include <QStringList>
#include <QTextDocument>
#include <QWidget>

#include <cmath>
#include <cstdio>

#include "core/I18n.h"
#include "ui/Dialogs.h"
#include "ui/LogView.h"
#include "ui/SendPane.h"
#include "ui/Theme.h"
#include "ui/ToolIcons.h"

namespace {

double channel(double value)
{
    value /= 255.0;
    return value <= 0.03928 ? value / 12.92 : std::pow((value + 0.055) / 1.055, 2.4);
}

double luminance(const QColor& color)
{
    return 0.2126 * channel(color.red()) + 0.7152 * channel(color.green())
           + 0.0722 * channel(color.blue());
}

double contrast(const QColor& a, const QColor& b)
{
    const double first = luminance(a);
    const double second = luminance(b);
    return (qMax(first, second) + 0.05) / (qMin(first, second) + 0.05);
}

bool checkContrast(const char* label, const QColor& foreground, const QColor& background,
                   double minimum)
{
    const double ratio = contrast(foreground, background);
    if (ratio + 0.001 < minimum) {
        std::fprintf(stderr, "contrast failed: %s %.2f < %.2f\n", label, ratio, minimum);
        return false;
    }
    return true;
}

QRect inkBounds(const QImage& image)
{
    int left = image.width();
    int top = image.height();
    int right = -1;
    int bottom = -1;
    for (int y = 0; y < image.height(); ++y) {
        for (int x = 0; x < image.width(); ++x) {
            if (image.pixelColor(x, y).alpha() <= 8)
                continue;
            left = qMin(left, x);
            top = qMin(top, y);
            right = qMax(right, x);
            bottom = qMax(bottom, y);
        }
    }
    if (right < left || bottom < top)
        return QRect();
    return QRect(QPoint(left, top), QPoint(right, bottom));
}

bool checkIcon(const scc::toolicons::Id id, const char* name)
{
    using namespace scc::toolicons;
    const QPixmap pm = pixmap(id, 20, QColor(0x1d, 0x1d, 0x1f), true, Outline, 1.0);
    if (pm.isNull() || pm.width() != 20 || pm.height() != 20) {
        std::fprintf(stderr, "icon size failed: %s\n", name);
        return false;
    }

    const QRect bounds = inkBounds(pm.toImage());
    if (!bounds.isValid()) {
        std::fprintf(stderr, "icon empty: %s\n", name);
        return false;
    }
    const int optical = qMax(bounds.width(), bounds.height());
    if (optical < 13 || optical > 16) {
        std::fprintf(stderr, "icon optical size failed: %s %d\n", name, optical);
        return false;
    }
    const QPointF center(bounds.center().x() + 0.5, bounds.center().y() + 0.5);
    if (std::abs(center.x() - 10.0) > 2.0 || std::abs(center.y() - 10.0) > 2.0) {
        std::fprintf(stderr, "icon center failed: %s\n", name);
        return false;
    }

    for (const qreal dpr : {1.25, 1.5, 2.0}) {
        const QPixmap scaled = pixmap(id, 20, QColor(0x1d, 0x1d, 0x1f), true, Outline, dpr);
        const int expected = qRound(20.0 * dpr);
        if (scaled.width() != expected
            || std::abs(scaled.devicePixelRatio() - dpr) > 0.001) {
            std::fprintf(stderr, "icon dpr failed: %s %.2f\n", name, dpr);
            return false;
        }
    }
    return true;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("WzmWorld"));
    QApplication::setApplicationName(QStringLiteral("NSCC_uitest"));
    scc::I18n::install();
    scc::theme::ThemeManager::install(&app);

    scc::LogView log;
    scc::LogOptions opt;
    opt.ascii = false;
    opt.showTime = true;
    opt.showPort = true;
    opt.showDir = true;
    opt.showSend = true;
    log.setOptions(opt);

    const QByteArray payload = QByteArray::fromHex("010300000001840A");
    for (int i = 0; i < 200; ++i)
        log.appendData(2, payload, (i % 2) == 0);
    log.appendNotice(QStringLiteral("=== UI smoke ==="));

    const scc::theme::Mode modes[] = {
        scc::theme::Mode::Light,
        scc::theme::Mode::Dark,
        scc::theme::Mode::Light,
        scc::theme::Mode::Dark,
    };
    for (const scc::theme::Mode mode : modes) {
        for (int i = 0; i < 20; ++i)
            log.appendData(2, payload, (i % 2) == 0);
        scc::theme::ThemeManager::instance().setMode(mode, false);
        QCoreApplication::processEvents();
        for (int i = 0; i < 5; ++i)
            log.refreshThemeFormats();

        if (log.toPlainText().isEmpty()) {
            std::fprintf(stderr, "UI smoke failed: log became empty\n");
            return 2;
        }
    }

    log.clearAll();
    log.appendData(2, payload, false);
    log.appendData(2, payload, true);
    const QString directionText = log.toPlainText();
    if (!directionText.contains(QStringLiteral("↑ "))
        || !directionText.contains(QStringLiteral("↓ "))) {
        std::fprintf(stderr, "direction arrows failed: expected send up / receive down\n");
        return 3;
    }

    scc::SendPane send;
    send.resize(420, 220);
    send.show();
    send.setPlainText(QStringLiteral("1"));
    QCoreApplication::processEvents();
    const int narrowWidth = send.lineNumberAreaWidth();
    QStringList manyLines;
    for (int i = 0; i < 120; ++i)
        manyLines << QStringLiteral("01 03 00 00 00 01 84 0A");
    send.setPlainText(manyLines.join(QLatin1Char('\n')));
    QCoreApplication::processEvents();
    const int wideWidth = send.lineNumberAreaWidth();
    if (wideWidth <= narrowWidth || wideWidth > 60) {
        std::fprintf(stderr, "line number width failed: %d -> %d\n", narrowWidth, wideWidth);
        return 4;
    }
    auto* gutter = send.findChild<QWidget*>(QStringLiteral("lineNumberArea"));
    if (gutter == nullptr || gutter->width() != wideWidth) {
        std::fprintf(stderr, "line number area failed\n");
        return 5;
    }

    using namespace scc::toolicons;
    const struct {
        Id id;
        const char* name;
    } icons[] = {
        {Save, "save"},       {Pane, "pane"},       {Play, "open"},    {Pause, "pause"},
        {Clear, "clear"},     {Filter, "filter"},   {SendLine, "send"}, {Loop, "loop"},
        {Trigger, "trigger"}, {AscRecv, "rx"},      {AscSend, "tx"},   {Refresh, "refresh"},
        {Automation, "automation"},
    };
    for (const auto& entry : icons) {
        if (!checkIcon(entry.id, entry.name))
            return 6;
    }

    for (const scc::theme::Mode mode : {scc::theme::Mode::Light, scc::theme::Mode::Dark}) {
        auto& tm = scc::theme::ThemeManager::instance();
        tm.setMode(mode, false);
        tm.applyNow();
        if (!checkContrast("primary/panel", tm.color(scc::theme::TextPrimary),
                           tm.color(scc::theme::BgPanel), 4.5)
            || !checkContrast("secondary/log", tm.color(scc::theme::TextSecondary),
                              tm.color(scc::theme::BgLog), 4.5)
            || !checkContrast("tertiary/panel", tm.color(scc::theme::TextTertiary),
                              tm.color(scc::theme::BgPanel), 4.5)
            || !checkContrast("receive/log", tm.color(scc::theme::LogRecv),
                              tm.color(scc::theme::BgLog), 4.5)
            || !checkContrast("send/log", tm.color(scc::theme::LogSend),
                              tm.color(scc::theme::BgLog), 4.5)
            || !checkContrast("accent/panel", tm.color(scc::theme::Accent),
                              tm.color(scc::theme::BgPanel), 3.0)) {
            return 7;
        }
    }

    scc::SendSettingsDialog settingsDialog(scc::SendSettings{});
    QRadioButton* modeSingle = nullptr;
    QRadioButton* modeMulti = nullptr;
    QRadioButton* lineCurrent = nullptr;
    QRadioButton* lineFixed = nullptr;
    for (QRadioButton* button : settingsDialog.findChildren<QRadioButton*>()) {
        if (button->text() == T("循环发送单行"))
            modeSingle = button;
        else if (button->text() == T("循环发送多行"))
            modeMulti = button;
        else if (button->text() == T("当前行"))
            lineCurrent = button;
        else if (button->text() == T("指定行"))
            lineFixed = button;
    }
    if (modeSingle == nullptr || modeMulti == nullptr || lineCurrent == nullptr
        || lineFixed == nullptr || !modeSingle->isChecked() || modeMulti->isChecked()
        || !lineCurrent->isChecked() || lineFixed->isChecked()) {
        std::fprintf(stderr, "send settings default radio groups failed\n");
        return 8;
    }

    auto& themeManager = scc::theme::ThemeManager::instance();
    for (const int scale : {90, 100, 110, 120}) {
        themeManager.setUiScale(scale, false);
        QCoreApplication::processEvents();
        const int expectedFont = qMax(11, qRound(13.0 * scale / 100.0));
        const int expectedIcon = qRound(20.0 * scale / 100.0);
        if (themeManager.uiScale() != scale || themeManager.uiFont().pixelSize() != expectedFont
            || themeManager.monoFont().pixelSize() != expectedFont
            || themeManager.iconPx() != expectedIcon
            || !themeManager.styleSheet().contains(
                QStringLiteral("font-size: %1px").arg(expectedFont))) {
            std::fprintf(stderr, "UI scale metrics failed at %d%%\n", scale);
            return 9;
        }
    }
    themeManager.setUiScale(100, false);

    std::printf("UI smoke OK: %d blocks, line gutter %d px\n", log.document()->blockCount(),
                wideWidth);
    return 0;
}
