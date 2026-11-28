#include "SendPane.h"

#include "core/CheckSum.h"
#include "core/Hex.h"
#include "ui/Theme.h"

#include <QFont>
#include <QFontMetrics>
#include <QKeyEvent>
#include <QPaintEvent>
#include <QPainter>
#include <QResizeEvent>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QWidget>

namespace scc {

namespace {

constexpr int kTabWidth = 4;

} // namespace

class LineNumberArea : public QWidget
{
public:
    explicit LineNumberArea(SendPane* pane)
        : QWidget(pane)
        , m_pane(pane)
    {
    }

    QSize sizeHint() const override
    {
        return QSize(m_pane->lineNumberAreaWidth(), 0);
    }

protected:
    void paintEvent(QPaintEvent* event) override { m_pane->paintLineNumbers(event); }

private:
    SendPane* m_pane;
};

SendPane::SendPane(QWidget* parent)
    : QPlainTextEdit(parent)
{
    QFont mono = theme::ThemeManager::instance().monoFont();
    setFont(mono);

    setTabStopDistance(fontMetrics().horizontalAdvance(QLatin1Char(' ')) * kTabWidth);
    setLineWrapMode(QPlainTextEdit::WidgetWidth);
    setPlaceholderText(
        QStringLiteral("每行一帧，字节间用空格分隔，例如：01 03 00 00 00 01\n"
                       "F2 / Ctrl+Enter 发送当前行 · Ctrl+Alt+A 转十六进制 · Ctrl+Alt+H 转文本 · "
                       "Ctrl+Alt+P 检查格式"));

    refreshPlaceholderTheme();
    document()->setDocumentMargin(4);

    m_lineNumberArea = new LineNumberArea(this);
    m_lineNumberArea->setObjectName(QStringLiteral("lineNumberArea"));
    connect(this, &QPlainTextEdit::blockCountChanged, this,
            &SendPane::updateLineNumberAreaWidth);
    connect(this, &QPlainTextEdit::updateRequest, this, &SendPane::updateLineNumberArea);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &SendPane::emitCursorInfo);
    connect(this, &QPlainTextEdit::cursorPositionChanged, this, [this] {
        if (m_lineNumberArea != nullptr)
            m_lineNumberArea->update();
    });
    updateLineNumberAreaWidth(0);
}

void SendPane::emitCursorInfo()
{
    const QTextCursor cur = textCursor();
    const QTextBlock block = cur.block();
    emit cursorInfoChanged(block.blockNumber() + 1, cur.positionInBlock() + 1);
}

void SendPane::refreshPlaceholderTheme()
{
    // 占位符颜色统一由 ThemeManager::palette() 提供；这里保持空实现，
    // 避免控件级 setPalette 在构造期触发重绘（曾导致启动崩溃）。
    if (m_lineNumberArea != nullptr) {
        updateLineNumberAreaWidth(0);
        m_lineNumberArea->update();
    }
    update();
}

int SendPane::lineNumberAreaWidth() const
{
    int digits = 1;
    int max = qMax(1, blockCount());
    while (max >= 10) {
        max /= 10;
        ++digits;
    }
    const int width =
        fontMetrics().horizontalAdvance(QLatin1Char('9')) * qMax(2, digits) + 20;
    return qBound(36, width, 60);
}

void SendPane::updateLineNumberAreaWidth(int)
{
    const int width = lineNumberAreaWidth();
    if (m_lineNumberArea != nullptr && m_lineNumberArea->width() == width)
        return;

    setViewportMargins(width, 0, 0, 0);
    if (m_lineNumberArea != nullptr) {
        const QRect area = contentsRect();
        m_lineNumberArea->setGeometry(
            QRect(area.left(), area.top(), width, area.height()));
    }
}

void SendPane::updateLineNumberArea(const QRect& rect, int dy)
{
    if (m_lineNumberArea == nullptr)
        return;
    if (dy != 0)
        m_lineNumberArea->scroll(0, dy);
    else
        m_lineNumberArea->update(0, rect.y(), m_lineNumberArea->width(), rect.height());

    if (rect.contains(viewport()->rect()))
        updateLineNumberAreaWidth(0);
}

void SendPane::resizeEvent(QResizeEvent* event)
{
    QPlainTextEdit::resizeEvent(event);
    if (m_lineNumberArea != nullptr) {
        const QRect area = contentsRect();
        m_lineNumberArea->setGeometry(
            QRect(area.left(), area.top(), lineNumberAreaWidth(), area.height()));
    }
}

