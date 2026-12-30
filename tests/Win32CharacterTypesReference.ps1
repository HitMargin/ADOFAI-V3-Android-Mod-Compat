param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Character type reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32CharacterTypesOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32CharacterTypesOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link user32.lib
if ($LASTEXITCODE -ne 0) { throw 'Character type native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Character type UTF-8 manifest embedding failed.' }
$binary = Join-Path $env:RUNNER_TEMP 'Win32CharacterTypes.bin'
$stdout = Join-Path $env:RUNNER_TEMP 'Win32CharacterTypes.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32CharacterTypes.stderr'
$process = Start-Process -FilePath $executable -ArgumentList @($binary) -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(30000)) { $process.Kill(); $process.WaitForExit(); throw 'Character type caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -lt 1000) { throw "Character type native caller failed, exit=$($process.ExitCode), rows=$($rows.Count)." }
$bytes = [IO.File]::ReadAllBytes($binary)
if ($bytes.Length -ne 1445892) { throw "Unexpected character type table size $($bytes.Length)." }
$packed = [IO.MemoryStream]::new()
$gzip = [IO.Compression.GZipStream]::new($packed, [IO.Compression.CompressionLevel]::Optimal, $true)
$gzip.Write($bytes, 0, $bytes.Length)
$gzip.Dispose()
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 character types and user32 character predicates'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    tableSha256 = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash.ToLowerInvariant()
    characterTypesGzipBase64 = [Convert]::ToBase64String($packed.ToArray())
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
$packed.Dispose()
