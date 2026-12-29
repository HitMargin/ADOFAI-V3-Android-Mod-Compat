param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Native-thread reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32NativeThreadsOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32NativeThreadsOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link ole32.lib user32.lib ws2_32.lib uuid.lib
if ($LASTEXITCODE -ne 0) { throw 'Native-thread Windows caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or $rows.Count -lt 60) { throw 'Native-thread Windows caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows native-thread COM, USER32 and Winsock'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
