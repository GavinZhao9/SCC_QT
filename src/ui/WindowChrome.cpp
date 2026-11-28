#include "WindowChrome.h"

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
                if (widget->isWindow() && widget->windowHandle() != nullptr)
                    apply(widget);
            }
        }
        return QObject::eventFilter(watched, event);
    }
};

} // namespace

void apply(QWidget* window)
{
    if (window == nullptr)
        return;
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(window->winId());
    if (hwnd == nullptr)
        return;

    BOOL dark = TRUE;
    ::DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
    // Win10 2004 之前的属性号
    ::DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));

    const DWORD preference = 2; // DWMWCP_ROUND
    ::DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &preference,
                            sizeof(preference));
#else
    Q_UNUSED(window);
#endif
}

void installGlobalDarkChrome(QApplication& app)
{
    app.installEventFilter(new ChromeFilter(&app));
}

} // namespace windowchrome
} // namespace scc
