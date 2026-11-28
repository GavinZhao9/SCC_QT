# NSCC_QT — NSCC-串口监视工具（Qt 6 重构版）

本仓库基于 [tyrhpx/SCC](https://github.com/tyrhpx/SCC.git) 进行 Qt 6 重构。

当前工程仓库：[GavinZhao9/SCC_QT](https://github.com/GavinZhao9/SCC_QT.git)

- 当前版本：`V1.1.0`
- 作者：Gavin Zhao
- 邮箱：JUNEFT99@163.com

## 技术栈

| 项 | 选择 |
|---|---|
| UI | Qt 6.8.3 Widgets（C++20） |
| 编译器 | MSVC 19.44（v143，x64） |
| 构建 | CMake 3.31 + Ninja |
| 串口 I/O | Win32 重叠 I/O（自管读线程） |
| 配置 | QSettings NativeFormat → `HKCU\Software\WzmWorld\SCC`（沿用旧版，配置可直接继承） |
| 发布 | 便携目录 + zip，或自解压单文件 EXE（约 27 MB） |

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

**布局：苹果风顶部图标栏 + 紧凑串口设置 + 内容卡片**（无红绿灯按钮）：

| 区 | 高度 | 内容 |
|---|---|---|
| 标题栏（自绘、无边框） | 44px | 图标 + `NSCC-串口监视工具` + 右侧作者/邮箱 + Windows 三键 ─ □ ✕ |
| 菜单栏 | 28px | 文件 / 编辑 / 视图 / 工具 / 添加校验 / 窗口 / 帮助 |
| 顶部操作栏 | 44px | 纯图标按钮（开始/停止·暂停·清除·过滤│发送·循环·触发│A↓·A↑ … 保存最右），悬停 tooltip |
| 紧凑连接栏 | 36px | 单行 COM / 波特率 / 校验 / 数据位 / 停止位 / RTO；控件按文本实测宽度 |
| 监视日志卡片 | 伸缩 | `↑ 发送 · ↓ 接收` 图例、收发计数、四色语义日志 |
| 发报窗卡片 | 可调 | 行号编辑器 + 右侧模式/发送间隔/高级设置/校验和 + 折叠/关闭 |
| 状态栏 | 26px | 状态灯 + 就绪/已连接 + 大写/数字/滚动 指示格 |

**主题：深色 / 浅色 / 跟随系统**（视图菜单切换，运行时生效，不需重启）

**界面大小：视图 → 界面大小**，可选 90% / 100% / 110% / 120%。字体、图标、行高、
间距和控件尺寸同步缩放，运行时生效并持久化到 `Settings/UiScale`。

- `ThemeManager` 单例持有 38 个设计 token × 2 套主题；QSS 与 QPalette 都由该表生成，
  不手写重复样式。
- 跟随系统走 `QStyleHints::colorSchemeChanged`（Windows 下由 `WM_SETTINGCHANGE`
  的 `ImmersiveColorSet` 触发），并做 0ms 防抖合并系统连发。
- 运行时切换只做：重设 palette → 重设 QSS → 重绘矢量箭头 → 日志按 tag 给历史行
  重新上色，**不重建窗口**，串口连接、滚动位置、输入内容都保留。
- 持久化键：`HKCU\Software\WzmWorld\SCC\Settings\Theme` = `auto|light|dark`。
- **浅色主题为冷调苹果灰**：窗口 `#e9ebef`、卡片 `#f3f4f6`、日志 `#f1f2f5`、
  输入框 `#f8f9fb`，不使用大面积纯白；正文和日志颜色对比度 ≥4.5:1。
- **图标高清**：20px 光学网格、约 1.6px 圆头细描边；`QIconEngine` 按 devicePixelRatio
  精确绘制，不在 16px/18px/20px 之间缩放。
- **收发方向**：发送 ↑、接收 ↓；日志卡片标题有彩色图例。
- **发报窗行号**：左侧行号栏按行数自适应宽度（36–60px），当前行使用强调色。
- **串口开关**：顶部使用开始三角 / 红色停止方块；“保存”使用软盘图标并固定在操作栏最右。
- **循环默认**：高级发送设置默认“单行循环 · 当前行”；多行循环会跳过空行继续，单行当前行为空时明确提示停止。
- **发报快捷控制**：发报窗右侧可直接切换单行/多行、修改发送间隔、打开高级设置或添加校验和。
- **完全折叠**：发报窗折叠后只保留标题条高度，展开时恢复用户拖动后的高度。
- **发送草稿恢复**：关闭程序时保存发报窗内容，下次启动自动恢复；草稿保存在当前用户的
  AppData 目录，并与不同 `--profile` 隔离。

**串口列表自动检测**

- 启动时只列出**实际存在**的串口（读 `HKLM\HARDWARE\DEVICEMAP\SERIALCOMM`，
  不打开端口，因此不会像原版那样翻转 DTR/RTS 复位设备）。
- 配置里保存的串口若当前未检测到，仍保留在下拉里但**置灰 + tooltip 说明**，
  避免配置被悄悄改掉。
- 插入设备后：切回窗口自动重新探测，或按 **F7**（工具 → 刷新串口列表）。
- 一个都没检测到时显示「无可用串口」并禁用下拉。

**其他视觉细节**

- 无边框窗体：拖动由系统 `startSystemMove` 处理，四边 6px 热区通过 `WM_NCHITTEST`
  做原生缩放，双击标题栏切换最大化。
- 所有控件由 `AppleStyle`（`QProxyStyle`）矢量绘制箭头/勾选框/单选框/焦点环，
  零图片资源；下拉箭头也由矢量绘制，不再经过 PNG 缩放。
- 对比度按 WCAG 2.1 核算：正文与日志四色在两套主题下均 ≥4.5:1，主按钮白字 4.6:1。

## 构建与打包

> **注意**：改动 `theme::ColorId` 枚举（`Theme.h`）会改变 `ThemeManager` 的类布局，
> 增量构建时旧 obj 不会重编，会出现启动即崩（0xC0000005 in Qt6Gui）。
> 改完枚举请删掉 `build/` 做一次全量构建。

```powershell
.\build.ps1                 # Release 构建 + 核心自测 + GUI 冒烟测试
.\build.ps1 -Config Debug   # Debug 构建
.\build.ps1 -NoGui          # 只编核心库与自测

.\pack.ps1                  # 生成 out\NSCC-1.1.0-win64\ 和 .zip 便携包
.\pack-single.ps1           # 生成 out\NSCC-串口监视工具.exe（单文件分发）
```

> Windows PowerShell 5.1 可能禁止运行脚本，必要时先执行
> `Set-ExecutionPolicy -Scope Process Bypass`。

产物：

- `build\bin\NSCC.exe` — 主程序
- `build\bin\scc_selftest.exe` — 控制台自测
- `out\NSCC-1.1.0-win64\` + `.zip` — 便携包（解压即用，无需安装 Qt）
- `out\NSCC-串口监视工具.exe` — 单个自解压分发包，包含主程序、Qt、插件和 VC++ 运行库

单文件版首次启动会解包到 `%LOCALAPPDATA%\NSCC\Runtime\<版本标识>`，之后直接复用。
发给其他人时只需要发送 `NSCC-串口监视工具.exe`；程序仍从该 exe 启动，不会在桌面留下旁路文件。

## AI 控制与 MCP

NSCC 可以作为本机 MCP stdio 服务，让支持 MCP 的 AI 客户端枚举串口、收发数据、
执行请求/应答测试，以及控制发报窗和循环发送。

1. 启动 NSCC。
2. 点击顶部“AI 控制”图标，状态栏出现“AI 可控”。
3. 在 MCP 客户端中加入 [mcp.json.example](mcp.json.example)，将 `command`
   改为实际 EXE 路径。
4. MCP 客户端以同一 EXE 加 `--mcp` 参数启动桥接进程，无需第二个程序。

```json
{
  "mcpServers": {
    "nscc-serial": {
      "command": "D:\\path\\NSCC-串口监视工具.exe",
      "args": ["--mcp"]
    }
  }
}
```

MCP 工具包括：

- `nscc_get_state`：连接、循环、计数与日志状态
- `serial_list_ports`、`serial_open`、`serial_close`
- `serial_write`、`serial_read`、`serial_expect`、`serial_transaction`
- `send_pane_get_text`、`send_pane_set_text`、`send_pane_send_line`
- `cycle_start`、`cycle_stop`、`log_clear`

数据支持 `hex`、`utf8` 和 `base64`。`serial_read` 使用递增游标；
`serial_transaction` 可在一次调用中完成发送和响应匹配。

安全边界：

- 控制默认关闭，必须由用户在 GUI 中按会话授权。
- 只使用当前 Windows 用户可访问的命名管道，不监听 TCP 端口。
- 授权令牌在关闭 AI 控制或退出 NSCC 时删除。
- MCP 客户端启动时若 GUI 未运行，会打开 GUI 并等待用户授权。
- 服务端同时支持 MCP `2026-07-28` 和 `2025-11-25` 协议。

## 自测与压测

```powershell
.\build\bin\scc_selftest.exe        # 控制台输出
.\build\bin\scc_uitest.exe          # GUI 主题热切换冒烟测试（不打开串口）
.\build\bin\NSCC.exe --selftest     # 结果写到 %TEMP%\scc_selftest.log
.\build\bin\NSCC.exe --ui-smoke     # 打开当前串口、发一帧、切主题/语言/界面比例并验证折叠后退出
.\build\bin\NSCC.exe --bench        # 吞吐压测
.\build\bin\NSCC.exe --mcp          # MCP stdio 模式，通常由 AI 客户端启动
```

`build.ps1` 会自动运行核心自测、GUI 主题冒烟测试与 MCP 协议冒烟测试；`--ui-smoke`
会短暂占用当前选中的真实串口，仅用于手工稳定性验证，不建议在串口被其他程序占用时运行。

当前实测（本机，Release x64）：

| 项目 | 结果 |
|---|---|
| 核心自测 | 106 项全部通过 |
| 十六进制格式化+解析 4096 字节 | 0.130 ms/次，约 30 MB/s |
| CRC16/MODBUS 4096 字节 | 约 93 MB/s |
| 空闲内存 | 约 96 MB |
| 便携包 | 约 25 MB 目录 / 约 12 MB zip |
| 单文件 EXE | 约 26.8 MB |

## 功能

1. 多串口同时监视与收发，串口参数可配置（波特率/校验/数据位/停止位/RTO）
2. 日志显示：时间戳、端口号、↑发/↓收 方向、HEX / ASCII 切换、暂停、清空、只读
3. 发报窗：多行报文逐行发送，Ctrl+Alt 快捷键（大小写、HEX 转换、格式诊断）
4. 定时循环发送（单行/多行区间，右侧可直接改间隔和模式）、触发发送、端口转发
5. 字节过滤（第 N 字节 == 值）与"只监视当前串口"
6. 定时自动保存（可配置目录与间隔，可选保存后清屏）
7. 六种校验和：MODBUS CRC16、CRC16/ANSI、CRC16/CCITT、CRC8/CCITT、累加和、双字节累加和；发报窗右侧可直接调用
8. 打开/保存监视报文、打印、窗口置顶与半屏布局

## 相对原版的关键改进

| 项目 | 原版 1.x | 本版 NSCC |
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

- 已在 COM3 的真实设备上完成打开、发送、接收、游标读取和请求/应答匹配验收；其他串口设备的驱动差异仍建议在使用现场复核。
- 旧 `.pcf` 是 RTF，本版只做尽力文本提取，格式控制会丢失。
- ASCII 显示模式下不可打印字节统一显示为 `.`（原版会原样输出并可能截断在 0x00）。
- 空闲内存约 96 MB，高于原 MFC 版的约 25 MB；这是 Qt 运行时 + 有界日志缓冲的代价。

## 目录

```
src/core/       无界面依赖：串口、校验和、十六进制、参数映射、配置、自测
src/automation/ MCP、命名管道、AI 会话授权与串口测试工具
src/ui/         主窗口、日志视图、发报窗、对话框、深色主题
selftest/   控制台自测入口
build/      构建产物与工具链脚本（git 忽略）
out/        便携包输出（git 忽略）
```

## 许可

- 本工程代码：沿用原工程约定
- Qt 6：LGPLv3，动态链接分发；发布包中应附 Qt 许可文本与源码获取方式
