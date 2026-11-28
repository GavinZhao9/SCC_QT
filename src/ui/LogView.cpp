#include "LogView.h"

#include "core/Hex.h"
#include "ui/Theme.h"

#include <QDateTime>
#include <QFont>
#include <QPalette>
#include <QScrollBar>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace scc {

namespace {

// 自定义文本属性：记录该片段属于哪种语义段，供切主题时重新上色
const int kTagProperty = QTextFormat::UserProperty + 1;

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
    setUndoRedoEnabled(false);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setMaximumBlockCount(m_opt.maxLines);
    setFrameShape(QFrame::NoFrame);
    document()->setDocumentMargin(4);

    QFont mono = theme::ThemeManager::instance().monoFont();
    setFont(mono);

    setPlaceholderText(
        QStringLiteral("尚未打开串口\n\n选择串口与波特率后，按 F5 打开串口开始监视\n"
                       "Ctrl+D 清除　Pause 暂停"));

    rebuildFormats();
    refreshPlaceholderTheme();
}

void LogView::rebuildFormats()
{
    m_fmtTime = tagged(makeFormat(theme::logTime()), TagTime);
    m_fmtPort = tagged(makeFormat(theme::logPort(), true), TagPort);
    m_fmtArrow = tagged(makeFormat(theme::textTertiary()), TagArrow);
    m_fmtRecv = tagged(makeFormat(theme::logRecv()), TagRecv);
    m_fmtSend = tagged(makeFormat(theme::logSend()), TagSend);
    m_fmtNotice = tagged(makeFormat(theme::logNotice()), TagNotice);
}

QTextCharFormat LogView::tagged(const QTextCharFormat& base, Tag tag) const
{
    QTextCharFormat f = base;
    f.setProperty(kTagProperty, int(tag));
    return f;
}

void LogView::refreshPlaceholderTheme()
{
    QPalette pal = palette();
    pal.setColor(QPalette::PlaceholderText,
                 theme::ThemeManager::instance().color(theme::TextTertiary));
    setPalette(pal);
}

void LogView::refreshThemeFormats()
{
    rebuildFormats();
    refreshPlaceholderTheme();

    QTextDocument* doc = document();
    if (doc == nullptr)
        return;

    QTextCharFormat byTag[6] = {m_fmtTime, m_fmtPort, m_fmtArrow,
                                m_fmtRecv, m_fmtSend, m_fmtNotice};

    QTextCursor editor(doc);
    editor.beginEditBlock();
    for (QTextBlock block = doc->begin(); block.isValid(); block = block.next()) {
        for (auto it = block.begin(); !it.atEnd(); ++it) {
            const QTextFragment fragment = it.fragment();
            if (!fragment.isValid())
                continue;
            const QVariant tag = fragment.charFormat().property(kTagProperty);
            if (!tag.isValid())
                continue;
            const int index = tag.toInt();
            if (index < 0 || index > TagNotice)
                continue;

            QTextCursor cursor(doc);
            cursor.setPosition(fragment.position());
            cursor.setPosition(fragment.position() + fragment.length(),
                               QTextCursor::KeepAnchor);
            cursor.setCharFormat(byTag[index]);
        }
    }
    editor.endEditBlock();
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
    cur.insertText(QStringLiteral("\n"), m_fmtArrow);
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
    if (m_opt.showDir) {
        QTextCharFormat arrow = received ? m_fmtRecv : m_fmtSend;
        arrow.setProperty(kTagProperty, int(TagArrow));
        cur.insertText(received ? QStringLiteral("↑ ") : QStringLiteral("↓ "), arrow);
    }

    cur.insertText(payload, received ? m_fmtRecv : m_fmtSend);
    cur.insertText(QStringLiteral("\n"), m_fmtArrow);

    cur.endEditBlock();

    if (follow)
        bar->setValue(bar->maximum());
}

} // namespace scc