void SendPane::paintLineNumbers(QPaintEvent* event)
{
    if (m_lineNumberArea == nullptr)
        return;

    const theme::ThemeManager& tm = theme::ThemeManager::instance();
    QPainter painter(m_lineNumberArea);
    painter.fillRect(event->rect(), tm.color(theme::BgChrome));
    painter.setPen(QPen(tm.color(theme::BorderHairline), 1.0));
    painter.drawLine(m_lineNumberArea->width() - 1, event->rect().top(),
                     m_lineNumberArea->width() - 1, event->rect().bottom());

    QFont lineFont = tm.monoFont();
    lineFont.setPixelSize(11);
    painter.setFont(lineFont);
    const QFontMetrics metrics(lineFont);
    const int currentBlock = textCursor().blockNumber();

    QTextBlock block = firstVisibleBlock();
    int blockNumber = block.blockNumber();
    int top = qRound(blockBoundingGeometry(block).translated(contentOffset()).top());
    int bottom = top + qRound(blockBoundingRect(block).height());

    while (block.isValid() && top <= event->rect().bottom()) {
        if (block.isVisible() && bottom >= event->rect().top()) {
            painter.setPen(blockNumber == currentBlock ? tm.color(theme::Accent)
                                                       : tm.color(theme::TextTertiary));
            painter.drawText(0, top, m_lineNumberArea->width() - 10, metrics.height(),
                             Qt::AlignRight | Qt::AlignVCenter,
                             QString::number(blockNumber + 1));
        }
        block = block.next();
        top = bottom;
        bottom = top + qRound(blockBoundingRect(block).height());
        ++blockNumber;
    }
}

QString SendPane::currentLineText() const
{
    return textCursor().block().text();
}

void SendPane::replaceCurrentLine(const QString& text)
{
    QTextCursor cur = textCursor();
    cur.beginEditBlock();
    cur.movePosition(QTextCursor::StartOfBlock);
    cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    cur.insertText(text);
    cur.endEditBlock();
    setTextCursor(cur);
    emitCursorInfo();
}

void SendPane::appendToCurrentLine(const QString& text)
{
    QTextCursor cur = textCursor();
    cur.beginEditBlock();
    cur.movePosition(QTextCursor::EndOfBlock);
    cur.insertText(text);
    cur.endEditBlock();
    setTextCursor(cur);
    emitCursorInfo();
}

void SendPane::changeCase(bool upper)
{
    QTextCursor cur = textCursor();
    QString text;
    if (cur.hasSelection()) {
        text = cur.selectedText();
    } else {
        text = cur.block().text();
        cur.movePosition(QTextCursor::StartOfBlock);
        cur.movePosition(QTextCursor::EndOfBlock, QTextCursor::KeepAnchor);
    }
    text = upper ? text.toUpper() : text.toLower();
    cur.beginEditBlock();
    cur.insertText(text);
    cur.endEditBlock();
    setTextCursor(cur);
}

void SendPane::convertToHex()
{
    const QString line = currentLineText();
    if (line.isEmpty())
        return;
    replaceCurrentLine(asciiToHexText(line.toUtf8()));
}

void SendPane::convertToAscii()
{
    const QString line = currentLineText();
    if (line.isEmpty())
        return;

    QString error;
    int pos = -1;
    bool ok = false;
    const QByteArray bytes = parseHex(line, &ok, &error, &pos);
    if (!ok) {
        emit validationFailed(error, pos);
        return;
    }
    replaceCurrentLine(toAsciiText(bytes));
}

bool SendPane::validateCurrentLine(QString* error, int* errorPos) const
{
    return validateHexText(currentLineText(), error, errorPos);
}

QByteArray SendPane::lineBytes(bool* ok, QString* error, int* errorPos) const
{
    return parseHex(currentLineText(), ok, error, errorPos);
}

bool SendPane::applyChecksum(int mode, QString* error)
{
    bool ok = false;
    QString parseError;
    int parsePos = -1;
    const QByteArray bytes = lineBytes(&ok, &parseError, &parsePos);
    if (!ok) {
        if (error != nullptr)
            *error = parseError;
        emit validationFailed(parseError, parsePos);
        return false;
    }

    if (mode == checksum::ModbusCrc16) {
        QByteArray frame;
        if (!checksum::modbusFrame(bytes, &frame)) {
            const QString msg = QStringLiteral("MODBUS 报文至少需要 6 个字节");
            if (error != nullptr)
                *error = msg;
            emit validationFailed(msg, 0);
            return false;
        }
        replaceCurrentLine(toHexText(frame));
        return true;
    }

    const QString tail = checksum::appendText(mode, bytes);
    if (tail.isEmpty()) {
        const QString msg = QStringLiteral("未知的校验和类型");
        if (error != nullptr)
            *error = msg;
        return false;
    }
    appendToCurrentLine(tail);
    return true;
}

void SendPane::keyPressEvent(QKeyEvent* event)
{
    const Qt::KeyboardModifiers mods = event->modifiers();
    const bool ctrl = mods.testFlag(Qt::ControlModifier);
    const bool alt = mods.testFlag(Qt::AltModifier);

    if (ctrl && alt) {
        switch (event->key()) {
        case Qt::Key_U:
            changeCase(true);
            return;
        case Qt::Key_L:
            changeCase(false);
            return;
        case Qt::Key_A:
            convertToHex();
            return;
        case Qt::Key_H:
            convertToAscii();
            return;
        case Qt::Key_P: {
            QString error;
            int pos = -1;
            if (!validateCurrentLine(&error, &pos))
                emit validationFailed(error, pos);
            return;
        }
        default:
            break;
        }
    }

    if (ctrl && (event->key() == Qt::Key_Return || event->key() == Qt::Key_Enter)) {
        emit sendRequested();
        return;
    }

    QPlainTextEdit::keyPressEvent(event);
}

} // namespace scc
