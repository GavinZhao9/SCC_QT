#pragma once

#include <QObject>
#include <QString>

namespace scc {

// 极简 i18n：以中文原文为 key，表中缺失时原样回退。
// 好处是漏翻只会显示中文，不会出现 key 或空白。
class I18n : public QObject
{
    Q_OBJECT

public:
    enum class Lang { Zh, En };

    static I18n& instance();
    static void install();

    Lang language() const { return m_lang; }
    void setLanguage(Lang lang, bool persist);

signals:
    void languageChanged();

private:
    explicit I18n(QObject* parent = nullptr) : QObject(parent) {}
    Lang m_lang = Lang::Zh;
};

// 取当前语言的文本；参数为中文原文
QString tr(const char* zhSource);

// 显式切换语言（同步持久化）
void setLanguage(I18n::Lang lang);

} // namespace scc

// 让调用点更短
inline QString T(const char* zhSource)
{
    return scc::tr(zhSource);
}
