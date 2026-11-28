#include "PortParams.h"

namespace scc {
namespace params {

namespace {

// 与 CSerialPort.h / CSCCTools::GetParams 的顺序逐项对应
const int kBaudRates[] = {
    600,   1200,  2400,  4800,  9600,  19200, 75,    110,   134,   150,   300,  1800,
    7200,  12000, 14400, 28800, 33600, 38400, 56000, 57600, 115200, 128000, 256000,
};

const char* const kParityNames[] = {"无校验", "奇校验", "偶校验", "Mark", "Space"};

const int kDataBits[] = {8, 7, 6, 5, 4};

const char* const kStopBitsNames[] = {"1", "1.5", "2"};

const char* const kFlowNames[] = {"无", "RTS/CTS", "XON/XOFF", "DTR/CTS", "RTS/DSR", "DTR/DSR"};

} // namespace

int baudCount()
{
    return int(sizeof(kBaudRates) / sizeof(kBaudRates[0]));
}

int baudRate(int index)
{
    if (index < 0 || index >= baudCount())
        return 9600;
    return kBaudRates[index];
}

int baudIndex(int rate)
{
    for (int i = 0; i < baudCount(); ++i) {
        if (kBaudRates[i] == rate)
            return i;
    }
    return 4; // 9600，与原版 GetParIndex 兜底一致
}

QStringList baudNames()
{
    QStringList list;
    list.reserve(baudCount());
    for (int i = 0; i < baudCount(); ++i)
        list << QString::number(kBaudRates[i]);
    return list;
}

int parityCount()
{
    return int(sizeof(kParityNames) / sizeof(kParityNames[0]));
}

QString parityName(int index)
{
    if (index < 0 || index >= parityCount())
        index = 0;
    return QString::fromUtf8(kParityNames[index]);
}

QStringList parityNames()
{
    QStringList list;
    for (int i = 0; i < parityCount(); ++i)
        list << QString::fromUtf8(kParityNames[i]);
    return list;
}

int dataBitsCount()
{
    return int(sizeof(kDataBits) / sizeof(kDataBits[0]));
}

int dataBitsFromIndex(int index)
{
    if (index < 0 || index >= dataBitsCount())
        return 8;
    return kDataBits[index];
}

int indexFromDataBits(int bits)
{
    for (int i = 0; i < dataBitsCount(); ++i) {
        if (kDataBits[i] == bits)
            return i;
    }
    return 0;
}

QStringList dataBitsNames()
{
    QStringList list;
    for (int i = 0; i < dataBitsCount(); ++i)
        list << QString::number(kDataBits[i]);
    return list;
}

int stopBitsCount()
{
    return int(sizeof(kStopBitsNames) / sizeof(kStopBitsNames[0]));
}

int stopBitsFromIndex(int index)
{
    if (index < 0 || index >= stopBitsCount())
        return 0;
    return index; // 0=1, 1=1.5, 2=2，恰好等于 DCB 值
}

int indexFromStopBits(int dcbValue)
{
    if (dcbValue < 0 || dcbValue >= stopBitsCount())
        return 0;
    return dcbValue;
}

QStringList stopBitsNames()
{
    QStringList list;
    for (int i = 0; i < stopBitsCount(); ++i)
        list << QString::fromUtf8(kStopBitsNames[i]);
    return list;
}

int flowCount()
{
    return int(sizeof(kFlowNames) / sizeof(kFlowNames[0]));
}

QString flowName(int index)
{
    if (index < 0 || index >= flowCount())
        index = 0;
    return QString::fromUtf8(kFlowNames[index]);
}

QStringList flowNames()
{
    QStringList list;
    for (int i = 0; i < flowCount(); ++i)
        list << QString::fromUtf8(kFlowNames[i]);
    return list;
}

int rtoCount()
{
    return 15;
}

int rtoFromIndex(int index)
{
    if (index < 0 || index >= rtoCount())
        index = 0;
    return (index + 1) * 20;
}

int rtoIndex(int rto)
{
    if (rto < 20)
        return 0;
    const int idx = rto / 20 - 1;
    return (idx < 0) ? 0 : (idx >= rtoCount() ? rtoCount() - 1 : idx);
}

QString encodeConfig(const PortConfig& cfg)
{
    return QStringLiteral("%1:%2:%3:%4:%5:%6")
        .arg(cfg.baudRate)
        .arg(cfg.parity)
        .arg(cfg.dataBits)
        .arg(cfg.stopBits)
        .arg(cfg.flowCtrl)
        .arg(cfg.readIntervalTimeout);
}

bool decodeConfig(const QString& text, PortConfig* cfg)
{
    if (cfg == nullptr)
        return false;
    const QStringList parts = text.split(QLatin1Char(':'), Qt::KeepEmptyParts);
    if (parts.size() != 6)
        return false;

    bool ok[6] = {false, false, false, false, false, false};
    int v[6] = {0, 0, 0, 0, 0, 0};
    for (int i = 0; i < 6; ++i)
        v[i] = parts.at(i).trimmed().toInt(&ok[i]);
    for (int i = 0; i < 6; ++i) {
        if (!ok[i])
            return false;
    }

    PortConfig tmp;
    tmp.baudRate = v[0] > 0 ? v[0] : 9600;
    tmp.parity = (v[1] >= 0 && v[1] <= 4) ? v[1] : 0;
    tmp.dataBits = (v[2] >= 4 && v[2] <= 8) ? v[2] : 8;
    tmp.stopBits = (v[3] >= 0 && v[3] <= 2) ? v[3] : 0;
    tmp.flowCtrl = (v[4] >= 0 && v[4] <= 5) ? v[4] : 0;
    tmp.readIntervalTimeout = (v[5] >= 1 && v[5] <= 10000) ? v[5] : 20;
    *cfg = tmp;
    return true;
}

} // namespace params
} // namespace scc
