param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Ordinal string reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32OrdinalStringsOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32OrdinalStringsOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Ordinal string native caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or $rows.Count -ne 280) {
    throw "Ordinal string caller failed, exit=$LASTEXITCODE, rows=$($rows.Count)."
}
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows CompareStringOrdinal and FindStringOrdinal'
    sourceCommit = $env:GITHUB_SHA
    nativeSourceSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 4 | Set-Content -LiteralPath $Output -Encoding utf8
