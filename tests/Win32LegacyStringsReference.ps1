param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Legacy string reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32LegacyStringsOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32LegacyStringsOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Legacy string native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Legacy string UTF-8 manifest embedding failed.' }
$stdout = Join-Path $env:RUNNER_TEMP 'Win32LegacyStrings.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32LegacyStrings.stderr'
$process = Start-Process -FilePath $executable -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(60000)) { $process.Kill(); $process.WaitForExit(); throw 'Legacy string caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -ne 5824) { throw "Legacy string caller failed, exit=$($process.ExitCode), rows=$($rows.Count)." }
$raw = [IO.File]::ReadAllBytes($stdout)
$packed = [IO.MemoryStream]::new()
$gzip = [IO.Compression.GZipStream]::new($packed, [IO.Compression.CompressionLevel]::Optimal, $true)
$gzip.Write($raw, 0, $raw.Length)
$gzip.Dispose()
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 legacy string operations'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeSourceSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    rawSha256 = (Get-FileHash -LiteralPath $stdout -Algorithm SHA256).Hash.ToLowerInvariant()
    caseCount = $rows.Count
    casesGzipBase64 = [Convert]::ToBase64String($packed.ToArray())
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
