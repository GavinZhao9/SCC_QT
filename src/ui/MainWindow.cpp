#include "MainWindow.h"

#include "core/CheckSum.h"
#include "core/Hex.h"
#include "core/PortParams.h"
#include "core/Settings.h"
#include "ui/SendPane.h"

#include <QAction>
#include <QApplication>
#include <QCloseEvent>
#include <QComboBox>
#include <QDateTime>
#include <QDir>
#include <QFile>
#include <QFileDialog>
#include <QFileInfo>
#include <QGuiApplication>
#include <QKeySequence>
#include <QLabel>
#include <QMenuBar>
#include <QMessageBox>
#include <QScreen>
#include <QSplitter>
#include <QStatusBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTimer>
#include <QToolBar>
#include <QVBoxLayout>
#include <QVector>

#ifdef Q_OS_WIN
#  include <windows.h>
#  include <dwmapi.h>
#endif

namespace scc {

namespace {

constexpr int kPortCount = 255;
constexpr int kMaxLogLines = 20000;
constexpr int kFlushIntervalMs = 16;

const char* const kOpenText = "打开串口";
const char* const kCloseText = "关闭串口";

// 让 Windows 把标题栏也画成深色，和主题一致
void applyDarkTitleBar(HWND hwnd)
{
#ifdef Q_OS_WIN
    if (hwnd == nullptr)
        return;
    BOOL dark = TRUE;
    // 20 = DWMWA_USE_IMMERSIVE_DARK_MODE（Win10 2004+），19 为早期版本
    ::DwmSetWindowAttribute(hwnd, 20, &dark, sizeof(dark));
    ::DwmSetWindowAttribute(hwnd, 19, &dark, sizeof(dark));
#else
    Q_UNUSED(hwnd);
#endif
}

// 旧版报文是 RTF（CXRichEditView::SaveFile 用 SF_RTF）。
// QTextDocument 不支持导入 RTF，这里做一次尽力提取：剥掉控制字与
// fonttbl/colortbl 等目标组，保留可读文本。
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
                                             "pict",     "object",   "header",     "footer",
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

        // 控制序列
        ++i;
        if (i >= n)
            break;
        const QChar next = src.at(i);

