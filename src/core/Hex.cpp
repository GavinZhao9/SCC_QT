#include "Hex.h"

#include <QChar>

namespace scc {

namespace {

inline int hexVal(QChar c)
{
    const ushort u = c.unicode();
    if (u >= '0' && u <= '9')
        return int(u - '0');
    if (u >= 'A' && u <= 'F')
        return int(u - 'A' + 10);
    if (u >= 'a' && u <= 'f')
        return int(u - 'a' + 10);
    return -1;
}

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

bool validateHexText(const QString& text, QString* error, int* errorPos)
{
    auto fail = [&](const QString& msg, int pos) {
        if (error)
            *error = msg;
        if (errorPos)
            *errorPos = pos;
        return false;
    };

    const int len = text.size();
    if (len < 2)
        return fail(QStringLiteral("长度不能小于 1 个字节！"), 0);

    for (int i = 0; i < len; i += 3) {
        if (i + 1 == len)
            return fail(QStringLiteral("最后不能为半个字节！"), i + 1);

        if (i + 3 == len) {
            const QChar last = text.at(i + 2);
            return fail(QStringLiteral("最后一个字节后多了字符 '%1'，末尾不能有任何字符")
                            .arg(last),
                        i + 2);
        }

        if (i + 2 != len) {
            const QChar sep = text.at(i + 2);
            if (sep != QLatin1Char(' '))
                return fail(QStringLiteral("第 %1 个字节后必须是空格，当前是 '%2'")
                                .arg(i / 3 + 1)
                                .arg(sep),
                            i + 2);
        }

        for (int j = 0; j < 2; ++j) {
            const QChar c = text.at(i + j);
            const QString which =
                (j == 0) ? QStringLiteral("高位") : QStringLiteral("低位");
            if (c == QLatin1Char(' '))
                return fail(QStringLiteral("第 %1 个字节的%2不能为空格，必须是 16 进制数")
                                .arg(i / 3 + 1)
                                .arg(which),
                            i + j);
            if (hexVal(c) < 0)
                return fail(QStringLiteral("第 %1 个字节的%2 '%3' 不是 16 进制数")
                                .arg(i / 3 + 1)
                                .arg(which)
                                .arg(c),
                            i + j);
        }
    }
    return true;
}

QByteArray parseHex(const QString& text, bool* ok, QString* error, int* errorPos)
{
    if (!validateHexText(text, error, errorPos)) {
        if (ok)
            *ok = false;
        return {};
    }

    const int len = text.size();
    QByteArray out;
    out.reserve(len / 3 + 1);
    for (int i = 0; i < len; i += 3) {
        const int v = hexVal(text.at(i)) * 16 + hexVal(text.at(i + 1));
        out.append(char(quint8(v)));
    }
    if (ok)
        *ok = true;
    return out;
}

QString toHexText(const QByteArray& data)
{
    if (data.isEmpty())
        return {};
    static const char kDigits[] = "0123456789ABCDEF";
    const int n = data.size();
    QString out;
    out.reserve(n * 3 - 1);
    for (int i = 0; i < n; ++i) {
        if (i)
            out.append(QLatin1Char(' '));
        const quint8 b = quint8(data.at(i));
        out.append(QLatin1Char(kDigits[b >> 4]));
        out.append(QLatin1Char(kDigits[b & 0x0F]));
    }
    return out;
}

QString asciiToHexText(const QByteArray& data)
{
    return toHexText(data);
}

QString toAsciiText(const QByteArray& data)
{
    QString out;
    out.reserve(data.size());
    for (const char ch : data) {
        const quint8 u = quint8(ch);
        out.append((u >= 0x20 && u <= 0x7E) ? QLatin1Char(char(u)) : QLatin1Char('.'));
    }
    return out;
}

} // namespace scc
