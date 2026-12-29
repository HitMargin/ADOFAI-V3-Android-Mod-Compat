param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'The COM reference requires the Windows system APIs.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32ComOriginal.exe'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 (Join-Path $PSScriptRoot 'Win32ComOriginal.cpp') "/Fe:$executable" /link ole32.lib uuid.lib
if ($LASTEXITCODE -ne 0) { throw 'COM native reference caller compilation failed.' }
# Native process startup leaves COM initialization entirely under the fixture.
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0) { throw 'COM native reference caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows ole32 system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'Win32ComOriginal.cpp') -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
