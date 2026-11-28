#include "SerialPortWorker.h"

#include <QDebug>
#include <QThread>

namespace scc {

namespace {
constexpr int kReadChunk = 4096;      // 单次最多读 4 KB，与原版 MAX_SCC_RECV_LEN 一致
constexpr DWORD kStopWaitMs = 1500;       // 正常退出等待上限
constexpr DWORD kForceStopWaitMs = 500;   // 关闭端口句柄后的兜底等待
} // namespace

SerialPortWorker::SerialPortWorker(int comNo, QObject* parent)
    : QThread(parent)
    , m_comNo(comNo)
{
    m_buffer.resize(kReadChunk);
}

SerialPortWorker::~SerialPortWorker()
{
    shutdown();
}

bool SerialPortWorker::open(const PortConfig& cfg, QString* error)
{
    auto fail = [error](const QString& msg, DWORD code = 0) {
        if (error) {
            if (code != 0)
                *error = QStringLiteral("%1（错误码 %2）").arg(msg).arg(code);
            else
                *error = msg;
        }
        return false;
    };

    if (m_hPort != nullptr || isRunning())
        return fail(QStringLiteral("端口已经打开"));

    const QString path = QStringLiteral("\\\\.\\COM%1").arg(m_comNo + 1);

    m_hPort = ::CreateFileW(reinterpret_cast<LPCWSTR>(path.utf16()),
                            GENERIC_READ | GENERIC_WRITE, 0, nullptr, OPEN_EXISTING,
                            FILE_ATTRIBUTE_NORMAL | FILE_FLAG_OVERLAPPED, nullptr);
    if (m_hPort == INVALID_HANDLE_VALUE) {
        const DWORD err = ::GetLastError();
        m_hPort = nullptr;
        switch (err) {
        case ERROR_FILE_NOT_FOUND:
            return fail(QStringLiteral("COM%1 不存在").arg(m_comNo + 1));
        case ERROR_ACCESS_DENIED:
            return fail(QStringLiteral("COM%1 已被其他程序占用").arg(m_comNo + 1));
        default:
            return fail(QStringLiteral("打开 COM%1 失败").arg(m_comNo + 1), err);
        }
    }

    DCB dcb{};
    dcb.DCBlength = sizeof(DCB);
    if (!::GetCommState(m_hPort, &dcb)) {
        const DWORD e = ::GetLastError();
        closeHandles();
        return fail(QStringLiteral("读取串口参数失败"), e);
    }

    dcb.BaudRate = DWORD(cfg.baudRate);
    dcb.ByteSize = BYTE(cfg.dataBits);
    dcb.Parity = BYTE(cfg.parity);
    dcb.StopBits = BYTE(cfg.stopBits);
    dcb.fBinary = TRUE;
    dcb.fParity = (cfg.parity != NOPARITY);
    dcb.fDsrSensitivity = FALSE;
    dcb.fNull = FALSE;
    dcb.fAbortOnError = FALSE;

    // 默认把 DTR/RTS 置为有效电平，多数 USB 转串口设备需要
    dcb.fDtrControl = DTR_CONTROL_ENABLE;
    dcb.fRtsControl = RTS_CONTROL_ENABLE;
    dcb.fOutxCtsFlow = FALSE;
    dcb.fOutxDsrFlow = FALSE;
    dcb.fOutX = FALSE;
    dcb.fInX = FALSE;

    switch (cfg.flowCtrl) {
    case 1: // RTS/CTS
        dcb.fOutxCtsFlow = TRUE;
        dcb.fRtsControl = RTS_CONTROL_HANDSHAKE;
        break;
    case 2: // XON/XOFF
        dcb.fOutX = TRUE;
        dcb.fInX = TRUE;
        dcb.XonChar = 0x11;
        dcb.XoffChar = 0x13;
        dcb.XonLim = 100;
        dcb.XoffLim = 100;
        break;
    case 3: // DTR/CTS
        dcb.fOutxCtsFlow = TRUE;
        dcb.fDtrControl = DTR_CONTROL_HANDSHAKE;
        break;
    case 4: // RTS/DSR
        dcb.fOutxDsrFlow = TRUE;
        dcb.fRtsControl = RTS_CONTROL_HANDSHAKE;
        break;
    case 5: // DTR/DSR
        dcb.fOutxDsrFlow = TRUE;
        dcb.fDtrControl = DTR_CONTROL_HANDSHAKE;
        break;
    default:
        break;
    }

    if (!::SetCommState(m_hPort, &dcb)) {
        const DWORD e = ::GetLastError();
        closeHandles();
        return fail(QStringLiteral("串口参数不被支持（波特率/数据位/校验/停止位）"), e);
    }

    if (!::SetupComm(m_hPort, DWORD(kReadChunk), DWORD(kReadChunk))) {
        const DWORD e = ::GetLastError();
        closeHandles();
        return fail(QStringLiteral("设置串口缓冲区失败"), e);
    }

    COMMTIMEOUTS to{};
    to.ReadIntervalTimeout = DWORD(cfg.readIntervalTimeout > 0 ? cfg.readIntervalTimeout : 20);
    to.ReadTotalTimeoutConstant = 0;
    to.ReadTotalTimeoutMultiplier = 0;
    to.WriteTotalTimeoutConstant = 5000;
    to.WriteTotalTimeoutMultiplier = 0;
    if (!::SetCommTimeouts(m_hPort, &to)) {
        const DWORD e = ::GetLastError();
        closeHandles();
        return fail(QStringLiteral("设置串口超时失败"), e);
    }

    if (!::SetCommMask(m_hPort, EV_RXCHAR)) {
        const DWORD e = ::GetLastError();
        closeHandles();
        return fail(QStringLiteral("设置串口事件掩码失败"), e);
    }

    ::PurgeComm(m_hPort, PURGE_RXCLEAR | PURGE_TXCLEAR | PURGE_RXABORT | PURGE_TXABORT);

    m_hStop = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    m_hRxEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    m_hTxEvent = ::CreateEventW(nullptr, TRUE, FALSE, nullptr);
    if (m_hStop == nullptr || m_hRxEvent == nullptr || m_hTxEvent == nullptr) {
        const DWORD e = ::GetLastError();
        closeHandles();
        return fail(QStringLiteral("创建串口事件失败"), e);
    }

    m_cfg = cfg;
    m_stopping.store(false);
    start();
    return true;
}

void SerialPortWorker::run()
{
    qInfo("worker: run start");
    DWORD eventMask = 0;
    DWORD commErrors = 0;
    COMSTAT stat{};

    for (;;) {
        if (m_stopping.load()) {
            break;
        }

        OVERLAPPED ov{};
        ov.hEvent = m_hRxEvent;
        ::ResetEvent(m_hRxEvent);
        eventMask = 0;

        const BOOL ok = ::WaitCommEvent(m_hPort, &eventMask, &ov);
        if (!ok) {
            const DWORD err = ::GetLastError();
            if (err != ERROR_IO_PENDING) {
                emit failure(m_comNo, QStringLiteral("等待串口事件失败（错误码 %1）").arg(err));
                break;
            }
            HANDLE waits[2] = {m_hStop, m_hRxEvent};
            const DWORD w = ::WaitForMultipleObjects(2, waits, FALSE, INFINITE);
            if (w == WAIT_OBJECT_0)
                break; // 外部要求停止
            if (w != WAIT_OBJECT_0 + 1) {
                emit failure(m_comNo, QStringLiteral("等待串口事件失败"));
                break;
            }
            DWORD transferred = 0;
            if (!::GetOverlappedResult(m_hPort, &ov, &transferred, FALSE)) {
                const DWORD e = ::GetLastError();
                if (e == ERROR_OPERATION_ABORTED)
                    break;
                emit failure(m_comNo, QStringLiteral("串口事件异常（错误码 %1）").arg(e));
                continue;
            }
        }

        if (!(eventMask & EV_RXCHAR))
            continue;

        // 一次把队列里已有的数据全部取完，避免"来一包读一包"
        for (;;) {
            if (m_stopping.load())
                break;
            ::ZeroMemory(&stat, sizeof(stat));
            if (!::ClearCommError(m_hPort, &commErrors, &stat))
                break;
            if (stat.cbInQue == 0)
                break;

            const DWORD want = (stat.cbInQue > DWORD(m_buffer.size())) ? DWORD(m_buffer.size())
                                                                      : stat.cbInQue;
            const qint64 got = readChunk(m_buffer.data(), want);
            if (got <= 0)
                break;
            emit received(m_comNo, QByteArray(m_buffer.constData(), int(got)));
        }
    }
    qInfo("worker: run exit");
}

qint64 SerialPortWorker::readChunk(char* dst, DWORD maxLen)
{
    if (m_hPort == nullptr || maxLen == 0)
        return -1;

    OVERLAPPED ov{};
    ov.hEvent = m_hRxEvent;
    ::ResetEvent(m_hRxEvent);

    DWORD got = 0;
    if (!::ReadFile(m_hPort, dst, maxLen, &got, &ov)) {
        const DWORD err = ::GetLastError();
        if (err != ERROR_IO_PENDING)
            return -1;
        HANDLE waits[2] = {m_hStop, m_hRxEvent};
        const DWORD w = ::WaitForMultipleObjects(2, waits, FALSE, 5000);
        if (w != WAIT_OBJECT_0 + 1)
            return -1;
        if (!::GetOverlappedResult(m_hPort, &ov, &got, FALSE))
            return -1;
    }
    return qint64(got);
}

qint64 SerialPortWorker::writeData(const QByteArray& data, QString* error)
{
    QMutexLocker locker(&m_writeMutex);

    if (m_hPort == nullptr) {
        if (error)
            *error = QStringLiteral("端口未打开");
        return -1;
    }
    if (data.isEmpty())
        return 0;

    qint64 total = 0;
    while (total < data.size()) {
        const DWORD chunk = DWORD(qMin<qint64>(data.size() - total, 65536));
        OVERLAPPED ov{};
        ov.hEvent = m_hTxEvent;
        ::ResetEvent(m_hTxEvent);

        DWORD wrote = 0;
        if (!::WriteFile(m_hPort, data.constData() + total, chunk, &wrote, &ov)) {
            const DWORD err = ::GetLastError();
            if (err != ERROR_IO_PENDING) {
                if (error)
                    *error = QStringLiteral("写串口失败（错误码 %1）").arg(err);
                return -1;
            }
            HANDLE waits[2] = {m_hStop, m_hTxEvent};
            const DWORD w = ::WaitForMultipleObjects(2, waits, FALSE, 5000);
            if (w != WAIT_OBJECT_0 + 1) {
                if (error)
                    *error = QStringLiteral("写串口超时");
                return -1;
            }
            if (!::GetOverlappedResult(m_hPort, &ov, &wrote, FALSE)) {
                if (error)
                    *error = QStringLiteral("写串口失败（错误码 %1）").arg(::GetLastError());
                return -1;
            }
        }
        if (wrote == 0) {
            if (error)
                *error = QStringLiteral("写串口失败：驱动未接受数据");
            return -1;
        }
        total += qint64(wrote);
    }
    return total;
}

bool SerialPortWorker::shutdown()
{
    if (m_hPort == nullptr && m_hStop == nullptr && m_hRxEvent == nullptr
        && m_hTxEvent == nullptr) {
        return !isRunning();
    }

    qInfo("worker: shutdown enter");
    m_stopping.store(true);

    if (m_hStop != nullptr)
        ::SetEvent(m_hStop);
    qInfo("worker: stop event set");
    if (m_hPort != nullptr)
        ::CancelIoEx(m_hPort, nullptr);
    qInfo("worker: cancel io done");

    bool stopped = wait(kStopWaitMs);
    qInfo(stopped ? "worker: wait1 ok" : "worker: wait1 timeout");
    if (!stopped) {
        // 驱动没有响应 SetEvent/CancelIoEx 时，关闭端口句柄强制让
        // WaitCommEvent/ReadFile 失败，再给线程一个很短的退出窗口。
        if (m_hPort != nullptr) {
            ::CloseHandle(m_hPort);
            m_hPort = nullptr;
        }
        if (m_hStop != nullptr)
            ::SetEvent(m_hStop);
        qInfo("worker: port handle closed");
        stopped = wait(kForceStopWaitMs);
        qInfo(stopped ? "worker: wait2 ok" : "worker: wait2 timeout");
    }

    if (stopped)
        closeHandles();
    qInfo("worker: shutdown return");
    return stopped;
}

void SerialPortWorker::closeHandles()
{
    if (m_hPort != nullptr) {
        ::CloseHandle(m_hPort);
        m_hPort = nullptr;
    }
    if (m_hStop != nullptr) {
        ::CloseHandle(m_hStop);
        m_hStop = nullptr;
    }
    if (m_hRxEvent != nullptr) {
        ::CloseHandle(m_hRxEvent);
        m_hRxEvent = nullptr;
    }
    if (m_hTxEvent != nullptr) {
        ::CloseHandle(m_hTxEvent);
        m_hTxEvent = nullptr;
    }
}

} // namespace scc
