#pragma once

#include <QIcon>
#include <QPixmap>

class QColor;

namespace scc {
namespace toolicons {

// 工具栏①的图标全部用 QPainter 矢量绘制（16px 网格），
// 好处是不占仓库体积、随主题换色、HiDPI 下清晰。
enum Id {
    Save = 0,
    Pane,
    Play,
    Pause,
    Clear,
    Filter,
    SendLine,
    Loop,
    Trigger,
    AscRecv,
    AscSend,
    Refresh,
    Collapse,
    Expand,
    ClosePane,
    AdvancePlaceholder
};

QPixmap pixmap(Id id, int size, const QColor& color, bool enabled = true);
QIcon icon(Id id, const QColor& color, bool enabled = true);

} // namespace toolicons
} // namespace scc
