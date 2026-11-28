#include "LogView.h"

#include "core/Hex.h"
#include "core/I18n.h"
#include "ui/Theme.h"

#include <QDateTime>
#include <QDebug>
#include <QFont>
#include <QPainter>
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

    rebuildFormats();
    refreshPlaceholderTheme();
}

// 空状态：使用左上角紧凑提示，避免大标题 + 居中 hero 的 AI 味。
// 在 viewportEvent 里于基类绘制完成后再画，避免在 paintEvent 中重复创建 painter
// 触发 Qt 的嵌套绘制崩溃。只在文档为空时执行，不进数据热路径。
bool LogView::viewportEvent(QEvent* event)
{
    const bool handled = QPlainTextEdit::viewportEvent(event);
    if (event->type() != QEvent::Paint)
        return handled;
    if (document() == nullptr || !document()->isEmpty())
        return handled;

    QPainter p(viewport());
    p.setRenderHint(QPainter::TextAntialiasing, true);

    const theme::ThemeManager& tm = theme::ThemeManager::instance();
    const QRect vp = viewport()->rect();

    QFont titleFont = tm.uiFont();
    titleFont.setPixelSize(13);
    titleFont.setWeight(QFont::DemiBold);
    QFont hintFont = tm.uiFont();
    hintFont.setPixelSize(12);

    const int left = vp.left() + 16;
    const int top = vp.top() + 14;
    const int width = qMax(0, vp.width() - 32);
    const QString title =
        m_portOpen
            ? (m_portName.isEmpty() ? T("串口已打开，等待报文")
                                    : T("%1 已连接，等待报文").arg(m_portName))
            : T("尚未打开串口");
    const QString hint =
        m_portOpen
            ? T("收到或发送的数据将显示在这里 · Ctrl+D 清除 · F4 发报窗")
            : T("选择串口后按 F5 开始监视 · Ctrl+D 清除 · F4 发报窗");
    p.setFont(titleFont);
    p.setPen(tm.color(theme::TextSecondary));
    p.drawText(QRect(left, top, width, 20), Qt::AlignLeft | Qt::AlignVCenter, title);
    p.setFont(hintFont);
    p.setPen(tm.color(theme::TextTertiary));
    p.drawText(QRect(left, top + 20, width, 20), Qt::AlignLeft | Qt::AlignVCenter, hint);
    return handled;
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
    // 占位符/正文颜色统一由 ThemeManager 的全局 palette 提供
    update();
}

void LogView::refreshThemeFormats()
{
    qInfo("log: refresh start");
    rebuildFormats();
    refreshPlaceholderTheme();

    QTextDocument* doc = document();
    if (doc == nullptr)
        return;

    QTextCharFormat byTag[6] = {m_fmtTime, m_fmtPort, m_fmtArrow,
                                m_fmtRecv, m_fmtSend, m_fmtNotice};

    // 第一遍只收集范围，绝不在遍历 QTextBlock 期间修改文档：
    // setCharFormat() 会拆分/合并文本片段，使 QTextBlock::iterator 失效，
    // 开串口后切换主题时会在 Qt6Gui 的 operator++ 里访问越界并闪退。
    struct Range
    {
        int position;
        int length;
        int tag;
    };
    QList<Range> ranges;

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
            ranges.append({fragment.position(), fragment.length(), index});
        }
    }

    QTextCursor editor(doc);
    editor.beginEditBlock();
    for (const Range& range : ranges) {
        QTextCursor cursor(doc);
        cursor.setPosition(range.position);
        cursor.setPosition(range.position + range.length, QTextCursor::KeepAnchor);
        cursor.setCharFormat(byTag[range.tag]);
    }
    editor.endEditBlock();
    qInfo("log: refresh done");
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

void LogView::setPortOpen(bool open, const QString& portName)
{
    if (m_portOpen == open && m_portName == portName)
        return;
    m_portOpen = open;
    m_portName = open ? portName : QString();
    update();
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
        arrow.setProperty(kTagProperty, int(received ? TagRecv : TagSend));
        cur.insertText(received ? QStringLiteral("↓ ") : QStringLiteral("↑ "), arrow);
    }

    cur.insertText(payload, received ? m_fmtRecv : m_fmtSend);
    cur.insertText(QStringLiteral("\n"), m_fmtArrow);

    cur.endEditBlock();

    if (follow)
        bar->setValue(bar->maximum());
}

} // namespace scc
