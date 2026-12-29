param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'The COM reference requires the Windows system APIs.' }
$compiler = Join-Path $env:WINDIR 'Microsoft.NET/Framework64/v4.0.30319/csc.exe'
$executable = Join-Path $env:RUNNER_TEMP 'Win32ComOriginal.exe'
& $compiler /nologo /target:exe "/out:$executable" (Join-Path $PSScriptRoot 'Win32ComOriginal.cs')
if ($LASTEXITCODE -ne 0) { throw 'COM native reference caller compilation failed.' }
# Use a separate process so PowerShell COM initialization does not affect COM state.
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0) { throw 'COM native reference caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows ole32 system implementation'
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
