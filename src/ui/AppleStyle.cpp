#include "AppleStyle.h"

#include "Theme.h"

#include <QPainter>
#include <QPainterPath>
#include <QStyleOption>

namespace scc {

namespace {

// 颜色全部取自当前主题，切换主题后下一次重绘即生效（无缓存）
inline QColor token(theme::ColorId id)
{
    return theme::ThemeManager::instance().color(id);
}

} // namespace

AppleStyle::AppleStyle()
    : QProxyStyle(QStringLiteral("Fusion"))
{
}

void AppleStyle::drawChevron(QPainter* painter, const QRect& rect, Qt::ArrowType direction,
                             const QColor& color, qreal width)
{
    const qreal w = qMin<qreal>(10.0, rect.width() - 2.0);
    const qreal h = qMin<qreal>(6.0, rect.height() - 2.0);
    if (w <= 2.0 || h <= 2.0)
        return;

    const QPointF center = QRectF(rect).center();
    QPainterPath path;
    switch (direction) {
    case Qt::UpArrow:
        path.moveTo(center.x() - w / 2, center.y() + h / 2);
        path.lineTo(center.x(), center.y() - h / 2);
        path.lineTo(center.x() + w / 2, center.y() + h / 2);
        break;
    case Qt::LeftArrow:
        path.moveTo(center.x() + h / 2, center.y() - w / 2);
        path.lineTo(center.x() - h / 2, center.y());
        path.lineTo(center.x() + h / 2, center.y() + w / 2);
        break;
    case Qt::RightArrow:
        path.moveTo(center.x() - h / 2, center.y() - w / 2);
        path.lineTo(center.x() + h / 2, center.y());
        path.lineTo(center.x() - h / 2, center.y() + w / 2);
        break;
    case Qt::DownArrow:
    default:
        path.moveTo(center.x() - w / 2, center.y() - h / 2);
        path.lineTo(center.x(), center.y() + h / 2);
        path.lineTo(center.x() + w / 2, center.y() - h / 2);
        break;
    }

    QPen pen(color, width, Qt::SolidLine, Qt::RoundCap, Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path);
}

void AppleStyle::drawCheckMark(QPainter* painter, const QRect& rect, const QColor& color)
{
    const QRectF r = QRectF(rect).adjusted(rect.width() * 0.24, rect.height() * 0.28,
                                            -rect.width() * 0.24, -rect.height() * 0.26);
    QPainterPath path;
    path.moveTo(r.left(), r.center().y() + r.height() * 0.05);
    path.lineTo(r.center().x() - r.width() * 0.08, r.bottom());
    path.lineTo(r.right(), r.top() + r.height() * 0.05);

    QPen pen(color, qMax<qreal>(1.6, rect.width() * 0.10), Qt::SolidLine, Qt::RoundCap,
             Qt::RoundJoin);
    painter->setPen(pen);
    painter->setBrush(Qt::NoBrush);
    painter->drawPath(path);
}

void AppleStyle::drawCheckBox(QPainter* painter, const QRect& rect, bool checked, bool partial,
                              bool enabled)
{
    const QRectF box = QRectF(rect).adjusted(0.5, 0.5, -0.5, -0.5);
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    QColor fill = token(theme::BgField);
    QColor border = token(theme::BorderInput);
    if (!enabled) {
        fill = token(theme::BgFieldDisabled);
        border = token(theme::BorderHairline);
    }
    if (checked || partial) {
        fill = enabled ? token(theme::AccentFill) : token(theme::BgFieldDisabled);
        border = fill;
    }

    painter->setPen(QPen(border, 1.0));
    painter->setBrush(fill);
    painter->drawRoundedRect(box, 3.0, 3.0);

    if (checked) {
        drawCheckMark(painter, rect.adjusted(1, 1, -1, -1),
                      enabled ? token(theme::OnAccent) : token(theme::TextDisabled));
    } else if (partial) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(enabled ? token(theme::OnAccent) : token(theme::TextDisabled));
        QRectF dash = box.adjusted(box.width() * 0.24, box.height() * 0.45,
                                   -box.width() * 0.24, -box.height() * 0.45);
        dash.setHeight(2.0);
        painter->drawRoundedRect(dash, 1.0, 1.0);
    }
    painter->restore();
}

