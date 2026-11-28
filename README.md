# NSCC-串口监视工具

[English](README.en.md) | **简体中文**

支持多串口实时监控，并允许本机 AI 通过 MCP 直接完成串口收发、报文匹配和自动化测试。

- 当前版本：`V1.1.0`
- 作者：Gavin Zhao
- 邮箱：JUNEFT99@163.com

## 用 AI 通过 MCP 控制

NSCC 内置 MCP stdio 服务。AI 客户端可以通过同一份 EXE 调用 NSCC 的串口和界面能力，
不需要额外安装控制端或修改固件。

### 1. 开启 AI 控制

1. 启动 `NSCC-串口监视工具.exe`。
2. 点击顶部工具栏的 AI 控制图标，或打开“工具 → 允许 AI 控制（本会话）”。
3. 状态栏出现“AI 可控”即表示授权成功。

授权只对当前运行会话有效。关闭 AI 控制或退出 NSCC 后，授权会自动撤销。

如果 MCP 客户端先于 NSCC 启动，客户端会自动打开 NSCC 窗口，并等待用户完成授权。

### 2. 配置 MCP 客户端

在支持 MCP 的客户端中加入以下配置，并将 `command` 改为实际 EXE 路径：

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

仓库也提供了可直接修改的 [mcp.json.example](mcp.json.example)。

### 3. 让 AI 执行串口测试

完成配置后，可以直接用自然语言提出测试任务，例如：

> 列出当前串口，打开 COM3（115200、8N1），发送
> `01 03 00 00 00 01 84 0A`，并等待匹配 `01 03 02` 的响应。

AI 通常会依次调用：

1. `serial_list_ports`：确认可用串口。
2. `serial_open`：打开端口并设置参数。
3. `serial_transaction`：发送请求并等待预期响应。
4. `nscc_get_state`：检查连接、计数、循环发送和日志状态。

### MCP 工具

| 工具 | 用途 |
|---|---|
| `nscc_get_state` | 读取当前串口、收发计数、循环状态和日志 |
| `serial_list_ports` | 列出真实存在的串口及打开状态 |
| `serial_open`、`serial_close` | 打开或关闭串口，可覆盖波特率、校验、数据位等参数 |
| `serial_write` | 发送 HEX、UTF-8 或 Base64 数据 |
| `serial_read` | 按递增游标读取接收/发送缓存，可等待新数据 |
| `serial_expect` | 等待包含、完全匹配或正则匹配的数据 |
| `serial_transaction` | 一次完成“发送请求 → 等待匹配响应” |
| `send_pane_get_text`、`send_pane_set_text` | 读取或修改可见发报窗内容 |
| `send_pane_send_line` | 按 NSCC 当前发送格式发送发报窗当前行 |
| `cycle_start`、`cycle_stop` | 启动或停止单行/多行循环发送 |
| `log_clear` | 清空监视窗日志 |

数据编码支持 `hex`、`utf8` 和 `base64`。服务端同时兼容 MCP
`2026-07-28` 与 `2025-11-25` 协议。

### 安全边界

- AI 控制默认关闭，必须由用户在图形界面中明确授权。
- MCP 桥接进程与 GUI 只通过当前 Windows 用户可访问的命名管道通信。
- 不监听 TCP 端口，不向局域网暴露控制接口。
- 授权令牌在关闭 AI 控制或退出 NSCC 时删除。

## 基本功能

| 功能 | 说明 |
|---|---|
| 多串口监控 | 同时打开和监控多个串口，显示时间、端口、发送与接收计数 |
| 串口参数 | 波特率、校验位、数据位、停止位和接收间隔超时可配置 |
| 报文显示 | HEX / ASCII 切换，发送 ↑、接收 ↓，支持暂停、过滤、清空和只读模式 |
| 发报窗 | 多行报文编辑、行号显示、当前行发送、发送草稿自动恢复 |
| 循环发送 | 支持单行循环和多行区间循环，可直接调整发送间隔 |
| 触发发送 | 收到指定报文后延迟发送发报窗中的目标行 |
| 串口转发 | 在两个串口之间转发收到的数据 |
| 校验和 | 支持 MODBUS CRC16、CRC16/ANSI、CRC16/CCITT、CRC8/CCITT、累加和和双字节累加和 |
| 日志处理 | 保存、打开、打印、定时自动保存，并支持保存后自动清屏 |
| 界面设置 | 深色、浅色、跟随系统，90%–120% 界面缩放 |
| 窗口布局 | 置顶、居中、半屏布局，顶部纯图标工具栏，悬停显示功能提示 |

### 串口和设备

- 串口列表通过 Windows 注册表只读枚举，不会通过试探打开端口而意外翻转 DTR/RTS。
- 插入设备后可切回窗口自动刷新，或按 `F7` 手动刷新。
- 已保存但当前不存在的串口仍会保留并置灰，避免配置被静默覆盖。

