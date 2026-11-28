#pragma once

#include <QByteArray>
#include <QJsonObject>
#include <QString>

namespace scc {
namespace automation {

inline constexpr char kProtocol2026[] = "2026-07-28";
inline constexpr char kProtocol2025[] = "2025-11-25";

QString automationDirectory();
QString profileKey(const QString& profile);
QString serverName(const QString& profile);
QString runtimePath(const QString& profile);
QString tokenPath(const QString& profile);
QString randomToken();

bool writeJsonAtomic(const QString& path, const QJsonObject& object);
QJsonObject readJsonObject(const QString& path, bool* ok = nullptr);
bool processAlive(qint64 pid);

bool decodePayload(const QString& text, const QString& encoding, QByteArray* data,
                   QString* error);
QString textPreview(const QByteArray& data);
int comNumber(const QString& text, bool* ok = nullptr);

} // namespace automation
} // namespace scc
