#include "ToolIcons.h"

#include <QColor>
#include <QFont>
#include <QPainter>
#include <QPainterPath>

namespace scc {
namespace toolicons {

namespace {

// 以 16x16 为设计网格，按 size 等比缩放
QPixmap render(Id id, int size, const QColor& color, bool enabled)
{
    const int s = qMax(8, size);
    QPixmap pm(s, s);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.scale(s / 16.0, s / 16.0);

    const QColor ink = enabled ? color : QColor(color.red(), color.green(), color.blue(), 90);
    QPen pen(ink, 1.5, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    switch (id) {
    case Save: {
        // 光学框收到 12x12：实心滑片让它墨量最重，需缩小外框平衡
        p.drawRoundedRect(QRectF(3.0, 3.0, 10.0, 10.0), 1.5, 1.5);
        p.setBrush(ink);
        p.drawRect(QRectF(5.6, 3.0, 4.8, 3.0));
        p.setBrush(Qt::NoBrush);
        p.drawRect(QRectF(5.0, 8.6, 6.0, 4.4));
        break;
    }
    case Pane: {
        // 上下分栏：整框 + 中间分隔线
        p.drawRoundedRect(QRectF(2.0, 3.0, 12.0, 10.0), 1.5, 1.5);
        p.drawLine(QPointF(2.0, 9.5), QPointF(14.0, 9.5));
        break;
    }
    case Play: {
        QPainterPath tri;
        tri.moveTo(5.0, 2.8);
        tri.lineTo(13.0, 8.0);
        tri.lineTo(5.0, 13.2);
        tri.closeSubpath();
        p.setBrush(ink);
        p.drawPath(tri);
        break;
    }
    case Pause: {
        p.setBrush(ink);
        p.setPen(Qt::NoPen);
        p.drawRoundedRect(QRectF(4.5, 2.0, 2.6, 12.0), 1.0, 1.0);
        p.drawRoundedRect(QRectF(8.9, 2.0, 2.6, 12.0), 1.0, 1.0);
        break;
    }
    case Clear: {
        // 点阵网格
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        for (int row = 0; row < 3; ++row) {
            for (int col = 0; col < 3; ++col)
                p.drawEllipse(QPointF(4.0 + col * 4.0, 4.0 + row * 4.0), 1.15, 1.15);
        }
        break;
    }
    case Filter: {
        // 正弦波
        QPainterPath wave;
        wave.moveTo(1.8, 8.0);
        wave.cubicTo(4.2, 2.4, 6.4, 2.4, 8.0, 8.0);
        wave.cubicTo(9.6, 13.6, 11.8, 13.6, 14.2, 8.0);
        p.drawPath(wave);
        break;
    }
    case SendLine: {
        // 报文框 + 向右箭头
        p.drawRoundedRect(QRectF(1.8, 3.2, 7.4, 9.6), 1.3, 1.3);
        p.drawLine(QPointF(9.4, 8.0), QPointF(14.4, 8.0));
        p.drawLine(QPointF(12.2, 5.8), QPointF(14.4, 8.0));
        p.drawLine(QPointF(12.2, 10.2), QPointF(14.4, 8.0));
        break;
    }
    case Loop: {
        // 循环箭头
        QPainterPath arc;
        arc.arcMoveTo(QRectF(2.0, 2.0, 12.0, 12.0), 60.0);
        arc.arcTo(QRectF(2.0, 2.0, 12.0, 12.0), 60.0, 285.0);
        p.drawPath(arc);
        p.drawLine(QPointF(10.2, 1.9), QPointF(13.0, 3.4));
        p.drawLine(QPointF(13.0, 3.4), QPointF(11.5, 6.2));
        break;
    }
    case Trigger: {
        // 只留闪电（去掉外框，避免与 SendLine 的方框重复且墨量过重）
        QPainterPath bolt;
        bolt.moveTo(9.4, 2.6);
        bolt.lineTo(5.4, 8.8);
        bolt.lineTo(7.9, 8.8);
        bolt.lineTo(6.7, 13.4);
        bolt.lineTo(10.8, 7.2);
        bolt.lineTo(8.3, 7.2);
        bolt.closeSubpath();
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        p.drawPath(bolt);
        break;
    }
    case AscRecv:
    case AscSend: {
        QFont f = p.font();
        f.setPixelSize(8);
        f.setBold(true);
        p.setFont(f);
        p.setPen(ink);
        p.drawText(QRectF(1.0, 6.5, 7.5, 8.5), Qt::AlignCenter, QStringLiteral("A"));
        const bool up = (id == AscRecv);
        p.setPen(pen);
        const qreal x = 11.6;
        const qreal y0 = up ? 10.6 : 5.4;
        const qreal y1 = up ? 5.4 : 10.6;
        p.drawLine(QPointF(x, y0), QPointF(x, y1));
        p.drawLine(QPointF(x - 1.7, up ? y1 + 2.0 : y1 - 2.0), QPointF(x, y1));
        p.drawLine(QPointF(x + 1.7, up ? y1 + 2.0 : y1 - 2.0), QPointF(x, y1));
        break;
    }
    case Refresh: {
        // 环形箭头：加粗圆弧 + 实心箭头，保证 16px 下仍能读出"刷新"
        QPen arc(ink, 2.0, Qt::SolidLine, Qt::RoundCap);
        p.setPen(arc);
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(3.0, 3.4, 10.0, 10.0), 40 * 16, 255 * 16);
        p.setPen(Qt::NoPen);
        p.setBrush(ink);
        QPainterPath head;
        head.moveTo(11.6, 1.2);
        head.lineTo(14.4, 5.4);
        head.lineTo(9.4, 5.6);
        head.closeSubpath();
        p.drawPath(head);
        break;
    }
    case AdvancePlaceholder:
    default: {
        p.drawRoundedRect(QRectF(3.0, 3.5, 10.0, 9.0), 1.2, 1.2);
        p.drawLine(QPointF(3.0, 6.5), QPointF(13.0, 6.5));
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
    for (const int s : {16, 20, 24, 32})
        result.addPixmap(render(id, s, color, enabled));
    return result;
}

} // namespace toolicons
} // namespace scc
