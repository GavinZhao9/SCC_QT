#include "AutomationServer.h"

#include "AutomationProtocol.h"
#include "core/Hex.h"
#include "core/I18n.h"
#include "core/PortParams.h"
#include "core/SerialManager.h"
#include "ui/LogView.h"
#include "ui/MainWindow.h"
#include "ui/SendPane.h"

#include <QCoreApplication>
#include <QComboBox>
#include <QDateTime>
#include <QElapsedTimer>
#include <QFile>
#include <QJsonDocument>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QSignalBlocker>
#include <QTimer>

#include <algorithm>

namespace scc {

namespace {

constexpr int kMaxMessageBytes = 1024 * 1024;
constexpr int kMaxPayloadBytes = 64 * 1024;
constexpr int kMaxEventsPerPort = 2000;
constexpr qint64 kMaxBufferedBytes = 1024 * 1024;
constexpr int kMaxWaitMs = 60000;

bool validPort(int comNo)
{
    return comNo >= 0 && comNo < 256;
}

QJsonObject errorObject(const QString& code, const QString& message)
{
    return QJsonObject{{QStringLiteral("code"), code},
                       {QStringLiteral("message"), message}};
}

bool matches(const QByteArray& data, const QByteArray& expected, const QString& mode)
{
    if (mode == QLatin1String("exact"))
        return data == expected;
    if (mode == QLatin1String("regex")) {
        const QRegularExpression expression(QString::fromUtf8(expected));
        return expression.isValid()
               && expression.match(QString::fromUtf8(data)).hasMatch();
    }
    return data.contains(expected);
}

} // namespace

AutomationServer::AutomationServer(MainWindow* host, QString profile, QObject* parent)
    : QObject(parent)
    , m_host(host)
    , m_profile(std::move(profile))
    , m_server(new QLocalServer(this))
{
    m_server->setSocketOptions(QLocalServer::UserAccessOption);
    connect(m_server, &QLocalServer::newConnection, this, &AutomationServer::onNewConnection);
    connect(host, &MainWindow::automationSerialData, this, &AutomationServer::onHostData);
    writeRuntimeMetadata();
}

AutomationServer::~AutomationServer()
{
    setEnabled(false);
    removeRuntimeMetadata();
}

bool AutomationServer::setEnabled(bool enabled, QString* error)
{
    if (m_enabled == enabled)
        return true;

    if (enabled) {
        m_buffers.clear();
        m_token = automation::randomToken();
        if (!m_server->listen(automation::serverName(m_profile))) {
            m_token.clear();
            if (error != nullptr)
                *error = QStringLiteral("无法启动本机 AI 控制通道：%1")
                             .arg(m_server->errorString());
            return false;
        }

        const QJsonObject token = {
            {QStringLiteral("version"), 1},
            {QStringLiteral("pid"), static_cast<double>(QCoreApplication::applicationPid())},
            {QStringLiteral("profile"), m_profile},
            {QStringLiteral("server"), automation::serverName(m_profile)},
            {QStringLiteral("token"), m_token},
        };
        if (!automation::writeJsonAtomic(automation::tokenPath(m_profile), token)) {
            m_server->close();
            QLocalServer::removeServer(automation::serverName(m_profile));
            m_token.clear();
            if (error != nullptr)
                *error = QStringLiteral("无法写入 AI 控制授权文件");
            return false;
        }
        m_enabled = true;
        emit enabledChanged(true);
        return true;
    }

    m_enabled = false;
    QFile::remove(automation::tokenPath(m_profile));
    const QList<QLocalSocket*> clients = m_server->findChildren<QLocalSocket*>();
    for (QLocalSocket* socket : clients) {
        cancelSocketWaits(socket);
        socket->disconnectFromServer();
        socket->deleteLater();
    }
    m_socketBuffers.clear();
    m_waiters.clear();
    m_buffers.clear();
    m_server->close();
    QLocalServer::removeServer(automation::serverName(m_profile));
    m_token.clear();
    emit enabledChanged(false);
    return true;
}

void AutomationServer::onNewConnection()
{
    while (m_server->hasPendingConnections()) {
        QLocalSocket* socket = m_server->nextPendingConnection();
        m_socketBuffers.insert(socket, {});
        connect(socket, &QLocalSocket::readyRead, this, &AutomationServer::onSocketReadyRead);
        connect(socket, &QLocalSocket::disconnected, this,
                &AutomationServer::onSocketDisconnected);
    }
}

void AutomationServer::onSocketReadyRead()
{
    auto* socket = qobject_cast<QLocalSocket*>(sender());
    if (socket == nullptr)
        return;
    QByteArray& buffer = m_socketBuffers[socket];
    buffer += socket->readAll();
    if (buffer.size() > kMaxMessageBytes && !buffer.contains('\n')) {
        respond(socket, QJsonValue(), toolError(QStringLiteral("REQUEST_TOO_LARGE"),
                                                QStringLiteral("请求超过 1 MiB 限制")));
        buffer.clear();
        return;
    }

    int newline = buffer.indexOf('\n');
    while (newline >= 0) {
        const QByteArray line = buffer.left(newline).trimmed();
        buffer.remove(0, newline + 1);
        if (!line.isEmpty()) {
            const QJsonDocument document = QJsonDocument::fromJson(line);
            if (document.isObject())
                requestAndDispatch(socket, document.object());
        }
        newline = buffer.indexOf('\n');
    }
}

void AutomationServer::onSocketDisconnected()
{
    auto* socket = qobject_cast<QLocalSocket*>(sender());
    if (socket == nullptr)
        return;
    cancelSocketWaits(socket);
    m_socketBuffers.remove(socket);
    socket->deleteLater();
}

void AutomationServer::onHostData(int comNo, const QByteArray& data, bool received)
{
    if (!m_enabled)
        return;
    recordEvent(comNo, data, received);
    flushWaiters(comNo);
}

bool AutomationServer::requireAuthorized(const QJsonObject& request) const
{
    return m_enabled && !m_token.isEmpty()
           && request.value(QStringLiteral("token")).toString() == m_token;
}

void AutomationServer::requestAndDispatch(QLocalSocket* socket, const QJsonObject& request)
{
    const QJsonValue requestId = request.value(QStringLiteral("id"));
    if (!requireAuthorized(request)) {
        respond(socket, requestId,
                toolError(QStringLiteral("AI_CONTROL_DISABLED"),
                          QStringLiteral("AI 控制未授权，请在 NSCC 窗口中开启 AI 控制")));
        return;
    }

    const QString tool = request.value(QStringLiteral("tool")).toString();
    const QJsonObject args = request.value(QStringLiteral("args")).toObject();
    m_currentSocket = socket;
    m_currentRequestId = requestId;
    QJsonObject result = executeTool(tool, args);
    m_currentRequestId = QJsonValue();
    m_currentSocket.clear();
    if (result.value(QStringLiteral("__deferred")).toBool())
        return;
    respond(socket, requestId, result);
}

QJsonObject AutomationServer::executeTool(const QString& name, const QJsonObject& args)
{
    if (name == QLatin1String("nscc_get_state"))
        return stateResult(args);
    if (name == QLatin1String("serial_list_ports"))
        return listPortsResult();
    if (name == QLatin1String("serial_open"))
        return openResult(args);
    if (name == QLatin1String("serial_close"))
        return closeResult(args);
    if (name == QLatin1String("serial_write"))
        return writeResult(args);
    if (name == QLatin1String("serial_read"))
        return readResult(args);
    if (name == QLatin1String("serial_expect"))
        return expectResult(args, false);
    if (name == QLatin1String("serial_transaction"))
        return expectResult(args, true);
    if (name == QLatin1String("send_pane_get_text"))
        return sendPaneGetResult();
    if (name == QLatin1String("send_pane_set_text"))
        return sendPaneSetResult(args);
    if (name == QLatin1String("send_pane_send_line"))
        return sendPaneSendResult(args);
    if (name == QLatin1String("cycle_start"))
        return cycleStartResult(args);
    if (name == QLatin1String("cycle_stop"))
        return cycleStopResult();
    if (name == QLatin1String("log_clear"))
        return logClearResult();
    return toolError(QStringLiteral("UNKNOWN_TOOL"),
                     QStringLiteral("未知工具：%1").arg(name));
}

QJsonObject AutomationServer::toolError(const QString& code, const QString& message,
                                        const QJsonObject& detail) const
{
    return QJsonObject{{QStringLiteral("ok"), false},
                       {QStringLiteral("error"), errorObject(code, message)},
                       {QStringLiteral("data"), detail}};
}

QJsonObject AutomationServer::toolOk(const QJsonObject& data) const
{
    return QJsonObject{{QStringLiteral("ok"), true},
                       {QStringLiteral("data"), data}};
}

QJsonObject AutomationServer::stateResult(const QJsonObject& args) const
{
    QJsonObject data;
    data.insert(QStringLiteral("ai_enabled"), m_enabled);
    data.insert(QStringLiteral("selected_port"),
                m_host->m_curCom >= 0 ? SerialManager::comName(m_host->m_curCom)
                                      : QString());
    data.insert(QStringLiteral("selected_port_open"), m_host->m_serial.isOpen(m_host->m_curCom));
    QJsonArray ports;
    QList<int> openPorts = m_host->m_serial.openPorts();
    std::sort(openPorts.begin(), openPorts.end());
    for (const int comNo : openPorts)
        ports.append(SerialManager::comName(comNo));
    data.insert(QStringLiteral("open_ports"), ports);
    data.insert(QStringLiteral("rx_bytes"), static_cast<double>(m_host->m_rxBytes));
    data.insert(QStringLiteral("tx_bytes"), static_cast<double>(m_host->m_txBytes));
    data.insert(QStringLiteral("cycle_active"), m_host->m_cycleAction->isChecked());
    data.insert(QStringLiteral("trigger_active"), m_host->m_triggerAction->isChecked());
    data.insert(QStringLiteral("send_mode"), m_host->m_sendSettings.mode == 1
                                                 ? QStringLiteral("multi")
                                                 : QStringLiteral("single"));
    data.insert(QStringLiteral("send_interval_ms"), m_host->m_sendSettings.intervalMs);
    data.insert(QStringLiteral("send_pane_length"), m_host->m_send->toPlainText().size());

    if (args.value(QStringLiteral("include_log")).toBool()) {
        const int limit = qBound(0, args.value(QStringLiteral("log_chars")).toInt(4000),
                                 20000);
        QString text = m_host->m_log->toPlainText();
        if (limit > 0 && text.size() > limit)
            text = text.right(limit);
        data.insert(QStringLiteral("log"), text);
    }
    return toolOk(data);
}

QJsonObject AutomationServer::listPortsResult() const
{
    QJsonArray list;
    QList<int> ports = SerialManager::presentPorts().values();
    std::sort(ports.begin(), ports.end());
    for (const int comNo : ports) {
        list.append(QJsonObject{{QStringLiteral("port"), SerialManager::comName(comNo)},
                                {QStringLiteral("open"), m_host->m_serial.isOpen(comNo)}});
    }
    return toolOk(QJsonObject{{QStringLiteral("ports"), list}});
}

QJsonObject AutomationServer::openResult(const QJsonObject& args)
{
    QString portText = args.value(QStringLiteral("port")).toString();
    int comNo = m_host->m_curCom;
    if (!portText.isEmpty()) {
        bool ok = false;
        const int number = automation::comNumber(portText, &ok);
        if (!ok)
            return toolError(QStringLiteral("INVALID_PORT"),
                             QStringLiteral("无效串口：%1").arg(portText));
        comNo = number - 1;
    }
    if (!validPort(comNo))
        return toolError(QStringLiteral("NO_PORT"), QStringLiteral("未选择可用串口"));

    PortConfig config = m_host->currentPortConfigFromUi();
    const QJsonObject override = args.value(QStringLiteral("config")).toObject();
    if (override.contains(QStringLiteral("baud_rate")))
        config.baudRate = override.value(QStringLiteral("baud_rate")).toInt(config.baudRate);
    if (override.contains(QStringLiteral("parity")))
        config.parity = override.value(QStringLiteral("parity")).toInt(config.parity);
    if (override.contains(QStringLiteral("data_bits")))
        config.dataBits = override.value(QStringLiteral("data_bits")).toInt(config.dataBits);
    if (override.contains(QStringLiteral("stop_bits")))
        config.stopBits = override.value(QStringLiteral("stop_bits")).toInt(config.stopBits);
    if (override.contains(QStringLiteral("flow_control")))
        config.flowCtrl = override.value(QStringLiteral("flow_control")).toInt(config.flowCtrl);
    if (override.contains(QStringLiteral("rto_ms")))
        config.readIntervalTimeout =
            override.value(QStringLiteral("rto_ms")).toInt(config.readIntervalTimeout);
    if (config.baudRate <= 0 || config.dataBits < 4 || config.dataBits > 8
        || config.parity < 0 || config.parity > 4 || config.stopBits < 0
        || config.stopBits > 2 || config.flowCtrl < 0 || config.flowCtrl > 5
        || config.readIntervalTimeout < 0)
        return toolError(QStringLiteral("INVALID_CONFIG"), QStringLiteral("串口参数无效"));

    if (m_host->m_serial.isOpen(comNo))
        m_host->m_serial.close(comNo);
    m_host->m_curCom = comNo;
    {
        const QSignalBlocker blocker(m_host->m_portBox);
        for (int i = 0; i < m_host->m_portBox->count(); ++i) {
            if (m_host->m_portBox->itemData(i).toInt() == comNo) {
                m_host->m_portBox->setCurrentIndex(i);
                break;
            }
        }
    }
    m_host->m_baudBox->setCurrentIndex(params::baudIndex(config.baudRate));
    m_host->m_parityBox->setCurrentIndex(config.parity);
    m_host->m_dataBox->setCurrentIndex(params::indexFromDataBits(config.dataBits));
    m_host->m_stopBox->setCurrentIndex(params::indexFromStopBits(config.stopBits));
    m_host->m_rtoBox->setCurrentIndex(params::rtoIndex(config.readIntervalTimeout));

    QString error;
    if (!m_host->m_serial.open(comNo, config, &error)) {
        m_host->updateUiState();
        m_host->updateStatus();
        return toolError(QStringLiteral("OPEN_FAILED"), error);
    }
    m_host->storePortConfig(comNo);
    m_host->updateUiState();
    m_host->updateStatus();
    m_host->m_log->appendNotice(
        QStringLiteral("[AI] 已打开 %1").arg(SerialManager::comName(comNo)));
    return toolOk(QJsonObject{{QStringLiteral("port"), SerialManager::comName(comNo)},
                              {QStringLiteral("open"), true}});
}

QJsonObject AutomationServer::closeResult(const QJsonObject& args)
{
    QString portText = args.value(QStringLiteral("port")).toString();
    int comNo = m_host->m_curCom;
    if (!portText.isEmpty()) {
        bool ok = false;
        const int number = automation::comNumber(portText, &ok);
        if (!ok)
            return toolError(QStringLiteral("INVALID_PORT"),
                             QStringLiteral("无效串口：%1").arg(portText));
        comNo = number - 1;
    }
    if (!validPort(comNo))
        return toolError(QStringLiteral("NO_PORT"), QStringLiteral("未选择串口"));
    if (!m_host->m_serial.isOpen(comNo))
        return toolOk(QJsonObject{{QStringLiteral("port"), SerialManager::comName(comNo)},
                                  {QStringLiteral("open"), false}});
    m_host->m_serial.close(comNo);
    m_host->updateUiState();
    m_host->updateStatus();
    m_host->m_log->appendNotice(
        QStringLiteral("[AI] 已关闭 %1").arg(SerialManager::comName(comNo)));
    return toolOk(QJsonObject{{QStringLiteral("port"), SerialManager::comName(comNo)},
                              {QStringLiteral("open"), false}});
}

QJsonObject AutomationServer::writeResult(const QJsonObject& args)
{
    QString portText = args.value(QStringLiteral("port")).toString();
    int comNo = m_host->m_curCom;
    if (!portText.isEmpty()) {
        bool ok = false;
        const int number = automation::comNumber(portText, &ok);
        if (!ok)
            return toolError(QStringLiteral("INVALID_PORT"),
                             QStringLiteral("无效串口：%1").arg(portText));
        comNo = number - 1;
    }
    if (!validPort(comNo) || !m_host->m_serial.isOpen(comNo))
        return toolError(QStringLiteral("PORT_CLOSED"), QStringLiteral("串口未打开"));

    QByteArray data;
    QString error;
    if (!automation::decodePayload(args.value(QStringLiteral("data")).toString(),
                                   args.value(QStringLiteral("encoding")).toString(),
                                   &data, &error))
        return toolError(QStringLiteral("INVALID_DATA"), error);
    if (data.isEmpty())
        return toolError(QStringLiteral("EMPTY_DATA"), QStringLiteral("发送数据为空"));
    if (data.size() > kMaxPayloadBytes)
        return toolError(QStringLiteral("PAYLOAD_TOO_LARGE"),
                         QStringLiteral("发送数据超过 64 KiB"));

    const qint64 sent = m_host->m_serial.send(comNo, data, &error);
    if (sent < 0)
        return toolError(QStringLiteral("WRITE_FAILED"), error);
    const QByteArray visible = sent == data.size() ? data : data.left(static_cast<int>(sent));
    m_host->m_txBytes += sent;
    m_host->m_log->appendData(comNo, visible, false);
    emit m_host->automationSerialData(comNo, visible, false);
    m_host->updateStatus();
    return toolOk(QJsonObject{{QStringLiteral("port"), SerialManager::comName(comNo)},
                              {QStringLiteral("sent_bytes"), static_cast<double>(sent)},
                              {QStringLiteral("data_hex"), toHexText(visible)}});
}

QJsonObject AutomationServer::readResult(const QJsonObject& args)
{
    bool ok = false;
    const int comNo = automation::comNumber(args.value(QStringLiteral("port")).toString(), &ok)
                      - 1;
    if (!ok || !validPort(comNo))
        return toolError(QStringLiteral("INVALID_PORT"), QStringLiteral("无效串口"));
    const quint64 after = static_cast<quint64>(
        args.value(QStringLiteral("after_seq")).toDouble(0));
    const QString direction =
        args.value(QStringLiteral("direction")).toString(QStringLiteral("both")).toLower();
    const int timeout = qBound(0, args.value(QStringLiteral("timeout_ms")).toInt(0),
                               kMaxWaitMs);
    const QJsonArray events = eventsSince(comNo, after, direction);
    if (!events.isEmpty() || timeout == 0) {
        return toolOk(QJsonObject{{QStringLiteral("cursor"),
                                   static_cast<double>(lastSequence(comNo))},
                                  {QStringLiteral("timed_out"), false},
                                  {QStringLiteral("events"), events}});
    }

    QLocalSocket* socket = m_currentSocket;
    if (socket == nullptr)
        return toolError(QStringLiteral("NO_CLIENT"), QStringLiteral("内部连接不可用"));
    if (beginReadWait(socket, m_currentRequestId, args, comNo, after, timeout))
        return QJsonObject{{QStringLiteral("__deferred"), true}};
    return toolError(QStringLiteral("WAIT_IN_PROGRESS"),
                     QStringLiteral("该串口已有等待中的读取或匹配请求"));
}

QJsonObject AutomationServer::expectResult(const QJsonObject& args, bool transaction)
{
    bool portOk = false;
    const int comNo =
        automation::comNumber(args.value(QStringLiteral("port")).toString(), &portOk) - 1;
    if (!portOk || !validPort(comNo))
        return toolError(QStringLiteral("INVALID_PORT"), QStringLiteral("无效串口"));
    if (!m_host->m_serial.isOpen(comNo))
        return toolError(QStringLiteral("PORT_CLOSED"), QStringLiteral("串口未打开"));

    quint64 startSequence = lastSequence(comNo);
    if (transaction) {
        const QJsonObject write = writeResult(args);
        if (!write.value(QStringLiteral("ok")).toBool())
            return write;
        startSequence = lastSequence(comNo);
    } else if (args.contains(QStringLiteral("after_seq"))) {
        startSequence =
            static_cast<quint64>(args.value(QStringLiteral("after_seq")).toDouble(0));
    }

    QByteArray expected;
    QString error;
    const QString encoding =
        args.value(QStringLiteral("match_encoding")).toString(QStringLiteral("hex"));
    const QString matchMode =
        args.value(QStringLiteral("match_mode")).toString(QStringLiteral("contains"))
            .toLower();
    const QString matchText = args.value(QStringLiteral("match")).toString();
    if (matchMode == QLatin1String("regex")) {
        const QRegularExpression expression(matchText);
        if (!expression.isValid())
            return toolError(QStringLiteral("INVALID_MATCH"),
                             QStringLiteral("正则表达式无效：%1")
                                 .arg(expression.errorString()));
        expected = matchText.toUtf8();
    } else if (!automation::decodePayload(matchText, encoding, &expected, &error)) {
        return toolError(QStringLiteral("INVALID_MATCH"), error);
    }
    if (expected.isEmpty())
        return toolError(QStringLiteral("INVALID_MATCH"), QStringLiteral("匹配内容为空"));

    QByteArray accumulated;
    const QJsonArray events = eventsSince(comNo, startSequence, QStringLiteral("rx"));
    for (const QJsonValue& value : events) {
        accumulated += QByteArray::fromHex(
            value.toObject().value(QStringLiteral("data_hex")).toString().toLatin1());
    }
    const qint64 startedMs = QDateTime::currentMSecsSinceEpoch();
    if (!accumulated.isEmpty()
        && matches(accumulated, expected, matchMode)) {
        return toolOk(QJsonObject{
            {QStringLiteral("matched"), true},
            {QStringLiteral("cursor"), static_cast<double>(lastSequence(comNo))},
            {QStringLiteral("elapsed_ms"), 0},
            {QStringLiteral("data_hex"), toHexText(accumulated)},
            {QStringLiteral("text"), automation::textPreview(accumulated)},
        });
    }

    const int timeout =
        qBound(1, args.value(QStringLiteral("timeout_ms")).toInt(5000), kMaxWaitMs);
    QLocalSocket* socket = m_currentSocket;
    if (socket == nullptr)
        return toolError(QStringLiteral("NO_CLIENT"), QStringLiteral("内部连接不可用"));
    if (!beginExpectWait(socket, m_currentRequestId, args, comNo, startSequence,
                         expected, matchMode, timeout))
        return toolError(QStringLiteral("WAIT_IN_PROGRESS"),
                         QStringLiteral("该串口已有等待中的读取或匹配请求"));

    auto it = m_waiters.find(m_nextWaitId - 1);
    if (it != m_waiters.end()) {
        it->accumulated = accumulated;
        it->startedMs = startedMs;
        it->waitEncoding = encoding;
    }
    return QJsonObject{{QStringLiteral("__deferred"), true}};
}

QJsonObject AutomationServer::sendPaneGetResult() const
{
    return toolOk(QJsonObject{{QStringLiteral("text"), m_host->m_send->toPlainText()}});
}

QJsonObject AutomationServer::sendPaneSetResult(const QJsonObject& args)
{
    const QString text = args.value(QStringLiteral("text")).toString();
    if (text.toUtf8().size() > kMaxMessageBytes)
        return toolError(QStringLiteral("PAYLOAD_TOO_LARGE"),
                         QStringLiteral("发报窗内容超过 1 MiB"));
    m_host->m_send->setPlainText(text);
    m_host->saveSendPaneDraft();
    m_host->m_log->appendNotice(QStringLiteral("[AI] 已更新发报窗内容"));
    return toolOk(QJsonObject{{QStringLiteral("length"), text.size()}});
}

QJsonObject AutomationServer::sendPaneSendResult(const QJsonObject& args)
{
    bool ok = false;
    int comNo = m_host->m_curCom;
    if (args.contains(QStringLiteral("port"))) {
        comNo = automation::comNumber(args.value(QStringLiteral("port")).toString(), &ok) - 1;
        if (!ok)
            return toolError(QStringLiteral("INVALID_PORT"), QStringLiteral("无效串口"));
    }
    if (!validPort(comNo) || !m_host->m_serial.isOpen(comNo))
        return toolError(QStringLiteral("PORT_CLOSED"), QStringLiteral("串口未打开"));
    if (!m_host->sendLine(comNo, -1))
        return toolError(QStringLiteral("SEND_FAILED"),
                         QStringLiteral("发送失败，请检查当前行内容和格式"));
    return toolOk(QJsonObject{{QStringLiteral("port"), SerialManager::comName(comNo)}});
}

QJsonObject AutomationServer::cycleStartResult(const QJsonObject& args)
{
    if (!m_host->m_serial.isOpen(m_host->m_curCom))
        return toolError(QStringLiteral("PORT_CLOSED"), QStringLiteral("串口未打开"));
    const QString mode = args.value(QStringLiteral("mode")).toString().toLower();
    if (mode == QLatin1String("multi")) {
        m_host->m_sendSettings.mode = 1;
        if (args.contains(QStringLiteral("start_line")))
            m_host->m_sendSettings.startLine =
                qMax(1, args.value(QStringLiteral("start_line")).toInt(1));
        if (args.contains(QStringLiteral("end_line")))
            m_host->m_sendSettings.endLine =
                qMax(m_host->m_sendSettings.startLine,
                     args.value(QStringLiteral("end_line")).toInt(
                         m_host->m_sendSettings.startLine));
    } else {
        m_host->m_sendSettings.mode = 0;
        if (args.contains(QStringLiteral("line")))
            m_host->m_sendSettings.singleLine =
                qMax(1, args.value(QStringLiteral("line")).toInt(1));
    }
    if (args.contains(QStringLiteral("interval_ms")))
        m_host->m_sendSettings.intervalMs =
            qBound(20, args.value(QStringLiteral("interval_ms")).toInt(1000), 108000000);
    m_host->syncSendQuickControls();
    m_host->m_cycleAction->setChecked(true);
    if (!m_host->m_cycleAction->isChecked())
        return toolError(QStringLiteral("CYCLE_START_FAILED"),
                         QStringLiteral("循环发送启动失败"));
    return toolOk(QJsonObject{{QStringLiteral("active"), true},
                              {QStringLiteral("interval_ms"),
                               m_host->m_sendSettings.intervalMs}});
}

QJsonObject AutomationServer::cycleStopResult()
{
    m_host->m_cycleAction->setChecked(false);
    return toolOk(QJsonObject{{QStringLiteral("active"), false}});
}

QJsonObject AutomationServer::logClearResult()
{
    m_host->onClearLog();
    m_host->m_log->appendNotice(QStringLiteral("[AI] 已清空监视日志"));
    return toolOk();
}

void AutomationServer::recordEvent(int comNo, const QByteArray& data, bool received)
{
    if (data.isEmpty())
        return;
    PortBuffer& buffer = m_buffers[comNo];
    buffer.events.enqueue(
        Event{buffer.nextSequence++, QDateTime::currentMSecsSinceEpoch(), data, received});
    buffer.bytes += data.size();
    while (buffer.events.size() > kMaxEventsPerPort || buffer.bytes > kMaxBufferedBytes) {
        buffer.bytes -= buffer.events.dequeue().data.size();
    }
}

void AutomationServer::flushWaiters(int comNo)
{
    struct Completion
    {
        quint64 waitId;
        QJsonObject result;
    };
    QList<Completion> completions;
    for (auto it = m_waiters.begin(); it != m_waiters.end(); ++it) {
        WaitState& wait = it.value();
        if (wait.comNo != comNo)
            continue;
        const PortBuffer& buffer = m_buffers.value(comNo);
        for (const Event& event : buffer.events) {
            if (event.sequence <= wait.afterSequence)
                continue;
            wait.afterSequence = event.sequence;
            if (wait.tool == QLatin1String("serial_expect")
                || wait.tool == QLatin1String("serial_transaction")) {
                if (event.received)
                    wait.accumulated += event.data;
            } else if (wait.direction == QLatin1String("rx") && !event.received) {
                continue;
            } else if (wait.direction == QLatin1String("tx") && event.received) {
                continue;
            } else {
                wait.accumulated += event.data;
            }
        }

        if (wait.tool == QLatin1String("serial_read") && !wait.accumulated.isEmpty()) {
            completions.append({it.key(), toolOk(QJsonObject{
                                                {QStringLiteral("cursor"),
                                                 static_cast<double>(lastSequence(comNo))},
                                                {QStringLiteral("timed_out"), false},
                                                {QStringLiteral("data_hex"),
                                                 toHexText(wait.accumulated)},
                                                {QStringLiteral("text"),
                                                 automation::textPreview(wait.accumulated)},
                                            })});
        } else if (wait.tool == QLatin1String("serial_expect")
                   || wait.tool == QLatin1String("serial_transaction")) {
            if (matches(wait.accumulated, wait.expected, wait.matchMode)) {
                completions.append({it.key(), toolOk(QJsonObject{
                                                    {QStringLiteral("matched"), true},
                                                    {QStringLiteral("cursor"),
                                                     static_cast<double>(
                                                         lastSequence(comNo))},
                                                    {QStringLiteral("elapsed_ms"),
                                                     QDateTime::currentMSecsSinceEpoch()
                                                         - wait.startedMs},
                                                    {QStringLiteral("data_hex"),
                                                     toHexText(wait.accumulated)},
                                                    {QStringLiteral("text"),
                                                     automation::textPreview(
                                                         wait.accumulated)},
                                                })});
            }
        }
    }
    for (const Completion& completion : completions)
        finishWaiter(completion.waitId, completion.result);
}

bool AutomationServer::beginReadWait(QLocalSocket* socket, const QJsonValue& id,
                                     const QJsonObject& args, int comNo,
                                     quint64 afterSequence, qint64 timeoutMs)
{
    if (portHasWaiter(comNo))
        return false;
    const quint64 waitId = m_nextWaitId++;
    WaitState wait;
    wait.waitId = waitId;
    wait.socket = socket;
    wait.requestId = id;
    wait.tool = QStringLiteral("serial_read");
    wait.comNo = comNo;
    wait.afterSequence = afterSequence;
    wait.direction =
        args.value(QStringLiteral("direction")).toString(QStringLiteral("both")).toLower();
    wait.startedMs = QDateTime::currentMSecsSinceEpoch();
    wait.timer = new QTimer(this);
    wait.timer->setSingleShot(true);
    connect(wait.timer, &QTimer::timeout, this, [this, waitId] {
        auto it = m_waiters.find(waitId);
        if (it == m_waiters.end())
            return;
        finishWaiter(waitId,
                     toolOk(QJsonObject{
                         {QStringLiteral("cursor"),
                          static_cast<double>(lastSequence(it->comNo))},
                         {QStringLiteral("timed_out"), true},
                         {QStringLiteral("events"), QJsonArray()},
                     }));
    });
    wait.timer->start(static_cast<int>(timeoutMs));
    m_waiters.insert(waitId, std::move(wait));
    return true;
}

bool AutomationServer::beginExpectWait(QLocalSocket* socket, const QJsonValue& id,
                                       const QJsonObject&, int comNo,
                                       quint64 afterSequence, const QByteArray& expected,
                                       const QString& matchMode, qint64 timeoutMs)
{
    if (portHasWaiter(comNo))
        return false;
    const quint64 waitId = m_nextWaitId++;
    WaitState wait;
    wait.waitId = waitId;
    wait.socket = socket;
    wait.requestId = id;
    wait.tool = QStringLiteral("serial_expect");
    wait.comNo = comNo;
    wait.afterSequence = afterSequence;
    wait.expected = expected;
    wait.matchMode = matchMode;
    wait.timer = new QTimer(this);
    wait.timer->setSingleShot(true);
    connect(wait.timer, &QTimer::timeout, this, [this, waitId] {
        auto it = m_waiters.find(waitId);
        if (it == m_waiters.end())
            return;
        QJsonObject detail{
            {QStringLiteral("matched"), false},
            {QStringLiteral("timed_out"), true},
            {QStringLiteral("cursor"), static_cast<double>(lastSequence(it->comNo))},
            {QStringLiteral("data_hex"), toHexText(it->accumulated)},
            {QStringLiteral("text"), automation::textPreview(it->accumulated)},
        };
        finishWaiter(waitId,
                     toolError(QStringLiteral("EXPECT_TIMEOUT"),
                               QStringLiteral("等待匹配数据超时"), detail));
    });
    wait.timer->start(static_cast<int>(timeoutMs));
    m_waiters.insert(waitId, std::move(wait));
    return true;
}

QJsonArray AutomationServer::eventsSince(int comNo, quint64 afterSequence,
                                         const QString& direction) const
{
    QJsonArray result;
    const auto it = m_buffers.constFind(comNo);
    if (it == m_buffers.constEnd())
        return result;
    for (const Event& event : it->events) {
        if (event.sequence <= afterSequence)
            continue;
        if (direction == QLatin1String("rx") && !event.received)
            continue;
        if (direction == QLatin1String("tx") && event.received)
            continue;
        result.append(QJsonObject{
            {QStringLiteral("seq"), static_cast<double>(event.sequence)},
            {QStringLiteral("timestamp_ms"), static_cast<double>(event.timestampMs)},
            {QStringLiteral("port"), SerialManager::comName(comNo)},
            {QStringLiteral("direction"),
             event.received ? QStringLiteral("rx") : QStringLiteral("tx")},
            {QStringLiteral("data_hex"), toHexText(event.data)},
            {QStringLiteral("text"), automation::textPreview(event.data)},
        });
    }
    return result;
}

quint64 AutomationServer::lastSequence(int comNo) const
{
    const auto it = m_buffers.constFind(comNo);
    return it == m_buffers.constEnd() ? 0 : it->nextSequence - 1;
}

bool AutomationServer::portHasWaiter(int comNo) const
{
    for (const WaitState& wait : m_waiters) {
        if (wait.comNo == comNo)
            return true;
    }
    return false;
}

void AutomationServer::finishWaiter(quint64 waitId, const QJsonObject& result)
{
    auto it = m_waiters.find(waitId);
    if (it == m_waiters.end())
        return;
    WaitState wait = it.value();
    m_waiters.erase(it);
    if (wait.timer != nullptr) {
        wait.timer->stop();
        wait.timer->deleteLater();
    }
    if (wait.socket != nullptr)
        respond(wait.socket, wait.requestId, result);
}

void AutomationServer::cancelSocketWaits(QLocalSocket* socket)
{
    QList<quint64> ids;
    for (auto it = m_waiters.constBegin(); it != m_waiters.constEnd(); ++it) {
        if (it.value().socket == socket)
            ids.append(it.key());
    }
    for (const quint64 id : ids) {
        const WaitState wait = m_waiters.take(id);
        if (wait.timer != nullptr) {
            wait.timer->stop();
            wait.timer->deleteLater();
        }
    }
}

void AutomationServer::respond(QLocalSocket* socket, const QJsonValue& requestId,
                               const QJsonObject& result)
{
    if (socket == nullptr || socket->state() != QLocalSocket::ConnectedState)
        return;
    QJsonObject response = result;
    response.insert(QStringLiteral("v"), 1);
    response.insert(QStringLiteral("id"), requestId);
    QByteArray line = QJsonDocument(response).toJson(QJsonDocument::Compact);
    line.append('\n');
    socket->write(line);
    socket->flush();
}

void AutomationServer::writeRuntimeMetadata()
{
    const QJsonObject runtime = {
        {QStringLiteral("version"), 1},
        {QStringLiteral("pid"), static_cast<double>(QCoreApplication::applicationPid())},
        {QStringLiteral("profile"), m_profile},
        {QStringLiteral("server"), automation::serverName(m_profile)},
    };
    automation::writeJsonAtomic(automation::runtimePath(m_profile), runtime);
}

void AutomationServer::removeRuntimeMetadata()
{
    bool ok = false;
    const QJsonObject runtime = automation::readJsonObject(
        automation::runtimePath(m_profile), &ok);
    if (!ok
        || static_cast<qint64>(runtime.value(QStringLiteral("pid")).toDouble())
               == QCoreApplication::applicationPid())
        QFile::remove(automation::runtimePath(m_profile));
}

} // namespace scc
