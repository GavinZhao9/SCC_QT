#include "ToolIcons.h"

#include <QColor>
#include <QIconEngine>
#include <QPainter>
#include <QPainterPath>
#include <QPixmap>

namespace scc {
namespace toolicons {

namespace {

constexpr qreal kCanvas = 20.0;
constexpr qreal kStroke = 1.6;
constexpr int kDisabledAlpha = 100;

QPen inkPen(const QColor& color, qreal width = kStroke)
{
    return QPen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
}

void drawArrowHead(QPainter& p, const QColor& color, const QPointF& tip, const QPointF& left,
                   const QPointF& right, bool filled)
{
    if (!filled) {
        p.drawLine(tip, left);
        p.drawLine(tip, right);
        return;
    }

    QPainterPath head;
    head.moveTo(tip);
    head.lineTo(left);
    head.lineTo(right);
    head.closeSubpath();
    const QPen oldPen = p.pen();
    const QBrush oldBrush = p.brush();
    p.setPen(Qt::NoPen);
    p.setBrush(color);
    p.drawPath(head);
    p.setPen(oldPen);
    p.setBrush(oldBrush);
}

void drawReceiveSendBadge(QPainter& p, const QColor& color, bool filled, bool send)
{
    // 左侧矢量 A，右侧 up/down to line：收发语义明确，且不依赖字体。
    p.setPen(inkPen(color, filled ? 1.9 : 1.5));
    p.setBrush(Qt::NoBrush);
    p.drawLine(QPointF(3.2, 16.0), QPointF(6.2, 4.5));
    p.drawLine(QPointF(6.2, 4.5), QPointF(9.2, 16.0));
    p.drawLine(QPointF(4.3, 12.0), QPointF(8.1, 12.0));

    p.setPen(inkPen(color, filled ? 1.9 : 1.6));
    const qreal x = 14.0;
    if (send) {
        p.drawLine(QPointF(x, 15.5), QPointF(x, 4.5));
        drawArrowHead(p, color, QPointF(x, 4.5), QPointF(11.5, 7.0), QPointF(16.5, 7.0),
                      filled);
    } else {
        p.drawLine(QPointF(x, 4.5), QPointF(x, 15.5));
        drawArrowHead(p, color, QPointF(x, 15.5), QPointF(11.5, 13.0), QPointF(16.5, 13.0),
                      filled);
    }
    p.setPen(inkPen(color, 1.4));
    p.drawLine(QPointF(11.0, 17.2), QPointF(17.0, 17.2));
}

void paintIcon(QPainter& p, Id id, const QColor& color, Style style)
{
    const bool filled = style == Filled;
    p.save();
    p.setRenderHint(QPainter::Antialiasing, true);
    p.setBrush(Qt::NoBrush);

    switch (id) {
    case Save: {
        // 经典软盘：明确表达“保存”，不与下载图标混淆。
        p.setPen(inkPen(color, filled ? 1.9 : kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        if (filled) {
            p.drawRoundedRect(QRectF(4.0, 4.0, 12.0, 12.0), 1.8, 1.8);
            p.setPen(Qt::NoPen);
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.setBrush(Qt::transparent);
            p.drawRoundedRect(QRectF(6.2, 4.0, 7.6, 3.4), 0.8, 0.8);
            p.drawRoundedRect(QRectF(6.8, 11.0, 6.4, 5.0), 0.8, 0.8);
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else {
            p.drawRoundedRect(QRectF(4.0, 4.0, 12.0, 12.0), 1.8, 1.8);
            p.drawRect(QRectF(6.2, 4.0, 7.6, 3.4));
            p.drawRect(QRectF(6.8, 11.0, 6.4, 5.0));
        }
        break;
    }
    case Pane: {
        const QRectF outer(4.0, 4.0, 12.0, 12.0);
        if (filled) {
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawRoundedRect(outer, 2.0, 2.0);
            // 在实心面板上挖出分隔线，让选中态的蓝色背景透出来。
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.setPen(QPen(Qt::transparent, 1.2));
            p.drawLine(QPointF(8.5, 4.0), QPointF(8.5, 16.0));
            p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        } else {
            p.setPen(inkPen(color, kStroke));
            p.setBrush(Qt::NoBrush);
            p.drawRoundedRect(outer, 2.0, 2.0);
            p.drawLine(QPointF(8.5, 4.0), QPointF(8.5, 16.0));
        }
        break;
    }
    case Play: {
        // 未打开串口：开始三角。
        QPainterPath play;
        play.moveTo(6.0, 3.5);
        play.lineTo(16.0, 10.0);
        play.lineTo(6.0, 16.5);
        play.closeSubpath();
        p.setPen(filled ? Qt::NoPen : inkPen(color, filled ? 1.8 : kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawPath(play);
        break;
    }
    case StopSquare: {
        // 已打开串口：红色方块由上层颜色决定，这里只负责形状。
        p.setPen(filled ? Qt::NoPen : inkPen(color, kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawRoundedRect(QRectF(4.0, 4.0, 12.0, 12.0), 2.0, 2.0);
        break;
    }
    case Pause: {
        p.setPen(filled ? Qt::NoPen : inkPen(color));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawRoundedRect(QRectF(6.3, 3.5, 2.6, 13.0), 1.2, 1.2);
        p.drawRoundedRect(QRectF(11.1, 3.5, 2.6, 13.0), 1.2, 1.2);
        break;
    }
    case Clear: {
        QPainterPath body;
        body.moveTo(6.0, 6.5);
        body.lineTo(14.0, 6.5);
        body.lineTo(13.3, 16.5);
        body.lineTo(6.7, 16.5);
        body.closeSubpath();
        p.setPen(inkPen(color, filled ? 1.7 : kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        if (filled) {
            p.drawPath(body);
        } else {
            p.drawLine(QPointF(4.8, 6.0), QPointF(15.2, 6.0));
            p.drawPath(body);
            p.drawLine(QPointF(8.5, 9.0), QPointF(8.5, 14.0));
            p.drawLine(QPointF(11.5, 9.0), QPointF(11.5, 14.0));
        }
        p.setPen(inkPen(color, filled ? 1.8 : kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawRoundedRect(QRectF(8.0, 3.2, 4.0, 2.4), 0.8, 0.8);
        break;
    }
    case Filter: {
        QPainterPath funnel;
        funnel.moveTo(4.0, 4.5);
        funnel.lineTo(16.0, 4.5);
        funnel.lineTo(11.3, 10.5);
        funnel.lineTo(11.3, 16.0);
        funnel.lineTo(8.7, 13.6);
        funnel.lineTo(8.7, 10.5);
        funnel.closeSubpath();
        p.setPen(inkPen(color, filled ? 1.8 : kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawPath(funnel);
        break;
    }
    case SendLine: {
        p.setPen(inkPen(color, filled ? 1.8 : kStroke));
        p.drawLine(QPointF(4.5, 16.0), QPointF(15.5, 16.0));
        if (filled) {
            QPainterPath arrow;
            arrow.moveTo(10.0, 3.0);
            arrow.lineTo(14.0, 8.0);
            arrow.lineTo(11.2, 8.0);
            arrow.lineTo(11.2, 14.0);
            arrow.lineTo(8.8, 14.0);
            arrow.lineTo(8.8, 8.0);
            arrow.lineTo(6.0, 8.0);
            arrow.closeSubpath();
            p.setPen(Qt::NoPen);
            p.setBrush(color);
            p.drawPath(arrow);
        } else {
            p.drawLine(QPointF(10.0, 15.0), QPointF(10.0, 4.5));
            drawArrowHead(p, color, QPointF(10.0, 4.5), QPointF(7.0, 7.5), QPointF(13.0, 7.5),
                          false);
        }
        break;
    }
    case Loop: {
        p.setPen(inkPen(color, filled ? 1.8 : kStroke));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(4.0, 4.0, 12.0, 12.0), 30 * 16, 135 * 16);
        p.drawArc(QRectF(4.0, 4.0, 12.0, 12.0), 210 * 16, 135 * 16);
        drawArrowHead(p, color, QPointF(13.0, 3.0), QPointF(16.0, 6.5), QPointF(11.5, 6.6),
                      filled);
        drawArrowHead(p, color, QPointF(7.0, 17.0), QPointF(4.0, 13.5), QPointF(8.5, 13.4),
                      filled);
        break;
    }
    case Trigger: {
        QPainterPath bolt;
        bolt.moveTo(11.8, 3.0);
        bolt.lineTo(6.3, 11.0);
        bolt.lineTo(9.8, 11.0);
        bolt.lineTo(8.4, 17.0);
        bolt.lineTo(14.2, 8.8);
        bolt.lineTo(10.6, 8.8);
        bolt.closeSubpath();
        p.setPen(filled ? Qt::NoPen : inkPen(color, kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawPath(bolt);
        break;
    }
    case AscRecv:
        drawReceiveSendBadge(p, color, filled, false);
        break;
    case AscSend:
        drawReceiveSendBadge(p, color, filled, true);
        break;
    case Refresh: {
        p.setPen(inkPen(color, filled ? 1.8 : kStroke));
        p.setBrush(Qt::NoBrush);
        p.drawArc(QRectF(4.0, 4.0, 12.0, 12.0), 40 * 16, 280 * 16);
        drawArrowHead(p, color, QPointF(13.0, 2.7), QPointF(16.0, 6.2), QPointF(11.3, 6.5),
                      filled);
        break;
    }
    case Automation: {
        const QRectF terminal(3.5, 4.5, 13.0, 11.0);
        p.setPen(filled ? Qt::NoPen : inkPen(color, kStroke));
        p.setBrush(filled ? color : Qt::NoBrush);
        p.drawRoundedRect(terminal, 2.0, 2.0);
        if (filled) {
            p.setCompositionMode(QPainter::CompositionMode_Clear);
            p.setPen(QPen(Qt::transparent, 1.45, Qt::SolidLine, Qt::RoundCap,
                          Qt::RoundJoin));
        } else {
            p.setPen(inkPen(color, filled ? 1.8 : 1.45));
        }
        p.drawLine(QPointF(6.3, 8.0), QPointF(8.5, 10.0));
        p.drawLine(QPointF(8.5, 10.0), QPointF(6.3, 12.0));
        p.drawLine(QPointF(10.5, 12.0), QPointF(13.6, 12.0));
        p.setCompositionMode(QPainter::CompositionMode_SourceOver);
        break;
    }
    case Collapse:
        p.setPen(inkPen(color, 1.7));
        p.drawLine(QPointF(4.0, 6.5), QPointF(10.0, 12.5));
        p.drawLine(QPointF(10.0, 12.5), QPointF(16.0, 6.5));
        break;
    case Expand:
        p.setPen(inkPen(color, 1.7));
        p.drawLine(QPointF(6.5, 4.0), QPointF(12.5, 10.0));
        p.drawLine(QPointF(12.5, 10.0), QPointF(6.5, 16.0));
        break;
    case ClosePane:
        p.setPen(inkPen(color, 1.7));
        p.drawLine(QPointF(5.0, 5.0), QPointF(15.0, 15.0));
        p.drawLine(QPointF(15.0, 5.0), QPointF(5.0, 15.0));
        break;
    case AdvancePlaceholder:
    default: {
        QPen dash(color, kStroke, Qt::DashLine, Qt::RoundCap, Qt::RoundJoin);
        p.setPen(dash);
        p.setBrush(Qt::NoBrush);
        p.drawRoundedRect(QRectF(4.0, 4.0, 12.0, 12.0), 2.0, 2.0);
        break;
    }
    }
    p.restore();
}

class VectorIconEngine final : public QIconEngine
{
public:
    VectorIconEngine(Id id, const QColor& color, bool enabled, Style style)
        : m_id(id)
        , m_color(color)
        , m_enabled(enabled)
        , m_style(style)
    {
    }

    void paint(QPainter* painter, const QRect& rect, QIcon::Mode mode, QIcon::State state) override
    {
        Q_UNUSED(state);
        if (painter == nullptr || rect.isEmpty())
            return;
        const qreal side = qMin(rect.width(), rect.height());
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->translate(QPointF(rect.center()) - QPointF(side / 2.0, side / 2.0));
        painter->scale(side / kCanvas, side / kCanvas);
        paintIcon(*painter, m_id, colorForMode(mode), m_style);
        painter->restore();
    }

    QPixmap pixmap(const QSize& size, QIcon::Mode mode, QIcon::State state) override
    {
        return scaledPixmap(size, mode, state, 1.0);
    }

    QPixmap scaledPixmap(const QSize& size, QIcon::Mode mode, QIcon::State state,
                         qreal scale) override
    {
        Q_UNUSED(state);
        const int logical = qMax(1, qMin(size.width(), size.height()));
        const qreal dpr = scale > 0.0 ? scale : 1.0;
        const int physical = qMax(1, qRound(logical * dpr));
        QPixmap pm(physical, physical);
        pm.fill(Qt::transparent);
        pm.setDevicePixelRatio(dpr);

        QPainter p(&pm);
        p.setRenderHint(QPainter::Antialiasing, true);
        p.scale(logical / kCanvas, logical / kCanvas);
        paintIcon(p, m_id, colorForMode(mode), m_style);
        p.end();
        return pm;
    }

    QIconEngine* clone() const override
    {
        return new VectorIconEngine(m_id, m_color, m_enabled, m_style);
    }

private:
    QColor colorForMode(QIcon::Mode mode) const
    {
        QColor color = m_color;
        if (!m_enabled || mode == QIcon::Disabled)
            color.setAlpha(kDisabledAlpha);
        return color;
    }

    Id m_id;
    QColor m_color;
    bool m_enabled;
    Style m_style;
};

} // namespace

QPixmap pixmap(Id id, int size, const QColor& color, bool enabled, Style style, qreal dpr)
{
    VectorIconEngine engine(id, color, enabled, style);
    return engine.scaledPixmap(QSize(size, size), QIcon::Normal, QIcon::Off, dpr);
}

QIcon icon(Id id, const QColor& color, bool enabled, Style style)
{
    return QIcon(new VectorIconEngine(id, color, enabled, style));
}

} // namespace toolicons
} // namespace scc
