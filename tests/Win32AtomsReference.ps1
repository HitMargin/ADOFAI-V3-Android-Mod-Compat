param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Atom reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32AtomsOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32AtomsOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link user32.lib
if ($LASTEXITCODE -ne 0) { throw 'Atom native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Atom UTF-8 manifest embedding failed.' }
$stdout = Join-Path $env:RUNNER_TEMP 'Win32Atoms.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32Atoms.stderr'
$process = Start-Process -FilePath $executable -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(10000)) { $process.Kill(); $process.WaitForExit(); throw 'Atom caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -lt 200) { throw "Atom native caller failed, exit=$($process.ExitCode), rows=$($rows.Count)." }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 local and global atoms'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
