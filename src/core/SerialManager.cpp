#include "SerialManager.h"

#include "SerialPortWorker.h"

#include <QDebug>
#include <QThread>

namespace scc {

SerialManager::SerialManager(QObject* parent)
    : QObject(parent)
{
    m_flushTimer.setInterval(16);
    m_flushTimer.setTimerType(Qt::PreciseTimer);
    connect(&m_flushTimer, &QTimer::timeout, this, &SerialManager::flushPending);
    m_flushTimer.start();
}

SerialManager::~SerialManager()
{
    closeAll();
}

QString SerialManager::comName(int comNo)
{
    return QStringLiteral("COM%1").arg(comNo + 1);
}

bool SerialManager::open(int comNo, const PortConfig& cfg, QString* error)
{
    if (comNo < 0 || comNo > 255) {
        if (error)
            *error = QStringLiteral("串口号超出范围");
        return false;
    }
    if (m_workers.contains(comNo))
        close(comNo);

    auto* worker = new SerialPortWorker(comNo);
    connect(worker, &SerialPortWorker::received, this, &SerialManager::onWorkerData,
            Qt::QueuedConnection);
    connect(worker, &SerialPortWorker::failure, this, &SerialManager::onWorkerFailure,
            Qt::QueuedConnection);

    if (!worker->open(cfg, error)) {
        if (worker->shutdown())
            delete worker;
        else
            connect(worker, &QThread::finished, worker, &QObject::deleteLater,
                    Qt::QueuedConnection);
        emit portError(comNo, error ? *error : QStringLiteral("打开失败"));
        return false;
    }

    m_workers.insert(comNo, worker);
    emit portOpened(comNo);
    return true;
}

void SerialManager::close(int comNo)
{
    auto it = m_workers.find(comNo);
    if (it == m_workers.end())
        return;

    qInfo("serial: close start");
    SerialPortWorker* worker = it.value();
    m_workers.erase(it);
    const bool stopped = worker->shutdown();
    qInfo(stopped ? "serial: shutdown stopped" : "serial: shutdown still running");
    if (stopped) {
        delete worker;
    } else {
        // 绝不能 delete 仍在运行的 QThread：QThread 析构会无限等待，
        // 表现为关闭串口/退出程序时界面永久卡死。这里脱离管理，
        // 等线程真正结束后再由事件循环回收。
        worker->setParent(nullptr);
        connect(worker, &QThread::finished, worker, &QObject::deleteLater,
                Qt::QueuedConnection);
    }

    qInfo("serial: close done");
    emit portClosed(comNo);
}

void SerialManager::closeAll()
{
    const QList<int> ports = m_workers.keys();
    for (const int comNo : ports)
        close(comNo);
}

bool SerialManager::isOpen(int comNo) const
{
    return m_workers.contains(comNo);
}

PortConfig SerialManager::config(int comNo) const
{
    const auto it = m_workers.constFind(comNo);
    return (it == m_workers.constEnd()) ? PortConfig() : (*it)->config();
}

QList<int> SerialManager::openPorts() const
{
    return m_workers.keys();
}

qint64 SerialManager::send(int comNo, const QByteArray& data, QString* error)
{
    auto it = m_workers.find(comNo);
    if (it == m_workers.end()) {
        if (error)
            *error = QStringLiteral("端口未打开");
        return -1;
    }
    return (*it)->writeData(data, error);
}

void SerialManager::setFlushInterval(int ms)
{
    m_flushTimer.setInterval(qBound(1, ms, 1000));
}

void SerialManager::onWorkerData(int comNo, const QByteArray& data)
{
    // 同一端口的数据先累积，按定时器一次交给界面
    m_pending[comNo].append(data);
}

void SerialManager::onWorkerFailure(int comNo, const QString& message)
{
    emit portError(comNo, message);
}

void SerialManager::flushPending()
{
    if (m_pending.isEmpty())
        return;

    const QHash<int, QByteArray> pending = m_pending;
    m_pending.clear();

    for (auto it = pending.constBegin(); it != pending.constEnd(); ++it) {
        if (!it.value().isEmpty())
            emit dataBurst(it.key(), it.value());
    }
}

QSet<int> SerialManager::presentPorts()
{
    QSet<int> result;

    HKEY key = nullptr;
    if (::RegOpenKeyExW(HKEY_LOCAL_MACHINE, L"HARDWARE\\DEVICEMAP\\SERIALCOMM", 0, KEY_READ,
                        &key) != ERROR_SUCCESS)
        return result;

    wchar_t name[256];
    wchar_t value[256];
    DWORD index = 0;
    for (;;) {
        DWORD nameLen = DWORD(sizeof(name) / sizeof(name[0]));
        DWORD valueLen = sizeof(value);
        DWORD type = 0;
        const LONG rc = ::RegEnumValueW(key, index, name, &nameLen, nullptr, &type,
                                        reinterpret_cast<LPBYTE>(value), &valueLen);
        if (rc != ERROR_SUCCESS)
            break;
        ++index;
        if (type != REG_SZ)
            continue;
        const QString text = QString::fromWCharArray(value).trimmed();
        if (text.startsWith(QLatin1String("COM"), Qt::CaseInsensitive)) {
            bool ok = false;
            const int n = text.mid(3).toInt(&ok);
            if (ok && n >= 1 && n <= 256)
                result.insert(n - 1);
        }
    }
    ::RegCloseKey(key);
    return result;
}

} // namespace scc
