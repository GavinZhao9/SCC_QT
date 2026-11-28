#pragma once

class QApplication;
class QWidget;

namespace scc {
namespace windowchrome {

// 让窗口的标题栏也变成深色（DWM），并在 Win11 上启用圆角。
// 主窗口是无边框自绘的，但对话框仍使用系统标题栏，
// 不处理就会出现"深色内容 + 白色标题栏"的割裂感。
void apply(QWidget* window);

// 安装一个应用级事件过滤器：任何顶层窗口 show 时自动套用上面的处理。
// 由 main() 在创建窗口前调用一次。
void installGlobalDarkChrome(QApplication& app);

} // namespace windowchrome
} // namespace scc
