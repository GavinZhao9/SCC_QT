param(
    [string]$Exe = ''
)

$ErrorActionPreference = 'Stop'
$root = Split-Path -Parent $PSScriptRoot
if (-not $Exe) {
    $Exe = Join-Path $root 'build\bin\NSCC.exe'
}
if (-not (Test-Path $Exe)) {
    throw "NSCC executable not found: $Exe"
}

$psi = New-Object System.Diagnostics.ProcessStartInfo
$psi.FileName = $Exe
$psi.Arguments = '--mcp'
$psi.WorkingDirectory = Split-Path -Parent $Exe
$psi.UseShellExecute = $false
$psi.RedirectStandardInput = $true
$psi.RedirectStandardOutput = $true
$psi.RedirectStandardError = $true

$process = [System.Diagnostics.Process]::Start($psi)
$stdoutTask = $process.StandardOutput.ReadToEndAsync()
$stderrTask = $process.StandardError.ReadToEndAsync()
$process.StandardInput.WriteLine(
    '{"jsonrpc":"2.0","id":1,"method":"server/discover","params":{},"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28"}}')
$process.StandardInput.WriteLine(
    '{"jsonrpc":"2.0","id":2,"method":"tools/list","params":{},"_meta":{"io.modelcontextprotocol/protocolVersion":"2026-07-28"}}')
$process.StandardInput.Close()

if (-not $process.WaitForExit(10000)) {
    $process.Kill($true)
    throw 'MCP smoke test timed out'
}
if (-not $stdoutTask.Wait(3000)) {
    throw 'MCP stdout did not close'
}
$stdout = $stdoutTask.Result
$stderr = $stderrTask.Result
if ($process.ExitCode -ne 0) {
    throw "MCP process failed ($($process.ExitCode)): $stderr"
}

$messages = @($stdout -split "`r?`n" | Where-Object { $_.Trim() } | ForEach-Object {
    $_ | ConvertFrom-Json
})
if ($messages.Count -ne 2) {
    throw "Unexpected MCP response count: $($messages.Count)"
}
$discover = $messages | Where-Object { $_.id -eq 1 }
$toolList = $messages | Where-Object { $_.id -eq 2 }
if (-not $discover.result.protocolVersions -or -not $toolList.result.tools) {
    throw 'MCP discover/tools response is incomplete'
}
$required = @(
    'nscc_get_state',
    'serial_list_ports',
    'serial_open',
    'serial_close',
    'serial_write',
    'serial_read',
    'serial_expect',
    'serial_transaction',
    'send_pane_set_text',
    'cycle_start',
    'cycle_stop'
)
$names = @($toolList.result.tools | ForEach-Object { $_.name })
foreach ($name in $required) {
    if ($names -notcontains $name) {
        throw "MCP tool missing: $name"
    }
}

Write-Host "[+] MCP smoke OK: $($names.Count) tools"
