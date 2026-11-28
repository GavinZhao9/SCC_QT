# SCC_QT — 串口通讯工具（Qt 6 重构版）

本仓库是原 MFC 版 `SCC`（位于 `D:\prog\SCC\SCC`）的 Qt 6 重构实现。
旧工程保持原样、不做修改，作为参照与回退版本。

## 目标

- 多串口同时监视与收发，替代原 MFC 版全部功能
- 高频数据下界面不卡顿（批量刷新 + 有界日志）
- 现代界面：深色主题、等宽日志、HiDPI
- 配置与旧版共用同一注册表路径，老用户配置零迁移

## 技术栈

| 项 | 选择 |
|---|---|
| UI | Qt 6 Widgets（C++20） |
| 编译器 | MSVC v143 x64 |
| 构建 | CMake + Ninja |
| 串口 I/O | Win32 重叠 I/O（保留原版全部串口特性：RTO、6 种流控、任意波特率） |
| 配置 | QSettings NativeFormat → `HKCU\Software\WzmWorld\SCC` |

> 串口层没有用 `QSerialPort`：它无法设置 `ReadIntervalTimeout`（原版的 RTO 特性）
> 和 DTR/DSR 系流控，会丢功能。改用自管重叠 I/O，行为与原版一致。

## 构建

前置：Visual Studio 2022 Build Tools（C++ 工作负载）+ Qt 6（`win64_msvc2022_64`，需含 `qtserialport`）。

```powershell
.\build.ps1              # 默认 Release
.\build.ps1 -Config Debug
```

产物：

- `build\bin\SCC.exe` + 依赖 DLL（由 `windeployqt` 部署）
- `out\SCC-<version>-win64.zip` 便携包（解压即用）

## 自测

```powershell
.\build\bin\SCC.exe --selftest    # 无界面，跑核心逻辑断言
.\build\bin\SCC.exe --bench       # 合成数据吞吐压测
```

## 与原版的行为差异

| 项目 | 原版 | 本版 |
|---|---|---|
| 日志缓冲区 | 撞上限整屏清空 | 达到 20000 行后自动淘汰最旧行 |
| 报文保存格式 | RTF（`.pcf`） | UTF-8 纯文本 + 标记；可尽力导入旧 RTF |
| 字符集 | MBCS/GBK | UTF-8 / QString(UTF-16)，界面无乱码 |
| ASCII 显示 | 原始字节（遇 0x00 截断） | 不可打印字节显示为 `.` |
| 平台 | Win32 | x64 |

## 目录

```
src/core/   无界面依赖：串口、校验和、十六进制、参数映射、配置
src/ui/     主窗口、日志视图、发报窗、各对话框
resources/  QSS 主题与图标
selftest/   无界面自测与压测入口
```

## 许可

- 本工程代码：沿用原工程约定（作者保留）
- Qt 6：LGPLv3，动态链接分发；发行包内附 Qt 许可文本与源码获取方式
