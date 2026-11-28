#include "MainWindow.h"

#include "core/CheckSum.h"
#include "core/Hex.h"
#include "core/PortParams.h"
#include "core/Settings.h"
#include "ui/AppIcon.h"
#include "ui/SendPane.h"
#include "ui/Theme.h"
#include "ui/TitleBar.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QFrame>
#include <QGuiApplication>
#include <QHBoxLayout>
#include <QKeySequence>
#include <QLabel>
#include <QMenu>
#include <QMenuBar>
#include <QMessageBox>
#include <QPrintDialog>
#include <QPrinter>
#include <QScreen>
#include <QSplitter>
#include <QStatusBar>
#include <QStyle>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolButton>
#include <QVBoxLayout>
#include <QVector>

#ifdef Q_OS_WIN
#  include <dwmapi.h>
#  include <windows.h>
#  include <windowsx.h>
#endif

namespace scc {

namespace {

constexpr int kPortCount = 255;
constexpr int kMaxLogLines = 20000;
constexpr int kFlushIntervalMs = 16;
constexpr int kResizeBorder = 6;
constexpr int kRecentMax = 4;

// 旧版报文是 RTF；QTextDocument 不支持导入，这里做尽力提取。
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
// 构造 / 生命周期
// ---------------------------------------------------------------------------

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_sendSettings.rules.resize(10);
    m_filter.rules.resize(10);
    m_autoSave.directory = QDir::homePath() + QStringLiteral("/SCC");
    m_serial.setFlushInterval(kFlushIntervalMs);

    buildUi();
    buildMenus();
    buildConfigBar();
    buildStatusBar();
    connectSignals();
    loadSettings();
    refreshComboPorts();
    loadPortConfig(m_curCom);
    refreshRecentMenu();
    updateUiState();
    updateStatus();
}

MainWindow::~MainWindow() = default;

void MainWindow::buildUi()
{
    setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowMinMaxButtonsHint);
    setAttribute(Qt::WA_StyledBackground, true);
    setObjectName(QStringLiteral("mainWindow"));
    setWindowTitle(QStringLiteral("SCC 串口监视工具"));
    setWindowIcon(appicon::icon());
    resize(1280, 840);
    setMinimumSize(960, 620);

    auto* central = new QWidget(this);
    central->setObjectName(QStringLiteral("centralRoot"));
    auto* rootLayout = new QVBoxLayout(central);
    rootLayout->setContentsMargins(0, 0, 0, 0);
    rootLayout->setSpacing(0);

    m_titleBar = new TitleBar(central);
    m_titleBar->setTitle(QStringLiteral("SCC 串口监视工具"));
    m_titleBar->setSubtitle(QStringLiteral("串口监视与收发"));
    m_titleBar->setAppIcon(appicon::pixmap(18));
    rootLayout->addWidget(m_titleBar);

    m_menuBar = new QMenuBar(central);
    rootLayout->addWidget(m_menuBar);

    m_configBar = new QWidget(central);
    m_configBar->setObjectName(QStringLiteral("configBar"));
    m_configBar->setAttribute(Qt::WA_StyledBackground, true);
    m_configBar->setFixedHeight(46);
    rootLayout->addWidget(m_configBar);

    m_log = new LogView(central);
    m_log->setObjectName(QStringLiteral("logView"));
    m_send = new SendPane(central);
    m_send->setObjectName(QStringLiteral("sendPane"));

    auto* sendWrap = new QWidget(central);
    sendWrap->setObjectName(QStringLiteral("sendPaneWrap"));
    sendWrap->setAttribute(Qt::WA_StyledBackground, true);
    auto* sendLayout = new QVBoxLayout(sendWrap);
    sendLayout->setContentsMargins(0, 0, 0, 0);
    sendLayout->setSpacing(0);

    m_sendHeader = new QWidget(sendWrap);
    m_sendHeader->setObjectName(QStringLiteral("sendHeader"));
    m_sendHeader->setAttribute(Qt::WA_StyledBackground, true);
    m_sendHeader->setFixedHeight(30);
    auto* headerLayout = new QHBoxLayout(m_sendHeader);
    headerLayout->setContentsMargins(12, 0, 8, 0);
    headerLayout->setSpacing(8);

