#pragma once

#include <QString>
#include <QStringList>

namespace scc {

// 串口参数。字段语义与原版（Win32 DCB）保持一致，
// 以保证旧注册表 "波特率:校验:数据位:停止位:流控:RTO" 可直接沿用。
struct PortConfig
{
    int baudRate = 9600;
    int parity = 0;             // 0=NOPARITY 1=ODD 2=EVEN 3=MARK 4=SPACE
    int dataBits = 8;           // 4..8
    int stopBits = 0;           // 0=ONESTOPBIT 1=ONE5STOPBITS 2=TWOSTOPBITS
    int flowCtrl = 0;           // 0=无 1=RTS/CTS 2=XON/XOFF 3=DTR/CTS 4=RTS/DSR 5=DTR/DSR
    int readIntervalTimeout = 20;  // 原版 RTO，写入 ReadIntervalTimeout(ms)

    bool operator==(const PortConfig& o) const
    {
        return baudRate == o.baudRate && parity == o.parity && dataBits == o.dataBits
               && stopBits == o.stopBits && flowCtrl == o.flowCtrl
               && readIntervalTimeout == o.readIntervalTimeout;
    }
};

} // namespace scc
