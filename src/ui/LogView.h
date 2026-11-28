#pragma once

#include <QByteArray>
#include <QPlainTextEdit>
#include <QString>
#include <QTextCharFormat>

namespace scc {

struct LogOptions
{
    bool showTime = true;
    bool showPort = true;
    bool showDir = true;   // 显示 ↑（收）/ ↓（发）
    bool showSend = true;  // 显示自己发出的内容
    bool ascii = false;    // false = 十六进制
    bool paused = false;
    int onlyPort = -1;     // 仅显示该端口（0 基），-1 = 全部
    int maxLines = 20000;
};

// 日志视图。
// 关键设计与原版 CXRichEditView 的差别：
//   * 用 QPlainTextEdit + setMaximumBlockCount：满行自动淘汰最旧行，不再整屏清空
//   * 一段数据一次插入（beginEditBlock 内多个 insertText），不是一段数据多次整段插入
//   * 关闭撤销栈，避免日志越长内存越大
class LogView : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit LogView(QWidget* parent = nullptr);

    void setOptions(const LogOptions& opt);
    const LogOptions& options() const { return m_opt; }

    void appendData(int comNo, const QByteArray& data, bool received);
    void appendNotice(const QString& text);

    void setMaxLines(int lines);
    void clearAll();
    void setContent(const QString& text); // 打开历史报文时整体替换

private:
    void appendSegments(int comNo, const QString& payload, bool received);

    LogOptions m_opt;
    QTextCharFormat m_fmtTime;
    QTextCharFormat m_fmtPort;
    QTextCharFormat m_fmtArrow;
    QTextCharFormat m_fmtRecv;
    QTextCharFormat m_fmtSend;
    QTextCharFormat m_fmtNotice;
};

} // namespace scc
