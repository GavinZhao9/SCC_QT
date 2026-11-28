#include "MainWindow.h"

#include "AppInfo.h"
#include "automation/AutomationServer.h"
#include "core/CheckSum.h"
#include "core/Hex.h"
#include "core/I18n.h"
#include "core/PortParams.h"
#include "core/Settings.h"
#include "ui/AppIcon.h"
#include "ui/MessageDialog.h"
#include "ui/PopupDownComboBox.h"
#include "ui/SendPane.h"
#include "ui/Theme.h"
#include "ui/TitleBar.h"
#include "ui/ToolIcons.h"

#include <QAction>
#include <QActionGroup>
#include <QApplication>
#include <QDebug>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDialog>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QInputDialog>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrintPreviewDialog>
#include <QPrinter>
#include <QSaveFile>
#include <QScreen>
#include <QSignalBlocker>
#include <QSpinBox>
#include <QSplitter>
#include <QStandardPaths>
#include <QStatusBar>
#include <QStyle>
#include <QTextBlock>
#include <QTextBrowser>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVector>

#include <algorithm>
#include <functional>

#ifdef Q_OS_WIN
#  include <dwmapi.h>
#  include <windows.h>
#  include <windowsx.h>
#endif

#include <QFile>
#include <QDir>
#include <QFile>
#include <QDir>
namespace scc {

namespace {

constexpr int kPortCount = 255;
constexpr int kMaxLogLines = 20000;
constexpr int kFlushIntervalMs = 16;
constexpr int kResizeBorder = 6;
constexpr int kRecentMax = 10;

QString sendPaneDraftPath()
{
    const QString directory =
        QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    if (directory.isEmpty())
        return {};

    QString fileName = QStringLiteral("send-pane");
    const QString profile = settings::profileName();
    if (!profile.isEmpty()) {
        fileName += QLatin1Char('-');
        for (const QChar ch : profile) {
            fileName += ch.isLetterOrNumber() || ch == QLatin1Char('_')
                            || ch == QLatin1Char('-')
                        ? ch
                        : QLatin1Char('_');
        }
    }
    return QDir(directory).filePath(fileName + QStringLiteral(".txt"));
}

QString extractRtfText(const QByteArray& raw)
{
    const QString src = QString::fromLatin1(raw);
    const int n = src.size();
    QString out;
    out.reserve(n / 4);

    QVector<bool> skipStack;
    bool skipping = false;

    auto isDestination = [](const QString& w) {
        static const char* const kDests[] = {"fonttbl", "colortbl", "stylesheet", "info",
                                             "pict",    "object",   "header",     "footer",
                                             "footnote", "listtable", "listoverridetable"};
        for (const char* d : kDests) {
            if (w == QLatin1String(d))
                return true;
        }
        return false;
    };

    int i = 0;
    while (i < n) {
        const QChar c = src.at(i);
        if (c == QLatin1Char('{')) {
            skipStack.append(skipping);
            ++i;
            continue;
        }
        if (c == QLatin1Char('}')) {
            if (!skipStack.isEmpty())
                skipping = skipStack.takeLast();
            ++i;
            continue;
        }
        if (c != QLatin1Char('\\')) {
            if (!skipping)
                out.append(c);
            ++i;
            continue;
        }
        ++i;
        if (i >= n)
            break;
        const QChar next = src.at(i);
        if (next == QLatin1Char('\'')) {
            if (i + 2 < n) {
                bool ok = false;
                const int code = src.mid(i + 1, 2).toInt(&ok, 16);
                if (!skipping)
                    out.append(ok ? QChar(ushort(code)) : QChar(QLatin1Char('.')));
                i += 3;
            } else {
                i = n;
            }
            continue;
        }
        if (!next.isLetter()) {
            if (!skipping
                && (next == QLatin1Char('\\') || next == QLatin1Char('{')
                    || next == QLatin1Char('}')))
                out.append(next);
            ++i;
            continue;
        }
        int j = i;
        while (j < n && src.at(j).isLetter())
            ++j;
        const QString word = src.mid(i, j - i);
        if (j < n && (src.at(j) == QLatin1Char('-') || src.at(j).isDigit())) {
            if (src.at(j) == QLatin1Char('-'))
                ++j;
            while (j < n && src.at(j).isDigit())
                ++j;
        }
        if (j < n && src.at(j) == QLatin1Char(' '))
            ++j;
        if (isDestination(word))
            skipping = true;
        else if (!skipping) {
            if (word == QLatin1String("par") || word == QLatin1String("line"))
                out.append(QLatin1Char('\n'));
            else if (word == QLatin1String("tab"))
                out.append(QLatin1Char('\t'));
        }
        i = j;
    }
    return out;
}

} // namespace

// ---------------------------------------------------------------------------
// 构造
// ---------------------------------------------------------------------------

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_sendSettings.rules.resize(10);
    m_filter.rules.resize(10);
    m_initialDir = QDir::homePath();
    m_autoSave.directory = m_initialDir + QStringLiteral("/NSCC");
    m_serial.setFlushInterval(kFlushIntervalMs);

    buildUi();
    buildMenus();
    buildActionRail();
    buildConfigBar();
    buildStatusBar();
    m_automation = new AutomationServer(this, settings::profileName(), this);
    connectSignals();
    loadSendPaneDraft();
    loadSettings();
    applyUiMetrics();
    loadPortConfig(m_curCom);
    refreshRecentMenu();
    refreshToolIcons();
    updateUiState();
    updateStatus();
    retranslate(); // 让启动语言立刻生效（源文本仍是中文）
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinMaxButtonsHint);
    setAttribute(Qt::WA_StyledBackground, true);
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(QString::fromUtf8(appinfo::Name));
    setWindowIcon(appicon::icon());
    resize(1280, 820);
    setMinimumSize(1040, 680);

    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralRoot"));
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_titleBar = new TitleBar(central);
    m_titleBar->setTitle(QString::fromUtf8(appinfo::Name));
    const qreal screenDpr =
        QGuiApplication::primaryScreen() != nullptr
            ? QGuiApplication::primaryScreen()->devicePixelRatio()
            : 1.0;
    m_titleBar->setAppIcon(appicon::pixmap(20, screenDpr));
    rootLayout->addWidget(m_titleBar);

    m_menuBar = new QMenuBar(central);
    m_menuBar->setObjectName(QStringLiteral("mainMenuBar"));
    m_menuBar->setMinimumHeight(28);
    rootLayout->addWidget(m_menuBar);

    m_actionRail = new QWidget(central);
    m_actionRail->setObjectName(QStringLiteral("actionBar"));
    m_actionRail->setAttribute(Qt::WA_StyledBackground, true);
    m_actionRail->setMinimumHeight(44);
    m_actionRail->setMaximumHeight(44);
    auto* railLayout = new QHBoxLayout(m_actionRail);
    railLayout->setContentsMargins(12, 4, 12, 4);
    railLayout->setSpacing(4);
    rootLayout->addWidget(m_actionRail);

    m_configBar = new QWidget(central);
    m_configBar->setObjectName(QStringLiteral("connectionBar"));
    m_configBar->setAttribute(Qt::WA_StyledBackground, true);
    m_configBar->setMinimumHeight(36);
    m_configBar->setMaximumHeight(36);
    rootLayout->addWidget(m_configBar);

    auto* content = new QWidget(central);
    content->setObjectName(QStringLiteral("contentArea"));
    auto* contentLayout = new QVBoxLayout(content);
    contentLayout->setContentsMargins(12, 10, 12, 10);
    contentLayout->setSpacing(8);

    m_log = new LogView(content);
    m_log->setObjectName(QStringLiteral("logView"));
    m_send = new SendPane(content);
    m_send->setObjectName(QStringLiteral("sendPane"));

    m_logCard = new QWidget(content);
    m_logCard->setObjectName(QStringLiteral("logCard"));
    m_logCard->setAttribute(Qt::WA_StyledBackground, true);
    auto* logLayout = new QVBoxLayout(m_logCard);
    logLayout->setContentsMargins(0, 0, 0, 0);
    logLayout->setSpacing(0);

    m_logHeader = new QWidget(m_logCard);
    m_logHeader->setObjectName(QStringLiteral("cardHeader"));
    m_logHeader->setAttribute(Qt::WA_StyledBackground, true);
    m_logHeader->setMinimumHeight(36);
    auto* logHeaderLayout = new QHBoxLayout(m_logHeader);
    logHeaderLayout->setContentsMargins(12, 0, 12, 0);
    logHeaderLayout->setSpacing(10);

    auto* logTitle = new QLabel(QStringLiteral("监视日志"), m_logHeader);
    logTitle->setObjectName(QStringLiteral("logTitle"));
    logTitle->setProperty("sourceText", QStringLiteral("监视日志"));
    logHeaderLayout->addWidget(logTitle);
    logHeaderLayout->addSpacing(2);

    m_legendSend = new QLabel(QStringLiteral("↑ 发送"), m_logHeader);
    m_legendSend->setObjectName(QStringLiteral("legendSend"));
    m_legendSend->setProperty("sourceText", QStringLiteral("↑ 发送"));
    m_legendRecv = new QLabel(QStringLiteral("↓ 接收"), m_logHeader);
    m_legendRecv->setObjectName(QStringLiteral("legendRecv"));
    m_legendRecv->setProperty("sourceText", QStringLiteral("↓ 接收"));
    logHeaderLayout->addWidget(m_legendSend);
    logHeaderLayout->addWidget(m_legendRecv);
    logHeaderLayout->addStretch(1);

    m_logMeta = new QLabel(T("收 %1 B · 发 %2 B").arg(0).arg(0), m_logHeader);
    m_logMeta->setObjectName(QStringLiteral("logMeta"));
    logHeaderLayout->addWidget(m_logMeta);
    logLayout->addWidget(m_logHeader);
    logLayout->addWidget(m_log, 1);

    m_sendWrap = new QWidget(content);
    m_sendWrap->setObjectName(QStringLiteral("sendCard"));
    m_sendWrap->setAttribute(Qt::WA_StyledBackground, true);
    auto* sendLayout = new QVBoxLayout(m_sendWrap);
    sendLayout->setContentsMargins(0, 0, 0, 0);
    sendLayout->setSpacing(0);

    m_sendHeader = new QWidget(m_sendWrap);
    m_sendHeader->setObjectName(QStringLiteral("cardHeader"));
    m_sendHeader->setAttribute(Qt::WA_StyledBackground, true);
    m_sendHeader->setMinimumHeight(36);
    auto* headerLayout = new QHBoxLayout(m_sendHeader);
    headerLayout->setContentsMargins(12, 0, 12, 0);
    headerLayout->setSpacing(8);

    auto* paneTitle = new QLabel(QStringLiteral("发报窗"), m_sendHeader);
    paneTitle->setObjectName(QStringLiteral("paneTitle"));
    headerLayout->addWidget(paneTitle);
    headerLayout->addSpacing(4);

    m_sendMetrics = new QLabel(QStringLiteral("[行 1，字节 1 (1)]"), m_sendHeader);
    m_sendMetrics->setObjectName(QStringLiteral("paneMetrics"));
    headerLayout->addWidget(m_sendMetrics);
    headerLayout->addStretch(1);

    auto* modeLabel = new QLabel(T("模式"), m_sendHeader);
    modeLabel->setObjectName(QStringLiteral("sendUtilityLabel"));
    modeLabel->setProperty("sourceText", QStringLiteral("模式"));
    headerLayout->addWidget(modeLabel);
    m_sendModeBox = new QComboBox(m_sendHeader);
    m_sendModeBox->setObjectName(QStringLiteral("sendUtilityCombo"));
    m_sendModeBox->addItem(T("单行循环"), 0);
    m_sendModeBox->addItem(T("多行循环"), 1);
    m_sendModeBox->setToolTip(T("循环发送模式"));
    m_sendModeBox->setMinimumWidth(86);
    headerLayout->addWidget(m_sendModeBox);

    auto* intervalLabel = new QLabel(T("间隔"), m_sendHeader);
    intervalLabel->setObjectName(QStringLiteral("sendUtilityLabel"));
    intervalLabel->setProperty("sourceText", QStringLiteral("间隔"));
    headerLayout->addWidget(intervalLabel);
    m_sendIntervalBox = new QSpinBox(m_sendHeader);
    m_sendIntervalBox->setObjectName(QStringLiteral("sendUtilitySpin"));
    m_sendIntervalBox->setRange(20, 108000000);
    m_sendIntervalBox->setSingleStep(100);
    m_sendIntervalBox->setSuffix(QStringLiteral(" ms"));
    m_sendIntervalBox->setKeyboardTracking(false);
    m_sendIntervalBox->setFixedWidth(94);
    m_sendIntervalBox->setToolTip(T("循环发送间隔"));
    headerLayout->addWidget(m_sendIntervalBox);

    m_sendAdvancedButton = new QToolButton(m_sendHeader);
    m_sendAdvancedButton->setObjectName(QStringLiteral("sendUtilityButton"));
    m_sendAdvancedButton->setText(T("高级"));
    m_sendAdvancedButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_sendAdvancedButton->setToolTip(T("高级发送设置 (F6)"));
    m_sendAdvancedButton->setCursor(Qt::PointingHandCursor);
    connect(m_sendAdvancedButton, &QToolButton::clicked, this,
            &MainWindow::onShowSendSettings);
    headerLayout->addWidget(m_sendAdvancedButton);

    m_sendChecksumButton = new QToolButton(m_sendHeader);
    m_sendChecksumButton->setObjectName(QStringLiteral("sendChecksumButton"));
    m_sendChecksumButton->setText(T("校验和"));
    m_sendChecksumButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    m_sendChecksumButton->setPopupMode(QToolButton::InstantPopup);
    m_sendChecksumButton->setToolTip(T("添加校验"));
    m_sendChecksumButton->setCursor(Qt::PointingHandCursor);
    headerLayout->addWidget(m_sendChecksumButton);

    m_paneCollapse = new QToolButton(m_sendHeader);
    m_paneCollapse->setObjectName(QStringLiteral("paneButton"));
    m_paneCollapse->setProperty("role", QStringLiteral("sendCollapse"));
    m_paneCollapse->setIconSize(QSize(20, 20));
    m_paneCollapse->setToolTip(QStringLiteral("折叠/展开发报窗"));
    m_paneCollapse->setCursor(Qt::PointingHandCursor);
    connect(m_paneCollapse, &QToolButton::clicked, this, [this] {
        setSendPaneCollapsed(!m_sendCollapsed);
    });
    headerLayout->addWidget(m_paneCollapse);

    m_paneClose = new QToolButton(m_sendHeader);
    m_paneClose->setObjectName(QStringLiteral("paneButton"));
    m_paneClose->setProperty("role", QStringLiteral("sendClose"));
    m_paneClose->setIconSize(QSize(20, 20));
    m_paneClose->setToolTip(QStringLiteral("隐藏发报窗（F4）"));
    m_paneClose->setCursor(Qt::PointingHandCursor);
    connect(m_paneClose, &QToolButton::clicked, this, [this] { onToggleSendPane(false); });
    headerLayout->addWidget(m_paneClose);

    sendLayout->addWidget(m_sendHeader);
    sendLayout->addWidget(m_send, 1);

    m_splitter = new QSplitter(Qt::Vertical, content);
    m_splitter->setObjectName(QStringLiteral("mainSplitter"));
    m_splitter->addWidget(m_logCard);
    m_splitter->addWidget(m_sendWrap);
    m_splitter->setStretchFactor(0, 4);
    m_splitter->setStretchFactor(1, 0);
    m_splitter->setChildrenCollapsible(false);
    m_splitter->setHandleWidth(8);
    m_splitter->setSizes({600, 186});
    contentLayout->addWidget(m_splitter, 1);
    rootLayout->addWidget(content, 1);

    setCentralWidget(central);

    m_cycleTimer = new QTimer(this);
    m_cycleTimer->setTimerType(Qt::PreciseTimer);
    m_triggerTimer = new QTimer(this);
    m_triggerTimer->setSingleShot(true);
    m_autoSaveTimer = new QTimer(this);
    m_lockTimer = new QTimer(this);
    m_lockTimer->setInterval(400);
    connect(m_lockTimer, &QTimer::timeout, this, &MainWindow::onUpdateLockIndicators);
    m_lockTimer->start();
}