### 发报窗

- 左侧显示自适应行号，当前行使用强调色。
- 右侧可直接修改单行/多行模式、发送间隔，或打开高级发送设置。
- 校验和入口位于发报窗右侧，可直接向当前报文追加校验。
- 发报窗可以完整折叠为标题行，关闭程序时会保存输入草稿。
- `Ctrl+Alt` 快捷键提供大小写转换、HEX 转换和格式诊断。

### 界面

- 苹果风无边框窗口和顶部图标栏，不使用红绿灯窗口按钮。
- 浅色主题采用冷调苹果灰，避免大面积纯白造成刺眼。
- 图标按高 DPI 精确绘制并与设备像素比对齐，减少模糊和粗细不一致。
- 发报窗高度和主窗口尺寸可调，布局状态会持久化。

## 发布版

日常分发只需要一个文件：

```text
out\NSCC-串口监视工具.exe
```

该 EXE 已包含 NSCC、Qt、插件和 VC++ 运行库。首次启动会解包到
`%LOCALAPPDATA%\NSCC\Runtime\<版本标识>`，后续直接复用同一份运行环境。

## 开发与构建

### 技术栈

| 项 | 选择 |
|---|---|
| UI | Qt 6.8.3 Widgets（C++20） |
| 编译器 | MSVC 19.44（v143，x64） |
| 构建 | CMake 3.31 + Ninja |
| 串口 I/O | Win32 重叠 I/O + 自管读写线程 |
| MCP 通信 | stdio + Windows 用户级命名管道 |
| 配置 | QSettings NativeFormat → `HKCU\Software\WzmWorld\SCC` |
| 发布 | 便携目录、ZIP 或自解压单文件 EXE |

串口层没有使用 `QSerialPort`，因为需要保留原版的 `ReadIntervalTimeout`（RTO）
以及 DTR/CTS、RTS/DSR、DTR/DSR 等流控能力。

### 环境准备

1. 以管理员身份安装 MSVC 编译工具链：

   ```powershell
   .\build\install-msvc.ps1
   ```

2. 安装 Qt 6：

   ```powershell
   uv tool install aqtinstall
   aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O D:\Qt --archives qtbase
   ```

默认 Qt 路径为 `D:\Qt\6.8.3\msvc2022_64`，可通过构建脚本的 `-QtDir` 参数覆盖。

### 构建命令

```powershell
.\build.ps1                 # Release 构建、核心自测、界面与 MCP 冒烟测试
.\build.ps1 -Config Debug   # Debug 构建
.\build.ps1 -NoGui          # 只构建核心库与自测

.\pack.ps1                  # 生成便携目录和 ZIP
.\pack-single.ps1           # 生成单文件 EXE
```

> 修改 `theme::ColorId` 枚举后应删除 `build/` 并执行一次全量构建，避免旧目标文件
> 与新类布局不匹配。

### 测试

```powershell
.\build\bin\scc_selftest.exe
.\build\bin\NSCC.exe --selftest
.\build\bin\NSCC.exe --ui-smoke
.\build\bin\NSCC.exe --bench
.\build\bin\NSCC.exe --mcp
.\tools\test-mcp.ps1 -Exe .\out\NSCC-串口监视工具.exe
```

当前自动化结果：核心自测 `106/106`、GUI 冒烟测试通过、MCP 新版与旧版协议
均通过并正确返回 14 个工具。已在 COM3 真实设备上完成打开、发送、接收、
游标读取和请求/应答匹配验收。

## 已知限制

- 其他串口设备的驱动差异仍建议在使用现场复核。
- 旧 `.pcf` 是 RTF 格式，本版只做尽力文本提取，格式控制会丢失。
- ASCII 显示模式下，不可打印字节统一显示为 `.`。
- Qt 运行时和有界日志缓冲使空闲内存约 96 MB，高于原 MFC 版本。

## 目录

```text
src/core/        串口、校验和、十六进制、参数映射、配置和自测
src/automation/  MCP、命名管道、会话授权和串口测试工具
src/ui/          主窗口、日志视图、发报窗和主题系统
selftest/        独立自测入口
build/           构建产物和工具链脚本（git 忽略）
out/             便携包与单文件 EXE（git 忽略）
```

## 许可

- 本工程代码：沿用原工程约定。
- Qt 6：LGPLv3，动态链接分发；发布包应附 Qt 许可文本与源码获取方式。

## 重构来源

本项目基于 [tyrhpx/SCC](https://github.com/tyrhpx/SCC.git) 的串口监视功能进行
Qt 6 重构，并在此基础上重新设计界面、串口线程模型和报文处理流程，新增本地
MCP AI 控制与自动化串口测试能力。

当前工程仓库：[GavinZhao9/SCC_QT](https://github.com/GavinZhao9/SCC_QT.git)
