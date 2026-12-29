param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'IP Helper reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32IpHelperOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32IpHelperOriginal.cpp'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable" /link iphlpapi.lib
if ($LASTEXITCODE -ne 0) { throw 'IP Helper caller compilation failed.' }
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or ($rows -match '^fill-error')) { throw 'IP Helper caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows iphlpapi system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
