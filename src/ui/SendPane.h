#pragma once

#include <QByteArray>
#include <QPlainTextEdit>
#include <QString>

class QPaintEvent;
class QRect;
class QResizeEvent;

namespace scc {

class LineNumberArea;

// 发报窗。
// 与原版 CXRichEditCtrl 的差别：按"行"操作（取行、替换行、行尾追加），
// 不再用 SCF_WORD 给整词上色，也不会把二进制当字符串。
class SendPane : public QPlainTextEdit
{
    Q_OBJECT

public:
    explicit SendPane(QWidget* parent = nullptr);

    QString currentLineText() const;
    void replaceCurrentLine(const QString& text);
    void appendToCurrentLine(const QString& text);

    void changeCase(bool upper);
    void convertToHex();    // 文本 -> 十六进制文本
    void convertToAscii();  // 十六进制文本 -> 文本

    bool validateCurrentLine(QString* error = nullptr, int* errorPos = nullptr) const;

    // mode 语义见 core/CheckSum.h。成功返回 true。
    bool applyChecksum(int mode, QString* error = nullptr);

    void refreshPlaceholderTheme();
    int lineNumberAreaWidth() const;

signals:
    void cursorInfoChanged(int line, int column);
    void sendRequested();
    void validationFailed(const QString& error, int positionInLine);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void resizeEvent(QResizeEvent* event) override;

private:
    friend class LineNumberArea;

    QByteArray lineBytes(bool* ok, QString* error = nullptr, int* errorPos = nullptr) const;
    void emitCursorInfo();
    void updateLineNumberAreaWidth(int newBlockCount);
    void updateLineNumberArea(const QRect& rect, int dy);
    void paintLineNumbers(QPaintEvent* event);

    QWidget* m_lineNumberArea = nullptr;
};

} // namespace scc
