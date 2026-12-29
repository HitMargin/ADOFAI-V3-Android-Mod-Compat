param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Fiber-local reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32FiberLocalOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32FiberLocalOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Fiber-local native caller compilation failed.' }
$stdout = Join-Path $env:RUNNER_TEMP 'Win32FiberLocal.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32FiberLocal.stderr'
$process = Start-Process -FilePath $executable -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
$timedOut = -not $process.WaitForExit(45000)
if ($timedOut) { $process.Kill(); $process.WaitForExit() }
$rows = @(Get-Content -LiteralPath $stdout)
if ($rows.Count -lt 20) { throw 'Fiber-local native caller produced insufficient data.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 fiber-local storage'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    timedOut = $timedOut
    exitCode = $process.ExitCode
    standardError = @(Get-Content -LiteralPath $stderr)
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
