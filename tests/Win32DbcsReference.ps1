param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'DBCS reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32DbcsOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32DbcsOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
$tables = Join-Path $env:RUNNER_TEMP 'Win32Dbcs.tables'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'DBCS native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'DBCS UTF-8 manifest embedding failed.' }
$rows = @(& $executable $tables)
if ($LASTEXITCODE -ne 0 -or $rows.Count -lt 1000) { throw "DBCS native caller failed, rows=$($rows.Count)." }
$stream = [System.IO.MemoryStream]::new()
$gzip = [System.IO.Compression.GZipStream]::new($stream, [System.IO.Compression.CompressionLevel]::Optimal, $true)
$raw = [System.IO.File]::ReadAllBytes($tables)
$gzip.Write($raw, 0, $raw.Length)
$gzip.Dispose()
$compressed = [Convert]::ToBase64String($stream.ToArray())
$stream.Dispose()
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 double-byte character conversion'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    tableSha256 = (Get-FileHash -LiteralPath $tables -Algorithm SHA256).Hash.ToLowerInvariant()
    tablesGzipBase64 = $compressed
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
