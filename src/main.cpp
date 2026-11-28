#include <QApplication>
#include <QAction>
#include <QByteArray>
#include <QComboBox>
#include <QCoreApplication>
#include <QDebug>
#include <QFont>
#include <QGuiApplication>
#include <QMenu>
#include <QMutex>
#include <QSpinBox>
#include <QStandardPaths>
#include <QString>
#include <QTimer>
#include <QToolButton>

#include <cstdio>
#include <cstring>
#ifdef Q_OS_WIN
#  include <fcntl.h>
#  include <io.h>
#endif

#include "AppInfo.h"
#include "automation/McpStdioServer.h"
#include "core/I18n.h"
#include "core/SelfTest.h"
#include "core/Settings.h"
#include "ui/AppleStyle.h"
#include "ui/AppIcon.h"
#include "ui/MainWindow.h"
#include "ui/SendPane.h"
#include "ui/Theme.h"

#include <QFile>
#include <QDir>

namespace {

void smokeLogHandler(QtMsgType, const QMessageLogContext&, const QString& message)
{
    static QMutex mutex;
    QMutexLocker locker(&mutex);
    QFile file(QDir::tempPath() + QStringLiteral("/scc_ui_smoke.log"));
    if (file.open(QIODevice::WriteOnly | QIODevice::Append | QIODevice::Text)) {
        file.write(message.toUtf8());
        file.write("\n");
        file.flush();
    }
}

QAction* cycleActionFor(QWidget* root)
{
    if (root == nullptr)
        return nullptr;
    for (QToolButton* button : root->findChildren<QToolButton*>()) {
        QAction* action = button->defaultAction();
        if (action != nullptr
            && (action->toolTip().contains(QStringLiteral("循环"))
                || action->toolTip().contains(QStringLiteral("Cyclic")))) {
            return action;
        }
    }
    return nullptr;
}

bool hasArgument(int argc, char** argv, const char* name)
{
    for (int i = 1; i < argc; ++i) {
        if (std::strcmp(argv[i], name) == 0)
            return true;
    }
    return false;
}

QString profileArgument(int argc, char** argv)
{
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--profile" && i + 1 < argc)
            return QString::fromLocal8Bit(argv[i + 1]);
        if (arg.startsWith("--profile="))
            return QString::fromLocal8Bit(arg.mid(10).constData());
    }
    return {};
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
    if (hasArgument(argc, argv, "--mcp")) {
        QCoreApplication coreApp(argc, argv);
        QCoreApplication::setOrganizationName(QStringLiteral("WzmWorld"));
        QCoreApplication::setApplicationName(
            QString::fromLatin1(scc::appinfo::ShortName));
        const QString profile = profileArgument(argc, argv);
        scc::settings::init(profile);
#ifdef Q_OS_WIN
        _setmode(_fileno(stdin), _O_BINARY);
        _setmode(_fileno(stdout), _O_BINARY);
#endif
        const QByteArray profileUtf8 = profile.toUtf8();
        return scc::automation::runMcpStdioServer(profileUtf8.constData());
    }

