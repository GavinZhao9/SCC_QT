#include <QApplication>
#include <QByteArray>
#include <QFont>
#include <QStandardPaths>
#include <QString>

#include <cstdio>
#include <cstring>

#include "core/I18n.h"
#include "core/SelfTest.h"
#include "core/Settings.h"
#include "ui/AppleStyle.h"
#include "ui/AppIcon.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

#include <QFile>
#include <QDir>

namespace {

// WIN32 子系统的程序没有 stdout。--selftest/--bench 时统一把结果写到
// %TEMP%\scc_selftest.log，便于自动化验证取回输出。
QString openOutputLog()
{
    const QString path = QStandardPaths::writableLocation(QStandardPaths::TempLocation)
                         + QStringLiteral("/scc_selftest.log");
    FILE* dummy = nullptr;
    const QByteArray native = path.toLocal8Bit();
    freopen_s(&dummy, native.constData(), "w", stdout);
    freopen_s(&dummy, native.constData(), "w", stderr);
    return path;
}

} // namespace

int main(int argc, char** argv)
{
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("WzmWorld"));
    QApplication::setApplicationName(QStringLiteral("SCC"));

    // 苹果风格底座：自绘箭头/勾选/单选，无图片资源
    QApplication::setStyle(new scc::AppleStyle);

    QString profile;
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--profile" && i + 1 < argc)
            profile = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg.startsWith("--profile="))
            profile = QString::fromLocal8Bit(arg.mid(10).constData());
    }
    scc::settings::init(profile);
    scc::I18n::install();

    bool selftest = false;
    bool bench = false;
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--selftest")
            selftest = true;
        else if (arg == "--bench")
            bench = true;
    }
    if (selftest || bench) {
        const QString logPath = openOutputLog();
        int rc = 0;
        if (bench)
            rc = scc::runBenchmark(true);
        else
            rc = (scc::runSelfTest(true) == 0) ? 0 : 1;
        std::fflush(stdout);
        std::printf("(输出文件：%s)\n", logPath.toLocal8Bit().constData());
        std::fflush(stdout);
        return rc;
    }

    // 主题：字体、调色板、样式表、系统主题监听一次装好
    scc::theme::ThemeManager::install(&app);
    app.setWindowIcon(scc::appicon::icon());

    scc::MainWindow window;
    window.show();

    return QApplication::exec();
}
