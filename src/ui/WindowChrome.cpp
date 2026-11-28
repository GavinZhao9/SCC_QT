#include "WindowChrome.h"

#include "Theme.h"

#include <QApplication>
#include <QEvent>
#include <QObject>
#include <QWidget>
#include <QWindow>

#ifdef Q_OS_WIN
#  include <dwmapi.h>
#  include <windows.h>
#endif

namespace scc {
namespace windowchrome {

namespace {

class ChromeFilter : public QObject
{
public:
    using QObject::QObject;

protected:
    bool eventFilter(QObject* watched, QEvent* event) override
    {
        if (event->type() == QEvent::Show) {
            if (auto* widget = qobject_cast<QWidget*>(watched)) {
                if (widget->isWindow() && widget->windowHandle() != nullptr) {
                    apply(widget, theme::ThemeManager::instance().variant() == theme::Variant::Dark);
                }
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

} // namespace

void apply(QWidget* window, bool dark)
{
    if (window == nullptr)
        return;
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd == nullptr)
        return;

    BOOL useDark = dark ? TRUE : FALSE;
    ::DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &useDark,
                            sizeof(useDark));
    // Win10 2004 之前的属性号
    ::DwmSetWindowAttribute(hwnd, 19, &useDark, sizeof(useDark));

    const DWORD preference = 2; // DWMWCP_ROUND
    ::DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &preference,
                            sizeof(preference));
#else
    Q_UNUSED(dark);
#endif
}

void installGlobalChrome(QApplication& app)
{
    app.installEventFilter(new ChromeFilter(&app));
}

} // namespace windowchrome
} // namespace scc