    QGuiApplication::setHighDpiScaleFactorRoundingPolicy(
        Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    QApplication::setOrganizationName(QStringLiteral("WzmWorld"));
    QApplication::setApplicationName(QString::fromLatin1(scc::appinfo::ShortName));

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
    bool uiSmoke = false;
    for (int i = 1; i < argc; ++i) {
        const QByteArray arg(argv[i]);
        if (arg == "--selftest")
            selftest = true;
        else if (arg == "--bench")
            bench = true;
        else if (arg == "--ui-smoke")
            uiSmoke = true;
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

    if (uiSmoke) {
        QFile::remove(QDir::tempPath() + QStringLiteral("/scc_ui_smoke.log"));
        qInstallMessageHandler(smokeLogHandler);
    }

    scc::MainWindow window;
    window.show();

    if (uiSmoke) {
        // 手动稳定性测试：打开当前选中的串口、灌入带 tag 的日志、
        // 连续切换主题后退出。退出时会走 closeAll()，同时覆盖关串口路径。
        const bool wasEnglish = scc::I18n::instance().language() == scc::I18n::Lang::En;
        const int restoreLanguage = wasEnglish ? 1 : 0;
        QTimer::singleShot(400, &window, [&window] {
            qInfo("smoke: open port");
            if (!scc::SerialManager::presentPorts().isEmpty())
                QMetaObject::invokeMethod(&window, "onToggleOpen");
            qInfo("smoke: after open port");
            if (auto* log = window.findChild<scc::LogView*>(QStringLiteral("logView"))) {
                log->appendNotice(QStringLiteral("=== UI smoke ==="));
                log->appendData(2, QByteArray::fromHex("010300000001840A"), true);
            }
            qInfo("smoke: after log seed");
        });
        QTimer::singleShot(600, &window, [&window] {
            if (scc::SerialManager::presentPorts().isEmpty())
                return;
            qInfo("smoke: start cyclic send");
            if (auto* send = window.findChild<scc::SendPane*>(QStringLiteral("sendPane"))) {
                send->setPlainText(QStringLiteral("01 03 00 00 00 01 84 0A"));
            }
            if (auto* interval =
                    window.findChild<QSpinBox*>(QStringLiteral("sendUtilitySpin"))) {
                interval->setValue(200);
            }
            if (auto* mode =
                    window.findChild<QComboBox*>(QStringLiteral("sendUtilityCombo"))) {
                mode->setCurrentIndex(0);
            }
            QAction* cycleAction = cycleActionFor(&window);
            if (cycleAction == nullptr) {
                qCritical("smoke: cycle action not found");
                QCoreApplication::exit(2);
            } else {
                cycleAction->setChecked(true);
            }
        });
        QTimer::singleShot(1400, &window, [&window] {
            if (scc::SerialManager::presentPorts().isEmpty())
                return;
            QAction* cycleAction = cycleActionFor(&window);
            const bool checked = cycleAction != nullptr && cycleAction->isChecked();
            if (!checked) {
                qCritical("smoke: cyclic send stopped unexpectedly");
                QCoreApplication::exit(2);
            } else {
                qInfo("smoke: cyclic send still running");
            }
        });
        QTimer::singleShot(1600, &window, [&window] {
            if (QAction* cycleAction = cycleActionFor(&window))
                cycleAction->setChecked(false);
        });
        QTimer::singleShot(1000, [] {
            qInfo("smoke: set light");
            scc::theme::ThemeManager::instance().setMode(scc::theme::Mode::Light, false);
        });
        QTimer::singleShot(1500, [] {
            qInfo("smoke: set dark");
            scc::theme::ThemeManager::instance().setMode(scc::theme::Mode::Dark, false);
        });
        QTimer::singleShot(1800, &window, [&window] {
            qInfo("smoke: language en");
            QMetaObject::invokeMethod(&window, "onLanguageAction", Q_ARG(int, 1));
        });
        QTimer::singleShot(1700, &window, [&window] {
            if (scc::SerialManager::presentPorts().isEmpty())
                return;
            qInfo("smoke: start multi-line cycle with empty line");
            if (auto* send = window.findChild<scc::SendPane*>(QStringLiteral("sendPane")))
                send->setPlainText(QStringLiteral("01 03 00 00 00 01 84 0A\n"));
            if (auto* mode =
                    window.findChild<QComboBox*>(QStringLiteral("sendUtilityCombo")))
                mode->setCurrentIndex(1);
            if (QAction* cycleAction = cycleActionFor(&window))
                cycleAction->setChecked(true);
        });
        QTimer::singleShot(2200, &window, [&window, restoreLanguage] {
            qInfo("smoke: language restore");
            QMetaObject::invokeMethod(&window, "onLanguageAction",
                                      Q_ARG(int, restoreLanguage));
        });
        QTimer::singleShot(2400, &window, [&window] {
            if (scc::SerialManager::presentPorts().isEmpty())
                return;
            QAction* cycleAction = cycleActionFor(&window);
            if (cycleAction == nullptr || !cycleAction->isChecked()) {
                qCritical("smoke: multi-line cycle stopped on empty line");
                QCoreApplication::exit(2);
            } else {
                qInfo("smoke: multi-line cycle still running");
            }
        });
        QTimer::singleShot(2500, &window, [&window] {
            if (QAction* cycleAction = cycleActionFor(&window))
                cycleAction->setChecked(false);
        });
        QTimer::singleShot(2600, [] {
            qInfo("smoke: set light again");
            scc::theme::ThemeManager::instance().setMode(scc::theme::Mode::Light, false);
        });
        QTimer::singleShot(2700, &window, [&window] {
            bool found = false;
            for (QToolButton* button : window.findChildren<QToolButton*>()) {
                if (button->menu() != nullptr && !button->menu()->actions().isEmpty()) {
                    found = true;
                    break;
                }
            }
            if (!found) {
                qCritical("smoke: checksum menu not attached");
                QCoreApplication::exit(2);
            } else {
                qInfo("smoke: checksum menu ready");
            }
        });
        QTimer::singleShot(2750, [] {
            scc::theme::ThemeManager::instance().setUiScale(120, false);
        });
        QTimer::singleShot(2820, &window, [&window] {
            QToolButton* collapse = nullptr;
            for (QToolButton* button : window.findChildren<QToolButton*>()) {
                if (button->property("role").toString() == QStringLiteral("sendCollapse")) {
                    collapse = button;
                    break;
                }
            }
            QWidget* sendCard = window.findChild<QWidget*>(QStringLiteral("sendCard"));
            if (collapse == nullptr || sendCard == nullptr) {
                qCritical("smoke: send pane collapse controls not found");
                QCoreApplication::exit(2);
                return;
            }
            collapse->click();
            QCoreApplication::processEvents();
            const int maximum =
                scc::theme::ThemeManager::instance().scaled(36) + 4;
            if (sendCard->height() > maximum) {
                qCritical("smoke: send pane did not collapse to its header (%d > %d)",
                          sendCard->height(), maximum);
                QCoreApplication::exit(2);
                return;
            }
            collapse->click();
            QCoreApplication::processEvents();
            if (sendCard->height() <= maximum) {
                qCritical("smoke: send pane did not restore its expanded height");
                QCoreApplication::exit(2);
                return;
            }
            qInfo("smoke: send pane collapse/restore ready");
        });
        QTimer::singleShot(3100, [] {
            scc::theme::ThemeManager::instance().setUiScale(100, false);
        });
        QTimer::singleShot(3000, &window, [&window] {
            if (auto* mode =
                    window.findChild<QComboBox*>(QStringLiteral("sendUtilityCombo")))
                mode->setCurrentIndex(0);
            if (auto* interval =
                    window.findChild<QSpinBox*>(QStringLiteral("sendUtilitySpin")))
                interval->setValue(1000);
        });
        QTimer::singleShot(3200, &app, [] {
            qInfo("smoke: quit");
            QCoreApplication::quit();
        });
    }

    return QApplication::exec();
}
