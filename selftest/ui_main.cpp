#include <QApplication>
#include <QCoreApplication>
#include <QTextDocument>

#include <cstdio>

#include "core/I18n.h"
#include "ui/LogView.h"
#include "ui/Theme.h"

// GUI smoke test for the theme hot-switch path.
// It deliberately fills the log with tagged fragments first: refreshing the
// theme used to mutate the document while iterating QTextBlock fragments,
// which crashed inside Qt6Gui's QTextBlock::iterator::operator++.
int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("WzmWorld"));
    QApplication::setApplicationName(QStringLiteral("SCC_uitest"));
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

    std::printf("UI smoke OK: %d blocks\n", log.document()->blockCount());
    return 0;
}
