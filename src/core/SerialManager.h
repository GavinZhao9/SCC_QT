#pragma once

#include <QByteArray>
#include <QHash>
#include <QList>
#include <QObject>
#include <QSet>
#include <QString>
#include <QTimer>

#include "PortConfig.h"

namespace scc {

class SerialPortWorker;

// 多串口管理：负责打开/关闭/写入，并把各端口收到的数据按固定节奏
// 合并成批次交给界面（避免一包一刷新）。
class SerialManager : public QObject
{
    Q_OBJECT

public:
    explicit SerialManager(QObject* parent = nullptr);
    ~SerialManager() override;

    bool open(int comNo, const PortConfig& cfg, QString* error);
    void close(int comNo);
    void closeAll();
    bool isOpen(int comNo) const;
    PortConfig config(int comNo) const;
    QList<int> openPorts() const;

    qint64 send(int comNo, const QByteArray& data, QString* error = nullptr);

    // 本机当前存在的串口（读注册表 SERIALCOMM，不会真的打开端口，
    // 避免原版枚举时 CreateFile 翻转 DTR/RTS 复位设备的问题）。
    static QSet<int> presentPorts();
    static QString comName(int comNo);

    void setFlushInterval(int ms);

signals:
    // comNo 为 0 基（0 表示 COM1）
    void dataBurst(int comNo, const QByteArray& data);
    void portOpened(int comNo);
    void portClosed(int comNo);
    void portError(int comNo, const QString& message);

private slots:
    void flushPending();
    void onWorkerData(int comNo, const QByteArray& data);
    void onWorkerFailure(int comNo, const QString& message);

private:
    QHash<int, SerialPortWorker*> m_workers;
    QHash<int, QByteArray> m_pending;
    QTimer m_flushTimer;
};

} // namespace scc
