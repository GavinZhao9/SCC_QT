#pragma once

#include <atomic>

#include <QByteArray>
#include <QMutex>
#include <QString>
#include <QThread>

#ifndef NOMINMAX
#  define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

#include "PortConfig.h"

namespace scc {

// 单个串口的读写线程。
//
// 与原版 CSerialPort 的关键差别：
//   * 数据以 QByteArray 副本通过队列连接送到 UI 线程，不再投递裸指针
//     （原版把 new char[] 的指针 PostMessage 给界面，高负载时会串包/悬空）。
//   * 关闭流程是 SetEvent -> CancelIoEx -> wait()，不再忙等自旋。
//   * 每次等待前 ResetEvent，避免手动复位事件导致的空转。
class SerialPortWorker : public QThread
{
    Q_OBJECT

public:
    explicit SerialPortWorker(int comNo, QObject* parent = nullptr);
    ~SerialPortWorker() override;

    bool open(const PortConfig& cfg, QString* error);
    // 返回 true 表示读线程已退出，可以安全 delete；
    // 返回 false 时线程仍在运行，调用方绝不能 delete（QThread 析构会无限 wait）。
    bool shutdown();
    bool isOpen() const { return m_hPort != nullptr; }

    int comNo() const { return m_comNo; }
    PortConfig config() const { return m_cfg; }

    // 返回实际写出的字节数；失败返回 -1 并填 error。
    qint64 writeData(const QByteArray& data, QString* error = nullptr);

signals:
    void received(int comNo, const QByteArray& data);
    void failure(int comNo, const QString& message);

protected:
    void run() override;

private:
    qint64 readChunk(char* dst, DWORD maxLen);
    void closeHandles();

    int m_comNo = 0;
    PortConfig m_cfg;

    HANDLE m_hPort = nullptr;
    HANDLE m_hStop = nullptr;
    HANDLE m_hRxEvent = nullptr;
    HANDLE m_hTxEvent = nullptr;

    QMutex m_writeMutex;
    QByteArray m_buffer;
    std::atomic<bool> m_stopping{false};
};

} // namespace scc