void AppleStyle::drawRadio(QPainter* painter, const QRect& rect, bool checked, bool enabled)
{
    painter->save();
    painter->setRenderHint(QPainter::Antialiasing, true);

    const QRectF outer = QRectF(rect).adjusted(0.75, 0.75, -0.75, -0.75);
    const QColor accent = enabled ? token(theme::AccentFill) : token(theme::BgFieldDisabled);

    if (checked) {
        painter->setPen(Qt::NoPen);
        painter->setBrush(accent);
        painter->drawEllipse(outer);
        painter->setBrush(enabled ? token(theme::OnAccent) : token(theme::TextDisabled));
        const qreal d = outer.width() * 0.38;
        painter->drawEllipse(outer.center(), d / 2.0, d / 2.0);
    } else {
        painter->setPen(QPen(enabled ? token(theme::BorderInput) : token(theme::BorderHairline),
                             1.0));
        painter->setBrush(enabled ? token(theme::BgField) : token(theme::BgFieldDisabled));
        painter->drawEllipse(outer);
    }
    painter->restore();
}

void AppleStyle::drawPrimitive(PrimitiveElement element, const QStyleOption* option,
                               QPainter* painter, const QWidget* widget) const
{
    const bool enabled = option ? (option->state & State_Enabled) : true;
    const QColor arrowColor = token(enabled ? theme::TextSecondary : theme::TextTertiary);

    switch (element) {
    case PE_IndicatorArrowDown:
    case PE_IndicatorArrowUp:
    case PE_IndicatorArrowLeft:
    case PE_IndicatorArrowRight: {
        const Qt::ArrowType dir = (element == PE_IndicatorArrowDown)  ? Qt::DownArrow
                                  : (element == PE_IndicatorArrowUp)  ? Qt::UpArrow
                                  : (element == PE_IndicatorArrowLeft) ? Qt::LeftArrow
                                                                       : Qt::RightArrow;
        drawChevron(painter, option->rect, dir, arrowColor, 1.5);
        return;
    }
    case PE_IndicatorSpinUp:
    case PE_IndicatorSpinDown:
        drawChevron(painter, option->rect,
                    element == PE_IndicatorSpinUp ? Qt::UpArrow : Qt::DownArrow, arrowColor, 1.4);
        return;

    case PE_IndicatorCheckBox:
        drawCheckBox(painter, option->rect, option->state & State_On,
                     option->state & State_NoChange, enabled);
        return;

    case PE_IndicatorItemViewItemCheck:
        drawCheckBox(painter, option->rect, option->state & State_On, false, enabled);
        return;

    case PE_IndicatorMenuCheckMark:
        drawCheckMark(painter, option->rect,
                      enabled ? token(theme::TextSecondary) : token(theme::TextDisabled));
        return;

    case PE_IndicatorRadioButton:
        drawRadio(painter, option->rect, option->state & State_On, enabled);
        return;

    case PE_FrameFocusRect: {
        if (!(option->state & State_HasFocus))
            return;
        painter->save();
        painter->setRenderHint(QPainter::Antialiasing, true);
        painter->setPen(QPen(token(theme::Accent), 2.0));
        painter->setBrush(Qt::NoBrush);
        painter->drawRoundedRect(QRectF(option->rect).adjusted(1.0, 1.0, -1.0, -1.0), 6.0,
                                 6.0);
        painter->restore();
        return;
    }

    default:
        break;
    }

    QProxyStyle::drawPrimitive(element, option, painter, widget);
}

int AppleStyle::pixelMetric(PixelMetric metric, const QStyleOption* option,
                            const QWidget* widget) const
{
    switch (metric) {
    case PM_IndicatorWidth:
    case PM_IndicatorHeight:
    case PM_ExclusiveIndicatorWidth:
    case PM_ExclusiveIndicatorHeight:
        return 16;
    case PM_CheckBoxLabelSpacing:
        return 8;
    case PM_RadioButtonLabelSpacing:
        return 8;
    case PM_SmallIconSize:
        return 16;
    case PM_ScrollBarExtent:
        return 10;
    default:
        break;
    }
    return QProxyStyle::pixelMetric(metric, option, widget);
}

QSize AppleStyle::sizeFromContents(ContentsType type, const QStyleOption* option,
                                   const QSize& size, const QWidget* widget) const
{
    QSize s = QProxyStyle::sizeFromContents(type, option, size, widget);
    if (type == CT_CheckBox || type == CT_RadioButton)
        s.setHeight(qMax(s.height(), 20));
    return s;
}

} // namespace scc
