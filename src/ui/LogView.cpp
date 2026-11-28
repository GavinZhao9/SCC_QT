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

    QFont mono(theme::logFontFamily(), 10);
    mono.setStyleHint(QFont::Monospace);
    mono.setFixedPitch(true);
    setFont(mono);

    m_fmtTime = makeFormat(QColor(0x83, 0x89, 0x92));
    m_fmtPort = makeFormat(QColor(0xd8, 0xa8, 0x4a), true);
    m_fmtArrow = makeFormat(QColor(0x83, 0x89, 0x92));
    m_fmtRecv = makeFormat(QColor(0x6c, 0xb6, 0xff));
    m_fmtSend = makeFormat(QColor(0xff, 0x8b, 0x6b));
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
        cur.insertText(received ? QStringLiteral("↑ ") : QStringLiteral("↓ "), m_fmtArrow);

    cur.insertText(payload, received ? m_fmtRecv : m_fmtSend);
    cur.insertText(QStringLiteral("\n"), m_fmtArrow);

    cur.endEditBlock();

    if (follow)
        bar->setValue(bar->maximum());
}

} // namespace scc