void MainWindow::showEvent(QShowEvent* event)
{
    QMainWindow::showEvent(event);
    applyRoundedCorners();

    // 串口列表在窗口真正显示后再填充：构造期改 QComboBox 的
    // enabled/currentIndex 会触发 QStyleSheetStyle 重抛光，Qt 6.8 下会崩。
    static bool firstShow = true;
    if (firstShow) {
        firstShow = false;
        QTimer::singleShot(0, this, [this] {
            refreshComboPorts();
            loadPortConfig(m_curCom);
            updateUiState();
            updateStatus();
            if (m_send != nullptr)
                m_send->setFocus(Qt::OtherFocusReason);
        });
    }
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange && m_titleBar)
        m_titleBar->setMaximized(isMaximized());
    // 切回窗口时重新探测串口（插拔 USB 转串口后无需手动刷新）
    if (event->type() == QEvent::ActivationChange && isActiveWindow()) {
        if (!m_initialFocusDone) {
            m_initialFocusDone = true;
            QTimer::singleShot(0, this, [this] {
                if (m_send != nullptr)
                    m_send->setFocus(Qt::OtherFocusReason);
            });
        }
        if (m_portBox != nullptr && !m_serial.isOpen(m_curCom))
            refreshComboPorts();
    }
    QMainWindow::changeEvent(event);
}

void MainWindow::applyRoundedCorners()
{
#ifdef Q_OS_WIN
    HWND hwnd = reinterpret_cast<HWND>(winId());
    if (hwnd == nullptr)
        return;
    const DWORD preference = 2; // DWMWCP_ROUND
    ::DwmSetWindowAttribute(hwnd, 33, &preference, sizeof(preference));
    BOOL dark = (theme::ThemeManager::instance().variant() == theme::Variant::Dark) ? TRUE : FALSE;
    ::DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
#endif
}

bool MainWindow::nativeEvent(const QByteArray& eventType, void* message, qintptr* result)
{
#ifdef Q_OS_WIN
    auto* msg = static_cast<MSG*>(message);
    if (msg->message == WM_NCHITTEST && !isMaximized()) {
        const POINT p = {GET_X_LPARAM(msg->lParam), GET_Y_LPARAM(msg->lParam)};
        RECT r{};
        if (::GetWindowRect(reinterpret_cast<HWND>(winId()), &r)) {
            const bool onLeft = p.x >= r.left && p.x < r.left + kResizeBorder;
            const bool onRight = p.x < r.right && p.x >= r.right - kResizeBorder;
            const bool onTop = p.y >= r.top && p.y < r.top + kResizeBorder;
            const bool onBottom = p.y < r.bottom && p.y >= r.bottom - kResizeBorder;
            if (onTop && onLeft) {
                *result = HTTOPLEFT;
                return true;
            }
            if (onTop && onRight) {
                *result = HTTOPRIGHT;
                return true;
            }
            if (onBottom && onLeft) {
                *result = HTBOTTOMLEFT;
                return true;
            }
            if (onBottom && onRight) {
                *result = HTBOTTOMRIGHT;
                return true;
            }
            if (onLeft) {
                *result = HTLEFT;
                return true;
            }
            if (onRight) {
                *result = HTRIGHT;
                return true;
            }
            if (onTop) {
                *result = HTTOP;
                return true;
            }
            if (onBottom) {
                *result = HTBOTTOM;
                return true;
            }
        }
    }
#endif
    return QMainWindow::nativeEvent(eventType, message, result);
}

void MainWindow::onMinimize()
{
    showMinimized();
}

void MainWindow::onMaximizeRestore()
{
    if (isMaximized())
        showNormal();
    else
        showMaximized();
}

// ---------------------------------------------------------------------------
// 菜单
// ---------------------------------------------------------------------------

void MainWindow::buildMenus()
{
    // ---- 文件 ----
    QMenu* fileMenu = m_menuBar->addMenu(QStringLiteral("文件(&F)"));
    fileMenu->addAction(QStringLiteral("打开监视报文(&O)…"), QKeySequence::Open, this,
                        &MainWindow::onOpenLog);
    fileMenu->addAction(QStringLiteral("保存监视报文(&S)…"), QKeySequence::Save, this,
                        &MainWindow::onSaveLog);
    fileMenu->addAction(QStringLiteral("定时保存、清除(&T)…"), this, &MainWindow::onShowAutoSave);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("打开发送报文(&F)"), this, &MainWindow::onOpenSendFile);
    fileMenu->addAction(QStringLiteral("保存发送报文(&A)"), this, &MainWindow::onSaveSendFile);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("打印(&P)…"), QKeySequence::Print, this,
                        &MainWindow::onPrintLog);
    fileMenu->addAction(QStringLiteral("打印预览(&V)"), this, &MainWindow::onPrintPreview);
    fileMenu->addSeparator();
    m_recentMenu = fileMenu->addMenu(QStringLiteral("最近打开"));
    for (int i = 0; i < kRecentMax; ++i) {
        auto* action = new QAction(this);
        action->setVisible(false);
        connect(action, &QAction::triggered, this, [this, i] { onOpenRecent(i); });
        m_recentMenu->addAction(action);
        m_recentActions[i] = action;
    }
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("退出(&X)"), QKeySequence::Quit, this, &QWidget::close);

    // ---- 编辑 ----
    QMenu* editMenu = m_menuBar->addMenu(QStringLiteral("编辑(&E)"));
    editMenu->addAction(QStringLiteral("撤消(&U)"), QKeySequence::Undo, this,
                        &MainWindow::onEditUndo);
    editMenu->addSeparator();
    editMenu->addAction(QStringLiteral("剪切(&T)"), QKeySequence::Cut, this,
                        &MainWindow::onEditCut);
    editMenu->addAction(QStringLiteral("复制(&C)"), QKeySequence::Copy, this,
                        &MainWindow::onEditCopy);
    editMenu->addAction(QStringLiteral("粘贴(&P)"), QKeySequence::Paste, this,
                        &MainWindow::onEditPaste);
    editMenu->addSeparator();
    editMenu->addAction(QStringLiteral("全选(&L)"), QKeySequence::SelectAll, this,
                        &MainWindow::onEditSelectAll);
    editMenu->addSeparator();
    editMenu->addAction(QStringLiteral("查找(&F)…"), QKeySequence::Find, this,
                        &MainWindow::onFind);
    QAction* findNext = editMenu->addAction(QStringLiteral("查找下一个(&I)"), this,
                                            &MainWindow::onFindNext);
    findNext->setShortcut(QKeySequence(Qt::Key_F3));

    // ---- 视图 ----
    QMenu* viewMenu = m_menuBar->addMenu(QStringLiteral("视图(&V)"));
    m_pauseAction = viewMenu->addAction(QStringLiteral("暂停报文显示(&P)"));
    m_pauseAction->setCheckable(true);
    m_pauseAction->setShortcut(QKeySequence(Qt::Key_Pause));
    viewMenu->addAction(QStringLiteral("报文过滤设置(&F)…"), this, &MainWindow::onShowFilterSettings);
    viewMenu->addSeparator();
    m_portLabelAction = viewMenu->addAction(QStringLiteral("显示端口(&P)"));
    m_portLabelAction->setCheckable(true);
    m_sendDisplayAction = viewMenu->addAction(QStringLiteral("显示发送报文(&D)"));
    m_sendDisplayAction->setCheckable(true);
    m_timeAction = viewMenu->addAction(QStringLiteral("显示时间(&T)"));
    m_timeAction->setCheckable(true);
    m_dirAction = viewMenu->addAction(QStringLiteral("显示收发方向(&R)"));
    m_dirAction->setCheckable(true);
    viewMenu->addAction(QStringLiteral("清除监视窗报文(&C)"), QKeySequence(QStringLiteral("Ctrl+D")),
                        this, &MainWindow::onClearLog);
    m_readOnlyAction = viewMenu->addAction(QStringLiteral("只读(&Y)"));
    m_readOnlyAction->setCheckable(true);
    m_readOnlyAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+R")));
    m_wrapAction = viewMenu->addAction(QStringLiteral("自动换行(&W)"));
    m_wrapAction->setCheckable(true);
    viewMenu->addSeparator();

    // 整窗界面比例：缩放字体、控件高度、图标、间距和 QSS 像素。
    QMenu* scaleMenu = viewMenu->addMenu(QStringLiteral("界面大小"));
    m_uiScaleGroup = new QActionGroup(this);
    m_uiScaleGroup->setExclusive(true);
    const int currentScale = theme::ThemeManager::instance().uiScale();
    for (const int percent : {90, 100, 110, 120}) {
        QAction* action =
            scaleMenu->addAction(QStringLiteral("%1%").arg(percent));
        action->setCheckable(true);
        action->setData(percent);
        action->setChecked(percent == currentScale);
        m_uiScaleGroup->addAction(action);
    }
    connect(m_uiScaleGroup, &QActionGroup::triggered, this, [](QAction* action) {
        if (action != nullptr)
            theme::ThemeManager::instance().setUiScale(action->data().toInt(), true);
    });

    // 语言（新增）
    QMenu* langMenu = viewMenu->addMenu(QStringLiteral("语言"));
    auto* langGroup = new QActionGroup(this);
    langGroup->setExclusive(true);
    m_langZhAction = langMenu->addAction(QStringLiteral("中文"));
    m_langEnAction = langMenu->addAction(QStringLiteral("English"));
    int langIndex = 0;
    for (QAction* action : {m_langZhAction, m_langEnAction}) {
        action->setCheckable(true);
        action->setData(langIndex);
        langGroup->addAction(action);
        ++langIndex;
    }
    connect(langGroup, &QActionGroup::triggered, this, [this](QAction* action) {
        onLanguageAction(action != nullptr ? action->data().toInt() : 0);
    });

    // 主题（新增）
    m_themeGroup = new QActionGroup(this);
    m_themeGroup->setExclusive(true);
    m_themeAuto = viewMenu->addAction(QStringLiteral("主题跟随系统"));
    m_themeLight = viewMenu->addAction(QStringLiteral("浅色主题"));
    m_themeDark = viewMenu->addAction(QStringLiteral("深色主题"));
    int idx = 0;
    for (QAction* action : {m_themeAuto, m_themeLight, m_themeDark}) {
        action->setCheckable(true);
        action->setData(idx);
        m_themeGroup->addAction(action);
        ++idx;
    }

    // ---- 工具 ----
    QMenu* toolMenu = m_menuBar->addMenu(QStringLiteral("工具(&T)"));
    m_openAction = toolMenu->addAction(QStringLiteral("打开串口(&O)"));
    m_openAction->setShortcut(QKeySequence(Qt::Key_F5));
    connect(m_openAction, &QAction::triggered, this, &MainWindow::onToggleOpen);
    m_defaultParamsAction = toolMenu->addAction(QStringLiteral("默认参数(&D)"), this,
                                                &MainWindow::onDefaultParams);
    QAction* refreshPorts = toolMenu->addAction(QStringLiteral("刷新串口列表(&L)"), this,
                                                &MainWindow::onRefreshPorts);
    refreshPorts->setShortcut(QKeySequence(Qt::Key_F7));
    toolMenu->addSeparator();
    m_sendLineAction = toolMenu->addAction(QStringLiteral("手动单行发报(&W)"));
    m_sendLineAction->setShortcuts({QKeySequence(Qt::Key_F2),
                                    QKeySequence(QStringLiteral("Ctrl+Return"))});
    connect(m_sendLineAction, &QAction::triggered, this, &MainWindow::onSendCurrentLine);
    m_toNextAction = toolMenu->addAction(QStringLiteral("发送后跳到下行(&N)"));
    m_toNextAction->setCheckable(true);
    toolMenu->addSeparator();
    m_asciiRecvAction = toolMenu->addAction(QStringLiteral("ASC模式接收(&R)"));
    m_asciiRecvAction->setCheckable(true);
    m_asciiSendAction = toolMenu->addAction(QStringLiteral("ASC模式发送(&S)"));
    m_asciiSendAction->setCheckable(true);
    QMenu* ascSendMenu = toolMenu->addMenu(QStringLiteral("ASC模式发送时"));
    m_stxAction = ascSendMenu->addAction(QStringLiteral("加 STX(0x02)"));
    m_stxAction->setCheckable(true);
    m_etxAction = ascSendMenu->addAction(QStringLiteral("加 ETX(0x03)"));
    m_etxAction->setCheckable(true);
    m_enterAction = ascSendMenu->addAction(QStringLiteral("加回车"));
    m_enterAction->setCheckable(true);
    m_echoAction = ascSendMenu->addAction(QStringLiteral("加换行"));
    m_echoAction->setCheckable(true);
    toolMenu->addSeparator();
    m_cycleAction = toolMenu->addAction(QStringLiteral("循环发送(&C)"));
    m_cycleAction->setCheckable(true);
    m_triggerAction = toolMenu->addAction(QStringLiteral("触发模式发送(&T)"));
    m_triggerAction->setCheckable(true);
    QAction* advance = toolMenu->addAction(QStringLiteral("循环或触发发送设置(&A)…"), this,
                                           &MainWindow::onShowSendSettings);
    advance->setShortcut(QKeySequence(Qt::Key_F6));
    toolMenu->addSeparator();
    toolMenu->addAction(QStringLiteral("转发设置(&Z)…"), this, &MainWindow::onShowTransmitSettings);
    toolMenu->addSeparator();
    m_aiControlAction = toolMenu->addAction(QStringLiteral("允许 AI 控制（本会话）"));
    m_aiControlAction->setCheckable(true);
    m_aiControlAction->setToolTip(QStringLiteral("允许本机 AI 通过 MCP 控制串口和发报窗"));

    // ---- 添加校验 ----
    QMenu* csMenu = m_menuBar->addMenu(QStringLiteral("添加校验(&P)"));
    m_sendChecksumMenu = new QMenu(this);
    const struct {
        int mode;
        const char* name;
        const char* shortcut;
    } checks[] = {
        {checksum::AddSum, "累加和(&C)", "Ctrl+F11"},
        {checksum::AddSumWord, "保留高位的累加和(&H)", nullptr},
        {checksum::ModbusCrc16, "MODBUS规约CRC(&M)", "Ctrl+M"},
        {checksum::CcittCrc16, "CCITT标准16位CRC(&O)", nullptr},
        {checksum::CcittCrc8, "CCITT标准8位CRC(&D)", nullptr},
        {checksum::AnsiCrc16, "ANSI标准16位CRC(&A)", nullptr},
    };
    for (const auto& c : checks) {
        auto* action = new QAction(QString::fromUtf8(c.name), this);
        if (c.shortcut != nullptr)
            action->setShortcut(QKeySequence(QString::fromLatin1(c.shortcut)));
        connect(action, &QAction::triggered, this,
                [this, mode = c.mode] { onChecksumTriggered(mode); });
        csMenu->addAction(action);
        m_sendChecksumMenu->addAction(action);
    }
    auto* cdt = new QAction(QStringLiteral("CDT规约CRC(&T)"), this);
    cdt->setEnabled(false);
    cdt->setToolTip(QStringLiteral("原版未实现此校验，保留菜单项占位"));
    csMenu->addAction(cdt);
    m_sendChecksumMenu->addAction(cdt);
    if (m_sendChecksumButton != nullptr)
        m_sendChecksumButton->setMenu(m_sendChecksumMenu);

    // ---- 窗口 ----
    QMenu* windowMenu = m_menuBar->addMenu(QStringLiteral("窗口(&W)"));
    m_toolBarAction = windowMenu->addAction(QStringLiteral("工具栏(&T)"));
    m_toolBarAction->setCheckable(true);
    m_toolBarAction->setChecked(true);
    m_statusBarAction = windowMenu->addAction(QStringLiteral("状态栏(&S)"));
    m_statusBarAction->setCheckable(true);
    m_statusBarAction->setChecked(true);
    windowMenu->addSeparator();
    m_paneAction = windowMenu->addAction(QStringLiteral("发报窗(&W)"));
    m_paneAction->setCheckable(true);
    m_paneAction->setChecked(true);
    m_paneAction->setShortcut(QKeySequence(Qt::Key_F4));
    m_configBarAction = windowMenu->addAction(QStringLiteral("串口设置栏(&C)"));
    m_configBarAction->setCheckable(true);
    m_configBarAction->setChecked(true);
    m_configBarAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+B")));
    windowMenu->addSeparator();
    m_topMostAction = windowMenu->addAction(QStringLiteral("总在最上面(&A)"));
    m_topMostAction->setCheckable(true);
    m_topMostAction->setShortcut(QKeySequence(QStringLiteral("Ctrl+T")));
    windowMenu->addSeparator();
    windowMenu->addAction(QStringLiteral("居中(&G)"), this, [this] { onWindowLayout(0); });
    QMenu* halfMenu = windowMenu->addMenu(QStringLiteral("窗口位于屏幕"));
    const struct {
        const char* name;
        int layout;
    } halfs[] = {{"上 半 部", 1}, {"下 半 部", 2}, {"左 半 部", 3}, {"右 半 部", 4}};
    for (const auto& hlf : halfs) {
        connect(halfMenu->addAction(QString::fromUtf8(hlf.name)), &QAction::triggered, this,
                [this, layout = hlf.layout] { onWindowLayout(layout); });
    }

    // ---- 帮助 ----
    QMenu* helpMenu = m_menuBar->addMenu(QStringLiteral("帮助(&H)"));
    helpMenu->addAction(QStringLiteral("使用说明"), this, &MainWindow::onShowUsage);
    helpMenu->addAction(QStringLiteral("关于 NSCC(&A)…"), this, &MainWindow::onShowAbout);
}

