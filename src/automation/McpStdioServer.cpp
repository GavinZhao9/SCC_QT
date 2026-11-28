#include "McpStdioServer.h"

#include "AutomationProtocol.h"
#include "AppInfo.h"

#include <QCoreApplication>
#include <QDir>
#include <QElapsedTimer>
#include <QFile>
#include <QFileInfo>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QLocalSocket>
#include <QThread>

#ifndef NOMINMAX
#  define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>
#include <shellapi.h>

#include <cstdio>
#include <iostream>
#include <string>

namespace scc {
namespace automation {

namespace {

QJsonObject textResult(const QString& text)
{
    return QJsonObject{{QStringLiteral("content"),
                        QJsonArray{QJsonObject{{QStringLiteral("type"),
                                                QStringLiteral("text")},
                                               {QStringLiteral("text"), text}}}},
                       {QStringLiteral("resultType"), QStringLiteral("complete")}};
}

QJsonObject objectSchema(const QJsonObject& properties, const QJsonArray& required = {})
{
    return QJsonObject{{QStringLiteral("type"), QStringLiteral("object")},
                       {QStringLiteral("properties"), properties},
                       {QStringLiteral("required"), required},
                       {QStringLiteral("additionalProperties"), false}};
}

QJsonObject prop(const QString& type, const QString& description)
{
    return QJsonObject{{QStringLiteral("type"), type},
                       {QStringLiteral("description"), description}};
}

QJsonObject enumProp(const QString& description, const QJsonArray& values,
                     const QString& defaultValue = {})
{
    QJsonObject result = prop(QStringLiteral("string"), description);
    result.insert(QStringLiteral("enum"), values);
    if (!defaultValue.isEmpty())
        result.insert(QStringLiteral("default"), defaultValue);
    return result;
}

QJsonObject annotations(bool readOnly, bool destructive)
{
    return QJsonObject{{QStringLiteral("readOnlyHint"), readOnly},
                       {QStringLiteral("destructiveHint"), destructive},
                       {QStringLiteral("openWorldHint"), false}};
}

QJsonArray tools()
{
    QJsonArray result;
    auto add = [&result](const QString& name, const QString& description,
                         const QJsonObject& schema, bool readOnly, bool destructive) {
        result.append(QJsonObject{
            {QStringLiteral("name"), name},
            {QStringLiteral("description"), description},
            {QStringLiteral("inputSchema"), schema},
            {QStringLiteral("annotations"), annotations(readOnly, destructive)},
        });
    };

    add(QStringLiteral("nscc_get_state"),
        QStringLiteral("读取 NSCC 当前串口、循环发送、计数和可选日志状态。"),
        objectSchema(
            {{QStringLiteral("include_log"),
              prop(QStringLiteral("boolean"), QStringLiteral("是否返回最近日志"))},
             {QStringLiteral("log_chars"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 0},
                          {QStringLiteral("maximum"), 20000},
                          {QStringLiteral("default"), 4000},
                          {QStringLiteral("description"),
                           QStringLiteral("日志最多返回字符数")}}}}),
        true, false);

    add(QStringLiteral("serial_list_ports"),
        QStringLiteral("列出当前机器上真实存在的串口及打开状态。"),
        objectSchema({}), true, false);