    auto* sendTitle = new QLabel(QStringLiteral("发报窗"), m_sendHeader);
    sendTitle->setObjectName(QStringLiteral("sendTitle"));
    headerLayout->addWidget(sendTitle);
    headerLayout->addStretch(1);

    m_sendMetrics = new QLabel(QStringLiteral("行 1 · 字节 1"), m_sendHeader);
    m_sendMetrics->setObjectName(QStringLiteral("sendMetrics"));
    headerLayout->addWidget(m_sendMetrics);

    auto* hideButton = new QToolButton(m_sendHeader);
    hideButton->setObjectName(QStringLiteral("secondaryAction"));
    hideButton->setText(QStringLiteral("隐藏"));
    hideButton->setCursor(Qt::PointingHandCursor);
    hideButton->setToolTip(QStringLiteral("隐藏发报窗"));
    connect(hideButton, &QToolButton::clicked, this, [this] { onToggleSendPane(false); });
    headerLayout->addWidget(hideButton);

    sendLayout->addWidget(m_sendHeader);
    sendLayout->addWidget(m_send, 1);

    auto* splitter = new QSplitter(Qt::Vertical, central);
    splitter->setObjectName(QStringLiteral("mainSplitter"));
    splitter->addWidget(m_log);
    splitter->addWidget(sendWrap);
    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(7);
    rootLayout->addWidget(splitter, 1);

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
}