void MainWindow::buildActionRail()
{
    auto* layout = static_cast<QHBoxLayout*>(m_actionRail->layout());
    const QColor ink = theme::ThemeManager::instance().color(theme::TextSecondary);
    const int px = theme::ThemeManager::instance().iconPx();

    auto addRailButton = [this, layout, px](QAction* action) {
        if (action == nullptr)
            return;
        auto* button = new QToolButton(m_actionRail);
        button->setObjectName(QStringLiteral("railButton"));
        button->setDefaultAction(action);
        button->setToolButtonStyle(Qt::ToolButtonIconOnly);
        const int side = theme::ThemeManager::instance().scaled(36);
        button->setFixedSize(side, side);
        button->setIconSize(QSize(px, px));
        button->setCursor(Qt::PointingHandCursor);
        button->setAutoRaise(true);
        button->setAccessibleName(action->toolTip().isEmpty() ? action->text()
                                                              : action->toolTip());
        button->setAccessibleDescription(action->toolTip());
        layout->addWidget(button, 0, Qt::AlignVCenter);
        m_railButtons.append(button);
    };
    auto addSeparator = [this, layout] {
        auto* line = new QFrame(m_actionRail);
        line->setObjectName(QStringLiteral("railSeparator"));
        line->setFrameShape(QFrame::NoFrame);
        line->setFixedWidth(1);
        line->setFixedHeight(20);
        line->setAttribute(Qt::WA_StyledBackground, true);
        layout->addWidget(line, 0, Qt::AlignVCenter);
    };

    m_saveAction = new QAction(toolicons::icon(toolicons::Save, ink),
                               QStringLiteral("保存"), this);
    m_saveAction->setToolTip(QStringLiteral("保存监视报文 (Ctrl+S)"));
    connect(m_saveAction, &QAction::triggered, this, &MainWindow::onSaveLog);

    m_paneAction->setIcon(toolicons::icon(toolicons::Pane, ink));
    m_paneAction->setToolTip(QStringLiteral("显示/隐藏发报窗 (F4)"));

    m_openAction->setIcon(toolicons::icon(toolicons::Play, ink));
    m_openAction->setToolTip(QStringLiteral("打开串口 (F5)"));

    m_pauseAction->setIcon(toolicons::icon(toolicons::Pause, ink));
    m_pauseAction->setToolTip(QStringLiteral("暂停/继续报文显示 (Pause)"));

    m_clearAction = new QAction(toolicons::icon(toolicons::Clear, ink),
                                QStringLiteral("清除"), this);
    m_clearAction->setToolTip(QStringLiteral("清除监视窗报文 (Ctrl+D)"));
    connect(m_clearAction, &QAction::triggered, this, &MainWindow::onClearLog);

    m_filterAction = new QAction(toolicons::icon(toolicons::Filter, ink),
                                 QStringLiteral("过滤"), this);
    m_filterAction->setToolTip(QStringLiteral("报文过滤设置"));
    connect(m_filterAction, &QAction::triggered, this, &MainWindow::onShowFilterSettings);

    m_sendLineAction->setIcon(toolicons::icon(toolicons::SendLine, ink));
    m_sendLineAction->setToolTip(QStringLiteral("发送当前行 (F2 / Ctrl+Enter)"));
    m_cycleAction->setIcon(toolicons::icon(toolicons::Loop, ink));
    m_cycleAction->setToolTip(QStringLiteral("循环发送 (F6 设置)"));
    m_triggerAction->setIcon(toolicons::icon(toolicons::Trigger, ink));
    m_triggerAction->setToolTip(QStringLiteral("触发模式发送 (F6 设置)"));
    m_asciiRecvAction->setIcon(toolicons::icon(toolicons::AscRecv, ink));
    m_asciiRecvAction->setToolTip(QStringLiteral("ASCII 模式接收"));
    m_asciiSendAction->setIcon(toolicons::icon(toolicons::AscSend, ink));
    m_asciiSendAction->setToolTip(QStringLiteral("ASCII 模式发送"));

    addRailButton(m_openAction);
    addRailButton(m_pauseAction);
    addRailButton(m_clearAction);
    addRailButton(m_filterAction);
    addSeparator();
    addRailButton(m_sendLineAction);
    addRailButton(m_cycleAction);
    addRailButton(m_triggerAction);
    addSeparator();
    addRailButton(m_asciiRecvAction);
    addRailButton(m_asciiSendAction);
    layout->addStretch(1);
    addSeparator();
    addRailButton(m_aiControlAction);
    addRailButton(m_saveAction);
}

void MainWindow::buildConfigBar()
{
    auto* layout = new QHBoxLayout(m_configBar);
    layout->setContentsMargins(12, 4, 12, 4);
    layout->setSpacing(5);

    m_portBox = new PopupDownComboBox(m_configBar);
    m_baudBox = new PopupDownComboBox(m_configBar);
    m_parityBox = new PopupDownComboBox(m_configBar);
    m_dataBox = new PopupDownComboBox(m_configBar);
    m_stopBox = new PopupDownComboBox(m_configBar);
    m_rtoBox = new PopupDownComboBox(m_configBar);
    m_portBox->setObjectName(QStringLiteral("portBox"));
    m_baudBox->setObjectName(QStringLiteral("baudBox"));
    m_parityBox->setObjectName(QStringLiteral("parityBox"));
    m_dataBox->setObjectName(QStringLiteral("dataBox"));
    m_stopBox->setObjectName(QStringLiteral("stopBox"));
    m_rtoBox->setObjectName(QStringLiteral("rtoBox"));

    m_baudBox->addItems(params::baudNames());
    m_parityBox->addItems(params::parityNames());
    m_dataBox->addItems(params::dataBitsNames());
    m_stopBox->addItems(params::stopBitsNames());

    for (int i = 0; i < params::rtoCount(); ++i)
        m_rtoBox->addItem(QString::number(params::rtoFromIndex(i)));

    // 串口列表由 refreshComboPorts() 按实际检测结果填充，不再固定 255 项
    m_portBox->setMaxVisibleItems(8);

    m_baudBox->setCurrentIndex(params::baudIndex(115200));

    const struct {
        QComboBox* box;
        const char* tip;
    } tooltips[] = {
        {m_portBox, "串口号"},
        {m_baudBox, "波特率"},
        {m_parityBox, "校验位"},
        {m_dataBox, "数据位"},
        {m_stopBox, "停止位"},
        {m_rtoBox, "读间隔超时 RTO(ms)"},
    };
    for (const auto& target : tooltips)
        target.box->setToolTip(T(target.tip));

    auto addLabel = [this, layout](const char* source) {
        auto* label = new QLabel(T(source), m_configBar);
        label->setObjectName(QStringLiteral("inlineFieldLabel"));
        label->setProperty("sourceText", QString::fromUtf8(source));
        layout->addWidget(label);
    };
    auto addField = [this, layout, &addLabel](const char* source, QComboBox* box) {
        addLabel(source);
        layout->addWidget(box);
    };
    auto addSeparator = [this, layout] {
        auto* line = new QFrame(m_configBar);
        line->setObjectName(QStringLiteral("vSep"));
        line->setFrameShape(QFrame::NoFrame);
        line->setFixedSize(1, theme::ThemeManager::instance().scaled(16));
        line->setAttribute(Qt::WA_StyledBackground, true);
        layout->addWidget(line);
    };

    // 刷新按钮：紧贴串口下拉框右侧，插拔设备后点一下即可重新枚举
    m_refreshPortsButton = new QToolButton(m_configBar);
    m_refreshPortsButton->setObjectName(QStringLiteral("refreshPorts"));
    const int refreshSide = theme::ThemeManager::instance().scaled(24);
    m_refreshPortsButton->setFixedSize(refreshSide, refreshSide);
    m_refreshPortsButton->setIconSize(
        QSize(theme::ThemeManager::instance().iconPx(), theme::ThemeManager::instance().iconPx()));
    m_refreshPortsButton->setCursor(Qt::PointingHandCursor);
    m_refreshPortsButton->setToolTip(T("刷新串口列表 (F7)"));
    m_refreshPortsButton->setIcon(toolicons::icon(
        toolicons::Refresh, theme::ThemeManager::instance().color(theme::TextSecondary)));
    connect(m_refreshPortsButton, &QToolButton::clicked, this, &MainWindow::onRefreshPorts);

    addLabel("串口");
    layout->addWidget(m_portBox);
    layout->addWidget(m_refreshPortsButton);
    addSeparator();
    addField("波特率", m_baudBox);
    addField("校验", m_parityBox);
    addField("数据位", m_dataBox);
    addField("停止位", m_stopBox);
    addSeparator();
    addField("RTO", m_rtoBox);
    layout->addStretch(1);
    updateConfigControlWidths();
}

void MainWindow::updateConfigControlWidths()
{
    const auto& tm = theme::ThemeManager::instance();
    const auto fit = [&tm](QComboBox* box, int minimumWidth) {
        if (box == nullptr)
            return;
        // 主题 QSS 的 repolish 可能滞后一帧，直接使用同一套缩放后的 UI 字体测宽。
        const QFontMetrics metrics(tm.uiFont());
        int textWidth = 0;
        for (int i = 0; i < box->count(); ++i)
            textWidth = qMax(textWidth, metrics.horizontalAdvance(box->itemText(i)));
        // 左右内边距、下拉箭头以及高 DPI 下 QStyle 的额外取整空间。
        const int width = qMax(tm.scaled(minimumWidth), textWidth + tm.scaled(46));
        box->setFixedWidth(width);
    };

    fit(m_portBox, 54);
    fit(m_baudBox, 72);
    fit(m_parityBox, 64);
    fit(m_dataBox, 44);
    fit(m_stopBox, 44);
    fit(m_rtoBox, 52);
}