    QJsonObject config = objectSchema(
        {{QStringLiteral("baud_rate"),
          QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                      {QStringLiteral("minimum"), 1}}},
         {QStringLiteral("parity"),
          QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                      {QStringLiteral("minimum"), 0},
                      {QStringLiteral("maximum"), 4}}},
         {QStringLiteral("data_bits"),
          QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                      {QStringLiteral("minimum"), 4},
                      {QStringLiteral("maximum"), 8}}},
         {QStringLiteral("stop_bits"),
          QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                      {QStringLiteral("minimum"), 0},
                      {QStringLiteral("maximum"), 2}}},
         {QStringLiteral("flow_control"),
          QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                      {QStringLiteral("minimum"), 0},
                      {QStringLiteral("maximum"), 5}}},
         {QStringLiteral("rto_ms"),
          QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                      {QStringLiteral("minimum"), 0}}}});

    add(QStringLiteral("serial_open"),
        QStringLiteral("打开指定串口；未给出的参数沿用 GUI 当前配置。"),
        objectSchema(
            {{QStringLiteral("port"), prop(QStringLiteral("string"),
                                           QStringLiteral("COM3 或 3"))},
             {QStringLiteral("config"), config}},
            {QStringLiteral("port")}),
        false, false);

    add(QStringLiteral("serial_close"),
        QStringLiteral("关闭指定串口，省略 port 时关闭当前串口。"),
        objectSchema(
            {{QStringLiteral("port"),
              prop(QStringLiteral("string"), QStringLiteral("COM3 或 3"))}}),
        false, false);

    add(QStringLiteral("serial_write"),
        QStringLiteral("向已打开串口发送 HEX、UTF-8 或 Base64 数据。"),
        objectSchema(
            {{QStringLiteral("port"),
              prop(QStringLiteral("string"), QStringLiteral("COM3 或 3"))},
             {QStringLiteral("data"),
              prop(QStringLiteral("string"), QStringLiteral("待发送数据"))},
             {QStringLiteral("encoding"),
              enumProp(QStringLiteral("数据编码"),
                       QJsonArray{QStringLiteral("hex"), QStringLiteral("utf8"),
                                  QStringLiteral("base64")},
                       QStringLiteral("hex"))}},
            {QStringLiteral("data")}),
        false, false);

    add(QStringLiteral("serial_read"),
        QStringLiteral("从端口接收/发送缓存读取数据；可用 after_seq 延续游标。"),
        objectSchema(
            {{QStringLiteral("port"),
              prop(QStringLiteral("string"), QStringLiteral("COM3 或 3"))},
             {QStringLiteral("after_seq"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 0}}},
             {QStringLiteral("direction"),
              enumProp(QStringLiteral("方向"),
                       QJsonArray{QStringLiteral("rx"), QStringLiteral("tx"),
                                  QStringLiteral("both")},
                       QStringLiteral("both"))},
             {QStringLiteral("timeout_ms"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 0},
                          {QStringLiteral("maximum"), 60000},
                          {QStringLiteral("default"), 0}}}},
            {QStringLiteral("port")}),
        true, false);

    const QJsonObject matchProperties = {
        {QStringLiteral("port"),
         prop(QStringLiteral("string"), QStringLiteral("COM3 或 3"))},
        {QStringLiteral("match"), prop(QStringLiteral("string"), QStringLiteral("期望数据"))},
        {QStringLiteral("match_encoding"),
         enumProp(QStringLiteral("匹配数据编码"),
                  QJsonArray{QStringLiteral("hex"), QStringLiteral("utf8"),
                             QStringLiteral("base64")},
                  QStringLiteral("hex"))},
        {QStringLiteral("match_mode"),
         enumProp(QStringLiteral("匹配模式"),
                  QJsonArray{QStringLiteral("contains"), QStringLiteral("exact"),
                             QStringLiteral("regex")},
                  QStringLiteral("contains"))},
        {QStringLiteral("timeout_ms"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("minimum"), 1},
                     {QStringLiteral("maximum"), 60000},
                     {QStringLiteral("default"), 5000}}},
        {QStringLiteral("after_seq"),
         QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                     {QStringLiteral("minimum"), 0}}},
    };
    add(QStringLiteral("serial_expect"),
        QStringLiteral("等待接收数据满足 contains、exact 或 regex 条件。"),
        objectSchema(matchProperties,
                     {QStringLiteral("port"), QStringLiteral("match")}),
        true, false);

    QJsonObject transactionProperties = matchProperties;
    transactionProperties.insert(
        QStringLiteral("data"),
        prop(QStringLiteral("string"), QStringLiteral("待发送请求数据")));
    transactionProperties.insert(
        QStringLiteral("encoding"),
        enumProp(QStringLiteral("发送数据编码"),
                 QJsonArray{QStringLiteral("hex"), QStringLiteral("utf8"),
                            QStringLiteral("base64")},
                 QStringLiteral("hex")));
    add(QStringLiteral("serial_transaction"),
        QStringLiteral("发送请求并等待预期响应，返回请求/应答测试结果。"),
        objectSchema(transactionProperties,
                     {QStringLiteral("port"), QStringLiteral("data"),
                      QStringLiteral("match")}),
        false, false);

    add(QStringLiteral("send_pane_get_text"),
        QStringLiteral("读取可见发报窗内容。"), objectSchema({}), true, false);
    add(QStringLiteral("send_pane_set_text"),
        QStringLiteral("设置可见发报窗内容并保存为草稿。"),
        objectSchema(
            {{QStringLiteral("text"),
              prop(QStringLiteral("string"), QStringLiteral("发报窗完整文本"))}},
            {QStringLiteral("text")}),
        false, false);
    add(QStringLiteral("send_pane_send_line"),
        QStringLiteral("按 NSCC 当前 HEX/ASCII 规则发送发报窗当前行。"),
        objectSchema(
            {{QStringLiteral("port"),
              prop(QStringLiteral("string"), QStringLiteral("COM3 或 3"))}}),
        false, false);
    add(QStringLiteral("cycle_start"),
        QStringLiteral("启动 NSCC 的单行或多行循环发送。"),
        objectSchema(
            {{QStringLiteral("mode"),
              enumProp(QStringLiteral("循环模式"),
                       QJsonArray{QStringLiteral("single"), QStringLiteral("multi")})},
             {QStringLiteral("line"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 1}}},
             {QStringLiteral("start_line"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 1}}},
             {QStringLiteral("end_line"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 1}}},
             {QStringLiteral("interval_ms"),
              QJsonObject{{QStringLiteral("type"), QStringLiteral("integer")},
                          {QStringLiteral("minimum"), 20},
                          {QStringLiteral("maximum"), 108000000}}}}),
        false, false);
    add(QStringLiteral("cycle_stop"), QStringLiteral("停止循环发送。"),
        objectSchema({}), false, false);
    add(QStringLiteral("log_clear"), QStringLiteral("清空监视窗日志。"),
        objectSchema({}), false, true);
    return result;
}

