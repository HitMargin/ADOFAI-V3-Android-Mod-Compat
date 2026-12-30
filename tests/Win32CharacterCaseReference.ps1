param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Character case reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32CharacterCaseOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32CharacterCaseOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link user32.lib
if ($LASTEXITCODE -ne 0) { throw 'Character case native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Character case UTF-8 manifest embedding failed.' }
$binary = Join-Path $env:RUNNER_TEMP 'Win32CharacterCase.bin'
$stdout = Join-Path $env:RUNNER_TEMP 'Win32CharacterCase.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32CharacterCase.stderr'
$process = Start-Process -FilePath $executable -ArgumentList @($binary) -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(60000)) { $process.Kill(); $process.WaitForExit(); throw 'Character case caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -lt 400) { throw "Character case native caller failed, exit=$($process.ExitCode), rows=$($rows.Count)." }
$coldRows = @()
foreach ($api in 0..3) {
    foreach ($value in @(0, 97, 233, 0xd800, 0xd801, 0xdbff, 0xdc00, 0xffff)) {
        $coldRows += & $executable --single $api $value
        if ($LASTEXITCODE -ne 0) { throw 'Character case cold caller failed.' }
    }
}
$stateRows = @()
foreach ($api in 0..7) {
    foreach ($pair in 0..1) {
        $stateRows += & $executable --state $api $pair
        if ($LASTEXITCODE -ne 0) { throw 'Character case initialization caller failed.' }
    }
}
$bytes = [IO.File]::ReadAllBytes($binary)
if ($bytes.Length -lt 3407916) { throw "Unexpected character case table size $($bytes.Length)." }
$packed = [IO.MemoryStream]::new()
$gzip = [IO.Compression.GZipStream]::new($packed, [IO.Compression.CompressionLevel]::Optimal, $true)
$gzip.Write($bytes, 0, $bytes.Length)
$gzip.Dispose()
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows user32 character case conversion'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    tableSha256 = (Get-FileHash -LiteralPath $binary -Algorithm SHA256).Hash.ToLowerInvariant()
    characterCaseGzipBase64 = [Convert]::ToBase64String($packed.ToArray())
    coldCases = $coldRows
    initializationCases = $stateRows
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
$packed.Dispose()