void MainWindow::buildStatusBar()
{
    auto* bar = statusBar();
    bar->setSizeGripEnabled(false);

    auto mk = [this, bar](const QString& objectName) {
        auto* label = new QLabel(bar);
        label->setObjectName(objectName);
        return label;
    };

    m_stateDot = mk(QStringLiteral("statusDot"));
    m_stateChip = mk(QStringLiteral("statusText"));
    m_capsChip = mk(QStringLiteral("lockCell"));
    m_numChip = mk(QStringLiteral("lockCell"));
    m_scrollChip = mk(QStringLiteral("lockCell"));
    m_aiChip = mk(QStringLiteral("aiChip"));

    m_capsChip->setText(T("大写"));
    m_numChip->setText(T("数字"));
    m_scrollChip->setText(T("滚动"));
    m_capsChip->setAlignment(Qt::AlignCenter);
    m_numChip->setAlignment(Qt::AlignCenter);
    m_scrollChip->setAlignment(Qt::AlignCenter);
    m_aiChip->setAlignment(Qt::AlignCenter);
    m_aiChip->setText(T("AI 可控"));
    m_aiChip->setProperty("sourceText", QStringLiteral("AI 可控"));
    m_aiChip->setVisible(false);

    m_stateDot->setProperty("state", QStringLiteral("idle"));
    bar->addWidget(m_stateDot);
    bar->addWidget(m_stateChip, 1);
    bar->addPermanentWidget(m_aiChip);
    bar->addPermanentWidget(m_capsChip);
    bar->addPermanentWidget(m_numChip);
    bar->addPermanentWidget(m_scrollChip);

    onUpdateLockIndicators();
}

void MainWindow::connectSignals()
{
    connect(&m_serial, &SerialManager::portOpened, this, &MainWindow::onPortOpened);
    connect(&m_serial, &SerialManager::portClosed, this, &MainWindow::onPortClosed);
    connect(&m_serial, &SerialManager::portError, this, &MainWindow::onPortError);
    connect(&m_serial, &SerialManager::dataBurst, this, &MainWindow::onDataBurst);

    connect(m_portBox, &QComboBox::currentIndexChanged, this, &MainWindow::onPortBoxChanged);
    connect(m_send, &SendPane::cursorInfoChanged, this, &MainWindow::onCursorInfo);
    connect(m_send, &SendPane::sendRequested, this, &MainWindow::onSendCurrentLine);
    connect(m_send, &SendPane::validationFailed, this, &MainWindow::onValidationFailed);
    connect(m_sendModeBox, QOverload<int>::of(&QComboBox::currentIndexChanged), this,
            &MainWindow::onQuickSendModeChanged);
    connect(m_sendIntervalBox, QOverload<int>::of(&QSpinBox::valueChanged), this,
            &MainWindow::onQuickSendIntervalChanged);
    connect(m_sendIntervalBox, &QSpinBox::editingFinished, this,
            &MainWindow::onQuickSendIntervalCommitted);
    connect(m_cycleTimer, &QTimer::timeout, this, &MainWindow::onCycleTimeout);
    connect(m_triggerTimer, &QTimer::timeout, this, &MainWindow::onTriggerTimeout);
    connect(m_autoSaveTimer, &QTimer::timeout, this, &MainWindow::onAutoSaveTimeout);

    connect(m_titleBar, &TitleBar::minimizeRequested, this, &MainWindow::onMinimize);
    connect(m_titleBar, &TitleBar::maximizeRestoreRequested, this, &MainWindow::onMaximizeRestore);
    connect(m_titleBar, &TitleBar::closeRequested, this, &QWidget::close);
    connect(m_splitter, &QSplitter::splitterMoved, this, [this] {
        if (!m_sendCollapsed)
            captureSendPaneHeight();
    });

    connect(m_paneAction, &QAction::toggled, this, &MainWindow::onToggleSendPane);
    connect(m_aiControlAction, &QAction::toggled, this, &MainWindow::onToggleAiControl);
    connect(m_toolBarAction, &QAction::toggled, this, &MainWindow::onToggleToolBar);
    connect(m_statusBarAction, &QAction::toggled, this, &MainWindow::onToggleStatusBar);
    connect(m_configBarAction, &QAction::toggled, this, &MainWindow::onToggleConfigBar);

    connect(m_cycleAction, &QAction::toggled, this, &MainWindow::onToggleCycle);
    connect(m_triggerAction, &QAction::toggled, this, &MainWindow::onToggleTrigger);
    connect(m_pauseAction, &QAction::toggled, this, &MainWindow::onTogglePause);
    connect(m_asciiRecvAction, &QAction::toggled, this, &MainWindow::onToggleAsciiRecv);
    connect(m_asciiSendAction, &QAction::toggled, this, &MainWindow::onToggleAsciiSend);
    connect(m_topMostAction, &QAction::toggled, this, &MainWindow::onToggleTopMost);
    connect(m_readOnlyAction, &QAction::toggled, this, &MainWindow::onToggleReadOnly);
    connect(m_wrapAction, &QAction::toggled, this, &MainWindow::onToggleWrap);
    connect(m_timeAction, &QAction::toggled, this, &MainWindow::onToggleTime);
    connect(m_portLabelAction, &QAction::toggled, this, &MainWindow::onTogglePortLabel);
    connect(m_dirAction, &QAction::toggled, this, &MainWindow::onToggleDir);
    connect(m_sendDisplayAction, &QAction::toggled, this, &MainWindow::onToggleSendDisplay);
    connect(m_toNextAction, &QAction::toggled, this, &MainWindow::onToggleToNext);
    connect(m_stxAction, &QAction::toggled, this, &MainWindow::onToggleAddStx);
    connect(m_etxAction, &QAction::toggled, this, &MainWindow::onToggleAddEtx);
    connect(m_enterAction, &QAction::toggled, this, &MainWindow::onToggleAddEnter);
    connect(m_echoAction, &QAction::toggled, this, &MainWindow::onToggleAddEcho);
    for (QAction* action : {m_paneAction, m_pauseAction, m_cycleAction, m_triggerAction,
                            m_asciiRecvAction, m_asciiSendAction}) {
        if (action == nullptr)
            continue;
        connect(action, &QAction::toggled, this, [this] { refreshToolIcons(); });
    }

    if (m_themeGroup != nullptr) {
        connect(m_themeGroup, &QActionGroup::triggered, this, [this](QAction* action) {
            onThemeAction(action != nullptr ? action->data().toInt() : 0);
        });
    }
    connect(&theme::ThemeManager::instance(), &theme::ThemeManager::changed, this,
            &MainWindow::onThemeChanged);
}

// ---------------------------------------------------------------------------
// 主题
// ---------------------------------------------------------------------------

void MainWindow::onThemeAction(int mode)
{
    theme::Mode m = theme::Mode::Auto;
    if (mode == 1)
        m = theme::Mode::Light;
    else if (mode == 2)
        m = theme::Mode::Dark;
    theme::ThemeManager::instance().setMode(m, true);
}

void MainWindow::onThemeChanged()
{
    qInfo("main: theme changed start");
    applyUiMetrics();
    const qreal dpr =
        QGuiApplication::primaryScreen() != nullptr
            ? QGuiApplication::primaryScreen()->devicePixelRatio()
            : 1.0;
    if (m_titleBar != nullptr)
        m_titleBar->setAppIcon(
            appicon::pixmap(theme::ThemeManager::instance().scaled(20), dpr));
    refreshToolIcons();
    qInfo("main: theme icons done");
    if (m_log != nullptr) {
        m_log->setFont(theme::ThemeManager::instance().monoFont());
        m_log->refreshThemeFormats();
    }
    qInfo("main: theme log formats done");
    if (m_send != nullptr) {
        m_send->setFont(theme::ThemeManager::instance().monoFont());
        m_send->refreshPlaceholderTheme();
    }
    if (m_portBox != nullptr && !m_serial.isOpen(m_curCom))
        refreshComboPorts();
    updateUiState();
    qInfo("main: theme ui state done");
    applyRoundedCorners();
    qInfo("main: theme changed done");

    const theme::Mode mode = theme::ThemeManager::instance().mode();
    QAction* target = (mode == theme::Mode::Light)   ? m_themeLight
                      : (mode == theme::Mode::Dark) ? m_themeDark
                                                    : m_themeAuto;
    if (target != nullptr && !target->isChecked())
        target->setChecked(true);
    if (m_uiScaleGroup != nullptr) {
        const int scale = theme::ThemeManager::instance().uiScale();
        for (QAction* action : m_uiScaleGroup->actions()) {
            if (action->data().toInt() == scale)
                action->setChecked(true);
        }
    }
}

// 以中文原文为 key 重译菜单/工具栏/状态栏。
// 首次见到某个 action 时把它的原文（中文）记下来，之后永远按原文查表，
// 因此 zh ↔ en 来回切换不会丢。
void MainWindow::retranslate()
{
    auto applyAction = [this](QAction* action) {
        if (action == nullptr)
            return;
        if (action == m_openAction) {
            const bool open = m_serial.isOpen(m_curCom);
            action->setText(open ? T("关闭串口(&O)") : T("打开串口(&O)"));
            action->setToolTip(open ? T("关闭串口 (F5)") : T("打开串口 (F5)"));
            return;
        }
        if (!m_sourceText.contains(action)) {
            m_sourceText.insert(action, action->text());
            m_sourceTip.insert(action, action->toolTip());
        }
        const QString source = m_sourceText.value(action);
        action->setText(T(source.toUtf8().constData()));

        const QString tip = m_sourceTip.value(action);
        if (!tip.isEmpty())
            action->setToolTip(T(tip.toUtf8().constData()));
    };

    std::function<void(QMenu*)> walkMenu = [this, &applyAction, &walkMenu](QMenu* menu) {
        if (menu == nullptr)
            return;
        for (QAction* action : menu->actions()) {
            applyAction(action);
            if (action->menu() != nullptr)
                walkMenu(action->menu());
        }
    };

    for (QAction* action : m_menuBar->actions()) {
        applyAction(action);
        if (action->menu() != nullptr)
            walkMenu(action->menu());
    }
    for (QAction* action : {m_saveAction, m_clearAction, m_filterAction, m_aiControlAction})
        applyAction(action);

    // 工具栏 action 已含在菜单里；配置栏 tooltip 与状态栏文字单独翻译
    struct TooltipTarget
    {
        QWidget* widget;
        const char* source;
    };
    const TooltipTarget tips[] = {
        {m_portBox, "串口号"},
        {m_baudBox, "波特率"},
        {m_parityBox, "校验位"},
        {m_dataBox, "数据位"},
        {m_stopBox, "停止位"},
        {m_rtoBox, "读间隔超时 RTO(ms)"},
    };
    for (const TooltipTarget& target : tips) {
        if (target.widget != nullptr)
            target.widget->setToolTip(T(target.source));
    }

    for (QLabel* label : findChildren<QLabel*>()) {
        const QVariant source = label->property("sourceText");
        if (source.isValid())
            label->setText(T(source.toString().toUtf8().constData()));
    }
    if (m_sendModeBox != nullptr) {
        const QSignalBlocker blocker(m_sendModeBox);
        const int index = m_sendModeBox->currentIndex();
        m_sendModeBox->setItemText(0, T("单行循环"));
        m_sendModeBox->setItemText(1, T("多行循环"));
        m_sendModeBox->setCurrentIndex(index);
        m_sendModeBox->setToolTip(T("循环发送模式"));
    }
    if (m_sendIntervalBox != nullptr)
        m_sendIntervalBox->setToolTip(T("循环发送间隔"));
    if (m_sendAdvancedButton != nullptr) {
        m_sendAdvancedButton->setText(T("高级"));
        m_sendAdvancedButton->setToolTip(T("高级发送设置 (F6)"));
    }
    if (m_sendChecksumButton != nullptr) {
        m_sendChecksumButton->setText(T("校验和"));
        m_sendChecksumButton->setToolTip(T("添加校验"));
    }
    for (QToolButton* button : m_railButtons) {
        if (button != nullptr && button->defaultAction() != nullptr) {
            const QAction* action = button->defaultAction();
            button->setAccessibleName(action->toolTip().isEmpty() ? action->text()
                                                                  : action->toolTip());
            button->setAccessibleDescription(button->defaultAction()->toolTip());
        }
    }

    if (m_sendMetrics != nullptr)
        onCursorInfo(m_lastCursorLine, m_lastCursorColumn);

    // 窗口标题 / 发报窗标题 / 占位提示
    setWindowTitle(T(appinfo::Name));
    if (m_titleBar != nullptr)
        m_titleBar->setTitle(T(appinfo::Name));
    if (auto* paneTitle = findChild<QLabel*>(QStringLiteral("paneTitle")))
        paneTitle->setText(T("发报窗"));
    if (m_send != nullptr && m_send->placeholderText().isEmpty() == false) {
        m_send->setPlaceholderText(
            T("每行一帧，字节间用空格分隔，例如：01 03 00 00 00 01\n"
              "F2 / Ctrl+Enter 发送当前行 · Ctrl+Alt+A 转十六进制 · Ctrl+Alt+H 转文本 · "
              "Ctrl+Alt+P 检查格式"));
    }

    // 下拉项：首次记录源文本，之后永远按源查表（否则英文会被当作源）
    static QHash<QComboBox*, QStringList> comboSources;
    QComboBox* const comboList[] = {m_baudBox, m_parityBox, m_dataBox, m_stopBox, m_rtoBox};
    for (QComboBox* box : comboList) {
        if (box == nullptr)
            continue;
        if (!comboSources.contains(box)) {
            QStringList source;
            for (int i = 0; i < box->count(); ++i)
                source << box->itemText(i);
            comboSources.insert(box, source);
        }
        const QStringList& source = comboSources.value(box);
        for (int i = 0; i < box->count() && i < source.size(); ++i)
            box->setItemText(i, T(source.at(i).toUtf8().constData()));
    }

    updateConfigControlWidths();
    updateStatus();
    refreshComboPorts();

    if (m_log != nullptr)
        m_log->update();

    // 语言菜单勾选状态
    if (m_langZhAction != nullptr && m_langEnAction != nullptr) {
        const bool en = I18n::instance().language() == I18n::Lang::En;
        m_langZhAction->setChecked(!en);
        m_langEnAction->setChecked(en);
    }
}

void MainWindow::onLanguageAction(int index)
{
    setLanguage(index == 1 ? I18n::Lang::En : I18n::Lang::Zh);
    retranslate();
}

