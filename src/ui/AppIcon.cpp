#include "AppIcon.h"

#include "Theme.h"

#include <QPainter>
#include <QPainterPath>

namespace scc {
namespace appicon {

QPixmap pixmap(int size)
{
    const int s = qMax(8, size);
    QPixmap pm(s, s);
    pm.fill(Qt::transparent);

    QPainter p(&pm);
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setRenderHint(QPainter::SmoothPixmapTransform, true);

    const qreal radius = s * 0.235;
    p.setPen(Qt::NoPen);
    p.setBrush(theme::accent());
    p.drawRoundedRect(QRectF(0, 0, s, s), radius, radius);

    // 双向箭头：上行发送、下行接收
    const qreal w = s * 0.46;
    const qreal gap = s * 0.16;
    const qreal left = (s - w) / 2.0;
    const qreal midY = s / 2.0;
    const qreal stroke = qMax<qreal>(1.4, s * 0.085);

    QPen pen(QColor(0xFF, 0xFF, 0xFF, 235), stroke, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    p.setPen(pen);
    p.setBrush(Qt::NoBrush);

    // 上箭头：→
    QPainterPath up;
    up.moveTo(left, midY - gap);
    up.lineTo(left + w, midY - gap);
    up.moveTo(left + w - stroke * 1.2, midY - gap - stroke * 1.2);
    up.lineTo(left + w, midY - gap);
    up.lineTo(left + w - stroke * 1.2, midY - gap + stroke * 1.2);
    p.drawPath(up);

    // 下箭头：←
    QPainterPath down;
    down.moveTo(left + w, midY + gap);
    down.lineTo(left, midY + gap);
    down.moveTo(left + stroke * 1.2, midY + gap - stroke * 1.2);
    down.lineTo(left, midY + gap);
    down.lineTo(left + stroke * 1.2, midY + gap + stroke * 1.2);
    p.drawPath(down);

    p.end();
    return pm;
}

QIcon icon()
{
    QIcon ic;
    for (const int s : {16, 20, 24, 32, 48, 64, 128, 256})
        ic.addPixmap(pixmap(s));
    return ic;
}

} // namespace appicon
} // namespace scc