        if (next == QLatin1Char('\'')) { // \'hh 十六进制字符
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

        if (!next.isLetter()) { // \\ \{ \} \* 等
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

        // 跳过 \wordN 的数字参数（可为负数）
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

MainWindow::MainWindow(QWidget* parent)
    : QMainWindow(parent)
{
    m_sendSettings.rules.resize(10);
    m_filter.rules.resize(10);
    m_autoSave.directory = QDir::homePath() + QStringLiteral("/SCC");
    m_serial.setFlushInterval(kFlushIntervalMs);

    buildUi();
    buildMenus();
    buildToolBar();
    buildStatusBar();
    connectSignals();
    loadSettings();
    refreshComboPorts();
    loadPortConfig(m_curCom);
    updateUiState();
    updateStatus();

    // 窗口真正建好后再改标题栏配色
    QTimer::singleShot(0, this, [this] {
        applyDarkTitleBar(reinterpret_cast<HWND>(winId()));
    });
}

MainWindow::~MainWindow() = default;

// ---------------------------------------------------------------------------
// 界面搭建
// ---------------------------------------------------------------------------

void MainWindow::buildUi()
{
    setWindowTitle(QStringLiteral("SCC 串口监视工具"));
    resize(1280, 820);

    m_log = new LogView(this);
    m_send = new SendPane(this);

    auto* splitter = new QSplitter(Qt::Vertical, this);
    splitter->addWidget(m_log);
    splitter->addWidget(m_send);
    splitter->setStretchFactor(0, 4);
    splitter->setStretchFactor(1, 1);
    splitter->setChildrenCollapsible(false);
    splitter->setHandleWidth(3);
    setCentralWidget(splitter);

    m_cycleTimer = new QTimer(this);
    m_cycleTimer->setTimerType(Qt::PreciseTimer);
    m_triggerTimer = new QTimer(this);
    m_triggerTimer->setSingleShot(true);
    m_autoSaveTimer = new QTimer(this);
}

void MainWindow::buildToolBar()
{
    auto* bar = addToolBar(QStringLiteral("串口"));
    bar->setObjectName(QStringLiteral("portToolBar"));
    bar->setMovable(false);
    bar->setFloatable(false);
    bar->setIconSize(QSize(16, 16));

    auto addCombo = [bar](QWidget* w, const QString& tip) {
        w->setToolTip(tip);
        bar->addWidget(w);
        return w;
    };

    m_portBox = new QComboBox(this);
    m_baudBox = new QComboBox(this);
    m_parityBox = new QComboBox(this);
    m_dataBox = new QComboBox(this);
    m_stopBox = new QComboBox(this);
    m_flowBox = new QComboBox(this);
    m_rtoBox = new QComboBox(this);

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
    m_flowBox->setEnabled(false); // 与原版一致：流控暂不改（保留数据兼容）

    // 固定宽度，避免 255 项的下拉框按最长项撑开导致工具栏溢出
    m_portBox->setMinimumWidth(96);
    m_portBox->setMaximumWidth(110);
    m_baudBox->setMinimumWidth(90);
    m_baudBox->setMaximumWidth(100);
    m_parityBox->setMinimumWidth(90);
    m_parityBox->setMaximumWidth(100);
    m_dataBox->setMinimumWidth(56);
    m_dataBox->setMaximumWidth(70);
    m_stopBox->setMinimumWidth(70);
    m_stopBox->setMaximumWidth(84);
    m_flowBox->setMinimumWidth(84);
    m_flowBox->setMaximumWidth(96);
    m_rtoBox->setMinimumWidth(90);
    m_rtoBox->setMaximumWidth(100);

    addCombo(m_portBox, QStringLiteral("串口号"));
    addCombo(m_baudBox, QStringLiteral("波特率"));
    addCombo(m_parityBox, QStringLiteral("校验位"));
    addCombo(m_dataBox, QStringLiteral("数据位"));
    addCombo(m_stopBox, QStringLiteral("停止位"));
    addCombo(m_flowBox, QStringLiteral("流控"));
    addCombo(m_rtoBox, QStringLiteral("读间隔超时（RTO）"));

    bar->addSeparator();
    m_openAction = bar->addAction(QString::fromUtf8(kOpenText));
    bar->addSeparator();

    m_sendDisplayAction = bar->addAction(QStringLiteral("显示发送"));
    m_sendDisplayAction->setCheckable(true);
    m_sendDisplayAction->setChecked(true);
    m_timeAction = bar->addAction(QStringLiteral("时间戳"));
    m_timeAction->setCheckable(true);
    m_pauseAction = bar->addAction(QStringLiteral("暂停"));
    m_pauseAction->setCheckable(true);
}

void MainWindow::buildMenus()
{
    // ---- 文件 ----
    QMenu* fileMenu = menuBar()->addMenu(QStringLiteral("文件(&F)"));
    fileMenu->addAction(QStringLiteral("打开监视报文…"), QKeySequence::Open, this,
                        &MainWindow::onOpenLog);
    fileMenu->addAction(QStringLiteral("保存监视报文…"), QKeySequence::Save, this,
                        &MainWindow::onSaveLog);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("自动保存…"), this, &MainWindow::onShowAutoSave);
    fileMenu->addSeparator();
    fileMenu->addAction(QStringLiteral("退出"), QKeySequence::Quit, this, &QWidget::close);

    // ---- 串口 ----
    QMenu* portMenu = menuBar()->addMenu(QStringLiteral("串口(&P)"));
    portMenu->addAction(QStringLiteral("打开/关闭当前串口"), QKeySequence(QStringLiteral("Ctrl+O")),
                        this, &MainWindow::onToggleOpen);
    portMenu->addAction(QStringLiteral("恢复默认参数"), this, [this] {
        if (m_serial.isOpen(m_curCom))
            return;
        m_baudBox->setCurrentIndex(params::baudIndex(115200));
        m_parityBox->setCurrentIndex(0);
        m_dataBox->setCurrentIndex(params::indexFromDataBits(8));
        m_stopBox->setCurrentIndex(0);
        m_rtoBox->setCurrentIndex(0);
    });

    // ---- 发送 ----
    QMenu* sendMenu = menuBar()->addMenu(QStringLiteral("发送(&S)"));
    sendMenu->addAction(QStringLiteral("发送当前行"), QKeySequence(QStringLiteral("Ctrl+Return")),
                        this, &MainWindow::onSendCurrentLine);
    m_cycleAction = sendMenu->addAction(QStringLiteral("循环发送"));
    m_cycleAction->setCheckable(true);
    m_triggerAction = sendMenu->addAction(QStringLiteral("触发发送"));
    m_triggerAction->setCheckable(true);
    sendMenu->addSeparator();
    sendMenu->addAction(QStringLiteral("高级发送设置…"), this, &MainWindow::onShowSendSettings);
    sendMenu->addSeparator();
    m_asciiSendAction = sendMenu->addAction(QStringLiteral("ASCII 方式发送"));
    m_asciiSendAction->setCheckable(true);
    m_toNextAction = sendMenu->addAction(QStringLiteral("发送后跳到下一行"));
    m_toNextAction->setCheckable(true);
    sendMenu->addSeparator();
    m_stxAction = sendMenu->addAction(QStringLiteral("发送时加 STX(0x02)"));
    m_stxAction->setCheckable(true);
    m_etxAction = sendMenu->addAction(QStringLiteral("发送时加 ETX(0x03)"));
    m_etxAction->setCheckable(true);
    m_enterAction = sendMenu->addAction(QStringLiteral("发送时加回车"));
    m_enterAction->setCheckable(true);
    m_echoAction = sendMenu->addAction(QStringLiteral("发送时加换行"));
    m_echoAction->setCheckable(true);

    // ---- 视图 ----
    QMenu* viewMenu = menuBar()->addMenu(QStringLiteral("视图(&V)"));
    m_asciiRecvAction = viewMenu->addAction(QStringLiteral("ASCII 方式显示"));
    m_asciiRecvAction->setCheckable(true);
    m_portLabelAction = viewMenu->addAction(QStringLiteral("显示端口号"));
    m_portLabelAction->setCheckable(true);
    m_dirAction = viewMenu->addAction(QStringLiteral("显示收发方向"));
    m_dirAction->setCheckable(true);
    m_readOnlyAction = viewMenu->addAction(QStringLiteral("只读"));
    m_readOnlyAction->setCheckable(true);
    m_wrapAction = viewMenu->addAction(QStringLiteral("自动换行"));
    m_wrapAction->setCheckable(true);
    m_topMostAction = viewMenu->addAction(QStringLiteral("窗口置顶"));
    m_topMostAction->setCheckable(true);
    viewMenu->addSeparator();
    viewMenu->addAction(QStringLiteral("清空显示"), QKeySequence(QStringLiteral("Ctrl+L")), this,
                        &MainWindow::onClearLog);
    viewMenu->addSeparator();

    QMenu* layoutMenu = viewMenu->addMenu(QStringLiteral("窗口布局"));
    const struct {
        const char* name;
        int layout;
    } layouts[] = {
        {"居中", 0}, {"上半屏", 1}, {"下半屏", 2}, {"左半屏", 3}, {"右半屏", 4},
    };
    for (const auto& l : layouts) {
        connect(layoutMenu->addAction(QString::fromUtf8(l.name)), &QAction::triggered, this,
                [this, layout = l.layout] { onWindowLayout(layout); });
    }

    // ---- 校验和 ----
    QMenu* csMenu = menuBar()->addMenu(QStringLiteral("校验和(&C)"));
    const struct {
        int mode;
        const char* name;
    } checks[] = {
        {checksum::ModbusCrc16, "MODBUS CRC16（前 6 字节，补全为 8 字节）"},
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

    // ---- 工具 ----
    QMenu* toolMenu = menuBar()->addMenu(QStringLiteral("工具(&T)"));
    toolMenu->addAction(QStringLiteral("报文过滤…"), this, &MainWindow::onShowFilterSettings);
    toolMenu->addAction(QStringLiteral("端口转发…"), this, &MainWindow::onShowTransmitSettings);

    // ---- 帮助 ----
    QMenu* helpMenu = menuBar()->addMenu(QStringLiteral("帮助(&H)"));
    helpMenu->addAction(QStringLiteral("关于 SCC…"), this, &MainWindow::onShowAbout);
}

void MainWindow::buildStatusBar()
{
    m_statusPort = new QLabel(this);
    m_statusCursor = new QLabel(this);
    m_statusCounters = new QLabel(this);

    statusBar()->addWidget(m_statusPort, 1);
    statusBar()->addPermanentWidget(m_statusCursor);
    statusBar()->addPermanentWidget(m_statusCounters);
}

void MainWindow::connectSignals()
{
    connect(&m_serial, &SerialManager::portOpened, this, &MainWindow::onPortOpened);
    connect(&m_serial, &SerialManager::portClosed, this, &MainWindow::onPortClosed);
    connect(&m_serial, &SerialManager::portError, this, &MainWindow::onPortError);
    connect(&m_serial, &SerialManager::dataBurst, this, &MainWindow::onDataBurst);

    connect(m_portBox, &QComboBox::currentIndexChanged, this, &MainWindow::onPortBoxChanged);
    connect(m_openAction, &QAction::triggered, this, &MainWindow::onToggleOpen);
    connect(m_send, &SendPane::cursorInfoChanged, this, &MainWindow::onCursorInfo);
    connect(m_send, &SendPane::sendRequested, this, &MainWindow::onSendCurrentLine);
    connect(m_send, &SendPane::validationFailed, this, &MainWindow::onValidationFailed);
    connect(m_cycleTimer, &QTimer::timeout, this, &MainWindow::onCycleTimeout);
    connect(m_triggerTimer, &QTimer::timeout, this, &MainWindow::onTriggerTimeout);
    connect(m_autoSaveTimer, &QTimer::timeout, this, &MainWindow::onAutoSaveTimeout);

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
}

// ---------------------------------------------------------------------------
// 配置读写
// ---------------------------------------------------------------------------

void MainWindow::loadSettings()
{
    m_curCom = settings::getInt(QStringLiteral("Settings/COMHis"), 0);
    if (m_curCom < 0 || m_curCom >= kPortCount)
        m_curCom = 0;

    // 与原版 Settings/Common 位布局兼容；首次运行给一个更友好的默认值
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

    // 高级发送
    m_sendSettings.intervalMs =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/CycTimer"), 1000);
    const int cycLine =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/CycLine"), 1);
    m_sendSettings.singleLine = cycLine & 0xFFFF;
    if (m_sendSettings.singleLine < 1)
        m_sendSettings.singleLine = 1;
    const int cycLines =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/CycLines"), 0x00020001);
    m_sendSettings.startLine = cycLines & 0xFFFF;
    m_sendSettings.endLine = (cycLines >> 16) & 0xFFFF;
    if (m_sendSettings.endLine < m_sendSettings.startLine)
        m_sendSettings.endLine = m_sendSettings.startLine + 1;

    const int advCommon =
        settings::getInt(QStringLiteral("Settings/AdvanceSend/Common"), 0);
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

    // 过滤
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

    // 转发
    const int tr = settings::getInt(QStringLiteral("Settings/Transmit/COM"), 0);
    if (tr != 0) {
        m_transmit.srcPort = tr & 0xFF;
        m_transmit.dstPort = (tr >> 8) & 0xFF;
        m_transmit.enabled = true;
        if (m_transmit.srcPort < 1 || m_transmit.srcPort > 255
            || m_transmit.dstPort < 1 || m_transmit.dstPort > 255)
            m_transmit = TransmitSettings{};
    }

    // 自动保存
    m_autoSave.directory = settings::getStr(QStringLiteral("Settings/AutoSave"),
                                            m_autoSave.directory);
    m_autoSave.intervalMinutes = settings::getInt(QStringLiteral("Settings/ASTime"), 1);
    if (m_autoSave.intervalMinutes < 1 || m_autoSave.intervalMinutes > 60000)
        m_autoSave.intervalMinutes = 1;
    m_autoSave.enabled = settings::getInt(QStringLiteral("Settings/ASEnabled"), 0) != 0;
    m_autoSave.clearAfterSave = settings::getInt(QStringLiteral("Settings/ASClear"), 0) != 0;

    // 同步到界面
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
                     (m_sendSettings.singleLine & 0xFFFF) | ((m_sendSettings.whichLine ? 1 : 0) << 16));
    settings::setInt(QStringLiteral("Settings/AdvanceSend/CycLines"),
                     (m_sendSettings.startLine & 0xFFFF) | ((m_sendSettings.endLine & 0xFFFF) << 16));
    settings::setInt(QStringLiteral("Settings/AdvanceSend/Common"),
                     (m_sendSettings.mode & 0x01) | (m_sendSettings.whichLine ? 0x02 : 0));
    settings::setInt(QStringLiteral("Settings/AdvanceSend/TriggerDelay"),
                     m_sendSettings.triggerDelayMs);
    for (int i = 0; i < m_sendSettings.rules.size(); ++i) {
        const TriggerRule& rule = m_sendSettings.rules.at(i);
        const QString key = QStringLiteral("Settings/AdvanceSend/Trigger%1").arg(i + 1);
        if (rule.enabled && rule.receivedLine > 0 && rule.sendLine > 0)
            settings::setInt(key, (rule.receivedLine & 0xFFFF) | ((rule.sendLine & 0xFFFF) << 16));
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
                     m_transmit.enabled ? ((m_transmit.srcPort & 0xFF)
                                           | ((m_transmit.dstPort & 0xFF) << 8))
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

// ---------------------------------------------------------------------------
// 串口操作
// ---------------------------------------------------------------------------

void MainWindow::refreshComboPorts()
{
    const QSet<int> ports = SerialManager::presentPorts();
    QStringList names;
    for (int i = 0; i < kPortCount; ++i) {
        if (ports.contains(i))
            names << QStringLiteral("COM%1").arg(i + 1);
    }
    if (ports.isEmpty())
        m_portBox->setToolTip(QStringLiteral("未检测到串口"));
    else
        m_portBox->setToolTip(QStringLiteral("本机串口：%1").arg(names.join(QStringLiteral("、"))));
}

void MainWindow::onPortBoxChanged(int index)
{
    if (index < 0 || index >= kPortCount)
        return;
    if (m_serial.isOpen(m_curCom))
        m_serial.close(m_curCom);
    m_curCom = index;
    loadPortConfig(m_curCom);
    applyFilterToLog(); // "仅当前串口"的过滤目标要跟着切换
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
        if (m_serial.open(m_curCom, cfg, &error)) {
            storePortConfig(m_curCom);
        } else {
            showInfo(QStringLiteral("打开串口失败"), error);
        }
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

bool MainWindow::parseLineAt(int lineIndex, QByteArray* bytes, QString* error) const
{
    const QString line = sendPaneLine(lineIndex);
    if (line.trimmed().isEmpty()) {
        if (error != nullptr)
            *error = QStringLiteral("该行为空");
        return false;
    }
    bool ok = false;
    int pos = -1;
    const QByteArray data = parseHex(line, &ok, error, &pos);
    if (!ok)
        return false;
    *bytes = data;
    return true;
}

bool MainWindow::sendLine(int comNo, int lineIndex)
{
    if (!m_serial.isOpen(comNo)) {
        m_log->appendNotice(QStringLiteral("发送失败：%1 未打开")
                                .arg(SerialManager::comName(comNo)));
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
// 显示与状态
// ---------------------------------------------------------------------------

void MainWindow::onClearLog()
{
    m_log->clearAll();
}

void MainWindow::onTogglePause(bool on)
{
    m_logOptions.paused = on;
    m_log->setOptions(m_logOptions);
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

void MainWindow::updateUiState()
{
    const bool open = m_serial.isOpen(m_curCom);
    m_openAction->setText(open ? QStringLiteral("%1 (%2)").arg(QString::fromUtf8(kCloseText),
                                                              SerialManager::comName(m_curCom))
                               : QStringLiteral("%1 (%2)").arg(QString::fromUtf8(kOpenText),
                                                              SerialManager::comName(m_curCom)));

    const bool editable = !open;
    m_portBox->setEnabled(editable);
    m_baudBox->setEnabled(editable);
    m_parityBox->setEnabled(editable);
    m_dataBox->setEnabled(editable);
    m_stopBox->setEnabled(editable);
    m_rtoBox->setEnabled(editable);
    m_flowBox->setEnabled(false);
}

void MainWindow::updateStatus()
{
    if (m_serial.isOpen(m_curCom)) {
        const PortConfig cfg = currentPortConfigFromUi();
        m_statusPort->setText(QStringLiteral("%1　%2-%3-%4-%5　RTO %6ms")
                                  .arg(SerialManager::comName(m_curCom))
                                  .arg(cfg.baudRate)
                                  .arg(cfg.dataBits)
                                  .arg(params::parityName(cfg.parity))
                                  .arg(cfg.stopBits == 0 ? QStringLiteral("1")
                                                         : (cfg.stopBits == 1
                                                                ? QStringLiteral("1.5")
                                                                : QStringLiteral("2")))
                                  .arg(cfg.readIntervalTimeout));
    } else {
        m_statusPort->setText(QStringLiteral("%1　未打开").arg(SerialManager::comName(m_curCom)));
    }
    m_statusCounters->setText(QStringLiteral("收 %1 字节　发 %2 字节")
                                  .arg(m_rxBytes)
                                  .arg(m_txBytes));
}

void MainWindow::onCursorInfo(int line, int column)
{
    const int byteIndex = (m_asciiSend || column <= 1) ? column : ((column - 1) / 3 + 1);
    m_statusCursor->setText(QStringLiteral("行 %1　列 %2　字节 %3").arg(line).arg(column).arg(byteIndex));
}

// ---------------------------------------------------------------------------
// 校验和 / 对话框
// ---------------------------------------------------------------------------

void MainWindow::onChecksumTriggered(int mode)
{
    QString error;
    if (!m_send->applyChecksum(mode, &error) && !error.isEmpty())
        m_statusPort->setText(error);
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

void MainWindow::applyFilterToLog()
{
    m_logOptions.onlyPort = (m_filter.onlyCurrentPort) ? m_curCom : -1;
    m_log->setOptions(m_logOptions);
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
            m_log->appendNotice(QStringLiteral("自动保存失败：目录不存在 %1")
                                    .arg(m_autoSave.directory));
            m_autoSaveTimer->stop();
            return;
        }

        const QString name =
            QDateTime::currentDateTime().toString(QStringLiteral("yyyyMMdd HHmm"))
            + QStringLiteral(".pcf");
        const QString path = dir.filePath(name);

        QFile file(path);
        if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate)) {
            m_log->appendNotice(
                QStringLiteral("自动保存失败：%1").arg(file.errorString()));
            m_autoSaveTimer->stop();
            return;
        }
        file.write(m_log->toPlainText().toUtf8());
        file.close();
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

    QString text;
    if (raw.startsWith("{\\rtf"))
        text = QStringLiteral("[旧版 RTF 报文，已尽力提取纯文本]\n") + extractRtfText(raw);
    else
        text = QString::fromUtf8(raw);

    m_log->setContent(text);
    m_statusPort->setText(QStringLiteral("已打开 %1").arg(QFileInfo(path).fileName()));
}

void MainWindow::onSaveLog()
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
    m_statusPort->setText(QStringLiteral("已保存 %1").arg(QFileInfo(path).fileName()));
}

// ---------------------------------------------------------------------------
// 其他
// ---------------------------------------------------------------------------

void MainWindow::showInfo(const QString& title, const QString& text)
{
    QMessageBox::information(this, title, text);
}

void MainWindow::onShowAbout()
{
    QMessageBox::about(
        this, QStringLiteral("关于 SCC"),
        QStringLiteral(
            "<h3>SCC 串口监视工具 2.0</h3>"
            "<p>Qt 6 重构版，可用于同时监视多个串口并发送数据。</p>"
            "<p>本版本相对 1.x 的主要变化：</p>"
            "<ul>"
            "<li>日志满 20000 行后自动淘汰最旧行，不再整屏清空</li>"
            "<li>接收数据批量刷新，高速数据下界面不再卡顿</li>"
            "<li>用队列代替跨线程裸指针，消除高速数据下的串包与崩溃</li>"
            "<li>十六进制解析带长度上限，4096 字节报文不再越界</li>"
            "<li>源码与界面改为 UTF-8，不再受系统区域设置影响</li>"
            "<li>配置仍保存在 HKEY_CURRENT_USER\\Software\\WzmWorld\\SCC，旧配置可直接沿用</li>"
            "</ul>"
            "<p>报文文件格式由 RTF 改为 UTF-8 纯文本，旧文件可导入（有损）。</p>"));
}

void MainWindow::closeEvent(QCloseEvent* event)
{
    m_cycleTimer->stop();
    m_triggerTimer->stop();
    m_autoSaveTimer->stop();
    saveSettings();
    m_serial.closeAll();
    event->accept();
}

} // namespace scc