void MainWindow::refreshToolIcons()
{
    const theme::ThemeManager& tm = theme::ThemeManager::instance();
    const QColor ink = tm.color(theme::TextSecondary);
    const QColor accent = tm.color(theme::Accent);
    const QColor paneInk = tm.color(theme::TextTertiary);
    const int px = tm.iconPx();
    const bool portOpen = m_serial.isOpen(m_curCom);

    auto actionIcon = [&](QAction* action, toolicons::Id id) {
        if (action == nullptr)
            return;
        const bool checked = action->isCheckable() && action->isChecked();
        QColor color = checked ? accent : ink;
        toolicons::Style style = checked ? toolicons::Filled : toolicons::Outline;
        action->setIcon(toolicons::icon(id, color, true, style));
    };

    for (QToolButton* button : m_railButtons) {
        if (button != nullptr)
            button->setIconSize(QSize(px, px));
    }
    if (m_refreshPortsButton != nullptr) {
        const int side = tm.scaled(24);
        m_refreshPortsButton->setFixedSize(side, side);
        m_refreshPortsButton->setIconSize(QSize(px, px));
        m_refreshPortsButton->setIcon(toolicons::icon(toolicons::Refresh, ink));
    }

    actionIcon(m_saveAction, toolicons::Save);
    actionIcon(m_aiControlAction, toolicons::Automation);
    actionIcon(m_paneAction, toolicons::Pane);
    if (m_openAction != nullptr) {
        const QColor color = portOpen ? tm.color(theme::DangerFill) : ink;
        m_openAction->setIcon(toolicons::icon(
            portOpen ? toolicons::StopSquare : toolicons::Play, color, true,
            toolicons::Filled));
    }
    actionIcon(m_pauseAction, toolicons::Pause);
    actionIcon(m_clearAction, toolicons::Clear);
    actionIcon(m_filterAction, toolicons::Filter);
    actionIcon(m_sendLineAction, toolicons::SendLine);
    actionIcon(m_cycleAction, toolicons::Loop);
    actionIcon(m_triggerAction, toolicons::Trigger);
    actionIcon(m_asciiRecvAction, toolicons::AscRecv);
    actionIcon(m_asciiSendAction, toolicons::AscSend);

    if (m_paneCollapse != nullptr) {
        m_paneCollapse->setIcon(
            toolicons::icon(m_sendCollapsed ? toolicons::Expand : toolicons::Collapse, paneInk));
    }
    if (m_paneClose != nullptr)
        m_paneClose->setIcon(toolicons::icon(toolicons::ClosePane, paneInk));

    m_log->refreshPlaceholderTheme();
    if (m_send != nullptr)
        m_send->refreshPlaceholderTheme();
}

void MainWindow::applyUiMetrics()
{
    const auto& tm = theme::ThemeManager::instance();
    const int scale = tm.uiScale();
    const int previousScale = m_appliedUiScale;
    m_appliedUiScale = scale;

    if (previousScale > 0 && previousScale != scale)
        m_paneHeight = qMax(tm.scaled(96), qRound(m_paneHeight * scale / double(previousScale)));

    if (m_menuBar != nullptr)
        m_menuBar->setFixedHeight(tm.scaled(28));

    if (m_actionRail != nullptr) {
        const int height = tm.scaled(44);
        m_actionRail->setMinimumHeight(height);
        m_actionRail->setMaximumHeight(height);
        if (auto* layout = qobject_cast<QHBoxLayout*>(m_actionRail->layout()))
            layout->setContentsMargins(tm.scaled(12), tm.scaled(4), tm.scaled(12),
                                       tm.scaled(4));
        for (QToolButton* button : m_railButtons)
            button->setFixedSize(tm.scaled(36), tm.scaled(36));
        for (QFrame* separator :
             m_actionRail->findChildren<QFrame*>(QStringLiteral("railSeparator"))) {
            separator->setFixedWidth(1);
            separator->setFixedHeight(tm.scaled(20));
        }
    }

    if (m_configBar != nullptr) {
        const int height = tm.scaled(36);
        m_configBar->setMinimumHeight(height);
        m_configBar->setMaximumHeight(height);
        if (auto* layout = qobject_cast<QHBoxLayout*>(m_configBar->layout())) {
            layout->setContentsMargins(tm.scaled(12), tm.scaled(4), tm.scaled(12),
                                       tm.scaled(4));
            layout->setSpacing(tm.scaled(5));
        }
        for (QFrame* separator :
             m_configBar->findChildren<QFrame*>(QStringLiteral("vSep")))
            separator->setFixedSize(1, tm.scaled(16));
    }

    if (auto* content = findChild<QWidget*>(QStringLiteral("contentArea"))) {
        if (auto* layout = qobject_cast<QVBoxLayout*>(content->layout())) {
            layout->setContentsMargins(tm.scaled(12), tm.scaled(10), tm.scaled(12),
                                       tm.scaled(10));
            layout->setSpacing(tm.scaled(8));
        }
    }

    const int headerHeight = tm.scaled(36);
    if (m_logHeader != nullptr)
        m_logHeader->setFixedHeight(headerHeight);
    if (m_sendHeader != nullptr)
        m_sendHeader->setFixedHeight(headerHeight);
    for (QWidget* header : {m_logHeader, m_sendHeader}) {
        if (header == nullptr)
            continue;
        if (auto* layout = qobject_cast<QHBoxLayout*>(header->layout())) {
            layout->setContentsMargins(tm.scaled(12), 0, tm.scaled(12), 0);
            layout->setSpacing(tm.scaled(8));
        }
    }

    if (m_sendModeBox != nullptr)
        m_sendModeBox->setMinimumWidth(tm.scaled(86));
    if (m_sendIntervalBox != nullptr)
        m_sendIntervalBox->setFixedWidth(tm.scaled(94));
    for (QToolButton* button : {m_paneCollapse, m_paneClose}) {
        if (button != nullptr)
            button->setIconSize(QSize(tm.scaled(20), tm.scaled(20)));
    }
    if (m_refreshPortsButton != nullptr) {
        const int side = tm.scaled(24);
        m_refreshPortsButton->setFixedSize(side, side);
    }
    if (m_splitter != nullptr)
        m_splitter->setHandleWidth(tm.scaled(8));

    updateConfigControlWidths();
    setSendPaneCollapsed(m_sendCollapsed);
}

void MainWindow::setSendPaneCollapsed(bool collapsed)
{
    if (m_send == nullptr || m_sendWrap == nullptr || m_sendHeader == nullptr
        || m_splitter == nullptr)
        return;

    if (collapsed && !m_sendCollapsed)
        captureSendPaneHeight();
    m_sendCollapsed = collapsed;
    const auto& tm = theme::ThemeManager::instance();

    if (collapsed) {
        const int targetHeight = qMax(1, m_sendHeader->height() > 0
                                            ? m_sendHeader->height()
                                            : tm.scaled(36));
        m_send->hide();
        m_sendWrap->setMinimumHeight(targetHeight);
        m_sendWrap->setMaximumHeight(targetHeight);
        QList<int> sizes = m_splitter->sizes();
        if (sizes.size() == 2) {
            const int total = sizes.at(0) + sizes.at(1);
            if (total > targetHeight)
                m_splitter->setSizes({total - targetHeight, targetHeight});
        }
    } else {
        m_sendWrap->setMinimumHeight(tm.scaled(96));
        m_sendWrap->setMaximumHeight(QWIDGETSIZE_MAX);
        m_send->show();

        QList<int> sizes = m_splitter->sizes();
        if (sizes.size() == 2) {
            const int desired = qMax(tm.scaled(96), m_paneHeight);
            int total = sizes.at(0) + sizes.at(1);
            if (total <= desired)
                total = desired + tm.scaled(320);
            m_splitter->setSizes({qMax(tm.scaled(220), total - desired), desired});
        }
    }
    refreshToolIcons();
}

void MainWindow::captureSendPaneHeight()
{
    if (m_sendCollapsed || m_sendWrap == nullptr || !m_sendWrap->isVisible())
        return;
    if (m_sendWrap->height() > 0)
        m_paneHeight = qMax(theme::ThemeManager::instance().scaled(96), m_sendWrap->height());
}

// ---------------------------------------------------------------------------
// 配置读写
// ---------------------------------------------------------------------------

void MainWindow::loadSettings()
{
    m_curCom = settings::getInt(QStringLiteral("Settings/COMHis"), -1);
    if (m_curCom < 0 || m_curCom >= kPortCount)
        m_curCom = -1;

    const int common = settings::has(QStringLiteral("Settings/Common"))
                           ? settings::getInt(QStringLiteral("Settings/Common"), 0)
                           : 0x07;

    m_logOptions.showPort = (common & 0x01) != 0;
    m_logOptions.showSend = (common & 0x02) != 0;
    m_logOptions.showTime = (common & 0x04) != 0;
    m_logOptions.ascii = (common & 0x08) != 0;
    m_asciiSend = (common & 0x10) != 0;
    m_addEnter = (common & 0x20) != 0;
    m_addStx = (common & 0x40) != 0;
    m_addEtx = (common & 0x80) != 0;
    m_addEcho = (common & 0x200) != 0;
    m_logOptions.showDir = true;
    m_logOptions.maxLines = kMaxLogLines;

    const bool topMost = (common & 0x100) != 0;

    m_sendSettings.intervalMs =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/CycTimer"), 1000);
    const int cycLine = settings::getInt(QStringLiteral("Settings/AdvanceSend/CycLine"), 1);
    m_sendSettings.singleLine = cycLine & 0xFFFF;
    if (m_sendSettings.singleLine < 1)
        m_sendSettings.singleLine = 1;
    const int cycLines =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/CycLines"), 0x00020001);
    m_sendSettings.startLine = cycLines & 0xFFFF;
    m_sendSettings.endLine = (cycLines >> 16) & 0xFFFF;
    if (m_sendSettings.endLine < m_sendSettings.startLine)
        m_sendSettings.endLine = m_sendSettings.startLine + 1;

    const int advCommon = settings::getInt(QStringLiteral("Settings/AdvanceSend/Common"), 0);
    m_sendSettings.mode = (advCommon & 0x01) ? 1 : 0;
    m_sendSettings.whichLine = (advCommon & 0x02) ? 1 : 0;
    m_sendSettings.triggerDelayMs =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/TriggerDelay"), 0);

    for (int i = 0; i < m_sendSettings.rules.size(); ++i) {
        const QString key = QStringLiteral("Settings/AdvanceSend/Trigger%1").arg(i + 1);
        const int packed = settings::getInt(key, 0);
        TriggerRule rule;
        if (packed != 0) {
            rule.receivedLine = packed & 0xFFFF;
            rule.sendLine = (packed >> 16) & 0xFFFF;
            rule.enabled = (rule.receivedLine > 0 && rule.sendLine > 0);
        }
        m_sendSettings.rules[i] = rule;
    }
    syncSendQuickControls();

    m_filter.enabled = settings::getInt(QStringLiteral("Settings/Filter/Enabled"), 0) != 0;
    m_filter.onlyCurrentPort =
        settings::getInt(QStringLiteral("Settings/Filter/OnlyCurrent"), 0) != 0;
    for (int i = 0; i < m_filter.rules.size(); ++i) {
        const QString key = QStringLiteral("Settings/Filter/Filter%1").arg(i + 1);
        const int packed = settings::getInt(key, 0);
        FilterRule rule;
        if (packed != 0) {
            rule.byteNo = packed & 0xFF;
            rule.value = (packed >> 8) & 0xFF;
            rule.enabled = (rule.byteNo >= 1);
        }
        m_filter.rules[i] = rule;
    }

    const int tr = settings::getInt(QStringLiteral("Settings/Transmit/COM"), 0);
    if (tr != 0) {
        m_transmit.srcPort = tr & 0xFF;
        m_transmit.dstPort = (tr >> 8) & 0xFF;
        m_transmit.enabled = true;
        if (m_transmit.srcPort < 1 || m_transmit.srcPort > 255 || m_transmit.dstPort < 1
            || m_transmit.dstPort > 255)
            m_transmit = TransmitSettings{};
    }

    m_autoSave.directory =
        settings::getStr(QStringLiteral("Settings/AutoSave"), m_autoSave.directory);
    m_autoSave.intervalMinutes = settings::getInt(QStringLiteral("Settings/ASTime"), 1);
    if (m_autoSave.intervalMinutes < 1 || m_autoSave.intervalMinutes > 60000)
        m_autoSave.intervalMinutes = 1;
    m_autoSave.enabled = settings::getInt(QStringLiteral("Settings/ASEnabled"), 0) != 0;
    m_autoSave.clearAfterSave = settings::getInt(QStringLiteral("Settings/ASClear"), 0) != 0;

    m_paneHeight = settings::getInt(QStringLiteral("Settings/PaneHeight"), 186);
    if (m_paneHeight < 96 || m_paneHeight > 2000)
        m_paneHeight = 186;

    for (int i = 0; i < kRecentMax; ++i) {
        const QString path = settings::getStr(QStringLiteral("Settings/Recent%1").arg(i + 1));
        if (!path.isEmpty())
            m_recentFiles << path;
    }

    // 主题
    const QString themeValue =
        settings::getStr(QStringLiteral("Settings/Theme"), QStringLiteral("auto"));
    theme::Mode mode = theme::Mode::Auto;
    if (themeValue == QLatin1String("light"))
        mode = theme::Mode::Light;
    else if (themeValue == QLatin1String("dark"))
        mode = theme::Mode::Dark;
    const int uiScale =
        settings::getInt(QStringLiteral("Settings/UiScale"),
                         theme::ThemeManager::instance().uiScale());
    theme::ThemeManager::instance().setUiScale(uiScale, false);
    theme::ThemeManager::instance().setMode(mode, false);
    if (m_uiScaleGroup != nullptr) {
        const int appliedScale = theme::ThemeManager::instance().uiScale();
        for (QAction* action : m_uiScaleGroup->actions()) {
            if (action->data().toInt() == appliedScale)
                action->setChecked(true);
        }
    }
    QAction* themeTarget = (mode == theme::Mode::Light)   ? m_themeLight
                           : (mode == theme::Mode::Dark) ? m_themeDark
                                                         : m_themeAuto;
    if (themeTarget != nullptr)
        themeTarget->setChecked(true);

    m_log->setOptions(m_logOptions);
    applyFilterToLog();

    m_timeAction->setChecked(m_logOptions.showTime);
    m_portLabelAction->setChecked(m_logOptions.showPort);
    m_dirAction->setChecked(m_logOptions.showDir);
    m_sendDisplayAction->setChecked(m_logOptions.showSend);
    m_asciiRecvAction->setChecked(m_logOptions.ascii);
    m_asciiSendAction->setChecked(m_asciiSend);
    m_toNextAction->setChecked(m_toNext);
    m_stxAction->setChecked(m_addStx);
    m_etxAction->setChecked(m_addEtx);
    m_enterAction->setChecked(m_addEnter);
    m_echoAction->setChecked(m_addEcho);
    m_topMostAction->setChecked(topMost);
    m_wrapAction->setChecked(false);
    m_readOnlyAction->setChecked(true);
    m_pauseAction->setChecked(false);
    m_toolBarAction->setChecked(true);
    m_statusBarAction->setChecked(true);
    m_configBarAction->setChecked(true);
    m_paneAction->setChecked(true);

    if (topMost)
        setWindowFlag(Qt::WindowStaysOnTopHint, true);

    applyAutoSaveTimer();
}

