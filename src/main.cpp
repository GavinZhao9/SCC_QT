#include <QApplication>
#include <QByteArray>
#include <QFile>
#include <QFont>
#include <QMessageBox>
#include <QStandardPaths>
#include <QString>
#include <QStringList>

#include <cstdio>
#include <cstring>

#ifdef Q_OS_WIN
#  ifndef NOMINMAX
#    define NOMINMAX
#  endif
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN
#  endif
#  include <windows.h>
#endif

#include "core/SelfTest.h"
#include "core/Settings.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"

namespace {

// WIN32 子系统的程序没有 stdout。--selftest/--bench 时统一把结果写到
// %TEMP%\scc_selftest.log，便于自动化验证取回输出（想直接看控制台就用
// 独立的 scc_selftest.exe 控制台程序）。
QString openOutputLog()
{
    const QString path =
        QStandardPaths::writableLocation(QStandardPaths::TempLocation)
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

    // 解析 --profile（开发期用独立配置子键，避免与旧版互相覆盖）
    QString profile;
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--profile" && i + 1 < argc)
            profile = QString::fromLocal8Bit(argv[i + 1]);
        else if (arg.startsWith("--profile="))
            profile = QString::fromLocal8Bit(arg.mid(10).constData());
    }
    scc::settings::init(profile);

    // 无界面模式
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

    // 全局字体与主题
    QFont uiFont(scc::theme::uiFontFamily(), 9);
    QApplication::setFont(uiFont);
    app.setStyleSheet(scc::theme::darkStyleSheet());

    scc::MainWindow window;
    window.show();

    return QApplication::exec();
}
