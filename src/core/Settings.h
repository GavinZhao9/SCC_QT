#pragma once

#include <QString>

namespace scc {

// 配置读写。为与旧版 MFC 完全互通，所有值都以字符串写入注册表
// （AfxGetApp()->WriteProfileInt 实际写的是 REG_SZ）。
// 根路径：HKEY_CURRENT_USER\Software\WzmWorld\SCC
// 键名与原版一致，例如 "Settings/COMHis"、"Settings/COM1"。
namespace settings {

// 必须在创建任何 QSettings 之前调用（main 里最先做）。
// profile 非空时使用独立的子键（如 SCC_dev），避免与旧程序互相覆盖。
void init(const QString& profile = QString());

QString profileName();

bool has(const QString& key);
int getInt(const QString& key, int defaultValue = 0);
QString getStr(const QString& key, const QString& defaultValue = QString());
void setInt(const QString& key, int value);
void setStr(const QString& key, const QString& value);
void remove(const QString& key);
void sync();

} // namespace settings
} // namespace scc