void MainWindow::saveSettings()
{
    settings::setInt(QStringLiteral("Settings/COMHis"), m_curCom);

    int common = 0;
    if (m_logOptions.showPort)
        common |= 0x01;
    if (m_logOptions.showSend)
        common |= 0x02;
    if (m_logOptions.showTime)
        common |= 0x04;
    if (m_logOptions.ascii)
        common |= 0x08;
    if (m_asciiSend)
        common |= 0x10;
    if (m_addEnter)
        common |= 0x20;
    if (m_addStx)
        common |= 0x40;
    if (m_addEtx)
        common |= 0x80;
    if (m_addEcho)
        common |= 0x200;
    if (isWindow() && (windowFlags() & Qt::WindowStaysOnTopHint))
        common |= 0x100;
    settings::setInt(QStringLiteral("Settings/Common"), common);

    settings::setInt(QStringLiteral("Settings/AdvanceSend/CycTimer"), m_sendSettings.intervalMs);
    settings::setInt(QStringLiteral("Settings/AdvanceSend/CycLine"),
                     (m_sendSettings.singleLine & 0xFFFF)
                         | ((m_sendSettings.whichLine ? 1 : 0) << 16));
    settings::setInt(QStringLiteral("Settings/AdvanceSend/CycLines"),
                     (m_sendSettings.startLine & 0xFFFF)
                         | ((m_sendSettings.endLine & 0xFFFF) << 16));
    settings::setInt(QStringLiteral("Settings/AdvanceSend/Common"),
                     (m_sendSettings.mode & 0x01) | (m_sendSettings.whichLine ? 0x02 : 0));
    settings::setInt(QStringLiteral("Settings/AdvanceSend/TriggerDelay"),
                     m_sendSettings.triggerDelayMs);
    for (int i = 0; i < m_sendSettings.rules.size(); ++i) {
        const TriggerRule& rule = m_sendSettings.rules.at(i);
        const QString key = QStringLiteral("Settings/AdvanceSend/Trigger%1").arg(i + 1);
        if (rule.enabled && rule.receivedLine > 0 && rule.sendLine > 0)
            settings::setInt(key,
                             (rule.receivedLine & 0xFFFF) | ((rule.sendLine & 0xFFFF) << 16));
        else
            settings::setInt(key, 0);
    }

    settings::setInt(QStringLiteral("Settings/Filter/Enabled"), m_filter.enabled ? 1 : 0);
    settings::setInt(QStringLiteral("Settings/Filter/OnlyCurrent"),
                     m_filter.onlyCurrentPort ? 1 : 0);
    for (int i = 0; i < m_filter.rules.size(); ++i) {
        const FilterRule& rule = m_filter.rules.at(i);
        const QString key = QStringLiteral("Settings/Filter/Filter%1").arg(i + 1);
        if (rule.enabled && rule.byteNo >= 1)
            settings::setInt(key, (rule.byteNo & 0xFF) | ((rule.value & 0xFF) << 8));
        else
            settings::setInt(key, 0);
    }

    settings::setInt(QStringLiteral("Settings/Transmit/COM"),
                     m_transmit.enabled
                         ? ((m_transmit.srcPort & 0xFF) | ((m_transmit.dstPort & 0xFF) << 8))
                         : 0);

    settings::setStr(QStringLiteral("Settings/AutoSave"), m_autoSave.directory);
    settings::setInt(QStringLiteral("Settings/ASTime"), m_autoSave.intervalMinutes);
    settings::setInt(QStringLiteral("Settings/ASEnabled"), m_autoSave.enabled ? 1 : 0);
    settings::setInt(QStringLiteral("Settings/ASClear"), m_autoSave.clearAfterSave ? 1 : 0);

    captureSendPaneHeight();
    settings::setInt(QStringLiteral("Settings/PaneHeight"), qMax(96, m_paneHeight));

    settings::sync();
}

void MainWindow::loadSendPaneDraft()
{
    if (m_send == nullptr)
        return;
    const QString path = sendPaneDraftPath();
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly))
        return;
    m_send->setPlainText(QString::fromUtf8(file.readAll()));
    m_send->moveCursor(QTextCursor::Start);
}

void MainWindow::saveSendPaneDraft()
{
    if (m_send == nullptr)
        return;
    const QString path = sendPaneDraftPath();
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return;
    file.write(m_send->toPlainText().toUtf8());
    file.commit();
}

void MainWindow::loadPortConfig(int comNo)
{
    if (comNo < 0)
        return;
    PortConfig cfg;
    const QString key = QStringLiteral("Settings/COM%1").arg(comNo + 1);
    const QString text = settings::getStr(key);
    if (!params::decodeConfig(text, &cfg)) {
        cfg = PortConfig{};
        cfg.baudRate = 115200;
    }

    m_baudBox->setCurrentIndex(params::baudIndex(cfg.baudRate));
    m_parityBox->setCurrentIndex(cfg.parity >= 0 && cfg.parity < params::parityCount()
                                     ? cfg.parity
                                     : 0);
    m_dataBox->setCurrentIndex(params::indexFromDataBits(cfg.dataBits));
    m_stopBox->setCurrentIndex(params::indexFromStopBits(cfg.stopBits));
    m_rtoBox->setCurrentIndex(params::rtoIndex(cfg.readIntervalTimeout));
}

void MainWindow::storePortConfig(int comNo)
{
    if (comNo < 0)
        return;
    const QString key = QStringLiteral("Settings/COM%1").arg(comNo + 1);
    settings::setStr(key, params::encodeConfig(currentPortConfigFromUi()));
    settings::sync();
}

PortConfig MainWindow::currentPortConfigFromUi() const
{
    PortConfig cfg;
    cfg.baudRate = params::baudRate(m_baudBox->currentIndex());
    cfg.parity = m_parityBox->currentIndex();
    cfg.dataBits = params::dataBitsFromIndex(m_dataBox->currentIndex());
    cfg.stopBits = params::stopBitsFromIndex(m_stopBox->currentIndex());
    cfg.flowCtrl = 0;
    cfg.readIntervalTimeout = params::rtoFromIndex(m_rtoBox->currentIndex());
    return cfg;
}

void MainWindow::refreshComboPorts()
{
    const QSet<int> ports = SerialManager::presentPorts();
    QList<int> ordered = ports.values();
    std::sort(ordered.begin(), ordered.end());

    QSignalBlocker blocker(m_portBox);
    m_portBox->clear();
    for (const int comNo : ordered)
        m_portBox->addItem(SerialManager::comName(comNo), comNo);

    if (ordered.isEmpty()) {
        // 没有任何可用串口：下拉保持空白，不注入占位项
        m_curCom = -1;
        m_portBox->setCurrentIndex(-1);
        m_portBox->setEnabled(false);
        m_portBox->setToolTip(QStringLiteral("未检测到可用串口。插入设备后按 F7 刷新"));
        loadPortConfig(m_curCom);
        updateConfigControlWidths();
        updateUiState();
        return;
    }

    // 保存的串口若已不存在，自动选中第一个真实端口
    int target = -1;
    for (int i = 0; i < m_portBox->count(); ++i) {
        if (m_portBox->itemData(i).toInt() == m_curCom) {
            target = i;
            break;
        }
    }
    if (target < 0) {
        target = 0;
        m_curCom = m_portBox->itemData(0).toInt();
    }
    m_portBox->setCurrentIndex(target);
    m_portBox->setEnabled(!m_serial.isOpen(m_curCom));
    loadPortConfig(m_curCom);

    QStringList names;
    for (const int comNo : ordered)
        names << SerialManager::comName(comNo);
    m_portBox->setToolTip(names.isEmpty()
                              ? QStringLiteral("未检测到可用串口。插入设备后按 F7 刷新")
                              : QStringLiteral("检测到 %1 个串口：%2（F7 刷新）")
                                    .arg(ordered.size())
                                    .arg(names.join(QStringLiteral("、"))));
    // 刷新后必须重算“打开”按钮与参数框的启用状态：设备可能在程序启动后
    // 才插入，若只更新下拉、不刷新状态，按钮会一直停留在禁用态。
    updateConfigControlWidths();
    updateUiState();
}

void MainWindow::onRefreshPorts()
{
    refreshComboPorts();
    m_stateChip->setText(QStringLiteral("已刷新串口列表"));
}

void MainWindow::applyFilterToLog()
{
    m_logOptions.onlyPort = m_filter.onlyCurrentPort ? m_curCom : -1;
    m_log->setOptions(m_logOptions);
}

void MainWindow::updateUiState()
{
    const bool open = m_serial.isOpen(m_curCom);
    const bool hasPort = (m_curCom >= 0);

    m_openAction->setText(open ? T("关闭串口(&O)") : T("打开串口(&O)"));
    const theme::ThemeManager& tm = theme::ThemeManager::instance();
    m_openAction->setIcon(toolicons::icon(
        open ? toolicons::StopSquare : toolicons::Play,
        tm.color(open ? theme::DangerFill : theme::TextSecondary), true,
        toolicons::Filled));
    m_openAction->setEnabled(open || hasPort);
    const QString openTip =
        open ? T("关闭串口 (F5)")
             : (hasPort ? T("打开串口 (F5)") : T("未检测到可用串口，按 F7 刷新"));
    m_openAction->setToolTip(openTip);
    m_sendLineAction->setEnabled(open);
    m_defaultParamsAction->setEnabled(!open && hasPort);

    const bool editable = !open && hasPort;
    m_portBox->setEnabled(!open);
    m_baudBox->setEnabled(editable);
    m_parityBox->setEnabled(editable);
    m_dataBox->setEnabled(editable);
    m_stopBox->setEnabled(editable);
    m_rtoBox->setEnabled(editable);
}

void MainWindow::updateStatus()
{
    const bool open = m_serial.isOpen(m_curCom);
    const bool hasPort = (m_curCom >= 0);
    if (m_log != nullptr) {
        m_log->setPortOpen(open, hasPort ? SerialManager::comName(m_curCom) : QString());
    }
    QString state = QStringLiteral("idle");
    QString text = T("就绪");
    if (!hasPort && !open) {
        text = T("未选择串口");
    } else if (m_logOptions.paused) {
        state = QStringLiteral("paused");
        text = T("已暂停");
    } else if (open) {
        state = QStringLiteral("open");
        text = T("%1 已连接").arg(SerialManager::comName(m_curCom));
    }

    const QString previousState = m_stateChip->property("state").toString();
    m_stateChip->setText(text);
    if (previousState != state) {
        m_stateDot->setProperty("state", state);
        m_stateChip->setProperty("state", state);
        m_stateDot->style()->unpolish(m_stateDot);
        m_stateDot->style()->polish(m_stateDot);
        m_stateChip->style()->unpolish(m_stateChip);
        m_stateChip->style()->polish(m_stateChip);
    }

    if (m_logMeta != nullptr)
        m_logMeta->setText(T("收 %1 B · 发 %2 B").arg(m_rxBytes).arg(m_txBytes));
}

void MainWindow::onUpdateLockIndicators()
{
#ifdef Q_OS_WIN
    struct LockCell
    {
        QLabel* label;
        bool on;
    };
    const LockCell cells[] = {
        {m_capsChip, (::GetKeyState(VK_CAPITAL) & 0x0001) != 0},
        {m_numChip, (::GetKeyState(VK_NUMLOCK) & 0x0001) != 0},
        {m_scrollChip, (::GetKeyState(VK_SCROLL) & 0x0001) != 0},
    };
    for (const LockCell& cell : cells) {
        if (cell.label == nullptr)
            continue;
        if (cell.label->property("on").toBool() == cell.on)
            continue;
        cell.label->setProperty("on", cell.on);
        cell.label->style()->unpolish(cell.label);
        cell.label->style()->polish(cell.label);
    }
#endif
}

void MainWindow::onCursorInfo(int line, int column)
{
    if (m_sendMetrics == nullptr)
        return;
    m_lastCursorLine = line;
    m_lastCursorColumn = column;
    // 与原版 CSendFrameWnd::DrawLnCol 一致：[行 N，字节 M (字符位)]
    const int byteIndex = (m_asciiSend || column <= 1) ? column : ((column - 1) / 3 + 1);
    m_sendMetrics->setText(
        T("[行 %1，字节 %2 (%3)]").arg(line).arg(byteIndex).arg(column));
}

// ---------------------------------------------------------------------------
// 串口
// ---------------------------------------------------------------------------

void MainWindow::onPortBoxChanged(int index)
{
    if (index < 0) {
        if (!m_serial.isOpen(m_curCom))
            m_curCom = -1;
        updateUiState();
        updateStatus();
        return;
    }
    const int comNo = m_portBox->itemData(index).toInt();
    if (comNo < 0) {
        m_curCom = -1;
        updateUiState();
        updateStatus();
        return;
    }

    if (m_serial.isOpen(m_curCom))
        m_serial.close(m_curCom);
    m_curCom = comNo;
    loadPortConfig(m_curCom);
    applyFilterToLog();
    updateUiState();
    updateStatus();
}

void MainWindow::onToggleOpen()
{
    if (m_curCom < 0) {
        showInfo(QStringLiteral("打开串口失败"),
                 QStringLiteral("未检测到可用串口。请插入设备后按 F7 刷新列表。"));
        return;
    }
    if (m_serial.isOpen(m_curCom)) {
        m_serial.close(m_curCom);
    } else {
        const PortConfig cfg = currentPortConfigFromUi();
        QString error;
        if (m_serial.open(m_curCom, cfg, &error))
            storePortConfig(m_curCom);
        else
            showInfo(QStringLiteral("打开串口失败"), error);
    }
    updateUiState();
    updateStatus();
}

void MainWindow::onDefaultParams()
{
    if (m_serial.isOpen(m_curCom))
        return;
    m_baudBox->setCurrentIndex(params::baudIndex(115200));
    m_parityBox->setCurrentIndex(0);
    m_dataBox->setCurrentIndex(params::indexFromDataBits(8));
    m_stopBox->setCurrentIndex(0);
    m_rtoBox->setCurrentIndex(0);
}