QJsonObject errorResult(int code, const QString& message, const QJsonValue& data = {})
{
    QJsonObject error{{QStringLiteral("code"), code},
                      {QStringLiteral("message"), message}};
    if (!data.isUndefined())
        error.insert(QStringLiteral("data"), data);
    return QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                       {QStringLiteral("error"), error}};
}

void writeMessage(const QJsonObject& message)
{
    QByteArray line = QJsonDocument(message).toJson(QJsonDocument::Compact);
    line.append('\n');
    std::fwrite(line.constData(), 1, static_cast<size_t>(line.size()), stdout);
    std::fflush(stdout);
}

class Bridge
{
public:
    explicit Bridge(QString profile)
        : m_profile(std::move(profile))
    {
    }

    QJsonObject handle(const QJsonObject& request);

private:
    bool ensureConnected(QString* error);
    bool launchGuiIfNeeded();
    bool sendIpc(const QString& tool, const QJsonObject& args, int timeoutMs,
                 QJsonObject* response, QString* error);
    QJsonObject callTool(const QString& name, const QJsonObject& args);

    QString m_profile;
    QLocalSocket m_socket;
    QByteArray m_readBuffer;
    quint64 m_nextIpcId = 1;
};

bool Bridge::launchGuiIfNeeded()
{
    bool runtimeOk = false;
    const QJsonObject runtime =
        readJsonObject(runtimePath(m_profile), &runtimeOk);
    if (runtimeOk
        && processAlive(static_cast<qint64>(
            runtime.value(QStringLiteral("pid")).toDouble())))
        return false;

    const std::wstring executable =
        QDir::toNativeSeparators(QCoreApplication::applicationFilePath()).toStdWString();
    const std::wstring directory =
        QDir::toNativeSeparators(QCoreApplication::applicationDirPath()).toStdWString();
    const std::wstring parameters =
        m_profile.isEmpty()
            ? std::wstring()
            : (L"--profile \"" + m_profile.toStdWString() + L"\"");
    SHELLEXECUTEINFOW execute{};
    execute.cbSize = sizeof(execute);
    execute.fMask = SEE_MASK_NOCLOSEPROCESS;
    execute.lpFile = executable.c_str();
    execute.lpParameters = parameters.empty() ? nullptr : parameters.c_str();
    execute.lpDirectory = directory.c_str();
    execute.nShow = SW_SHOWNORMAL;
    if (ShellExecuteExW(&execute) && execute.hProcess != nullptr)
        CloseHandle(execute.hProcess);
    return true;
}

bool Bridge::ensureConnected(QString* error)
{
    if (m_socket.state() == QLocalSocket::ConnectedState)
        return true;

    bool tokenOk = false;
    QJsonObject tokenFile = readJsonObject(tokenPath(m_profile), &tokenOk);
    if (tokenOk
        && !processAlive(static_cast<qint64>(
            tokenFile.value(QStringLiteral("pid")).toDouble()))) {
        QFile::remove(tokenPath(m_profile));
        tokenOk = false;
        tokenFile = {};
    }
    if (!tokenOk) {
        launchGuiIfNeeded();
        QElapsedTimer timer;
        timer.start();
        while (!tokenOk && timer.elapsed() < 15000) {
            QThread::msleep(100);
            QCoreApplication::processEvents();
            tokenFile = readJsonObject(tokenPath(m_profile), &tokenOk);
        }
    }
    if (!tokenOk) {
        *error = QStringLiteral(
            "NSCC 已启动，但 AI 控制尚未授权。请在 NSCC 窗口顶部点击“AI 控制”后重试。");
        return false;
    }

    const QString token = tokenFile.value(QStringLiteral("token")).toString();
    const QString server = tokenFile.value(QStringLiteral("server")).toString();
    if (token.isEmpty() || server.isEmpty()) {
        *error = QStringLiteral("AI 控制授权文件无效，请关闭并重新开启 AI 控制。");
        return false;
    }

    m_socket.abort();
    m_readBuffer.clear();
    m_socket.connectToServer(server);
    if (!m_socket.waitForConnected(2000)) {
        *error = QStringLiteral("无法连接 NSCC AI 控制通道：%1")
                     .arg(m_socket.errorString());
        return false;
    }
    return true;
}

