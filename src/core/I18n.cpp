#include "core/I18n.h"

#include "core/Settings.h"

#include <QHash>

namespace scc {

namespace {

struct Entry
{
    const char* zh;
    const char* en;
};

// 以中文原文为 key 的对照表。缺项直接回退中文。
const Entry kTable[] = {
    // 菜单
    {"文件(&F)", "&File"},
    {"编辑(&E)", "&Edit"},
    {"视图(&V)", "&View"},
    {"工具(&T)", "&Tools"},
    {"添加校验(&P)", "Chec&ksum"},
    {"窗口(&W)", "&Window"},
    {"帮助(&H)", "&Help"},

    // 文件
    {"打开监视报文(&O)…", "&Open Monitor Log…"},
    {"保存监视报文(&S)…", "&Save Monitor Log…"},
    {"定时保存、清除(&T)…", "&Auto Save / Clear…"},
    {"打开发送报文(&F)", "Open Send &File"},
    {"保存发送报文(&A)", "Save Send File(&A)"},
    {"打印(&P)…", "&Print…"},
    {"打印预览(&V)", "Print Pre&view"},
    {"最近打开", "Recent Files"},
    {"退出(&X)", "E&xit"},

    // 编辑
    {"撤消(&U)", "&Undo"},
    {"剪切(&T)", "Cu&t"},
    {"复制(&C)", "&Copy"},
    {"粘贴(&P)", "&Paste"},
    {"全选(&L)", "Select &All"},
    {"查找(&F)…", "&Find…"},
    {"查找下一个(&I)", "Find &Next"},

    // 视图
    {"暂停报文显示(&P)", "&Pause Display"},
    {"报文过滤设置(&F)…", "&Filter Settings…"},
    {"显示端口(&P)", "Show &Port"},
    {"显示发送报文(&D)", "Show Sent &Data"},
    {"显示时间(&T)", "Show &Time"},
    {"显示收发方向(&R)", "Show Di&rection"},
    {"清除监视窗报文(&C)", "&Clear Log"},
    {"只读(&Y)", "Read Onl&y"},
    {"自动换行(&W)", "&Word Wrap"},
    {"主题跟随系统", "Theme: Follow System"},    {"浅色主题", "Theme: Light"},
    {"字体大小", "Font Size"},
    {"小", "Small"},
    {"标准", "Default"},
    {"大", "Large"},
    {"特大", "Extra Large"},
    {"深色主题", "Theme: Dark"},
    {"语言", "Language"},
    {"中文", "中文"},
    {"English", "English"},

    // 工具
    {"打开串口(&O)", "&Open Port"},
    {"关闭串口(&O)", "&Close Port"},
    {"默认参数(&D)", "&Default Parameters"},
    {"刷新串口列表(&L)", "Refresh Port &List"},
    {"手动单行发报(&W)", "Send Current &Line"},
    {"发送后跳到下行(&N)", "Move to Next Line"},
    {"ASC模式接收(&R)", "ASCII Receive(&R)"},
    {"ASC模式发送(&S)", "ASCII Send(&S)"},
    {"ASC模式发送时", "When Sending ASCII"},
    {"加 STX(0x02)", "Add STX (0x02)"},
    {"加 ETX(0x03)", "Add ETX (0x03)"},
    {"加回车", "Append CR"},
    {"加换行", "Append LF"},
    {"循环发送(&C)", "&Cyclic Send"},
    {"触发模式发送(&T)", "&Trigger Send"},
    {"循环或触发发送设置(&A)…", "Cyclic / Trigger &Settings…"},
    {"转发设置(&Z)…", "For&warding Settings…"},

    // 校验
    {"累加和(&C)", "Additive &Sum"},
    {"保留高位的累加和(&H)", "Additive Sum (Keep &High)"},
    {"MODBUS规约CRC(&M)", "MODBUS CRC(&M)"},
    {"CCITT标准16位CRC(&O)", "CCITT 16-bit CRC(&O)"},
    {"CCITT标准8位CRC(&D)", "CCITT 8-bit CRC(&D)"},
    {"ANSI标准16位CRC(&A)", "ANSI 16-bit CRC(&A)"},
    {"CDT规约CRC(&T)", "CDT CRC(&T)"},
    {"原版未实现此校验，保留菜单项占位",
     "Not implemented in the original app; kept as a placeholder"},

    // 窗口
    {"工具栏(&T)", "&Toolbar"},
    {"状态栏(&S)", "&Status Bar"},
    {"发报窗(&W)", "Send &Pane"},
    {"串口设置栏(&C)", "Port &Settings Bar"},
    {"总在最上面(&A)", "Always on &Top"},
    {"居中(&G)", "&Center"},
    {"窗口位于屏幕", "Move Window To"},
    {"上 半 部", "Upper Half"},
    {"下 半 部", "Lower Half"},
    {"左 半 部", "Left Half"},
    {"右 半 部", "Right Half"},

    // 帮助
    {"使用说明", "Usage"},
    {"关于 NSCC(&A)…", "&About NSCC…"},
    {"关于 NSCC", "About NSCC"},

    // 工具栏 / 配置栏 tooltip
    {"保存", "Save"},
    {"允许 AI 控制（本会话）", "Allow AI control (this session)"},
    {"允许本机 AI 通过 MCP 控制串口和发报窗",
     "Allow local AI to control serial ports and the send pane through MCP"},
    {"AI 可控", "AI enabled"},
    {"清除", "Clear"},
    {"过滤", "Filter"},
    {"发报窗", "Send Pane"},
    {"监视日志", "Monitor Log"},
    {"↑ 发送", "↑ Send"},
    {"↓ 接收", "↓ Receive"},
    {"保存监视报文 (Ctrl+S)", "Save monitor log (Ctrl+S)"},
    {"暂停/继续报文显示 (Pause)", "Pause / resume display (Pause)"},
    {"发送当前行 (F2 / Ctrl+Enter)", "Send current line (F2 / Ctrl+Enter)"},
    {"循环发送 (F6 设置)", "Cyclic Send (F6 settings)"},
    {"触发模式发送 (F6 设置)", "Trigger Send (F6 settings)"},
    {"ASCII 模式接收", "ASCII Receive"},
    {"ASCII 模式发送", "ASCII Send"},
    {"打开串口", "Open Port"},
    {"关闭串口", "Close Port"},
    {"打开串口 (F5)", "Open Port (F5)"},
    {"关闭串口 (F5)", "Close Port (F5)"},
    {"RTO (ms)", "RTO (ms)"},
    {"连接", "Connect"},
    {"流控", "Flow"},
    {"打开", "Open"},
    {"暂停", "Pause"},
    {"发送", "Send"},
    {"循环", "Cycle"},
    {"触发", "Trigger"},
    {"收ASC", "RX ASCII"},
    {"发ASC", "TX ASCII"},
    {"保存监视报文", "Save monitor log"},
    {"显示/隐藏发报窗 (F4)", "Show/hide send pane (F4)"},
    {"清除监视窗报文 (Ctrl+D)", "Clear log (Ctrl+D)"},
    {"报文过滤设置", "Filter settings"},
    {"串口号", "Port"},
    {"串口", "Port"},
    {"波特率", "Baud rate"},
    {"校验位", "Parity"},
    {"校验", "Parity"},
    {"RTO", "RTO"},
    {"校验和", "Checksum"},
    {"模式", "Mode"},
    {"间隔", "Interval"},
    {"单行循环", "Single-line Cycle"},
    {"多行循环", "Multi-line Cycle"},
    {"高级", "Advanced"},
    {"高级发送设置 (F6)", "Advanced Send Settings (F6)"},
    {"添加校验", "Add Checksum"},
    {"循环发送模式", "Cyclic send mode"},
    {"循环发送间隔", "Cyclic send interval"},
    {"当前行没有报文，循环已停止", "Current line is empty; cycling stopped"},
    {"循环范围内没有可发送报文", "No sendable frames in the cyclic range"},
    {"数据位", "Data bits"},
    {"停止位", "Stop bits"},
    {"读间隔超时 RTO(ms)", "Read timeout RTO (ms)"},
    {"流控（暂不可改，保留兼容）", "Flow control (read-only, kept for compatibility)"},
    {"原版预留按钮，无功能", "Reserved by the original app; no function"},
    {"未检测到可用串口。插入设备后按 F7 刷新",
     "No serial port detected. Plug in a device and press F7."},
    {"检测到 %1 个串口：%2（F7 刷新）", "%1 port(s) detected: %2 (F7 to refresh)"},
    {"未检测到可用串口，按 F7 刷新", "No serial port detected. Press F7 to refresh."},
    {"刷新串口列表 (F7)", "Refresh port list (F7)"},

    // 状态栏
    {"就绪", "Ready"},
    {"已暂停", "Paused"},
    {"未选择串口", "No port selected"},
    {"%1 已连接", "%1 connected"},
    {"收 %1 B · 发 %2 B", "RX %1 B · TX %2 B"},
    {"大写", "CAPS"},
    {"数字", "NUM"},
    {"滚动", "SCRL"},
    {"已刷新串口列表", "Port list refreshed"},
    {"已打开 %1", "Opened %1"},
    {"已保存 %1", "Saved %1"},
    {"未找到：%1", "Not found: %1"},
    {"已自动保存：%1", "Auto-saved: %1"},
    {"该串口当前未被检测到", "This port is not currently detected"},

    // 空状态
    {"尚未打开串口", "No port open"},
    {"选择串口后按 F5 开始监视 · Ctrl+D 清除 · F4 发报窗",
     "Pick a port, press F5 to monitor · Ctrl+D clear · F4 send pane"},
    {"选择串口与波特率，按 F5 打开串口开始监视",
     "Pick a port and baud rate, then press F5 to start monitoring"},
    {"Ctrl+D 清除 · F4 发报窗 · F6 发送设置", "Ctrl+D clear · F4 send pane · F6 settings"},

    // 消息框
    {"打开串口失败", "Cannot open port"},
    {"未检测到可用串口。请插入设备后按 F7 刷新列表。",
     "No serial port detected. Plug in a device and press F7."},
    {"报文格式", "Message format"},
    {"参数错误", "Invalid parameter"},

    // 设置对话框
    {"高级发送设置", "Advanced Send Settings"},
    {"循环发送单行", "Cyclic: single line"},
    {"循环发送多行", "Cyclic: multiple lines"},
    {"当前行", "Current line"},
    {"指定行", "Specific line"},
    {"从", "From"},
    {"到", "To"},
    {"定时循环发送", "Cyclic Send"},
    {"发送间隔", "Interval"},
    {"单行来源", "Single-line source"},
    {"多行范围", "Multi-line range"},
    {"收到第 N 行内容时", "When line N is received"},
    {"发送第 M 行", "Send line M"},
    {"启用", "Enable"},
    {"触发发送", "Trigger Send"},
    {"触发后延迟", "Trigger delay"},
    {"应用", "Apply"},
    {"隐藏", "Hide"},
    {"第 %1 条触发规则的行号必须在 1~60000 之间",
     "Trigger rule %1: line number must be between 1 and 60000"},
    {"多行范围的结束行不能小于起始行", "End line must not be less than start line"},
    {"报文过滤", "Message Filter"},
    {"启用字节过滤（只显示匹配的报文）", "Enable byte filter (show matching frames only)"},
    {"只监视当前串口", "Only monitor the current port"},
    {"第 N 个字节", "Byte N"},
    {"值（十六进制）", "Value (hex)"},
    {"第 %1 条过滤规则的字节序号必须在 1~255 之间",
     "Filter rule %1: byte index must be between 1 and 255"},
    {"第 %1 条过滤规则的字节值必须是 00~FF", "Filter rule %1: value must be 00~FF"},
    {"端口转发", "Port Forwarding"},
    {"启用转发（任一端口收到的数据转发到另一端口）",
     "Enable forwarding (data received on one port is sent to the other)"},
    {"端口 A", "Port A"},
    {"端口 B", "Port B"},
    {"必须选择两个不同的串口", "You must pick two different ports"},
    {"自动保存", "Auto Save"},
    {"启用定时保存监视内容", "Enable timed saving of the log"},
    {"每次保存后清空显示", "Clear the log after each save"},
    {" 分钟", " min"},
    {"浏览…", "Browse…"},
    {"保存间隔", "Save interval"},
    {"保存目录", "Save directory"},
    {"选择自动保存目录", "Select the auto-save directory"},
    {"启用自动保存时必须选择保存目录", "A directory is required when auto-save is enabled"},
    {"发送失败", "Send failed"},
    {"无法启动循环发送", "Cannot start cyclic send"},
    {"请先打开串口", "Open a port first"},
    {"打开失败", "Cannot open file"},
    {"保存失败", "Cannot save file"},
    {"确定", "OK"},
    {"取消", "Cancel"},
    {"关闭", "Close"},
    {"是", "Yes"},
    {"否", "No"},

    // 下拉项
    {"无校验", "None"},
    {"奇校验", "Odd"},
    {"偶校验", "Even"},
    {"无", "None"},
    {"串口已打开，等待报文", "Serial port open - waiting for data"},
    {"%1 已连接，等待报文", "%1 connected - waiting for data"},
    {"收到或发送的数据将显示在这里 · Ctrl+D 清除 · F4 发报窗",
     "Incoming and outgoing data will appear here · Ctrl+D Clear · F4 Send Pane"},

    // 窗口/发报窗
    {"NSCC-串口监视工具", "NSCC - Serial Port Monitor"},
    {"发报窗", "Send Pane"},
    {"[行 %1，字节 %2 (%3)]", "[Line %1, Byte %2 (%3)]"},
    {"每行一帧，字节间用空格分隔，例如：01 03 00 00 00 01\n"
     "F2 / Ctrl+Enter 发送当前行 · Ctrl+Alt+A 转十六进制 · Ctrl+Alt+H 转文本 · "
     "Ctrl+Alt+P 检查格式",
     "One frame per line, bytes separated by spaces, e.g. 01 03 00 00 00 01\n"
     "F2 / Ctrl+Enter send current line · Ctrl+Alt+A to hex · Ctrl+Alt+H to text · "
     "Ctrl+Alt+P validate"},
};

QHash<QByteArray, QByteArray>& table()
{
    static QHash<QByteArray, QByteArray> map = [] {
        QHash<QByteArray, QByteArray> m;
        const int n = int(sizeof(kTable) / sizeof(kTable[0]));
        m.reserve(n);
        for (int i = 0; i < n; ++i)
            m.insert(QByteArray(kTable[i].zh), QByteArray(kTable[i].en));
        return m;
    }();
    return map;
}

} // namespace

I18n& I18n::instance()
{
    static I18n self;
    return self;
}

void I18n::install()
{
    const QString value =
        settings::getStr(QStringLiteral("Settings/Language"), QStringLiteral("zh"));
    instance().m_lang = (value == QLatin1String("en")) ? Lang::En : Lang::Zh;
}

void I18n::setLanguage(Lang lang, bool persist)
{
    if (instance().m_lang == lang)
        return;
    instance().m_lang = lang;
    if (persist)
        settings::setStr(QStringLiteral("Settings/Language"),
                         lang == Lang::En ? QStringLiteral("en") : QStringLiteral("zh"));
    emit instance().languageChanged();
}

QString tr(const char* zhSource)
{
    if (zhSource == nullptr)
        return QString();
    if (I18n::instance().language() == I18n::Lang::En) {
        const auto it = table().constFind(QByteArray(zhSource));
        if (it != table().constEnd())
            return QString::fromUtf8(it.value());
    }
    return QString::fromUtf8(zhSource);
}

void setLanguage(I18n::Lang lang)
{
    I18n::instance().setLanguage(lang, true);
}

} // namespace scc