void MainWindow::onPortOpened(int comNo)
{
    m_log->appendNotice(QStringLiteral("=== %1 已打开 ===").arg(SerialManager::comName(comNo)));
    updateStatus();
}

void MainWindow::onPortClosed(int comNo)
{
    m_log->appendNotice(QStringLiteral("=== %1 已关闭 ===").arg(SerialManager::comName(comNo)));
    updateStatus();
}

void MainWindow::onPortError(int comNo, const QString& message)
{
    m_log->appendNotice(
        QStringLiteral("!!! %1：%2").arg(SerialManager::comName(comNo)).arg(message));
    updateUiState();
    updateStatus();
}

void MainWindow::onDataBurst(int comNo, const QByteArray& data)
{
    if (data.isEmpty())
        return;

    emit automationSerialData(comNo, data, true);
    m_rxBytes += data.size();
    const bool pass = [this, &data]() {
        if (!m_filter.enabled)
            return true;
        bool any = false;
        for (const FilterRule& rule : m_filter.rules) {
            if (!rule.enabled)
                continue;
            any = true;
            if (rule.byteNo < 1 || rule.byteNo > data.size())
                continue;
            if (quint8(data.at(rule.byteNo - 1)) == quint8(rule.value))
                return true;
        }
        return !any;
    }();

    if (pass)
        m_log->appendData(comNo, data, true);

    forwardIfNeeded(comNo, data);

    if (pass && m_triggerEnabled)
        checkTrigger(comNo, data);

    updateStatus();
}

void MainWindow::forwardIfNeeded(int comNo, const QByteArray& data)
{
    if (!m_transmit.enabled)
        return;

    const int a = m_transmit.srcPort - 1;
    const int b = m_transmit.dstPort - 1;
    int target = -1;
    if (comNo == a)
        target = b;
    else if (comNo == b)
        target = a;
    else
        return;

    if (!m_serial.isOpen(target))
        return;

    QString error;
    const qint64 sent = m_serial.send(target, data, &error);
    if (sent > 0) {
        const QByteArray visible = data.left(static_cast<int>(sent));
        m_txBytes += sent;
        m_log->appendData(target, visible, false);
        emit automationSerialData(target, visible, false);
    }
}

QString MainWindow::formatForCompare(const QByteArray& data) const
{
    return m_logOptions.ascii ? toAsciiText(data) : toHexText(data);
}

void MainWindow::checkTrigger(int comNo, const QByteArray& received)
{
    if (m_sendSettings.rules.isEmpty())
        return;

    const QString text = formatForCompare(received);
    for (int i = 0; i < m_sendSettings.rules.size(); ++i) {
        const TriggerRule& rule = m_sendSettings.rules.at(i);
        if (!rule.enabled || rule.receivedLine < 1)
            continue;
        const QString candidate = sendPaneLine(rule.receivedLine - 1).trimmed();
        if (candidate.isEmpty() || candidate != text)
            continue;

        m_pendingTriggerRule = i;
        m_pendingTriggerPort = comNo;
        if (m_sendSettings.triggerDelayMs <= 0)
            onTriggerTimeout();
        else
            m_triggerTimer->start(m_sendSettings.triggerDelayMs);
        return;
    }
}

void MainWindow::onTriggerTimeout()
{
    m_triggerTimer->stop();
    const int ruleIndex = m_pendingTriggerRule;
    const int port = m_pendingTriggerPort;
    m_pendingTriggerRule = -1;
    m_pendingTriggerPort = -1;

    if (ruleIndex < 0 || ruleIndex >= m_sendSettings.rules.size())
        return;
    const TriggerRule& rule = m_sendSettings.rules.at(ruleIndex);
    if (rule.sendLine < 1)
        return;
    sendLine(port, rule.sendLine - 1);
}

// ---------------------------------------------------------------------------
// 发送
// ---------------------------------------------------------------------------

QString MainWindow::sendPaneLine(int lineIndex) const
{
    const QTextDocument* doc = m_send->document();
    if (lineIndex < 0)
        lineIndex = m_send->textCursor().blockNumber();
    const QTextBlock block = doc->findBlockByNumber(lineIndex);
    return block.isValid() ? block.text() : QString();
}

bool MainWindow::sendLine(int comNo, int lineIndex)
{
    if (!m_serial.isOpen(comNo)) {
        m_stateChip->setText(
            QStringLiteral("%1 未打开").arg(SerialManager::comName(comNo)));
        return false;
    }

    const QString text = sendPaneLine(lineIndex);
    if (text.trimmed().isEmpty()) {
        m_send->setFocus();
        return false;
    }

    QByteArray data;
    if (m_asciiSend) {
        data = text.toUtf8();
        if (m_addStx)
            data.prepend(char(0x02));
        if (m_addEtx)
            data.append(char(0x03));
        if (m_addEnter)
            data.append('\r');
        if (m_addEcho)
            data.append('\n');
    } else {
        QString error;
        int pos = -1;
        bool ok = false;
        data = parseHex(text, &ok, &error, &pos);
        if (!ok) {
            onValidationFailed(error, pos);
            return false;
        }
        if (data.isEmpty())
            return false;
    }

    QString error;
    const qint64 sent = m_serial.send(comNo, data, &error);
    if (sent < 0) {
        showInfo(QStringLiteral("发送失败"), error);
        return false;
    }

    const QByteArray visible = data.left(static_cast<int>(sent));
    m_txBytes += sent;
    m_log->appendData(comNo, visible, false);
    emit automationSerialData(comNo, visible, false);

    if (m_toNext) {
        QTextCursor cur = m_send->textCursor();
        cur.movePosition(QTextCursor::NextBlock);
        m_send->setTextCursor(cur);
    }
    updateStatus();
    return true;
}

void MainWindow::onSendCurrentLine()
{
    sendLine(m_curCom, -1);
}

void MainWindow::syncSendQuickControls()
{
    if (m_sendModeBox != nullptr) {
        const QSignalBlocker blocker(m_sendModeBox);
        m_sendModeBox->setCurrentIndex(m_sendSettings.mode == 1 ? 1 : 0);
    }
    if (m_sendIntervalBox != nullptr) {
        const QSignalBlocker blocker(m_sendIntervalBox);
        m_sendIntervalBox->setValue(qMax(20, m_sendSettings.intervalMs));
    }
}

void MainWindow::onQuickSendModeChanged(int index)
{
    m_sendSettings.mode = (index == 1) ? 1 : 0;
    m_cycleLine = qMax(0, m_sendSettings.startLine - 1);
    if (m_cycleAction != nullptr && m_cycleAction->isChecked())
        m_cycleTimer->start(qMax(20, m_sendSettings.intervalMs));
    saveSettings();
}

void MainWindow::onQuickSendIntervalChanged(int value)
{
    m_sendSettings.intervalMs = qMax(20, value);
    if (m_cycleAction != nullptr && m_cycleAction->isChecked())
        m_cycleTimer->start(qMax(20, m_sendSettings.intervalMs));
}

void MainWindow::onQuickSendIntervalCommitted()
{
    saveSettings();
}

bool MainWindow::resolveCycleLine(int* line)
{
    if (line == nullptr || m_send == nullptr)
        return false;

    if (m_sendSettings.mode == 0) {
        const int index = (m_sendSettings.whichLine == 1)
                              ? m_sendSettings.singleLine - 1
                              : m_send->textCursor().blockNumber();
        *line = index;
        return !sendPaneLine(index).trimmed().isEmpty();
    }

    const int maxBlock = m_send->document()->blockCount() - 1;
    if (maxBlock < 0)
        return false;
    const int start = qMax(0, m_sendSettings.startLine - 1);
    if (start > maxBlock)
        return false;
    const int end = qMin(maxBlock, qMax(start, m_sendSettings.endLine - 1));
    int candidate = m_cycleLine;
    if (candidate < start || candidate > end)
        candidate = start;

    const int count = end - start + 1;
    for (int i = 0; i < count; ++i) {
        if (!sendPaneLine(candidate).trimmed().isEmpty()) {
            *line = candidate;
            m_cycleLine = (candidate >= end) ? start : candidate + 1;
            return true;
        }
        candidate = (candidate >= end) ? start : candidate + 1;
    }
    return false;
}

void MainWindow::onToggleCycle(bool on)
{
    if (on) {
        if (!m_serial.isOpen(m_curCom)) {
            m_cycleAction->setChecked(false);
            showInfo(QStringLiteral("无法启动循环发送"), QStringLiteral("请先打开串口"));
            return;
        }
        m_cycleLine = qMax(0, m_sendSettings.startLine - 1);
        m_cycleTimer->start(qMax(20, m_sendSettings.intervalMs));
    } else {
        m_cycleTimer->stop();
    }
}

void MainWindow::onCycleTimeout()
{
    int line = -1;
    if (!resolveCycleLine(&line)) {
        m_cycleTimer->stop();
        m_cycleAction->setChecked(false);
        m_stateChip->setText(
            m_sendSettings.mode == 0 ? T("当前行没有报文，循环已停止")
                                     : T("循环范围内没有可发送报文"));
        return;
    }

    if (!sendLine(m_curCom, line)) {
        m_cycleTimer->stop();
        m_cycleAction->setChecked(false);
    }
}

void MainWindow::onToggleTrigger(bool on)
{
    m_triggerEnabled = on;
    if (!on) {
        m_triggerTimer->stop();
        m_pendingTriggerRule = -1;
        m_pendingTriggerPort = -1;
    }
}

// ---------------------------------------------------------------------------
// 显示开关
// ---------------------------------------------------------------------------

void MainWindow::onClearLog()
{
    m_log->clearAll();
    m_rxBytes = 0;
    m_txBytes = 0;
    updateStatus();
}

void MainWindow::onTogglePause(bool on)
{
    m_logOptions.paused = on;
    m_log->setOptions(m_logOptions);
    updateStatus();
}

void MainWindow::onToggleAsciiRecv(bool on)
{
    m_logOptions.ascii = on;
    m_log->setOptions(m_logOptions);
}

void MainWindow::onToggleAsciiSend(bool on)
{
    m_asciiSend = on;
}

void MainWindow::onToggleTopMost(bool on)
{
    const QRect geo = geometry();
    setWindowFlag(Qt::WindowStaysOnTopHint, on);
    show();
    setGeometry(geo);
}

void MainWindow::onToggleReadOnly(bool on)
{
    m_log->setReadOnly(on);
}

void MainWindow::onToggleWrap(bool on)
{
    m_log->setLineWrapMode(on ? QPlainTextEdit::WidgetWidth : QPlainTextEdit::NoWrap);
}

void MainWindow::onToggleTime(bool on)
{
    m_logOptions.showTime = on;
    m_log->setOptions(m_logOptions);
}

void MainWindow::onTogglePortLabel(bool on)
{
    m_logOptions.showPort = on;
    m_log->setOptions(m_logOptions);
}

void MainWindow::onToggleDir(bool on)
{
    m_logOptions.showDir = on;
    m_log->setOptions(m_logOptions);
}

void MainWindow::onToggleSendDisplay(bool on)
{
    m_logOptions.showSend = on;
    m_log->setOptions(m_logOptions);
}

void MainWindow::onToggleToNext(bool on)
{
    m_toNext = on;
}

void MainWindow::onToggleAddStx(bool on)
{
    m_addStx = on;
}

void MainWindow::onToggleAddEtx(bool on)
{
    m_addEtx = on;
}

void MainWindow::onToggleAddEnter(bool on)
{
    m_addEnter = on;
}

void MainWindow::onToggleAddEcho(bool on)
{
    m_addEcho = on;
}

void MainWindow::onToggleToolBar(bool on)
{
    if (m_actionRail != nullptr)
        m_actionRail->setVisible(on);
}

void MainWindow::onToggleStatusBar(bool on)
{
    if (statusBar() != nullptr)
        statusBar()->setVisible(on);
}

void MainWindow::onToggleConfigBar(bool on)
{
    if (m_configBar != nullptr)
        m_configBar->setVisible(on);
}

void MainWindow::onToggleAiControl(bool on)
{
    if (m_automation == nullptr)
        return;
    QString error;
    if (!m_automation->setEnabled(on, &error)) {
        const QSignalBlocker blocker(m_aiControlAction);
        m_aiControlAction->setChecked(false);
        showInfo(QStringLiteral("AI 控制启动失败"), error);
        return;
    }
    if (m_aiChip != nullptr)
        m_aiChip->setVisible(on);
    if (m_log != nullptr)
        m_log->appendNotice(on ? QStringLiteral("[AI] 本会话控制已授权")
                               : QStringLiteral("[AI] 本会话控制已关闭"));
}

void MainWindow::onToggleSendPane(bool on)
{
    if (m_sendWrap != nullptr) {
        if (!on)
            captureSendPaneHeight();
        m_sendWrap->setVisible(on);
        if (on)
            setSendPaneCollapsed(m_sendCollapsed);
    }
    if (m_paneAction != nullptr && m_paneAction->isChecked() != on)
        m_paneAction->setChecked(on);
    if (m_sendMetrics != nullptr)
        m_sendMetrics->setVisible(true);
}

void MainWindow::onWindowLayout(int layout)
{
    QScreen* screen = QGuiApplication::primaryScreen();
    if (screen == nullptr)
        return;
    const QRect area = screen->availableGeometry();

    QRect target;
    switch (layout) {
    case 0:
        target = QRect(area.left() + area.width() / 6, area.top() + area.height() / 6,
                       area.width() * 2 / 3, area.height() * 2 / 3);
        break;
    case 1:
        target = QRect(area.left(), area.top(), area.width(), area.height() / 2);
        break;
    case 2:
        target = QRect(area.left(), area.top() + area.height() / 2, area.width(),
                       area.height() / 2);
        break;
    case 3:
        target = QRect(area.left(), area.top(), area.width() / 2, area.height());
        break;
    default:
        target = QRect(area.left() + area.width() / 2, area.top(), area.width() / 2,
                       area.height());
        break;
    }
    setGeometry(target);
}

// ---------------------------------------------------------------------------
// 校验和 / 对话框
// ---------------------------------------------------------------------------

void MainWindow::onChecksumTriggered(int mode)
{
    QString error;
    if (!m_send->applyChecksum(mode, &error) && !error.isEmpty())
        m_stateChip->setText(error);
}

void MainWindow::onValidationFailed(const QString& error, int positionInLine)
{
    if (positionInLine >= 0) {
        QTextCursor cur = m_send->textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor,
                         qMin(positionInLine, cur.block().length() - 1));
        m_send->setTextCursor(cur);
    }
    MessageDialog::warning(this, T("报文格式"), error);
}

