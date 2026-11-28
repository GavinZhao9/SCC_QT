#include "Settings.h"

#include "AppInfo.h"

#include <QCoreApplication>
#include <QSettings>

namespace scc {
namespace settings {

namespace {

QString g_profile;
QSettings* g_settings = nullptr;

const char kOrganization[] = "WzmWorld";
const char kApplication[] = "SCC";

QSettings* ensure()
{
    if (g_settings == nullptr) {
        g_settings = new QSettings(QSettings::NativeFormat, QSettings::UserScope,
                                   QString::fromLatin1(kOrganization),
                                   QString::fromLatin1(kApplication));
    }
    return g_settings;
}

} // namespace

void init(const QString& profile)
{
    g_profile = profile;

    QCoreApplication::setOrganizationName(QString::fromLatin1(kOrganization));
    if (profile.isEmpty())
        QCoreApplication::setApplicationName(QString::fromLatin1(appinfo::ShortName));
    else
        QCoreApplication::setApplicationName(
            QStringLiteral("%1_%2").arg(QString::fromLatin1(appinfo::ShortName), profile));

    delete g_settings;
    g_settings = nullptr; // 下次访问时按新名字重建
}

QString profileName()
{
    return g_profile;
}

bool has(const QString& key)
{
    return ensure()->contains(key);
}

int getInt(const QString& key, int defaultValue)
{
    const QVariant v = ensure()->value(key);
    if (!v.isValid())
        return defaultValue;
    if (v.typeId() == QMetaType::Int || v.typeId() == QMetaType::UInt ||
        v.typeId() == QMetaType::LongLong || v.typeId() == QMetaType::ULongLong)
        return v.toInt();
    bool ok = false;
    const int n = v.toString().trimmed().toInt(&ok);
    return ok ? n : defaultValue;
}

QString getStr(const QString& key, const QString& defaultValue)
{
    const QVariant v = ensure()->value(key);
    return v.isValid() ? v.toString() : defaultValue;
}

void setInt(const QString& key, int value)
{
    // 写成字符串，保持与旧版 REG_SZ 一致
    ensure()->setValue(key, QString::number(value));
}

void setStr(const QString& key, const QString& value)
{
    ensure()->setValue(key, value);
}

void remove(const QString& key)
{
    ensure()->remove(key);
}

void sync()
{
    ensure()->sync();
}

} // namespace settings
} // namespace scc
