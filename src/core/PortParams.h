#pragma once

#include "PortConfig.h"

#include <QString>
#include <QStringList>

namespace scc {
namespace params {

// 波特率表顺序与原版 GetParams 完全一致（索引 0..22），保证旧配置索引不变。
int baudCount();
int baudRate(int index);
int baudIndex(int rate);
QStringList baudNames();

int parityCount();
QString parityName(int index); // Win32 语义：0 无 1 奇 2 偶 3 Mark 4 Space
QStringList parityNames();

int dataBitsCount();
int dataBitsFromIndex(int index); // 8,7,6,5,4
int indexFromDataBits(int bits);
QStringList dataBitsNames();

int stopBitsCount();
int stopBitsFromIndex(int index); // DCB 值：0/1/2
int indexFromStopBits(int dcbValue);
QStringList stopBitsNames();

int flowCount();
QString flowName(int index);
QStringList flowNames();

int rtoCount(); // 15 档
int rtoFromIndex(int index); // (index+1)*20
int rtoIndex(int rto);

// 原版注册表值格式："9600:0:8:0:0:20"
QString encodeConfig(const PortConfig& cfg);
bool decodeConfig(const QString& text, PortConfig* cfg);

} // namespace params
} // namespace scc
