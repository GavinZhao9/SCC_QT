#pragma once

#include <QByteArray>
#include <QString>

namespace scc {

// 校验和算法移植自原版 CCheckSum，逐位结果保持一致（含原版的字节序处理）。
// 原版在这些函数里用 return -1 表示参数错误，返回类型却是 WORD/BYTE，
// 会把 -1 变成 0xFFFF/0xFF 被当作合法校验值；这里改用 ok 出参。
namespace checksum {

// 各模式的编号与原版 CheckSum(nFlag) 一致
enum Mode {
    ModbusCrc16 = 0,   // CRC16/MODBUS，取前 6 字节，补成 8 字节整帧
    CcittCrc16 = 1,    // CCITT V.41 x16+x12+x5+1
    CcittCrc8 = 2,     // CCITT CRC-8，x8+x2+x+1
    AnsiCrc16 = 3,     // ANSI CRC-16 x16+x15+x2+1
    AddSum = 4,        // 单字节累加和
    AddSumWord = 5,    // 累加和，按低字节在前输出
};

quint16 addSum(const QByteArray& data);
quint16 ccittCrc16(const QByteArray& data);
quint8 ccittCrc8(const QByteArray& data);
quint16 ansiCrc16(const QByteArray& data);

// 返回要追加到该行末尾的文本（含前导空格），字节序与原版一致。
// ModbusCrc16 不走这个函数，见 modbusFrame。
QString appendText(int mode, const QByteArray& data);

// MODBUS：取前 6 字节计算 CRC，返回 8 字节整帧。数据不足 6 字节返回 false。
bool modbusFrame(const QByteArray& data, QByteArray* frame);

QString modeName(int mode);

} // namespace checksum

} // namespace scc