bool Bridge::sendIpc(const QString& tool, const QJsonObject& args, int timeoutMs,
                     QJsonObject* response, QString* error)
{
    if (!ensureConnected(error))
        return false;
    bool tokenOk = false;
    const QJsonObject tokenFile = readJsonObject(tokenPath(m_profile), &tokenOk);
    if (!tokenOk) {
        *error = QStringLiteral("AI 控制已关闭");
        m_socket.abort();
        return false;
    }

    const quint64 id = m_nextIpcId++;
    const QJsonObject request{
        {QStringLiteral("v"), 1},
        {QStringLiteral("id"), static_cast<double>(id)},
        {QStringLiteral("token"), tokenFile.value(QStringLiteral("token"))},
        {QStringLiteral("tool"), tool},
        {QStringLiteral("args"), args},
    };
    QByteArray line = QJsonDocument(request).toJson(QJsonDocument::Compact);
    line.append('\n');
    m_socket.write(line);
    m_socket.flush();

    QElapsedTimer timer;
    timer.start();
    while (timer.elapsed() < timeoutMs) {
        const int newline = m_readBuffer.indexOf('\n');
        if (newline >= 0) {
            const QByteArray responseLine = m_readBuffer.left(newline).trimmed();
            m_readBuffer.remove(0, newline + 1);
            const QJsonDocument document = QJsonDocument::fromJson(responseLine);
            if (document.isObject()) {
                const QJsonObject object = document.object();
                if (static_cast<quint64>(object.value(QStringLiteral("id")).toDouble())
                    == id) {
                    *response = object;
                    return true;
                }
            }
            continue;
        }
        if (!m_socket.waitForReadyRead(250) && m_socket.state() != QLocalSocket::ConnectedState) {
            *error = QStringLiteral("NSCC AI 控制通道已断开");
            return false;
        }
        m_readBuffer += m_socket.readAll();
    }
    *error = QStringLiteral("等待 NSCC 响应超时");
    m_socket.abort();
    return false;
}

QJsonObject Bridge::callTool(const QString& name, const QJsonObject& args)
{
    int timeout = 10000;
    if (args.contains(QStringLiteral("timeout_ms")))
        timeout = qBound(1000, args.value(QStringLiteral("timeout_ms")).toInt(5000),
                         60000)
                  + 5000;
    QJsonObject response;
    QString error;
    if (!sendIpc(name, args, timeout, &response, &error)) {
        QJsonObject result = textResult(error);
        result.insert(QStringLiteral("isError"), true);
        return result;
    }
    const bool ok = response.value(QStringLiteral("ok")).toBool();
    const QJsonObject data = response.value(QStringLiteral("data")).toObject();
    if (ok) {
        QJsonObject result = textResult(
            QString::fromUtf8(QJsonDocument(data).toJson(QJsonDocument::Compact)));
        result.insert(QStringLiteral("structuredContent"), data);
        result.insert(QStringLiteral("isError"), false);
        return result;
    }
    const QJsonObject errorObject =
        response.value(QStringLiteral("error")).toObject();
    QJsonObject result = textResult(
        errorObject.value(QStringLiteral("message")).toString(QStringLiteral("工具调用失败")));
    result.insert(QStringLiteral("structuredContent"),
                  QJsonObject{{QStringLiteral("error"), errorObject},
                              {QStringLiteral("data"), data}});
    result.insert(QStringLiteral("isError"), true);
    return result;
}

