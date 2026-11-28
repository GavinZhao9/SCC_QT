#pragma once

#include <QByteArray>
#include <QString>

namespace scc {

// 严格解析 "AA BB CC" 形式的十六进制文本：
//   - 每个字节两位 16 进制数，字节之间恰好一个空格
//   - 末尾不能有多余字符
// 成功时返回字节数组并把 ok 置 true；失败返回空并把 error/errorPos 填好。
QByteArray parseHex(const QString& text, bool* ok = nullptr,
                    QString* error = nullptr, int* errorPos = nullptr);

// 仅校验格式，不产出数据。
bool validateHexText(const QString& text, QString* error = nullptr, int* errorPos = nullptr);

// 字节数组 -> "AA BB CC"（大写，单空格分隔，末尾无空格）
QString toHexText(const QByteArray& data);

// 文本 -> 十六进制文本，每个字符视为一个字节（原版 ASCII->HEX 转换）
QString asciiToHexText(const QByteArray& data);

// 字节数组 -> 可显示 ASCII：0x20..0x7E 原样，其余显示为 '.'
QString toAsciiText(const QByteArray& data);

} // namespace scc
