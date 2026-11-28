#pragma once

#include <QString>

namespace scc {
namespace assets {

// Qt 的 QSS 里 ::down-arrow / ::up-arrow 必须有 image，否则不绘制。
// 这里在运行时用 QPainter 生成箭头 PNG 写到临时目录，再把路径注入样式表：
// 既不往仓库里塞二进制图片，也不依赖 Qt SVG 模块。
// dark 为 true 时用深色主题的灰阶，文件名带主题后缀，避免切主题后串用旧图。
QString chevronDown(bool dark);
QString chevronUp(bool dark);
QString chevronRight(bool dark);
QString chevronDownDim(bool dark); // 禁用态

} // namespace assets
} // namespace scc
