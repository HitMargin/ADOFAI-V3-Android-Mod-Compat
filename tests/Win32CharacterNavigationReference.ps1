param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Character navigation reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32CharacterNavigationOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32CharacterNavigationOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link user32.lib
if ($LASTEXITCODE -ne 0) { throw 'Character navigation native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Character navigation UTF-8 manifest embedding failed.' }
$stdout = Join-Path $env:RUNNER_TEMP 'Win32CharacterNavigation.stdout'
$stderr = Join-Path $env:RUNNER_TEMP 'Win32CharacterNavigation.stderr'
$process = Start-Process -FilePath $executable -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
if (-not $process.WaitForExit(60000)) { $process.Kill(); $process.WaitForExit(); throw 'Character navigation caller timed out.' }
$rows = @(Get-Content -LiteralPath $stdout)
if ($process.ExitCode -ne 0 -or $rows.Count -lt 40000) { throw "Character navigation caller failed, exit=$($process.ExitCode), rows=$($rows.Count)." }
$states = @()
foreach ($code in @(0, 3, 932, 1252, 50220, 50221, 50222, 50225, 50227, 50229, 52936, 54936, 65001, 65535)) {
    $captured = @(& $executable --state $code)
    if ($LASTEXITCODE -ne 0 -or $captured.Count -ne 6) { throw "Character navigation state caller failed for $code." }
    $states += ,$captured
}
$tablePath = Join-Path $env:RUNNER_TEMP 'Win32CharacterNavigation.bin'
& $executable --tables $tablePath
if ($LASTEXITCODE -ne 0) { throw 'Complete Windows UTF-16 navigation table capture failed.' }
$raw = [IO.File]::ReadAllBytes($tablePath)
$packed = [IO.MemoryStream]::new()
$gzip = [IO.Compression.GZipStream]::new($packed, [IO.Compression.CompressionLevel]::Optimal, $true)
$gzip.Write($raw, 0, $raw.Length)
$gzip.Dispose()
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows user32 character pointer navigation'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeSourceSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    tableSha256 = (Get-FileHash -LiteralPath $tablePath -Algorithm SHA256).Hash.ToLowerInvariant()
    navigationGzipBase64 = [Convert]::ToBase64String($packed.ToArray())
    stateCases = $states
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