void MainWindow::changeEvent(QEvent* event)
{
    if (event->type() == QEvent::WindowStateChange) {
        if (m_titleBar)
            m_titleBar->setMaximized(isMaximized());
        applyRoundedCorners();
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
    ::DwmSetWindowAttribute(hwnd, 33 /*DWMWA_WINDOW_CORNER_PREFERENCE*/, &preference,
                            sizeof(preference));
    BOOL dark = TRUE;
    ::DwmSetWindowAttribute(hwnd, 20 /*DWMWA_USE_IMMERSIVE_DARK_MODE*/, &dark, sizeof(dark));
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

void MainWindow::onToggleMaximizeState()
{
    m_titleBar->setMaximized(isMaximized());
}

// ---------------------------------------------------------------------------
// 菜单
// ---------------------------------------------------------------------------

void MainWindow::buildMenus()
{
    // ---- 文件 ----
    QMenu* fileMenu = m_menuBar->addMenu(QStringLiteral("文件(&F)"));
    fileMenu->addAction(QStringLiteral("打开监视报文…"), QKeySequence::Open, this,
                        &MainWindow::onOpenLog);
    fileMenu->addAction(QStringLiteral("保存监视报文"), QKeySequence::Save, this,
                        &MainWindow::onSaveLog);
    fileMenu->addAction(QStringLiteral("另存为…"), QKeySequence::SaveAs, this,
                        &MainWindow::onSaveLogAs);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("自动保存…"), this, &MainWindow::onShowAutoSave);
    m_recentMenu = fileMenu->addMenu(QStringLiteral("最近打开"));
    for (int i = 0; i < kRecentMax; ++i) {
        auto* action = new QAction(this);
        action->setVisible(false);
        connect(action, &QAction::triggered, this, [this, i] { onOpenRecent(i); });
        m_recentMenu->addAction(action);
        m_recentActions[i] = action;
    }
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("打印…"), QKeySequence::Print, this, &MainWindow::onPrintLog);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("退出"), QKeySequence::Quit, this, &QWidget::close);

    // ---- 编辑（作用于发报窗）----
    QMenu* editMenu = m_menuBar->addMenu(QStringLiteral("编辑(&E)"));
    editMenu->addAction(QStringLiteral("撤销"), QKeySequence::Undo, this, &MainWindow::onEditUndo);
    editMenu->addSeparator();
    editMenu->addAction(QStringLiteral("剪切"), QKeySequence::Cut, this, &MainWindow::onEditCut);
    editMenu->addAction(QStringLiteral("复制"), QKeySequence::Copy, this, &MainWindow::onEditCopy);
    editMenu->addAction(QStringLiteral("粘贴"), QKeySequence::Paste, this, &MainWindow::onEditPaste);
    editMenu->addAction(QStringLiteral("全选"), QKeySequence::SelectAll, this,
                        &MainWindow::onEditSelectAll);

    // ---- 视图 ----
    QMenu* viewMenu = m_menuBar->addMenu(QStringLiteral("视图(&V)"));
    m_timeAction = viewMenu->addAction(QStringLiteral("时间戳"));
    m_timeAction->setCheckable(true);
    m_portLabelAction = viewMenu->addAction(QStringLiteral("端口号"));
    m_portLabelAction->setCheckable(true);
    m_dirAction = viewMenu->addAction(QStringLiteral("收发方向"));
    m_dirAction->setCheckable(true);
    m_sendDisplayAction = viewMenu->addAction(QStringLiteral("显示发送"));
    m_sendDisplayAction->setCheckable(true);
    m_asciiRecvAction = viewMenu->addAction(QStringLiteral("ASCII 显示"));
    m_asciiRecvAction->setCheckable(true);
    viewMenu->addSeparator();
    m_pauseAction = viewMenu->addAction(QStringLiteral("暂停显示"));
    m_pauseAction->setCheckable(true);
    m_pauseAction->setShortcut(QKeySequence(QStringLiteral("F8")));
    viewMenu->addAction(QStringLiteral("清空显示"), QKeySequence(QStringLiteral("Ctrl+L")), this,
                        &MainWindow::onClearLog);
    viewMenu->addSeparator();
    m_readOnlyAction = viewMenu->addAction(QStringLiteral("只读"));
    m_readOnlyAction->setCheckable(true);
    m_wrapAction = viewMenu->addAction(QStringLiteral("自动换行"));
    m_wrapAction->setCheckable(true);
    viewMenu->addSeparator();
    m_topMostAction = viewMenu->addAction(QStringLiteral("窗口置顶"));
    m_topMostAction->setCheckable(true);

    // ---- 工具 ----
    QMenu* toolMenu = m_menuBar->addMenu(QStringLiteral("工具(&T)"));
    toolMenu->addAction(QStringLiteral("高级发送…"), this, &MainWindow::onShowSendSettings);
    toolMenu->addAction(QStringLiteral("报文过滤…"), this, &MainWindow::onShowFilterSettings);
    toolMenu->addAction(QStringLiteral("端口转发…"), this, &MainWindow::onShowTransmitSettings);
    toolMenu->addSeparator();
    m_cycleAction = toolMenu->addAction(QStringLiteral("循环发送"));
    m_cycleAction->setCheckable(true);
    m_triggerAction = toolMenu->addAction(QStringLiteral("触发发送"));
    m_triggerAction->setCheckable(true);
    toolMenu->addSeparator();
    m_asciiSendAction = toolMenu->addAction(QStringLiteral("ASCII 方式发送"));
    m_asciiSendAction->setCheckable(true);
    m_toNextAction = toolMenu->addAction(QStringLiteral("发送后跳到下一行"));
    m_toNextAction->setCheckable(true);
    m_stxAction = toolMenu->addAction(QStringLiteral("发送时加 STX(0x02)"));
    m_stxAction->setCheckable(true);
    m_etxAction = toolMenu->addAction(QStringLiteral("发送时加 ETX(0x03)"));
    m_etxAction->setCheckable(true);
    m_enterAction = toolMenu->addAction(QStringLiteral("发送时加回车"));
    m_enterAction->setCheckable(true);
    m_echoAction = toolMenu->addAction(QStringLiteral("发送时加换行"));
    m_echoAction->setCheckable(true);

    // ---- 添加校验 ----
    QMenu* csMenu = m_menuBar->addMenu(QStringLiteral("添加校验(&P)"));
    const struct {
        int mode;
        const char* name;
    } checks[] = {
        {checksum::ModbusCrc16, "MODBUS CRC16（前 6 字节，补全 8 字节）"},
        {checksum::AnsiCrc16, "CRC16/ANSI"},
        {checksum::CcittCrc16, "CRC16/CCITT"},
        {checksum::CcittCrc8, "CRC8/CCITT"},
        {checksum::AddSum, "累加和（单字节）"},
        {checksum::AddSumWord, "累加和（双字节）"},
    };
    for (const auto& c : checks) {
        connect(csMenu->addAction(QString::fromUtf8(c.name)), &QAction::triggered, this,
                [this, mode = c.mode] { onChecksumTriggered(mode); });
    }

    // ---- 窗口 ----
    QMenu* windowMenu = m_menuBar->addMenu(QStringLiteral("窗口(&W)"));
    const struct {
        const char* name;
        int layout;
    } layouts[] = {
        {"居中", 0},
        {"上半屏", 1},
        {"下半屏", 2},
        {"左半屏", 3},
        {"右半屏", 4},
    };
    for (const auto& l : layouts) {
        connect(windowMenu->addAction(QString::fromUtf8(l.name)), &QAction::triggered, this,
                [this, layout = l.layout] { onWindowLayout(layout); });
    }
    windowMenu->addSeparator();
    m_configBarAction = windowMenu->addAction(QStringLiteral("显示串口配置条"));
    m_configBarAction->setCheckable(true);
    m_configBarAction->setChecked(true);
    m_sendPaneAction = windowMenu->addAction(QStringLiteral("显示发报窗"));
    m_sendPaneAction->setCheckable(true);
    m_sendPaneAction->setChecked(true);

    // ---- 帮助 ----
    QMenu* helpMenu = m_menuBar->addMenu(QStringLiteral("帮助(&H)"));
    helpMenu->addAction(QStringLiteral("使用说明"), this, &MainWindow::onShowUsage);
    helpMenu->addAction(QStringLiteral("关于 SCC…"), this, &MainWindow::onShowAbout);
}

