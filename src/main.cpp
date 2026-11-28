#include <QApplication>
#include <QByteArray>
#include <QFont>
#include <QPalette>
#include <QStandardPaths>
#include <QString>

#include <cstdio>
#include <cstring>

#include "core/SelfTest.h"
#include "core/Settings.h"
#include "ui/AppleStyle.h"
#include "ui/AppIcon.h"
#include "ui/MainWindow.h"
#include "ui/Theme.h"
#include "ui/UiAssets.h"
#include "ui/WindowChrome.h"

namespace {

// 深色调色板：QSS 覆盖不到的控件（勾选框、数值框箭头、原生弹窗）兜底，
// 避免出现亮色白块。
void applyDarkPalette()
{
    QPalette pal;
    pal.setColor(QPalette::Window, QColor(0x16, 0x16, 0x18));
    pal.setColor(QPalette::WindowText, QColor(0xf5, 0xf5, 0xf7));
    pal.setColor(QPalette::Base, QColor(0x13, 0x13, 0x15));
    pal.setColor(QPalette::AlternateBase, QColor(0x1f, 0x1f, 0x22));
    pal.setColor(QPalette::Text, QColor(0xf5, 0xf5, 0xf7));
    pal.setColor(QPalette::Button, QColor(0x2a, 0x2a, 0x2d));
    pal.setColor(QPalette::ButtonText, QColor(0xf5, 0xf5, 0xf7));
    pal.setColor(QPalette::BrightText, Qt::white);
    pal.setColor(QPalette::Highlight, QColor(0x0a, 0x84, 0xff));
    pal.setColor(QPalette::HighlightedText, Qt::white);
    pal.setColor(QPalette::ToolTipBase, QColor(0x2a, 0x2a, 0x2d));
    pal.setColor(QPalette::ToolTipText, QColor(0xf5, 0xf5, 0xf7));
    pal.setColor(QPalette::PlaceholderText, QColor(0x6e, 0x6e, 0x73));
    pal.setColor(QPalette::Disabled, QPalette::WindowText, QColor(0x5a, 0x5a, 0x5f));
    pal.setColor(QPalette::Disabled, QPalette::Text, QColor(0x5a, 0x5a, 0x5f));
    pal.setColor(QPalette::Disabled, QPalette::ButtonText, QColor(0x5a, 0x5a, 0x5f));
    pal.setColor(QPalette::Disabled, QPalette::Highlight, QColor(0x2a, 0x4a, 0x6e));
    QApplication::setPalette(pal);
}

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

    QFont uiFont(scc::theme::uiFontFamily(), 9);
    QApplication::setFont(uiFont);
    applyDarkPalette();

    // 样式表里的箭头占位符换成运行时生成的 PNG（QSS 的 ::down-arrow 必须有 image）
    QString sheet = scc::theme::styleSheet();
    sheet.replace(QStringLiteral("@CHEVRON_DOWN_DIM@"), scc::assets::chevronDownDim());
    sheet.replace(QStringLiteral("@CHEVRON_DOWN@"), scc::assets::chevronDown());
    sheet.replace(QStringLiteral("@CHEVRON_UP@"), scc::assets::chevronUp());
    app.setStyleSheet(sheet);
    app.setWindowIcon(scc::appicon::icon());

    // 对话框仍使用系统标题栏，这里统一把标题栏也刷成深色
    scc::windowchrome::installGlobalDarkChrome(app);

    scc::MainWindow window;
    window.show();

    return QApplication::exec();
}