void MainWindow::onShowSendSettings()
{
    SendSettingsDialog dlg(m_sendSettings, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_sendSettings = dlg.settings();
    syncSendQuickControls();
    m_cycleLine = qMax(0, m_sendSettings.startLine - 1);
    if (m_cycleAction->isChecked())
        m_cycleTimer->start(qMax(20, m_sendSettings.intervalMs));
    saveSettings();
}

void MainWindow::onShowFilterSettings()
{
    FilterDialog dlg(m_filter, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_filter = dlg.settings();
    applyFilterToLog();
    saveSettings();
}

void MainWindow::onShowTransmitSettings()
{
    TransmitDialog dlg(m_transmit, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_transmit = dlg.settings();
    saveSettings();
}

void MainWindow::onShowAutoSave()
{
    AutoSaveDialog dlg(m_autoSave, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_autoSave = dlg.settings();
    applyAutoSaveTimer();
    saveSettings();
}

void MainWindow::applyAutoSaveTimer()
{
    m_autoSaveTimer->stop();
    if (!m_autoSave.enabled && !m_autoSave.clearAfterSave)
        return;
    const qint64 ms = qBound<qint64>(60000LL, qint64(m_autoSave.intervalMinutes) * 60000LL,
                                     qint64(0x7FFFFFFF));
    m_autoSaveTimer->start(int(ms));
}

void MainWindow::onAutoSaveTimeout()
{
    if (!m_autoSave.enabled && !m_autoSave.clearAfterSave) {
        m_autoSaveTimer->stop();
        return;
    }

    if (m_autoSave.enabled) {
        const QDir dir(m_autoSave.directory);
        if (!dir.exists() && !dir.mkpath(QStringLiteral("."))) {
            m_log->appendNotice(
                QStringLiteral("自动保存失败：目录不存在 %1").arg(m_autoSave.directory));
            m_autoSaveTimer->stop();
            return;
        }
        const QString name = QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd HHmm"))
                             + QStringLiteral(".pcf");
        const QString path = dir.filePath(name);
        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_log->appendNotice(QStringLiteral("自动保存失败：%1").arg(file.errorString()));
            m_autoSaveTimer->stop();
            return;
        }
        file.write(m_log->toPlainText().toUtf8());
        file.close();
        m_lastSavePath = path;
        m_log->appendNotice(QStringLiteral("已自动保存：%1").arg(path));
    }

    if (m_autoSave.clearAfterSave) {
        m_log->clearAll();
        m_rxBytes = 0;
        m_txBytes = 0;
        updateStatus();
    }
}

// ---------------------------------------------------------------------------
// 文件
// ---------------------------------------------------------------------------

void MainWindow::onOpenLog()
{
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("打开监视报文"), m_initialDir,
        QStringLiteral("NSCC 报文 (*.pcf *.txt *.rtf);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        showInfo(QStringLiteral("打开失败"), file.errorString());
        return;
    }
    const QByteArray raw = file.readAll();
    file.close();

    m_log->setContent(raw.startsWith("{\\rtf") ? extractRtfText(raw) : QString::fromUtf8(raw));
    addToRecent(path);
    m_stateChip->setText(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::onSaveLog()
{
    if (m_lastSavePath.isEmpty()) {
        onSaveLogAs();
        return;
    }
    QFile file(m_lastSavePath);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        showInfo(QStringLiteral("保存失败"), file.errorString());
        return;
    }
    file.write(m_log->toPlainText().toUtf8());
    file.close();
    m_stateChip->setText(QStringLiteral("已保存 %1").arg(QFileInfo(m_lastSavePath).fileName()));
}

void MainWindow::onSaveLogAs()
{
    const QString defaultName =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd HHmmss"))
        + QStringLiteral(".pcf");
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("保存监视报文"),
        m_initialDir + QLatin1Char('/') + defaultName,
        QStringLiteral("NSCC 报文 (*.pcf);;文本文件 (*.txt)"));
    if (path.isEmpty())
        return;

    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        showInfo(QStringLiteral("保存失败"), file.errorString());
        return;
    }
    file.write(m_log->toPlainText().toUtf8());
    file.close();
    m_lastSavePath = path;
    addToRecent(path);
    m_stateChip->setText(QStringLiteral("已保存 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::onPrintLog()
{
    QPrinter printer(QPrinter::HighResolution);
    QPrintDialog dialog(&printer, this);
    dialog.setWindowTitle(QStringLiteral("打印监视报文"));
    if (dialog.exec() != QDialog::Accepted)
        return;

    QTextDocument doc;
    doc.setDefaultFont(theme::ThemeManager::instance().monoFont());
    doc.setPlainText(m_log->toPlainText());
    doc.print(&printer);
}

void MainWindow::onPrintPreview()
{
    QPrinter printer(QPrinter::HighResolution);
    QPrintPreviewDialog dialog(&printer, this);
    dialog.setWindowTitle(QStringLiteral("打印预览"));
    connect(&dialog, &QPrintPreviewDialog::paintRequested, this, [this](QPrinter* target) {
        QTextDocument doc;
        doc.setDefaultFont(theme::ThemeManager::instance().monoFont());
        doc.setPlainText(m_log->toPlainText());
        doc.print(target);
    });
    dialog.exec();
}

void MainWindow::onOpenSendFile()
{
    if (!m_send->isVisible())
        return;
    const QString path = QFileDialog::getOpenFileName(
        this, QStringLiteral("打开发送窗报文"), m_initialDir,
        QStringLiteral("NSCC 报文 (*.pcf *.txt);;所有文件 (*.*)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        showInfo(QStringLiteral("打开失败"), file.errorString());
        return;
    }
    const QByteArray raw = file.readAll();
    file.close();
    m_send->setPlainText(raw.startsWith("{\\rtf") ? extractRtfText(raw) : QString::fromUtf8(raw));
}

void MainWindow::onSaveSendFile()
{
    if (!m_send->isVisible())
        return;
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("保存发送窗报文"), m_initialDir,
        QStringLiteral("NSCC 报文 (*.pcf);;文本文件 (*.txt)"));
    if (path.isEmpty())
        return;
    QFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
        showInfo(QStringLiteral("保存失败"), file.errorString());
        return;
    }
    file.write(m_send->toPlainText().toUtf8());
    file.close();
}

void MainWindow::onFind()
{
    bool ok = false;
    const QString text = QInputDialog::getText(this, QStringLiteral("查找"),
                                               QStringLiteral("查找内容："), QLineEdit::Normal,
                                               m_findText, &ok);
    if (!ok || text.isEmpty())
        return;
    m_findText = text;
    onFindNext();
}

void MainWindow::onFindNext()
{
    if (m_findText.isEmpty()) {
        onFind();
        return;
    }
    if (!m_log->find(m_findText))
        m_stateChip->setText(QStringLiteral("未找到：%1").arg(m_findText));
}

// ---------------------------------------------------------------------------
// 编辑
// ---------------------------------------------------------------------------

void MainWindow::onEditUndo()
{
    if (m_send != nullptr && m_send->hasFocus())
        m_send->undo();
    else if (m_log != nullptr)
        m_log->undo();
}

void MainWindow::onEditCut()
{
    if (m_send != nullptr)
        m_send->cut();
}

void MainWindow::onEditCopy()
{
    if (m_send != nullptr && m_send->hasFocus())
        m_send->copy();
    else if (m_log != nullptr)
        m_log->copy();
}

void MainWindow::onEditPaste()
{
    if (m_send != nullptr)
        m_send->paste();
}

void MainWindow::onEditSelectAll()
{
    if (m_send != nullptr && m_send->hasFocus())
        m_send->selectAll();
    else if (m_log != nullptr)
        m_log->selectAll();
}

// ---------------------------------------------------------------------------
// 最近打开
// ---------------------------------------------------------------------------

void MainWindow::addToRecent(const QString& path)
{
    if (path.isEmpty())
        return;
    m_recentFiles.removeAll(path);
    m_recentFiles.prepend(path);
    while (m_recentFiles.size() > kRecentMax)
        m_recentFiles.removeLast();

    for (int i = 0; i < kRecentMax; ++i) {
        const QString key = QStringLiteral("Settings/Recent%1").arg(i + 1);
        if (i < m_recentFiles.size())
            settings::setStr(key, m_recentFiles.at(i));
        else
            settings::remove(key);
    }
    settings::sync();
    refreshRecentMenu();
}

void MainWindow::refreshRecentMenu()
{
    if (m_recentMenu == nullptr)
        return;
    for (int i = 0; i < kRecentMax; ++i) {
        QAction* action = m_recentActions[i];
        if (action == nullptr)
            continue;
        if (i < m_recentFiles.size()) {
            const QString path = m_recentFiles.at(i);
            action->setText(QStringLiteral("%1  %2").arg(i + 1).arg(QFileInfo(path).fileName()));
            action->setToolTip(path);
            action->setVisible(true);
        } else {
            action->setVisible(false);
        }
    }
    m_recentMenu->setEnabled(!m_recentFiles.isEmpty());
}

void MainWindow::onOpenRecent(int index)
{
    if (index < 0 || index >= m_recentFiles.size())
        return;
    const QString path = m_recentFiles.at(index);
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly)) {
        showInfo(QStringLiteral("打开失败"), file.errorString());
        m_recentFiles.removeAt(index);
        refreshRecentMenu();
        return;
    }
    const QByteArray raw = file.readAll();
    file.close();
    m_log->setContent(raw.startsWith("{\\rtf") ? extractRtfText(raw) : QString::fromUtf8(raw));
    m_stateChip->setText(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
}

// ---------------------------------------------------------------------------
// 帮助 / 退出
// ---------------------------------------------------------------------------

void MainWindow::onShowUsage()
{
    QMessageBox::information(
        this, QStringLiteral("使用说明"),
        QStringLiteral(
            "<h3>基本流程</h3>"
            "<ol>"
            "<li>在串口设置栏选择串口号与波特率，按 F5 或工具栏 ▶ 打开串口</li>"
            "<li>在发报窗按行输入报文，每行一帧，字节间用空格：<code>01 03 00 00 00 01</code></li>"
            "<li>F2 或 Ctrl+Enter 发送当前行；工具菜单可开启循环/触发发送</li>"
            "<li>「添加校验」菜单可给当前行补 MODBUS/CCITT/ANSI 等校验值</li>"
            "</ol>"
            "<h3>快捷键</h3>"
            "<table>"
            "<tr><td>F5</td><td>打开/关闭串口</td></tr>"
            "<tr><td>F2 / Ctrl+Enter</td><td>手动单行发报</td></tr>"
            "<tr><td>F4</td><td>显示/隐藏发报窗</td></tr>"
            "<tr><td>F6</td><td>循环或触发发送设置</td></tr>"
            "<tr><td>Pause</td><td>暂停报文显示</td></tr>"
            "<tr><td>Ctrl+D</td><td>清除监视窗报文</td></tr>"
            "<tr><td>Ctrl+R</td><td>只读</td></tr>"
            "<tr><td>Ctrl+T</td><td>总在最上面</td></tr>"
            "<tr><td>Ctrl+B</td><td>串口设置栏显隐</td></tr>"
            "<tr><td>Ctrl+M</td><td>MODBUS 规约 CRC</td></tr>"
            "<tr><td>Ctrl+Alt+A / H</td><td>文本 ↔ 十六进制转换</td></tr>"
            "<tr><td>Ctrl+Alt+P</td><td>检查当前行格式</td></tr>"
            "</table>"));
}

void MainWindow::onShowAbout()
{
    const QString projectUrl = QString::fromLatin1(appinfo::ProjectUrl);
    const QString repositoryUrl = QString::fromLatin1(appinfo::RepositoryUrl);
    const QString email = QString::fromLatin1(appinfo::Email);
    const QString body =
        QStringLiteral(
            "<h3>%1</h3>"
            "<p><b>当前版本：</b>%2</p>"
            "<p>基于 <a href=\"%3\">%3</a> 进行重构。</p>"
            "<p><b>当前工程仓库：</b><a href=\"%4\">%4</a></p>"
            "<p><b>作者：</b>%5<br>"
            "<b>邮箱：</b><a href=\"mailto:%6\">%6</a></p>"
            "<p>Qt 6 重构版，可用于同时监视多个串口并发送数据。</p>"
            "<p>相对原版 1.x 的主要变化：</p>"
            "<ul>"
            "<li>日志满 20000 行自动淘汰最旧行，不再整屏清空</li>"
            "<li>接收数据批量刷新，高速数据下界面不卡顿</li>"
            "<li>队列代替跨线程裸指针，消除串包与崩溃</li>"
            "<li>十六进制解析带长度上限，4096 字节报文不再越界</li>"
            "<li>新增深色/浅色/跟随系统三种主题，可运行时切换</li>"
            "<li>配置继续使用 HKEY_CURRENT_USER\\Software\\WzmWorld\\SCC，"
            "原有配置可直接沿用</li>"
            "</ul>"
            "<p>报文文件格式为 UTF-8 纯文本，旧 RTF 文件可导入（有损）。</p>")
            .arg(QString::fromUtf8(appinfo::Name), QString::fromLatin1(appinfo::Version),
                 projectUrl, repositoryUrl, QString::fromLatin1(appinfo::Author), email);
    QDialog dialog(this);
    dialog.setObjectName(QStringLiteral("aboutDialog"));
    dialog.setWindowTitle(QStringLiteral("关于 NSCC"));
    dialog.setWindowIcon(appicon::icon());
    dialog.setModal(true);
    dialog.resize(560, 500);

    auto* layout = new QVBoxLayout(&dialog);
    layout->setContentsMargins(16, 14, 16, 16);
    auto* content = new QTextBrowser(&dialog);
    content->setObjectName(QStringLiteral("aboutText"));
    content->setFrameShape(QFrame::NoFrame);
    content->setOpenExternalLinks(true);
    content->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    content->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
    content->setHtml(body);
    layout->addWidget(content);
    dialog.exec();
}

void MainWindow::showInfo(const QString& title, const QString& text)
{
    MessageDialog::info(this, title, text);
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    qInfo("main: closeEvent start");
    if (m_automation != nullptr)
        m_automation->setEnabled(false);
    m_cycleTimer->stop();
    m_triggerTimer->stop();
    m_autoSaveTimer->stop();
    m_lockTimer->stop();
    saveSendPaneDraft();
    saveSettings();
    qInfo("main: closeEvent settings saved");
    m_serial.closeAll();
    qInfo("main: closeEvent ports closed");
    event->accept();
}

} // namespace scc