void MainWindow::buildConfigBar()
{
    auto* layout = new QHBoxLayout(m_configBar);
    layout->setContentsMargins(12, 8, 12, 8);
    layout->setSpacing(6);

    auto addLabel = [this, layout](const QString& text) {
        auto* label = new QLabel(text, m_configBar);
        label->setObjectName(QStringLiteral("fieldLabel"));
        layout->addWidget(label);
    };
    auto addSeparator = [this, layout]() {
        auto* line = new QFrame(m_configBar);
        line->setObjectName(QStringLiteral("vSep"));
        line->setFrameShape(QFrame::NoFrame);
        line->setFixedWidth(1);
        layout->addWidget(line);
    };

    m_portBox = new QComboBox(m_configBar);
    m_baudBox = new QComboBox(m_configBar);
    m_parityBox = new QComboBox(m_configBar);
    m_dataBox = new QComboBox(m_configBar);
    m_stopBox = new QComboBox(m_configBar);
    m_flowBox = new QComboBox(m_configBar);
    m_rtoBox = new QComboBox(m_configBar);

    for (int i = 0; i < kPortCount; ++i)
        m_portBox->addItem(QStringLiteral("COM%1").arg(i + 1));
    m_baudBox->addItems(params::baudNames());
    m_parityBox->addItems(params::parityNames());
    m_dataBox->addItems(params::dataBitsNames());
    m_stopBox->addItems(params::stopBitsNames());
    m_flowBox->addItems(params::flowNames());
    for (int i = 0; i < params::rtoCount(); ++i)
        m_rtoBox->addItem(QStringLiteral("%1 ms").arg(params::rtoFromIndex(i)));

    m_baudBox->setCurrentIndex(params::baudIndex(115200));

    const struct {
        QComboBox* box;
        int width;
    } sizing[] = {
        {m_portBox, 102}, {m_baudBox, 108}, {m_parityBox, 98},
        {m_dataBox, 60},  {m_stopBox, 72},  {m_rtoBox, 102}, {m_flowBox, 98},
    };
    for (const auto& s : sizing)
        s.box->setFixedWidth(s.width);

    addLabel(QStringLiteral("串口"));
    layout->addWidget(m_portBox);
    addSeparator();
    addLabel(QStringLiteral("参数"));
    layout->addWidget(m_baudBox);
    layout->addWidget(m_parityBox);
    layout->addWidget(m_dataBox);
    layout->addWidget(m_stopBox);
    layout->addWidget(m_rtoBox);
    layout->addWidget(m_flowBox);
    addSeparator();

    m_openAction = new QAction(QStringLiteral("打开串口"), this);
    connect(m_openAction, &QAction::triggered, this, &MainWindow::onToggleOpen);

    m_openButton = new QToolButton(m_configBar);
    m_openButton->setObjectName(QStringLiteral("primaryAction"));
    m_openButton->setDefaultAction(m_openAction);
    m_openButton->setCursor(Qt::PointingHandCursor);
    m_openButton->setToolButtonStyle(Qt::ToolButtonTextOnly);
    layout->addWidget(m_openButton);

    m_sendButton = new QToolButton(m_configBar);
    m_sendButton->setObjectName(QStringLiteral("secondaryAction"));
    m_sendButton->setText(QStringLiteral("发送"));
    m_sendButton->setCursor(Qt::PointingHandCursor);
    m_sendButton->setToolTip(QStringLiteral("发送当前行（Ctrl+Enter）"));
    connect(m_sendButton, &QToolButton::clicked, this, &MainWindow::onSendCurrentLine);
    layout->addWidget(m_sendButton);

    layout->addStretch(1);

    auto addChip = [this, layout](QAction* action) {
        auto* chip = new QToolButton(m_configBar);
        chip->setObjectName(QStringLiteral("toggleChip"));
        chip->setDefaultAction(action);
        chip->setToolButtonStyle(Qt::ToolButtonTextOnly);
        chip->setCursor(Qt::PointingHandCursor);
        layout->addWidget(chip);
        return chip;
    };
    m_chipSend = addChip(m_sendDisplayAction);
    m_chipTime = addChip(m_timeAction);
    m_chipPause = addChip(m_pauseAction);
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

    m_stateChip = mk(QStringLiteral("stateChip"));
    m_countChip = mk(QStringLiteral("countChip"));
    m_posChip = mk(QStringLiteral("lockChip"));
    m_capsChip = mk(QStringLiteral("lockChip"));
    m_numChip = mk(QStringLiteral("lockChip"));
    m_scrollChip = mk(QStringLiteral("lockChip"));

    m_capsChip->setText(QStringLiteral("大写"));
    m_numChip->setText(QStringLiteral("数字"));
    m_scrollChip->setText(QStringLiteral("滚动"));

    bar->addWidget(m_stateChip, 1);
    bar->addPermanentWidget(m_countChip);
    bar->addPermanentWidget(m_posChip);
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
    connect(m_cycleTimer, &QTimer::timeout, this, &MainWindow::onCycleTimeout);
    connect(m_triggerTimer, &QTimer::timeout, this, &MainWindow::onTriggerTimeout);
    connect(m_autoSaveTimer, &QTimer::timeout, this, &MainWindow::onAutoSaveTimeout);

    connect(m_titleBar, &TitleBar::minimizeRequested, this, &MainWindow::onMinimize);
    connect(m_titleBar, &TitleBar::maximizeRestoreRequested, this, &MainWindow::onMaximizeRestore);
    connect(m_titleBar, &TitleBar::closeRequested, this, &QWidget::close);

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
    connect(m_configBarAction, &QAction::toggled, this, &MainWindow::onToggleConfigBar);
    connect(m_sendPaneAction, &QAction::toggled, this, &MainWindow::onToggleSendPane);
}

