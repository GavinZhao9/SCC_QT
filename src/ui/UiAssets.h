#pragma once

#include <QString>

namespace scc {
namespace assets {

// Qt 的 QSS 里 ::down-arrow / ::up-arrow 必须有 image，否则不绘制。
// 这里在运行时用 QPainter 生成箭头 PNG 写到临时目录，再把路径注入样式表：
// 既不往仓库里塞二进制图片，也不依赖 Qt SVG 模块。
// 返回的路径已经转成 QSS url() 可用的正斜杠形式。
QString chevronDown();
QString chevronUp();
QString chevronRight();
QString chevronDownDim(); // 禁用态

} // namespace assets
} // namespace scc
