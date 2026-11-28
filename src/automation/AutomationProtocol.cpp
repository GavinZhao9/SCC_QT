#include "AutomationProtocol.h"

#include "core/Hex.h"

#include <QCryptographicHash>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QRandomGenerator>
#include <QSaveFile>
#include <QStandardPaths>

#ifndef NOMINMAX
#  define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN
#endif
#include <windows.h>

namespace scc {
namespace automation {

QString automationDirectory()
{
    return QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
}

QString profileKey(const QString& profile)
{
    const QByteArray source = profile.isEmpty() ? QByteArrayLiteral("default")
                                                : profile.toUtf8();
    return QString::fromLatin1(
        QCryptographicHash::hash(source, QCryptographicHash::Sha256).toHex().left(12));
}

QString serverName(const QString& profile)
{
    return QStringLiteral("NSCC-Automation-%1").arg(profileKey(profile));
}

QString runtimePath(const QString& profile)
{
    return QDir(automationDirectory())
        .filePath(QStringLiteral("automation-%1.runtime.json").arg(profileKey(profile)));
}

QString tokenPath(const QString& profile)
{
    return QDir(automationDirectory())
        .filePath(QStringLiteral("automation-%1.token.json").arg(profileKey(profile)));
}

QString randomToken()
{
    QString token;
    token.reserve(64);
    for (int i = 0; i < 4; ++i) {
        token += QString::number(QRandomGenerator::system()->generate64(), 16)
                     .rightJustified(16, QLatin1Char('0'));
    }
    return token;
}

bool writeJsonAtomic(const QString& path, const QJsonObject& object)
{
    if (path.isEmpty() || !QDir().mkpath(QFileInfo(path).absolutePath()))
        return false;
    QSaveFile file(path);
    if (!file.open(QIODevice::WriteOnly | QIODevice::Truncate))
        return false;
    file.write(QJsonDocument(object).toJson(QJsonDocument::Compact));
    return file.commit();
}

QJsonObject readJsonObject(const QString& path, bool* ok)
{
    if (ok != nullptr)
        *ok = false;
    QFile file(path);
    if (!file.open(QIODevice::ReadOnly) || file.size() > 1024 * 1024)
        return {};
    const QJsonDocument document = QJsonDocument::fromJson(file.readAll());
    if (!document.isObject())
        return {};
    if (ok != nullptr)
        *ok = true;
    return document.object();
}

bool processAlive(qint64 pid)
{
    if (pid <= 0)
        return false;
    const HANDLE process =
        OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, static_cast<DWORD>(pid));
    if (process == nullptr)
        return false;
    DWORD exitCode = 0;
    const bool alive = GetExitCodeProcess(process, &exitCode) != 0
                       && exitCode == STILL_ACTIVE;
    CloseHandle(process);
    return alive;
}

bool decodePayload(const QString& text, const QString& encoding, QByteArray* data,
                   QString* error)
{
    if (data == nullptr)
        return false;
    const QString mode = encoding.trimmed().toLower();
    if (mode.isEmpty() || mode == QLatin1String("hex")) {
        bool ok = false;
        int position = -1;
        QString parseError;
        *data = parseHex(text, &ok, &parseError, &position);
        if (!ok) {
            if (error != nullptr) {
                *error = position >= 0
                             ? QStringLiteral("HEX 格式错误，位置 %1：%2")
                                   .arg(position + 1)
                                   .arg(parseError)
                             : parseError;
            }
            return false;
        }
        return true;
    }
    if (mode == QLatin1String("utf8") || mode == QLatin1String("text")) {
        *data = text.toUtf8();
        return true;
    }
    if (mode == QLatin1String("base64")) {
        *data = QByteArray::fromBase64(text.toLatin1());
        if (data->isEmpty() && !text.trimmed().isEmpty()) {
            if (error != nullptr)
                *error = QStringLiteral("Base64 数据无效");
            return false;
        }
        return true;
    }
    if (error != nullptr)
        *error = QStringLiteral("未知编码：%1（支持 hex、utf8、base64）").arg(encoding);
    return false;
}

QString textPreview(const QByteArray& data)
{
    QString text = QString::fromUtf8(data);
    for (QChar& ch : text) {
        if (ch.unicode() < 0x20 && ch != QLatin1Char('\n') && ch != QLatin1Char('\r')
            && ch != QLatin1Char('\t'))
            ch = QChar(0x00b7);
    }
    return text;
}

int comNumber(const QString& text, bool* ok)
{
    const QString normalized = text.trimmed().toUpper();
    QString digits = normalized;
    if (digits.startsWith(QLatin1String("COM")))
        digits = digits.mid(3);
    bool parsed = false;
    const int number = digits.toInt(&parsed);
    if (ok != nullptr)
        *ok = parsed && number >= 1 && number <= 256;
    return number;
}

} // namespace automation
} // namespace scc
