# NSCC Serial Port Monitor

[简体中文](README.md) | **English**

Real-time multi-port serial monitoring with local AI control for serial I/O, frame matching, and automated testing through MCP.

- Current version: `V1.1.0`
- Author: Gavin Zhao
- Email: JUNEFT99@163.com

## Control NSCC with AI through MCP

NSCC includes a built-in MCP stdio server. An AI client can use the same EXE to control NSCC's serial ports and visible
interface without installing a separate controller or modifying device firmware.

### 1. Enable AI control

1. Start `NSCC-串口监视工具.exe`.
2. Click the AI control icon in the top toolbar, or select **Tools → Allow AI control (this session)**.
3. Wait until **AI enabled** appears in the status bar.

Authorization is valid only for the current process session. It is revoked automatically when AI control is disabled
or NSCC exits.

If an MCP client starts before NSCC, the client launches the NSCC window and waits for the user to authorize access.

### 2. Configure the MCP client

Add the following configuration to an MCP-compatible client and replace `command` with the actual EXE path:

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

The repository also includes an editable [mcp.json.example](mcp.json.example).

### 3. Ask AI to perform a serial test

Once configured, describe the test in natural language. For example:

> List the available serial ports, open COM3 at 115200 baud with 8N1 settings, send
> `01 03 00 00 00 01 84 0A`, and wait for a response matching `01 03 02`.

The AI will normally call:

1. `serial_list_ports` to find available ports.
2. `serial_open` to open the port and configure its parameters.
3. `serial_transaction` to send the request and wait for the expected response.
4. `nscc_get_state` to inspect connections, counters, cycling, and log state.

### MCP tools

| Tool | Purpose |
|---|---|
| `nscc_get_state` | Read the selected port, TX/RX counters, cycle state, and log |
| `serial_list_ports` | List existing serial ports and their open state |
| `serial_open`, `serial_close` | Open or close a port; optional settings override baud rate, parity, data bits, and related parameters |
| `serial_write` | Send HEX, UTF-8, or Base64 data |
| `serial_read` | Read TX/RX buffers from an increasing cursor and optionally wait for new data |
| `serial_expect` | Wait for data using contains, exact, or regular-expression matching |
| `serial_transaction` | Perform send-request and wait-for-response in one call |
| `send_pane_get_text`, `send_pane_set_text` | Read or replace the visible send pane |
| `send_pane_send_line` | Send the current send-pane line using NSCC's active format |
| `cycle_start`, `cycle_stop` | Start or stop single-line or multi-line cycle transmission |
| `log_clear` | Clear the monitor log |

Payloads support `hex`, `utf8`, and `base64` encodings. The server supports both MCP `2026-07-28` and
`2025-11-25` protocol versions.

### Security boundaries

- AI control is disabled by default and requires explicit authorization in the GUI.
- The MCP bridge and GUI communicate only through a named pipe accessible to the current Windows user.
- NSCC does not listen on a TCP port or expose the control interface to the local network.
- The authorization token is deleted when AI control is disabled or NSCC exits.

## Main features

| Feature | Description |
|---|---|
| Multi-port monitoring | Open and monitor multiple serial ports with timestamps, port names, and TX/RX counters |
| Port settings | Configure baud rate, parity, data bits, stop bits, and receive timeout |
| Frame display | Switch between HEX and ASCII; TX uses ↑ and RX uses ↓; supports pause, filtering, clearing, and read-only mode |
| Send pane | Multi-line frame editor, line numbers, current-line transmission, and automatic draft recovery |
| Cycle transmission | Single-line and multi-line range cycling with an adjustable interval |
| Trigger transmission | Delay-send a target send-pane line after receiving a specified frame |
| Port forwarding | Forward received data between two serial ports |
| Checksums | MODBUS CRC16, CRC16/ANSI, CRC16/CCITT, CRC8/CCITT, additive sum, and two-byte additive sum |
| Logs | Save, open, print, schedule automatic saves, and optionally clear after saving |
| Appearance | Dark, light, and system themes with 90%–120% UI scaling |
| Window layout | Always-on-top, centered, and half-screen layouts; icon-only toolbar with hover tooltips |

### Ports and devices

- Serial ports are enumerated read-only from the Windows registry, avoiding exploratory opens that can toggle DTR/RTS.
- After connecting a device, switch back to the window to refresh automatically or press `F7`.
- Saved ports that are currently unavailable remain visible in a disabled state instead of being silently removed.

### Send pane

