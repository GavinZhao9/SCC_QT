#pragma once

#include <QProxyStyle>

namespace scc {

// 苹果风格的控件绘制底座。
//
// 为什么需要它：QSS 无法在不引入图片资源的情况下画出下拉箭头与勾选标记
// （Qt 的 ::down-arrow 必须配 image，否则不绘制）。这里用 QProxyStyle
// 直接画矢量图形，既没有资源依赖，也不会在高 DPI 下发虚。
class AppleStyle : public QProxyStyle
{
    Q_OBJECT

public:
    AppleStyle();

    void drawPrimitive(PrimitiveElement element, const QStyleOption* option, QPainter* painter,
                       const QWidget* widget = nullptr) const override;
    int pixelMetric(PixelMetric metric, const QStyleOption* option = nullptr,
                    const QWidget* widget = nullptr) const override;
    QSize sizeFromContents(ContentsType type, const QStyleOption* option, const QSize& size,
                           const QWidget* widget = nullptr) const override;

private:
    static void drawChevron(QPainter* painter, const QRect& rect, Qt::ArrowType direction,
                            const QColor& color, qreal width);
    static void drawCheckBox(QPainter* painter, const QRect& rect, bool checked, bool partial,
                             bool enabled);
    static void drawRadio(QPainter* painter, const QRect& rect, bool checked, bool enabled);
    static void drawCheckMark(QPainter* painter, const QRect& rect, const QColor& color);
};

} // namespace scc
