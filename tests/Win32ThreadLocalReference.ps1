param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Thread-local reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32ThreadLocalOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32ThreadLocalOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Thread-local native caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or $rows.Count -lt 20) { throw 'Thread-local native caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 thread-local storage'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
