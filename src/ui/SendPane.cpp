#include "SendPane.h"

#include "core/CheckSum.h"
#include "core/Hex.h"
#include "ui/Theme.h"

#include <QFont>
#include <QKeyEvent>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>

namespace scc {

namespace {

constexpr int kTabWidth = 4;

} // namespace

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

    connect(this, &QPlainTextEdit::cursorPositionChanged, this, &SendPane::emitCursorInfo);
}

void SendPane::emitCursorInfo()
{
    const QTextCursor cur = textCursor();
    const QTextBlock block = cur.block();
    emit cursorInfoChanged(block.blockNumber() + 1, cur.positionInBlock() + 1);
}

void SendPane::refreshPlaceholderTheme()
{
    // 占位符颜色跟随主题；正文颜色由全局 QSS 控制，这里不再覆盖 palette 的其它项
    QPalette pal = palette();
    pal.setColor(QPalette::PlaceholderText,
                 theme::ThemeManager::instance().color(theme::TextTertiary));
    setPalette(pal);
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