QJsonObject Bridge::handle(const QJsonObject& request)
{
    const QJsonValue id = request.value(QStringLiteral("id"));
    const QString method = request.value(QStringLiteral("method")).toString();
    const QJsonObject params = request.value(QStringLiteral("params")).toObject();
    const QJsonObject meta = request.value(QStringLiteral("_meta")).toObject();
    const QString requestedProtocol =
        meta.value(QStringLiteral("io.modelcontextprotocol/protocolVersion")).toString();
    if (!requestedProtocol.isEmpty() && requestedProtocol != QLatin1String(kProtocol2026)
        && requestedProtocol != QLatin1String(kProtocol2025)) {
        QJsonObject response = errorResult(
            -32600, QStringLiteral("不支持的 MCP 协议版本：%1").arg(requestedProtocol),
            QJsonArray{QString::fromLatin1(kProtocol2026),
                       QString::fromLatin1(kProtocol2025)});
        response.insert(QStringLiteral("jsonrpc"), QStringLiteral("2.0"));
        response.insert(QStringLiteral("id"), id);
        return response;
    }

    if (method == QLatin1String("initialize")) {
        QJsonObject capabilities{
            {QStringLiteral("tools"),
             QJsonObject{{QStringLiteral("listChanged"), false}}}};
        QJsonObject response{
            {QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
            {QStringLiteral("id"), id},
            {QStringLiteral("result"),
             QJsonObject{
                 {QStringLiteral("protocolVersion"), QString::fromLatin1(kProtocol2025)},
                 {QStringLiteral("capabilities"), capabilities},
                 {QStringLiteral("serverInfo"),
                  QJsonObject{{QStringLiteral("name"), QStringLiteral("nscc-serial-mcp")},
                              {QStringLiteral("version"),
                               QString::fromLatin1(appinfo::Version)}}},
             }},
        };
        return response;
    }
    if (method == QLatin1String("notifications/initialized")
        || method.startsWith(QLatin1String("notifications/")))
        return {};
    if (method == QLatin1String("server/discover")) {
        return QJsonObject{
            {QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
            {QStringLiteral("id"), id},
            {QStringLiteral("result"),
             QJsonObject{
                 {QStringLiteral("serverInfo"),
                  QJsonObject{{QStringLiteral("name"), QStringLiteral("nscc-serial-mcp")},
                              {QStringLiteral("version"),
                               QString::fromLatin1(appinfo::Version)}}},
                 {QStringLiteral("protocolVersions"),
                  QJsonArray{QString::fromLatin1(kProtocol2026),
                             QString::fromLatin1(kProtocol2025)}},
                 {QStringLiteral("capabilities"),
                  QJsonObject{{QStringLiteral("tools"), QJsonObject{}}}},
                 {QStringLiteral("resultType"), QStringLiteral("complete")},
                 {QStringLiteral("ttlMs"), 3600000},
                 {QStringLiteral("cacheScope"), QStringLiteral("private")},
             }},
        };
    }
    if (method == QLatin1String("ping")) {
        return QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                           {QStringLiteral("id"), id},
                           {QStringLiteral("result"), QJsonObject{}}};
    }
    if (method == QLatin1String("tools/list")) {
        return QJsonObject{
            {QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
            {QStringLiteral("id"), id},
            {QStringLiteral("result"),
             QJsonObject{{QStringLiteral("tools"), tools()},
                         {QStringLiteral("resultType"), QStringLiteral("complete")},
                         {QStringLiteral("ttlMs"), 300000},
                         {QStringLiteral("cacheScope"), QStringLiteral("private")}}},
        };
    }
    if (method == QLatin1String("tools/call")) {
        const QString name = params.value(QStringLiteral("name")).toString();
        const QJsonObject arguments = params.value(QStringLiteral("arguments")).toObject();
        return QJsonObject{{QStringLiteral("jsonrpc"), QStringLiteral("2.0")},
                           {QStringLiteral("id"), id},
                           {QStringLiteral("result"), callTool(name, arguments)}};
    }

    QJsonObject response =
        errorResult(-32601, QStringLiteral("不支持的 MCP 方法：%1").arg(method));
    response.insert(QStringLiteral("id"), id);
    return response;
}

} // namespace

int runMcpStdioServer(const char* profile)
{
    Bridge bridge(QString::fromLocal8Bit(profile != nullptr ? profile : ""));
    std::string line;
    while (std::getline(std::cin, line)) {
        if (line.empty())
            continue;
        const QJsonDocument document =
            QJsonDocument::fromJson(QByteArray::fromStdString(line));
        if (!document.isObject()) {
            writeMessage(errorResult(-32700, QStringLiteral("JSON-RPC 解析失败")));
            continue;
        }
        const QJsonObject response = bridge.handle(document.object());
        if (!response.isEmpty())
            writeMessage(response);
    }
    return 0;
}

} // namespace automation
} // namespace scc
