param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Desktop reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32DesktopOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32DesktopOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link user32.lib gdi32.lib
if ($LASTEXITCODE -ne 0) { throw 'Windows desktop caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or ($rows -match '^bitmap-error')) { throw 'Windows desktop caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows user32 and gdi32 system implementations'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
