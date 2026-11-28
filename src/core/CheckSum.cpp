#include "CheckSum.h"

namespace scc {
namespace checksum {

namespace {

inline QString hex2(quint8 v)
{
    static const char kDigits[] = "0123456789ABCDEF";
    QString s;
    s.reserve(2);
    s.append(QLatin1Char(kDigits[v >> 4]));
    s.append(QLatin1Char(kDigits[v & 0x0F]));
    return s;
}

} // namespace

quint16 ccittCrc16(const QByteArray& data)
{
    quint16 crc = 0;
    for (const char ch : data) {
        crc ^= quint16(quint8(ch)) << 8;
        for (int j = 0; j < 8; ++j)
            crc = (crc & 0x8000) ? quint16((crc << 1) ^ 0x1021) : quint16(crc << 1);
    }
    // 原版按 "应用时低在先" 做了字节交换
    return quint16((crc >> 8) + (crc << 8));
}

quint16 ansiCrc16(const QByteArray& data)
{
    quint16 crc = 0xFFFF;
    for (const char ch : data) {
        crc ^= quint16(quint8(ch));
        for (int j = 0; j < 8; ++j) {
            const quint16 tmp = quint16(crc & 0x0001);
            crc >>= 1;
            if (tmp)
                crc = quint16(crc ^ 0xA001);
        }
    }
    // 原版按 "应用时高在先" 做了字节交换
    return quint16((crc >> 8) + (crc << 8));
}

quint8 ccittCrc8(const QByteArray& data)
{
    quint8 crc = 0;
    for (const char ch : data) {
        crc = quint8(crc ^ quint8(ch));
        for (int j = 0; j < 8; ++j)
            crc = (crc & 0x80) ? quint8((crc << 1) ^ 0x07) : quint8(crc << 1);
    }
    return quint8(~crc);
}

quint16 addSum(const QByteArray& data)
{
    quint32 sum = 0;
    for (const char ch : data)
        sum += quint8(ch);
    return quint16(sum);
}

QString appendText(int mode, const QByteArray& data)
{
    switch (mode) {
    case CcittCrc16: {
        const quint16 c = ccittCrc16(data);
        return QStringLiteral(" ") + hex2(quint8(c)) + QLatin1Char(' ') + hex2(quint8(c >> 8));
    }
    case CcittCrc8: {
        const quint8 c = ccittCrc8(data);
        return QStringLiteral(" ") + hex2(c);
    }
    case AnsiCrc16: {
        const quint16 c = ansiCrc16(data);
        return QStringLiteral(" ") + hex2(quint8(c >> 8)) + QLatin1Char(' ') + hex2(quint8(c));
    }
    case AddSum: {
        const quint16 c = addSum(data);
        return QStringLiteral(" ") + hex2(quint8(c));
    }
    case AddSumWord: {
        const quint16 c = addSum(data);
        return QStringLiteral(" ") + hex2(quint8(c)) + QLatin1Char(' ') + hex2(quint8(c >> 8));
    }
    default:
        return {};
    }
}

bool modbusFrame(const QByteArray& data, QByteArray* frame)
{
    if (data.size() < 6 || frame == nullptr)
        return false;

    const QByteArray head = data.left(6);
    const quint16 crc = ansiCrc16(head); // 已按原版字节交换

    QByteArray out(head);
    out.append(char(quint8(crc >> 8)));
    out.append(char(quint8(crc)));
    *frame = out;
    return true;
}

QString modeName(int mode)
{
    switch (mode) {
    case ModbusCrc16:
        return QStringLiteral("MODBUS CRC16");
    case CcittCrc16:
        return QStringLiteral("CRC16/CCITT");
    case CcittCrc8:
        return QStringLiteral("CRC8/CCITT");
    case AnsiCrc16:
        return QStringLiteral("CRC16/ANSI");
    case AddSum:
        return QStringLiteral("累加和");
    case AddSumWord:
        return QStringLiteral("累加和(字)");
    default:
        return QStringLiteral("未知");
    }
}

} // namespace checksum
} // namespace scc
