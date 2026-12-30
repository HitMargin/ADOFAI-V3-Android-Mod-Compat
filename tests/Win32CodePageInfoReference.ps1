param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Code-page information reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32CodePageInfoOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32CodePageInfoOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Code-page information native caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Code-page information UTF-8 manifest embedding failed.' }
$rawOutput = $Output + '.raw.txt'
[IO.File]::WriteAllText($rawOutput, '')
$rows = @(& $executable | ForEach-Object {
    Add-Content -LiteralPath $rawOutput -Value $_ -Encoding utf8
    if ($_.StartsWith('# ')) { Write-Host $_ }
    else { $_ }
})
if ($LASTEXITCODE -ne 0 -or $rows.Count -lt 60) { throw "Code-page information native caller failed, rows=$($rows.Count)." }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 code-page information'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
