#pragma once

#include <QIcon>
#include <QPixmap>

class QColor;

namespace scc {
namespace toolicons {

// 操作栏图标全部用 QPainter 矢量绘制（20px 网格，2px 圆头描边）。
// QIconEngine 按实际 devicePixelRatio 渲染，避免位图缩放发虚。
enum Id {
    Save = 0,
    Pane,
    Play,
    StopSquare,
    Pause,
    Clear,
    Filter,
    SendLine,
    Loop,
    Trigger,
    AscRecv,
    AscSend,
    Refresh,
    Automation,
    Collapse,
    Expand,
    ClosePane,
    AdvancePlaceholder
};

enum Style { Outline, Filled };

QPixmap pixmap(Id id, int size, const QColor& color, bool enabled = true,
               Style style = Outline, qreal dpr = 1.0);
QIcon icon(Id id, const QColor& color, bool enabled = true, Style style = Outline);

} // namespace toolicons
} // namespace scc
