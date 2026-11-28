#pragma once

#include <QAbstractItemView>
#include <QComboBox>
#include <QGuiApplication>
#include <QScreen>
#include <QWindow>

namespace scc {

// 强制向下弹出的下拉框。
//
// Qt 的弹出方向只由"弹层高度 vs 锚点下方可用高度"决定，没有公开 API 可指定。
// 我们的 QSS 把行高撑到 24px，16 行 ≈ 392px，窗口靠下时必然翻到上方。
// 这里在 showPopup() 之后把弹层几何重新摆到输入框下沿，并按下方可用高度裁剪。
class PopupDownComboBox : public QComboBox
{
    Q_OBJECT

public:
    using QComboBox::QComboBox;

protected:
    void showPopup() override
    {
        QComboBox::showPopup();

        QWidget* popup = view() != nullptr ? view()->window() : nullptr;
        if (popup == nullptr)
            return;

        QScreen* scr = screen() != nullptr ? screen() : QGuiApplication::primaryScreen();
        if (scr == nullptr)
            return;

        const QRect avail = scr->availableGeometry();
        const QPoint anchorTop = mapToGlobal(QPoint(0, 0));
        const QPoint anchorBottom = mapToGlobal(QPoint(0, height()));
        const int below = avail.bottom() - anchorBottom.y() + 1;

        QRect geo = popup->geometry();
        geo.setLeft(anchorTop.x());
        geo.setWidth(qMax(width(), geo.width()));

        const int popupHeight = geo.height();
        if (below >= qMin(popupHeight, 80)) {
            // 常态：贴下沿，高度按下方空间裁剪
            geo.moveTop(anchorBottom.y() + 1);
            geo.setHeight(qMin(popupHeight, below));
            if (geo.height() < popupHeight)
                view()->setVerticalScrollBarPolicy(Qt::ScrollBarAsNeeded);
        } else {
            // 下方实在没空间：最后手段才向上，并确保不超出屏幕上沿
            const int above = anchorTop.y() - avail.top() - 1;
            geo.setHeight(qMin(popupHeight, qMax(above, 60)));
            geo.moveBottom(anchorTop.y() - 1);
        }
        popup->setGeometry(geo);
    }
};

} // namespace scc