// ---------------------------------------------------------------------------
// 编辑动作
// ---------------------------------------------------------------------------

void MainWindow::onEditUndo()
{
    if (m_send && m_send->hasFocus())
        m_send->undo();
    else if (m_log)
        m_log->undo();
}

void MainWindow::onEditCut()
{
    if (m_send)
        m_send->cut();
}

void MainWindow::onEditCopy()
{
    if (m_send && m_send->hasFocus())
        m_send->copy();
    else if (m_log)
        m_log->copy();
}

void MainWindow::onEditPaste()
{
    if (m_send)
        m_send->paste();
}

void MainWindow::onEditSelectAll()
{
    if (m_send && m_send->hasFocus())
        m_send->selectAll();
    else if (m_log)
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

void MainWindow::onUpdateRecentMenu()
{
    refreshRecentMenu();
}

// ---------------------------------------------------------------------------
// 配置读写
// ---------------------------------------------------------------------------

void MainWindow::loadSettings()
{
    m_curCom = settings::getInt(QStringLiteral("Settings/COMHis"), 0);
    if (m_curCom < 0 || m_curCom >= kPortCount)
        m_curCom = 0;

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

    for (int i = 0; i < kRecentMax; ++i) {
        const QString path =
            settings::getStr(QStringLiteral("Settings/Recent%1").arg(i + 1));
        if (!path.isEmpty())
            m_recentFiles << path;
    }

    m_portBox->setCurrentIndex(m_curCom);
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
    m_configBarAction->setChecked(true);
    m_sendPaneAction->setChecked(true);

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

    settings::sync();
}

void MainWindow::loadPortConfig(int comNo)
{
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
    if (cfg.flowCtrl >= 0 && cfg.flowCtrl < params::flowCount())
        m_flowBox->setCurrentIndex(cfg.flowCtrl);
}

void MainWindow::storePortConfig(int comNo)
{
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
    cfg.flowCtrl = m_flowBox->currentIndex();
    cfg.readIntervalTimeout = params::rtoFromIndex(m_rtoBox->currentIndex());
    return cfg;
}

void MainWindow::refreshComboPorts()
{
    const QSet<int> ports = SerialManager::presentPorts();
    QStringList names;
    for (int i = 0; i < kPortCount; ++i) {
        if (ports.contains(i))
            names << QStringLiteral("COM%1").arg(i + 1);
    }
    m_portBox->setToolTip(ports.isEmpty() ? QStringLiteral("未检测到串口")
                                          : QStringLiteral("本机串口：%1")
                                                .arg(names.join(QStringLiteral("、"))));
}

void MainWindow::applyFilterToLog()
{
    m_logOptions.onlyPort = m_filter.onlyCurrentPort ? m_curCom : -1;
    m_log->setOptions(m_logOptions);
}

void MainWindow::updateUiState()
{
    const bool open = m_serial.isOpen(m_curCom);
    if (open) {
        m_openAction->setText(QStringLiteral("关闭 %1").arg(SerialManager::comName(m_curCom)));
        m_openButton->setObjectName(QStringLiteral("secondaryAction"));
    } else {
        m_openAction->setText(QStringLiteral("打开串口"));
        m_openButton->setObjectName(QStringLiteral("primaryAction"));
    }
    m_openButton->style()->unpolish(m_openButton);
    m_openButton->style()->polish(m_openButton);

    m_sendButton->setEnabled(open);

    const bool editable = !open;
    m_portBox->setEnabled(editable);
    m_baudBox->setEnabled(editable);
    m_parityBox->setEnabled(editable);
    m_dataBox->setEnabled(editable);
    m_stopBox->setEnabled(editable);
    m_rtoBox->setEnabled(editable);
    m_flowBox->setEnabled(editable);

    updateTitleStatus();
}

void MainWindow::updateTitleStatus()
{
    const PortConfig cfg = currentPortConfigFromUi();

    // 校验位的标准单字母记法：N/O/E/M/S
    QString parityLetter = QStringLiteral("N");
    switch (cfg.parity) {
    case 1:
        parityLetter = QStringLiteral("O");
        break;
    case 2:
        parityLetter = QStringLiteral("E");
        break;
    case 3:
        parityLetter = QStringLiteral("M");
        break;
    case 4:
        parityLetter = QStringLiteral("S");
        break;
    default:
        break;
    }

    const QString stopText = cfg.stopBits == 0   ? QStringLiteral("1")
                             : cfg.stopBits == 1 ? QStringLiteral("1.5")
                                                 : QStringLiteral("2");
    const QString frameText =
        QStringLiteral("%1-%2-%3").arg(cfg.dataBits).arg(parityLetter).arg(stopText);
    m_titleBar->setSubtitle(QStringLiteral("%1 · %2 bps · %3%4")
                                .arg(SerialManager::comName(m_curCom))
                                .arg(cfg.baudRate)
                                .arg(frameText)
                                .arg(m_serial.isOpen(m_curCom) ? QStringLiteral(" · 已连接")
                                                               : QString()));
}

void MainWindow::updateStatus()
{
    const bool open = m_serial.isOpen(m_curCom);
    QString state = QStringLiteral("closed");
    if (m_logOptions.paused)
        state = QStringLiteral("paused");
    else if (open)
        state = QStringLiteral("open");

    m_stateChip->setProperty("state", state);
    m_stateChip->style()->unpolish(m_stateChip);
    m_stateChip->style()->polish(m_stateChip);

    if (m_logOptions.paused) {
        m_stateChip->setText(QStringLiteral("● 已暂停"));
    } else if (open) {
        m_stateChip->setText(
            QStringLiteral("● %1 已连接").arg(SerialManager::comName(m_curCom)));
    } else {
        m_stateChip->setText(
            QStringLiteral("○ %1 未打开").arg(SerialManager::comName(m_curCom)));
    }

    m_countChip->setText(
        QStringLiteral("收 %1 B · 发 %2 B").arg(m_rxBytes).arg(m_txBytes));
}

void MainWindow::onUpdateLockIndicators()
{
#ifdef Q_OS_WIN
    const bool caps = (::GetKeyState(VK_CAPITAL) & 0x0001) != 0;
    const bool num = (::GetKeyState(VK_NUMLOCK) & 0x0001) != 0;
    const bool scroll = (::GetKeyState(VK_SCROLL) & 0x0001) != 0;

    auto apply = [](QLabel* label, bool on) {
        label->setProperty("on", on);
        label->style()->unpolish(label);
        label->style()->polish(label);
    };
    apply(m_capsChip, caps);
    apply(m_numChip, num);
    apply(m_scrollChip, scroll);
#endif
}

void MainWindow::onCursorInfo(int line, int column)
{
    const int byteIndex = (m_asciiSend || column <= 1) ? column : ((column - 1) / 3 + 1);
    if (m_sendMetrics)
        m_sendMetrics->setText(
            QStringLiteral("行 %1 · 字节 %2").arg(line).arg(byteIndex));
    if (m_posChip)
        m_posChip->setText(QStringLiteral("行 %1 列 %2").arg(line).arg(column));
}

void MainWindow::showInfo(const QString& title, const QString& text)
{
    QMessageBox::information(this, title, text);
}

// ---------------------------------------------------------------------------
// 串口操作
// ---------------------------------------------------------------------------

void MainWindow::onPortBoxChanged(int index)
{
    if (index < 0 || index >= kPortCount)
        return;
    if (m_serial.isOpen(m_curCom))
        m_serial.close(m_curCom);
    m_curCom = index;
    loadPortConfig(m_curCom);
    applyFilterToLog();
    updateUiState();
    updateStatus();
}

void MainWindow::onToggleOpen()
{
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

void MainWindow::onPortOpened(int comNo)
{
    m_log->appendNotice(QStringLiteral("=== %1 已打开 ===").arg(SerialManager::comName(comNo)));
}

void MainWindow::onPortClosed(int comNo)
{
    m_log->appendNotice(QStringLiteral("=== %1 已关闭 ===").arg(SerialManager::comName(comNo)));
}

void MainWindow::onPortError(int comNo, const QString& message)
{
    m_log->appendNotice(
        QStringLiteral("!!! %1：%2").arg(SerialManager::comName(comNo)).arg(message));
    updateUiState();
}

void MainWindow::onDataBurst(int comNo, const QByteArray& data)
{
    if (data.isEmpty())
        return;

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
        m_txBytes += sent;
        m_log->appendData(target, data, false);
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
            QStringLiteral("● %1 未打开").arg(SerialManager::comName(comNo)));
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

    m_txBytes += sent;
    m_log->appendData(comNo, data, false);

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
    if (m_sendSettings.mode == 0) {
        line = (m_sendSettings.whichLine == 1) ? m_sendSettings.singleLine - 1
                                               : m_send->textCursor().blockNumber();
    } else {
        line = m_cycleLine;
        ++m_cycleLine;
        if (m_cycleLine > m_sendSettings.endLine - 1 || m_cycleLine < 0)
            m_cycleLine = qMax(0, m_sendSettings.startLine - 1);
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

void MainWindow::onToggleConfigBar(bool on)
{
    if (m_configBar)
        m_configBar->setVisible(on);
}

void MainWindow::onToggleSendPane(bool on)
{
    if (m_sendHeader)
        m_sendHeader->setVisible(on);
    if (m_send)
        m_send->setVisible(on);
    if (m_sendPaneAction && m_sendPaneAction->isChecked() != on)
        m_sendPaneAction->setChecked(on);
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
    QMessageBox box(this);
    box.setIcon(QMessageBox::Warning);
    box.setWindowTitle(QStringLiteral("报文格式"));
    box.setText(error);

    if (positionInLine >= 0) {
        QTextCursor cur = m_send->textCursor();
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.movePosition(QTextCursor::Right, QTextCursor::MoveAnchor,
                         qMin(positionInLine, cur.block().length() - 1));
        m_send->setTextCursor(cur);
    }
    box.exec();
}

void MainWindow::onShowSendSettings()
{
    SendSettingsDialog dlg(m_sendSettings, this);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_sendSettings = dlg.settings();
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
        this, QStringLiteral("打开监视报文"), QDir::homePath(),
        QStringLiteral("SCC 报文 (*.pcf *.txt *.rtf);;所有文件 (*.*)"));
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
    m_stateChip->setText(
        QStringLiteral("已保存 %1").arg(QFileInfo(m_lastSavePath).fileName()));
}

void MainWindow::onSaveLogAs()
{
    const QString defaultName =
        QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd HHmmss"))
        + QStringLiteral(".pcf");
    const QString path = QFileDialog::getSaveFileName(
        this, QStringLiteral("保存监视报文"), QDir::homePath() + QLatin1Char('/') + defaultName,
        QStringLiteral("SCC 报文 (*.pcf);;文本文件 (*.txt)"));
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
    QFont mono(theme::logFontFamily(), 9);
    mono.setStyleHint(QFont::Monospace);
    doc.setDefaultFont(mono);
    doc.setPlainText(m_log->toPlainText());
    doc.print(&printer);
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
            "<li>在配置条选择串口号与波特率，点击<b>打开串口</b>（Ctrl+O）</li>"
            "<li>在发报窗按行输入报文，每行一帧，字节间用空格：<code>01 03 00 00 00 01</code></li>"
            "<li>Ctrl+Enter 发送当前行；「发送」菜单可开启循环/触发发送</li>"
            "<li>「添加校验」可给当前行补 MODBUS/CCITT/ANSI 等校验值</li>"
            "</ol>"
            "<h3>快捷键</h3>"
            "<table>"
            "<tr><td>Ctrl+O</td><td>打开/关闭串口</td></tr>"
            "<tr><td>Ctrl+Enter</td><td>发送当前行</td></tr>"
            "<tr><td>Ctrl+Alt+A / H</td><td>文本 ↔ 十六进制转换</td></tr>"
            "<tr><td>Ctrl+Alt+P</td><td>检查当前行格式</td></tr>"
            "<tr><td>Ctrl+Alt+U / L</td><td>转大写 / 小写</td></tr>"
            "<tr><td>F8</td><td>暂停/继续显示</td></tr>"
            "<tr><td>Ctrl+L</td><td>清空显示</td></tr>"
            "</table>"));
}

void MainWindow::onShowAbout()
{
    QMessageBox::about(
        this, QStringLiteral("关于 SCC"),
        QStringLiteral(
            "<h3>SCC 串口监视工具 2.0</h3>"
            "<p>Qt 6 重构版，可用于同时监视多个串口并发送数据。</p>"
            "<p>相对 1.x 的主要变化：</p>"
            "<ul>"
            "<li>日志满 20000 行自动淘汰最旧行，不再整屏清空</li>"
            "<li>接收数据批量刷新，高速数据下界面不卡顿</li>"
            "<li>队列代替跨线程裸指针，消除串包与崩溃</li>"
            "<li>十六进制解析带长度上限，4096 字节报文不再越界</li>"
            "<li>配置仍保存在 HKEY_CURRENT_USER\\Software\\WzmWorld\\SCC，旧配置可直接沿用</li>"
            "</ul>"
            "<p>报文文件格式为 UTF-8 纯文本，旧 RTF 文件可导入（有损）。</p>"));
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    m_cycleTimer->stop();
    m_triggerTimer->stop();
    m_autoSaveTimer->stop();
    m_lockTimer->stop();
    saveSettings();
    m_serial.closeAll();
    event->accept();
}

} // namespace scc
