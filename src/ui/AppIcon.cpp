#include "AppIcon.h"

#include "Theme.h"

#include <QPainter>
#include <QPainterPath>

namespace scc {
namespace appicon {

QPixmap pixmap(int size, qreal dpr)
{
    const qreal scale = dpr > 0.0 ? dpr : 1.0;
    const int s = qMax(8, size);
    QPixmap pm(qMax(8, qRound(s * scale)), qMax(8, qRound(s * scale)));
    pm.setDevicePixelRatio(scale);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal radius = s * 0.235;
    p.setPen(Qt::NoPen);
    p.setBrush(theme::accent());
    p.drawRoundedRect(QRectF(0, 0, s, s), radius, radius);

    // 垂直双向箭头：发送向上、接收向下。
    const qreal cx = s / 2.0;
    const qreal top = s * 0.30;
    const qreal bottom = s * 0.70;
    const qreal head = s * 0.12;
    const qreal stroke = qMax<qreal>(1.4, s * 0.085);

    QPen pen(QColor(0xFF, 0xFF, 0xFF, 235), stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    p.drawLine(QPointF(cx, top), QPointF(cx, bottom));
    p.drawLine(QPointF(cx - head, top + head), QPointF(cx, top));
    p.drawLine(QPointF(cx + head, top + head), QPointF(cx, top));
    p.drawLine(QPointF(cx - head, bottom - head), QPointF(cx, bottom));
    p.drawLine(QPointF(cx + head, bottom - head), QPointF(cx, bottom));

    p.end();
    return pm;
}

QIcon icon()
{
    QIcon ic;
    for (const int s : {16, 20, 24, 32, 48, 64, 128, 256}) {
        for (const qreal dpr : {1.0, 1.25, 1.5, 2.0})
            ic.addPixmap(pixmap(s, dpr));
    }
    return ic;
}

} // namespace appicon
} // namespace scc