- The left gutter shows adaptive line numbers and highlights the current line.
- Single-line/multi-line mode and the send interval are available directly on the right.
- Checksum actions on the right append a checksum to the current frame.
- The pane collapses completely to its title bar, and the draft is saved when NSCC exits.
- `Ctrl+Alt` shortcuts provide case conversion, HEX conversion, and format diagnostics.

### Interface

- Apple-inspired frameless window and top icon rail, without macOS traffic-light controls.
- Cool gray light theme avoids large, glaring white surfaces.
- Icons are rendered for the active DPI and device pixel ratio to reduce blur and inconsistent stroke weights.
- The send-pane height and main-window size can be adjusted, and layout state is persisted.

## Release package

Normal distribution requires only one file:

```text
out\NSCC-串口监视工具.exe
```

The EXE includes NSCC, Qt, plugins, and the VC++ runtime. On first launch it extracts to
`%LOCALAPPDATA%\NSCC\Runtime\<version-id>` and reuses that runtime on later launches.

The GitHub release uses the ASCII asset name `NSCC-Serial-Port-Monitor.exe`; it contains the same executable.

## Development and build

### Technology stack

| Item | Choice |
|---|---|
| UI | Qt 6.8.3 Widgets (C++20) |
| Compiler | MSVC 19.44 (v143, x64) |
| Build | CMake 3.31 + Ninja |
| Serial I/O | Win32 overlapped I/O with dedicated read/write threads |
| MCP transport | stdio + Windows user-scoped named pipe |
| Configuration | QSettings NativeFormat → `HKCU\Software\WzmWorld\SCC` |
| Distribution | Portable directory, ZIP, or self-extracting single EXE |

The serial layer does not use `QSerialPort` because NSCC preserves the original `ReadIntervalTimeout` (RTO) behavior
and DTR/CTS, RTS/DSR, and DTR/DSR flow-control modes.

### Environment setup

1. Install the MSVC build tools as Administrator:

   ```powershell
   .\build\install-msvc.ps1
   ```

2. Install Qt 6:

   ```powershell
   uv tool install aqtinstall
   aqt install-qt windows desktop 6.8.3 win64_msvc2022_64 -O D:\Qt --archives qtbase
   ```

The default Qt path is `D:\Qt\6.8.3\msvc2022_64`. Override it with the build script's `-QtDir` parameter when needed.

### Build commands

```powershell
.\build.ps1                 # Release build, core tests, UI smoke test, and MCP smoke test
.\build.ps1 -Config Debug   # Debug build
.\build.ps1 -NoGui          # Build only the core library and self-tests

.\pack.ps1                  # Create the portable directory and ZIP
.\pack-single.ps1           # Create the single-file EXE
```

> After changing the `theme::ColorId` enum, delete `build/` and perform a full rebuild to avoid object files using the
> previous class layout.

### Tests

```powershell
.\build\bin\scc_selftest.exe
.\build\bin\NSCC.exe --selftest
.\build\bin\NSCC.exe --ui-smoke
.\build\bin\NSCC.exe --bench
.\build\bin\NSCC.exe --mcp
.\tools\test-mcp.ps1 -Exe .\out\NSCC-串口监视工具.exe
```

Current automated results: core self-tests `106/106`, the GUI smoke test passes, and both supported MCP protocol
versions pass with 14 tools. Open, send, receive, cursor reads, and request/response matching were validated on a real
device connected to COM3.

## Known limitations

- Driver differences on other serial devices should still be verified in the target environment.
- Legacy `.pcf` files use RTF; NSCC performs best-effort text extraction and loses formatting controls.
- In ASCII mode, non-printable bytes are displayed as `.`.
- The Qt runtime and bounded log buffer result in approximately 96 MB of idle memory, higher than the MFC version.

## Repository layout

```text
src/core/        Serial I/O, checksums, hexadecimal handling, parameter mapping, settings, and tests
src/automation/  MCP, named pipe, session authorization, and serial test tools
src/ui/          Main window, log view, send pane, and theme system
selftest/        Standalone self-test entry point
build/           Build outputs and toolchain scripts (git-ignored)
out/             Portable and single-file packages (git-ignored)
```

## License

- Project code: follows the original project's licensing terms.
- Qt 6: LGPLv3, distributed through dynamic linking. Release packages should include the Qt license text and source
  acquisition information.

## Upstream origin

This project is a Qt 6 reconstruction of the serial-monitor functionality in
[tyrhpx/SCC](https://github.com/tyrhpx/SCC.git). The interface, serial threading model, and frame-processing pipeline
were redesigned, and local MCP AI control plus automated serial testing were added.

Current repository: [GavinZhao9/SCC_QT](https://github.com/GavinZhao9/SCC_QT.git)
