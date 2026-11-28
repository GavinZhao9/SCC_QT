#pragma once

#include <QIcon>
#include <QPixmap>

class QPainter;

namespace scc {
namespace appicon {

// 自绘应用图标：#0a84ff 圆角方块 + 双向箭头（串口收发）。
// 不依赖任何图片资源，任意尺寸都清晰。
QPixmap pixmap(int size, qreal dpr = 1.0);
QIcon icon();

} // namespace appicon
} // namespace scc
