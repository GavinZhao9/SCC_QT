# SCC_QT — 串口通讯工具（Qt 6 重构版）

本仓库是原 MFC 版 `SCC`（位于 `D:\prog\SCC\SCC`）的 Qt 6 重构实现。
旧工程保持原样、不做修改，作为参照与回退版本。

## 技术栈

| 项 | 选择 |
|---|---|
| UI | Qt 6.8.3 Widgets（C++20） |
| 编译器 | MSVC 19.44（v143，x64） |
| 构建 | CMake 3.31 + Ninja |
| 串口 I/O | Win32 重叠 I/O（自管读线程） |
| 配置 | QSettings NativeFormat → `HKCU\Software\WzmWorld\SCC` |
| 发布 | 便携目录 + zip（`windeployqt`，约 25 MB） |

> 串口层没有使用 `QSerialPort`：它无法设置 `ReadIntervalTimeout`（原版的 RTO 特性），
> 也不支持 DTR/CTS、RTS/DSR、DTR/DSR 三种流控，会丢功能。因此改用自管重叠 I/O，
> 行为与原版 1:1 对齐。

## 一次性环境准备

1. **MSVC 编译工具链**（需管理员，会弹一次 UAC）：

   ```powershell
   # 以管理员身份运行
   .\build\install-msvc.ps1
   ```

   等价于安装 VS 2022 Build Tools 的 C++ 工作负载 + Windows SDK + CMake + Ninja。

2. **Qt 6**（免管理员）：

   ```powershell
   uv tool install aqtinstall
   aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O D:\Qt --archives qtbase
   ```

   默认路径 `D:\Qt\6.8.3\msvc2022_64`；如装在别处，用 `-QtDir` 指定。

## 界面设计

参照苹果桌面应用的观感（设计依据来自 `ui-ux-pro-max` 检索到的
**Developer Tool / IDE → Dark Mode + Minimalism & Swiss Style + Blue focus**）：

- **无边框窗体**：自绘 40px 标题栏（应用图标 + 标题 + 实时串口状态副标题），
  拖动由系统 `startSystemMove` 处理，双击标题栏切换最大化，
  四边 6px 热区通过 `WM_NCHITTEST` 交给系统做原生缩放。
- **窗口按钮按 Windows 语义**：右侧三个按钮（最小化 ─、最大化 □/还原、关闭 ✕），
  不使用 macOS 红黄绿灯。关闭按钮 hover 变红 `#e81123`。
- **分层配色**（苹果深色）：窗口 `#161618` → 栏/标题栏 `#1c1c1e` →
  面板 `#1b1b1e` → 控件 `#2a2a2d`，分隔用 1px `#2e2e31` 细线而不是描边。
- **强调色**：`#0a84ff`（焦点环/选中/图标），主按钮填充用 `#0a6cd6`
  （白字对比 4.6:1，满足 AA）。
- **自绘控件**：`AppleStyle`（`QProxyStyle`）用矢量画下拉箭头、勾选框、
  单选框、焦点环，不依赖任何图片资源，HiDPI 不发虚。
  下拉箭头所需的 `::down-arrow` 图像在运行时生成到
  `%TEMP%\scc_qt_ui\` 再注入样式表。
- **对话框**：仍用系统标题栏，但通过 DWM 统一刷成深色 + Win11 圆角，避免
  "深色内容 + 白色标题栏"。
- **状态栏**：状态圆点（未打开灰 / 已连接绿 / 已暂停黄）+ 收发字节计数
  + 光标位置 + 大写/数字/滚动锁指示（与原版一致）。
- **日志四色**：时间 `#8e8e93`、端口 `#ffd60a`、收 `#64b5ff`、发 `#ffb86b`。

功能与原版保持一致：文件（打开/保存/另存为/自动保存/最近打开/打印/退出）、
编辑、视图、工具、添加校验、窗口、帮助七个菜单，以及发报窗的
「行 / 字节」显示与隐藏按钮。

## 构建与打包

```powershell
.\build.ps1                 # Release 构建 + 自动跑核心自测
.\build.ps1 -Config Debug   # Debug 构建
.\build.ps1 -NoGui          # 只编核心库与自测

.\pack.ps1                  # 生成 out\SCC-2.0.0-win64\ 和 .zip 便携包
```

