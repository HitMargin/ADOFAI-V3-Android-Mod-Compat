param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Fiber conversion reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32FibersOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32FibersOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Fiber conversion native caller compilation failed.' }
$stdout = Join-Path $env:RUNNER_TEMP 'Win32Fibers.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32Fibers.stderr'
$process = Start-Process -FilePath $executable -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(10000)) { $process.Kill(); $process.WaitForExit(); throw 'Fiber conversion caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -lt 50) { throw 'Fiber conversion native caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 primary fiber conversion'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
