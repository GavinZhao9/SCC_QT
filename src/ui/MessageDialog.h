#pragma once

#include <QDialog>

class QLabel;

namespace scc {

// 与主窗同一套视觉的自绘消息框，替代系统 QMessageBox：
// 无边框、圆角、矢量图标、主次按钮分色。
class MessageDialog : public QDialog
{
    Q_OBJECT

public:
    enum class Kind { Info, Warning, Error, Question };

    static void info(QWidget* parent, const QString& title, const QString& text);
    static void warning(QWidget* parent, const QString& title, const QString& text);
    static void error(QWidget* parent, const QString& title, const QString& text);
    static bool confirm(QWidget* parent, const QString& title, const QString& text);

protected:
    void paintEvent(QPaintEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;

private:
    MessageDialog(QWidget* parent, Kind kind, const QString& title, const QString& text,
                  bool confirm);

    Kind m_kind;
};

} // namespace scc
