param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Native-thread reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32NativeThreadsOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32NativeThreadsOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link ole32.lib user32.lib ws2_32.lib uuid.lib
if ($LASTEXITCODE -ne 0) { throw 'Native-thread Windows caller compilation failed.' }
$standardOutput = Join-Path $env:RUNNER_TEMP 'Win32NativeThreadsOriginal.stdout.txt'
$standardError = Join-Path $env:RUNNER_TEMP 'Win32NativeThreadsOriginal.stderr.txt'
$process = Start-Process -FilePath $executable -NoNewWindow -PassThru -RedirectStandardOutput $standardOutput -RedirectStandardError $standardError
if (-not $process.WaitForExit(120000)) {
    $process.Kill()
    $process.WaitForExit()
    Get-Content -LiteralPath $standardOutput | Write-Host
    Get-Content -LiteralPath $standardError | Write-Host
    throw 'Native-thread Windows caller exceeded 120 seconds.'
}
$process.WaitForExit()
$rows = @(Get-Content -LiteralPath $standardOutput)
if ($process.ExitCode -ne 0 -or $rows.Count -lt 60) {
    $rows | Write-Host
    Get-Content -LiteralPath $standardError | Write-Host
    throw 'Native-thread Windows caller failed.'
}
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows native-thread COM, USER32 and Winsock'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
