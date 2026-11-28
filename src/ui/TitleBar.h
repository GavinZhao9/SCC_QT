#pragma once

#include <QAbstractButton>
#include <QWidget>

class QLabel;

namespace scc {

// 自绘的窗口按钮：最小化 / 最大化(还原) / 关闭。
// 按用户要求使用 Windows 的窗口按钮语义（三个图形在右侧），
// 不使用 macOS 的红黄绿灯。
class WindowButton : public QAbstractButton
{
    Q_OBJECT

public:
    enum Kind { Minimize, Maximize, Restore, Close };

    explicit WindowButton(Kind kind, QWidget* parent = nullptr);

    void setKind(Kind kind);
    QSize sizeHint() const override;

protected:
    void paintEvent(QPaintEvent* event) override;
    void enterEvent(QEnterEvent* event) override;
    void leaveEvent(QEvent* event) override;

private:
    Kind m_kind;
    bool m_hover = false;
};

// 无边框窗口的自绘标题栏：图标 + 标题 + 副标题 + 窗口按钮。
// 拖动由 startSystemMove 交给系统，双击切换最大化。
class TitleBar : public QWidget
{
    Q_OBJECT

public:
    explicit TitleBar(QWidget* parent = nullptr);

    void setTitle(const QString& title);
    void setSubtitle(const QString& subtitle);
    void setMaximized(bool maximized);
    void setAppIcon(const QPixmap& pixmap);

signals:
    void minimizeRequested();
    void maximizeRestoreRequested();
    void closeRequested();

protected:
    void mousePressEvent(QMouseEvent* event) override;
    void mouseDoubleClickEvent(QMouseEvent* event) override;

private:
    void applyUiScale();

    QLabel* m_icon = nullptr;
    QLabel* m_title = nullptr;
    QLabel* m_subtitle = nullptr;
    QLabel* m_credit = nullptr;
    WindowButton* m_minimize = nullptr;
    WindowButton* m_maximize = nullptr;
    WindowButton* m_close = nullptr;
};

} // namespace scc
