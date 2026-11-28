#include "ToolIcons.h"

#include <QColor>
#include <QPainter>
#include <QPainterPath>

namespace scc {
namespace toolicons {

namespace {

// ---- 图标网格规范 ----------------------------------------------------------
// 画布 16x16，光学安全区 14x14（四周留 1px），所有图形收在 12x12 的内容框内；
// 描边统一 1.5px、圆头圆角；实心图形也限制在同一内容框，保证 12 个图标
// 视觉重量接近。中心取 8，线宽 1.5 时坐标落在 x.5 上不会糊。
constexpr qreal kCanvas = 16.0;
constexpr qreal kStroke = 1.5;
constexpr qreal kBoxL = 2.5;
constexpr qreal kBoxR = 13.5;
constexpr qreal kBoxT = 2.5;
constexpr qreal kBoxB = 13.5;

constexpr qreal kInkAlphaDisabled = 90.0;

QPixmap render(Id id, int size, const QColor& color, bool enabled)
{
    const qreal dpr = 1.0; // 尺寸由 iconSize 决定；pixmap 按实际像素绘制
    QPixmap pm(int(size * dpr), int(size * dpr));
    pm.setDevicePixelRatio(dpr);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(size / kCanvas, size / kCanvas);

    const QColor ink = enabled ? color
                               : QColor(color.red(), color.green(), color.blue(),
                                        int(kInkAlphaDisabled));
    QPen pen(ink, kStroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (id) {
    case Save: {
        // 软盘：外框 9x11 略高于宽；顶部滑片收窄、底部标签收窄，
        // 避免放大后两条竖缝把图形读成字母 H
        p.drawRoundedRect(QRectF(3.5, 2.5, 9.0, 11.0), 1.5, 1.5);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawRect(QRectF(6.2, 2.5, 3.6, 2.8));
        p.setPen(pen);
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(5.6, 9.4, 4.8, 4.1));
        break;
    }
    case Pane: {
        // 面板：外框 + 左侧竖分隔，读作"侧栏面板"
        p.drawRoundedRect(QRectF(2.5, 3.5, 11.0, 9.0), 1.5, 1.5);
        p.drawLine(QPointF(6.5, 3.5), QPointF(6.5, 12.5));
        break;
    }
    case Play: {
        // 实心三角，光学中心右移 0.5 抵消三角的视觉右倾
        QPainterPath tri;
        tri.moveTo(5.0, 3.0);
        tri.lineTo(12.5, 8.0);
        tri.lineTo(5.0, 13.0);
        tri.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPath(tri);
        break;
    }
    case Pause: {
        // 两根 2.5x9 圆角条，总宽 8，与外框类图标同比
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawRoundedRect(QRectF(5.0, 3.5, 2.4, 9.0), 1.0, 1.0);
        p.drawRoundedRect(QRectF(8.6, 3.5, 2.4, 9.0), 1.0, 1.0);
        break;
    }
    case Clear: {
        // 3x3 点阵，间距 3.6，总占 9.2，居中对齐
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col)
                p.drawEllipse(QPointF(4.2 + col * 3.8, 4.2 + row * 3.8), 1.35, 1.35);
        }
        break;
    }
    case Filter: {
        // 漏斗：上沿顶格 11px，向下收口到 2px 颈
        QPainterPath funnel;
        funnel.moveTo(kBoxL, 3.5);
        funnel.lineTo(kBoxR, 3.5);
        funnel.lineTo(9.0, 8.8);
        funnel.lineTo(9.0, 13.0);
        funnel.lineTo(7.0, 13.0);
        funnel.lineTo(7.0, 8.8);
        funnel.closeSubpath();
        p.drawPath(funnel);
        break;
    }
    case SendLine: {
        // 两行报文 + 右向箭头（发送当前行）
        p.drawLine(QPointF(2.5, 4.5), QPointF(9.5, 4.5));
        p.drawLine(QPointF(2.5, 11.5), QPointF(9.5, 11.5));
        p.drawLine(QPointF(10.5, 8.0), QPointF(13.5, 8.0));
        p.drawLine(QPointF(11.9, 6.6), QPointF(13.5, 8.0));
        p.drawLine(QPointF(11.9, 9.4), QPointF(13.5, 8.0));
        break;
    }
    case Loop: {
        // 循环：两段 140° 圆弧 + 双箭头，与 Refresh 的单环区分开
        p.drawArc(QRectF(3.0, 3.0, 10.0, 10.0), 30 * 16, 140 * 16);
        p.drawArc(QRectF(3.0, 3.0, 10.0, 10.0), 210 * 16, 140 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        QPainterPath a1;
        a1.moveTo(12.2, 2.6);
        a1.lineTo(13.6, 6.2);
        a1.lineTo(10.0, 5.6);
        a1.closeSubpath();
        p.drawPath(a1);
        QPainterPath a2;
        a2.moveTo(3.8, 13.4);
        a2.lineTo(2.4, 9.8);
        a2.lineTo(6.0, 10.4);
        a2.closeSubpath();
        p.drawPath(a2);
        break;
    }
    case Trigger: {
        // 闪电：实心，限制在 8x11 内，避免比其它图标"胖"
        QPainterPath bolt;
        bolt.moveTo(9.6, 3.0);
        bolt.lineTo(5.8, 8.6);
        bolt.lineTo(8.0, 8.6);
        bolt.lineTo(6.6, 13.0);
        bolt.lineTo(10.6, 7.2);
        bolt.lineTo(8.4, 7.2);
        bolt.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPath(bolt);
        break;
    }
    case Refresh: {
        // 刷新：单段 260° 圆弧 + 单箭头（与 Loop 的双箭头区分）
        p.drawArc(QRectF(3.2, 3.2, 9.6, 9.6), 40 * 16, 260 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        QPainterPath head;
        head.moveTo(11.6, 1.8);
        head.lineTo(14.0, 5.6);
        head.lineTo(9.8, 5.8);
        head.closeSubpath();
        p.drawPath(head);
        break;
    }
    case Collapse: {
        // 向下折角：展开态发报窗的折叠按钮
        p.drawLine(QPointF(3.5, 5.5), QPointF(8.0, 10.5));
        p.drawLine(QPointF(8.0, 10.5), QPointF(12.5, 5.5));
        break;
    }
    case Expand: {
        // 向右折角：折叠态发报窗的展开按钮
        p.drawLine(QPointF(5.5, 3.5), QPointF(10.5, 8.0));
        p.drawLine(QPointF(10.5, 8.0), QPointF(5.5, 12.5));
        break;
    }
    case ClosePane: {
        // 叉号：发报窗关闭按钮
        p.drawLine(QPointF(4.0, 4.0), QPointF(12.0, 12.0));
        p.drawLine(QPointF(12.0, 4.0), QPointF(4.0, 12.0));
        break;
    }
    case AscRecv:
    case AscSend: {
        // 字母 A 用矢量描边（不用字体），保证与其它图标的笔画粗细一致；
        // 右侧小箭头向下=接收、向上=发送
        p.drawLine(QPointF(1.8, 12.2), QPointF(4.6, 4.2));
        p.drawLine(QPointF(4.6, 4.2), QPointF(7.4, 12.2));
        p.drawLine(QPointF(3.0, 9.2), QPointF(6.2, 9.2));
        if (id == AscSend) {
            p.drawLine(QPointF(11.5, 12.0), QPointF(11.5, 4.6));
            p.drawLine(QPointF(9.6, 6.5), QPointF(11.5, 4.6));
            p.drawLine(QPointF(13.4, 6.5), QPointF(11.5, 4.6));
        } else {
            p.drawLine(QPointF(11.5, 4.0), QPointF(11.5, 11.4));
            p.drawLine(QPointF(9.6, 9.5), QPointF(11.5, 11.4));
            p.drawLine(QPointF(13.4, 9.5), QPointF(11.5, 11.4));
        }
        break;
    }
    case AdvancePlaceholder:
    default: {
        // 原版遗留占位：虚线空框，视觉上明确"不可点"
        QPen dash(ink, kStroke, Qt::DashLine, Qt::RoundCap);
        p.setPen(dash);
        p.drawRoundedRect(QRectF(3.5, 3.5, 9.0, 9.0), 1.5, 1.5);
        break;
    }
    }

    p.end();
    return pm;
}

} // namespace

QPixmap pixmap(Id id, int size, const QColor& color, bool enabled)
{
    return render(id, size, color, enabled);
}

QIcon icon(Id id, const QColor& color, bool enabled)
{
    QIcon result;
    for (const int s : {16, 20, 24, 32, 40})
        result.addPixmap(render(id, s, color, enabled));
    return result;
}

} // namespace toolicons
} // namespace scc
