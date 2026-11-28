#pragma once

#include <QByteArray>
#include <QHash>
#include <QJsonArray>
#include <QJsonObject>
#include <QJsonValue>
#include <QObject>
#include <QPointer>
#include <QQueue>
#include <QString>

class QLocalServer;
class QLocalSocket;
class QTimer;

namespace scc {

class MainWindow;

class AutomationServer : public QObject
{
    Q_OBJECT

public:
    explicit AutomationServer(MainWindow* host, QString profile,
                              QObject* parent = nullptr);
    ~AutomationServer() override;

    bool setEnabled(bool enabled, QString* error = nullptr);
    bool isEnabled() const { return m_enabled; }

signals:
    void enabledChanged(bool enabled);

private slots:
    void onNewConnection();
    void onSocketReadyRead();
    void onSocketDisconnected();
    void onHostData(int comNo, const QByteArray& data, bool received);

private:
    struct Event
    {
        quint64 sequence = 0;
        qint64 timestampMs = 0;
        QByteArray data;
        bool received = false;
    };

    struct PortBuffer
    {
        quint64 nextSequence = 1;
        qint64 bytes = 0;
        QQueue<Event> events;
    };

    struct WaitState
    {
        quint64 waitId = 0;
        QPointer<QLocalSocket> socket;
        QJsonValue requestId;
        QString tool;
        int comNo = -1;
        quint64 afterSequence = 0;
        QByteArray accumulated;
        QByteArray expected;
        QString matchMode;
        QString waitEncoding;
        QString direction;
        qint64 startedMs = 0;
        QTimer* timer = nullptr;
    };

    QJsonObject executeTool(const QString& name, const QJsonObject& args);
    QJsonObject toolError(const QString& code, const QString& message,
                          const QJsonObject& detail = {}) const;
    QJsonObject toolOk(const QJsonObject& data = {}) const;

    QJsonObject stateResult(const QJsonObject& args) const;
    QJsonObject listPortsResult() const;
    QJsonObject openResult(const QJsonObject& args);
    QJsonObject closeResult(const QJsonObject& args);
    QJsonObject writeResult(const QJsonObject& args);
    QJsonObject readResult(const QJsonObject& args);
    QJsonObject expectResult(const QJsonObject& args, bool transaction);
    QJsonObject sendPaneGetResult() const;
    QJsonObject sendPaneSetResult(const QJsonObject& args);
    QJsonObject sendPaneSendResult(const QJsonObject& args);
    QJsonObject cycleStartResult(const QJsonObject& args);
    QJsonObject cycleStopResult();
    QJsonObject logClearResult();

    void recordEvent(int comNo, const QByteArray& data, bool received);
    void flushWaiters(int comNo);
    void finishWaiter(quint64 waitId, const QJsonObject& result);
    bool beginReadWait(QLocalSocket* socket, const QJsonValue& id, const QJsonObject& args,
                       int comNo, quint64 afterSequence, qint64 timeoutMs);
    bool beginExpectWait(QLocalSocket* socket, const QJsonValue& id, const QJsonObject& args,
                         int comNo, quint64 afterSequence, const QByteArray& expected,
                         const QString& matchMode, qint64 timeoutMs);
    QJsonArray eventsSince(int comNo, quint64 afterSequence, const QString& direction) const;
    quint64 lastSequence(int comNo) const;
    bool portHasWaiter(int comNo) const;
    void cancelSocketWaits(QLocalSocket* socket);

    void respond(QLocalSocket* socket, const QJsonValue& requestId,
                 const QJsonObject& result);
    void requestAndDispatch(QLocalSocket* socket, const QJsonObject& request);
    void writeRuntimeMetadata();
    void removeRuntimeMetadata();
    bool requireAuthorized(const QJsonObject& request) const;

    MainWindow* m_host = nullptr;
    QString m_profile;
    QLocalServer* m_server = nullptr;
    QHash<QLocalSocket*, QByteArray> m_socketBuffers;
    QHash<int, PortBuffer> m_buffers;
    QHash<quint64, WaitState> m_waiters;
    quint64 m_nextWaitId = 1;
    QPointer<QLocalSocket> m_currentSocket;
    QJsonValue m_currentRequestId;
    QString m_token;
    bool m_enabled = false;
};

} // namespace scc
