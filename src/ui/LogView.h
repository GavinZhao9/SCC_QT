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
    bool showDir = true;   // 显示 ↑（发）/ ↓（收）
    bool showSend = true;  // 显示自己发出的内容
    bool ascii = false;    // false = 十六进制
    bool paused = false;
    int onlyPort = -1;     // 仅显示该端口（0 基），-1 = 全部
    int maxLines = 20000;
};

// 日志视图：QPlainTextEdit + 行数上限 + 批量插入。
// 文本片段用自定义属性打 tag，切换主题时按 tag 重新上色，
// 避免"切到浅色主题后历史行还是深色配色"。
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
    void setContent(const QString& text);
    void setPortOpen(bool open, const QString& portName = QString());

    // 主题切换：重建格式对象并给已有文本重新上色
    void refreshThemeFormats();
    void refreshPlaceholderTheme();

protected:
    bool viewportEvent(QEvent* event) override;

private:
    enum Tag : int { TagTime = 0, TagPort, TagArrow, TagRecv, TagSend, TagNotice };

    void rebuildFormats();
    QTextCharFormat tagged(const QTextCharFormat& base, Tag tag) const;
    void appendSegments(int comNo, const QString& payload, bool received);

    LogOptions m_opt;
    QTextCharFormat m_fmtTime;
    QTextCharFormat m_fmtPort;
    QTextCharFormat m_fmtArrow;
    QTextCharFormat m_fmtRecv;
    QTextCharFormat m_fmtSend;
    QTextCharFormat m_fmtNotice;
    bool m_portOpen = false;
    QString m_portName;
};

} // namespace scc
