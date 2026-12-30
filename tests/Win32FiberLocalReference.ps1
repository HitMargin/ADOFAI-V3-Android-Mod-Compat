param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Fiber-local reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32FiberLocalOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32FiberLocalOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Fiber-local native caller compilation failed.' }
function Invoke-FlsCase([string]$Name, [string]$Argument) {
    $stdout = Join-Path $env:RUNNER_TEMP ("Win32FiberLocal-$Name.stdout")
    $stderr = Join-Path $env:RUNNER_TEMP ("Win32FiberLocal-$Name.stderr")
    $start = @{FilePath=$executable; PassThru=$true; NoNewWindow=$true; RedirectStandardOutput=$stdout; RedirectStandardError=$stderr}
    if ($Argument) { $start.ArgumentList = $Argument }
    $process = Start-Process @start
    $timedOut = -not $process.WaitForExit(5000)
    if ($timedOut) { $process.Kill(); $process.WaitForExit() }
    [ordered]@{ name=$Name; timedOut=$timedOut; exitCode=$process.ExitCode; standardError=@(Get-Content -LiteralPath $stderr); cases=@(Get-Content -LiteralPath $stdout) }
}
$core = Invoke-FlsCase 'core' ''
if ($core.timedOut -or $core.exitCode -ne 0 -or $core.cases.Count -lt 20) { throw 'Fiber-local core caller failed.' }
$isolated = @(foreach ($case in @('self-free', 'allocate-free', 'other-free', 'self-exit', 'allocate-exit', 'other-exit', 'create-exit', 'cross-free', 'overwrite-exit', 'fill-exit', 'rearm-cross-free', 'gap-exit', 'replace-exit', 'reuse-order', 'reuse-capacity', 'gap-full-exit', 'reuse-cursor', 'reuse-single-capacity', 'capacity-kind-0', 'capacity-kind-1', 'capacity-kind-2', 'capacity-kind-3', 'reuse-buckets', 'tail-gap-exit')) { Invoke-FlsCase $case $case })
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 fiber-local storage'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $core.cases
    isolated = $isolated
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