> Windows PowerShell 5.1 可能禁止运行脚本，必要时先执行
> `Set-ExecutionPolicy -Scope Process Bypass`。

产物：

- `build\bin\SCC.exe` — 主程序
- `build\bin\scc_selftest.exe` — 控制台自测
- `out\SCC-2.0.0-win64\` + `.zip` — 便携包（解压即用，无需安装 Qt）

## 自测与压测

```powershell
.\build\bin\scc_selftest.exe        # 控制台输出
.\build\bin\SCC.exe --selftest      # 结果写到 %TEMP%\scc_selftest.log
.\build\bin\SCC.exe --bench         # 吞吐压测
```

当前实测（本机，Release x64）：

| 项目 | 结果 |
|---|---|
| 核心自测 | 94 项全部通过 |
| 十六进制格式化+解析 4096 字节 | 0.130 ms/次，约 30 MB/s |
| CRC16/MODBUS 4096 字节 | 约 93 MB/s |
| 空闲内存 | 约 96 MB |
| 便携包 | 25.1 MB 目录 / 10.9 MB zip |

## 功能

1. 多串口同时监视与收发，串口参数可配置（波特率/校验/数据位/停止位/流控/RTO）
2. 日志显示：时间戳、端口号、↑收/↓发 方向、HEX / ASCII 切换、暂停、清空、只读
3. 发报窗：多行报文逐行发送，Ctrl+Alt 快捷键（大小写、HEX 转换、格式诊断）
4. 定时循环发送（单行/多行区间）、触发发送、端口转发
5. 字节过滤（第 N 字节 == 值）与"只监视当前串口"
6. 定时自动保存（可配置目录与间隔，可选保存后清屏）
7. 六种校验和：MODBUS CRC16、CRC16/ANSI、CRC16/CCITT、CRC8/CCITT、累加和、双字节累加和
8. 打开/保存监视报文、打印、窗口置顶与半屏布局

## 相对原版的关键改进

| 项目 | 原版 1.x | 本版 2.0 |
|---|---|---|
| 接收线程 → 界面 | `PostMessage` 传裸指针，缓冲区被复用 | 队列聚合 + 批量刷新，无跨线程指针 |
| 关串口 | 自旋等待、界面可能卡死 | `SetEvent` + `CancelIoEx` + 限时等待 |
| 日志缓冲 | 撞上限整屏清空 | 满 20000 行自动淘汰最旧行 |
| 十六进制解析 | `%02X` 写入 `BYTE` 造成 3 字节栈越界 | 带容量契约，4096 字节边界有测试覆盖 |
| 报文保存格式 | RTF（`.pcf`） | UTF-8 纯文本；旧 RTF 可导入（有损） |
| 字符集 | MBCS / GBK 源文件 | UTF-8 源码 / QString，不受系统区域设置影响 |
| 串口枚举 | `CreateFile` 逐个试探（会翻转 DTR/RTS） | 只读注册表 `SERIALCOMM`，不打扰设备 |
| 平台 | Win32 only | x64 |

## 已知限制

- **未在真实串口硬件上验证**：核心逻辑有自测覆盖，但收发链路需插设备或装 com0com 虚拟串口对做一次自环验收。
- 旧 `.pcf` 是 RTF，本版只做尽力文本提取，格式控制会丢失。
- ASCII 显示模式下不可打印字节统一显示为 `.`（原版会原样输出并可能截断在 0x00）。
- 空闲内存约 96 MB，高于原 MFC 版的约 25 MB；这是 Qt 运行时 + 有界日志缓冲的代价。

## 目录

```
src/core/   无界面依赖：串口、校验和、十六进制、参数映射、配置、自测
src/ui/     主窗口、日志视图、发报窗、对话框、深色主题
selftest/   控制台自测入口
build/      构建产物与工具链脚本（git 忽略）
out/        便携包输出（git 忽略）
```

## 许可

- 本工程代码：沿用原工程约定
- Qt 6：LGPLv3，动态链接分发；发布包中应附 Qt 许可文本与源码获取方式
