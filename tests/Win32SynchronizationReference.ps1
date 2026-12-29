param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Synchronization reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32SynchronizationOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32SynchronizationOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Synchronization native caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or ($rows -match 'sync-error\|')) {
    $rows | Write-Host
    throw "Synchronization native caller failed with exit code $LASTEXITCODE."
}
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 synchronization objects'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
