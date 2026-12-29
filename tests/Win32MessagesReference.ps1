param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Message reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32MessagesOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32MessagesOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link user32.lib
if ($LASTEXITCODE -ne 0) { throw 'Message caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or ($rows -match '-error\|')) { throw 'Windows message caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows user32 message queue and keyboard translation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
