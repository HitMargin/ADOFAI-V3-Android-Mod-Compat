param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Instruction-cache reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32InstructionCacheOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32InstructionCacheOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Instruction-cache native caller compilation failed.' }
$stdout = Join-Path $env:RUNNER_TEMP 'Win32InstructionCache.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32InstructionCache.stderr'
$process = Start-Process -FilePath $executable -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(10000)) { $process.Kill(); $process.WaitForExit(); throw 'Instruction-cache caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -ne 10) { throw "Instruction-cache caller failed, exit=$($process.ExitCode), rows=$($rows.Count). stderr=$((Get-Content -LiteralPath $stderr -Raw))" }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 FlushInstructionCache'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
