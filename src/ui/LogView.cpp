#include "LogView.h"

#include "core/Hex.h"
#include "ui/Theme.h"

#include <QDateTime>
#include <QFont>
#include <QScrollBar>
#include <QTextCursor>
#include <QTextDocument>

namespace scc {

namespace {

QTextCharFormat makeFormat(const QColor& color, bool bold = false)
{
    QTextCharFormat f;
    f.setForeground(color);
    if (bold)
        f.setFontWeight(QFont::DemiBold);
    return f;
}

} // namespace

LogView::LogView(QWidget* parent)
    : QPlainTextEdit(parent)
{
    setReadOnly(true);
    setUndoRedoEnabled(false); // 日志不需要撤销栈
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setMaximumBlockCount(m_opt.maxLines);
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(6);

    QFont mono;
    mono.setFamilies({theme::logFontFamily(), theme::logFontFallback()});
    mono.setPointSizeF(10.0);
    mono.setStyleHint(QFont::Monospace);
    mono.setFixedPitch(true);
    setFont(mono);

    setPlaceholderText(
        QStringLiteral("尚未打开串口\n\n选择串口与波特率后，点击「打开串口」开始监视\n"
                       "Ctrl+O 打开/关闭串口　Ctrl+L 清空"));

    m_fmtTime = makeFormat(theme::logTime());
    m_fmtPort = makeFormat(theme::logPort(), true);
    m_fmtArrow = makeFormat(theme::textTertiary());
    m_fmtRecv = makeFormat(theme::logRecv());
    m_fmtSend = makeFormat(theme::logSend());
    m_fmtNotice = makeFormat(QColor(0x7c, 0xd0, 0x8a));
}

void LogView::setOptions(const LogOptions& opt)
{
    m_opt = opt;
    setMaximumBlockCount(m_opt.maxLines > 0 ? m_opt.maxLines : 1);
}

void LogView::setMaxLines(int lines)
{
    m_opt.maxLines = lines > 0 ? lines : 1;
    setMaximumBlockCount(m_opt.maxLines);
}

void LogView::clearAll()
{
    clear();
}

void LogView::setContent(const QString& text)
{
    setPlainText(text);
    verticalScrollBar()->setValue(verticalScrollBar()->maximum());
}

void LogView::appendData(int comNo, const QByteArray& data, bool received)
{
    if (m_opt.paused || data.isEmpty())
        return;
    if (!received && !m_opt.showSend)
        return;
    if (m_opt.onlyPort >= 0 && comNo != m_opt.onlyPort)
        return;

    const QString payload = m_opt.ascii ? toAsciiText(data) : toHexText(data);
    appendSegments(comNo, payload, received);
}

void LogView::appendNotice(const QString& text)
{
    auto* bar = verticalScrollBar();
    const bool follow = (bar->value() >= bar->maximum() - 2);

    QTextCursor cur(document());
    cur.movePosition(QTextCursor::End);
    cur.beginEditBlock();
    cur.insertText(text, m_fmtNotice);
    cur.insertText(QStringLiteral("\n"), m_fmtNotice);
    cur.endEditBlock();

    if (follow)
        bar->setValue(bar->maximum());
}

void LogView::appendSegments(int comNo, const QString& payload, bool received)
{
    auto* bar = verticalScrollBar();
    const bool follow = (bar->value() >= bar->maximum() - 2);

    QTextCursor cur(document());
    cur.movePosition(QTextCursor::End);
    cur.beginEditBlock();

    if (m_opt.showTime) {
        const QString stamp =
            QDateTime::currentDateTime().toString(QStringLiteral("HH:mm:ss.zzz"));
        cur.insertText(QStringLiteral("[%1] ").arg(stamp), m_fmtTime);
    }
    if (m_opt.showPort) {
        cur.insertText(QStringLiteral("COM%1").arg(comNo + 1), m_fmtPort);
        cur.insertText(QStringLiteral(" "), m_fmtArrow);
    }
    if (m_opt.showDir)
        cur.insertText(received ? QStringLiteral("↑ ") : QStringLiteral("↓ "),
                       received ? m_fmtRecv : m_fmtSend);

    cur.insertText(payload, received ? m_fmtRecv : m_fmtSend);
    cur.insertText(QStringLiteral("\n"), m_fmtArrow);

    cur.endEditBlock();

    if (follow)
        bar->setValue(bar->maximum());
}

} // namespace scc
