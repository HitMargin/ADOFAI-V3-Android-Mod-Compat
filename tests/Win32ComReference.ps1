param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'The COM reference requires the Windows system APIs.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32ComOriginal.exe'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 (Join-Path $PSScriptRoot 'Win32ComOriginal.cpp') "/Fe:$executable" /link ole32.lib uuid.lib
if ($LASTEXITCODE -ne 0) { throw 'COM native reference caller compilation failed.' }
# Native process startup leaves COM initialization entirely under the fixture.
$rows = @(& $executable)
if ($LASTEXITCODE -ne 0 -or ($rows -match '-error\|')) { throw 'COM native reference caller failed.' }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows ole32 system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'Win32ComOriginal.cpp') -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8

$threadExecutable = Join-Path $env:RUNNER_TEMP 'Win32ComThreadsOriginal.exe'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 (Join-Path $PSScriptRoot 'Win32ComThreadsOriginal.cpp') "/Fe:$threadExecutable" /link ole32.lib uuid.lib
if ($LASTEXITCODE -ne 0) { throw 'COM native thread caller compilation failed.' }
$threadRows = @(& $threadExecutable)
if ($LASTEXITCODE -ne 0) { $threadRows | Write-Host; throw "COM native thread caller failed with exit code $LASTEXITCODE." }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows ole32 system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'Win32ComThreadsOriginal.cpp') -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $threadRows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path (Split-Path -Parent $Output) 'win32-com-threads-reference.json') -Encoding utf8

$multiExecutable = Join-Path $env:RUNNER_TEMP 'Win32ComMultiOriginal.exe'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 (Join-Path $PSScriptRoot 'Win32ComMultiOriginal.cpp') "/Fe:$multiExecutable" /link ole32.lib uuid.lib
if ($LASTEXITCODE -ne 0) { throw 'COM native multiple-interface caller compilation failed.' }
$multiRows = @(& $multiExecutable)
$multiRows | Write-Host
if ($LASTEXITCODE -ne 0) { $multiRows | Write-Host; throw "COM native multiple-interface caller failed with exit code $LASTEXITCODE." }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows ole32 system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'Win32ComMultiOriginal.cpp') -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $multiRows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path (Split-Path -Parent $Output) 'win32-com-multi-reference.json') -Encoding utf8

$registryExecutable = Join-Path $env:RUNNER_TEMP 'Win32ComRegistryOriginal.exe'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 (Join-Path $PSScriptRoot 'Win32ComRegistryOriginal.cpp') "/Fe:$registryExecutable" /link ole32.lib uuid.lib advapi32.lib
if ($LASTEXITCODE -ne 0) { throw 'COM registry native caller compilation failed.' }
$registryRows = @(& $registryExecutable)
$registryRows | Write-Host
if ($LASTEXITCODE -ne 0) { throw "COM registry native caller failed with exit code $LASTEXITCODE." }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows ole32 system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'Win32ComRegistryOriginal.cpp') -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $registryRows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path (Split-Path -Parent $Output) 'win32-com-registry-reference.json') -Encoding utf8

$classesExecutable = Join-Path $env:RUNNER_TEMP 'Win32ClassesOriginal.exe'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 (Join-Path $PSScriptRoot 'Win32ClassesOriginal.cpp') "/Fe:$classesExecutable" /link advapi32.lib
if ($LASTEXITCODE -ne 0) { throw 'Classes registry native caller compilation failed.' }
$classesRows = @(& $classesExecutable)
$classesRows | Write-Host
if ($LASTEXITCODE -ne 0) { throw "Classes registry native caller failed with exit code $LASTEXITCODE." }
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows advapi32 system implementation'
    sourceCommit = $env:GITHUB_SHA
    nativeCallerSha256 = (Get-FileHash -LiteralPath (Join-Path $PSScriptRoot 'Win32ClassesOriginal.cpp') -Algorithm SHA256).Hash.ToLowerInvariant()
    cases = $classesRows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath (Join-Path (Split-Path -Parent $Output) 'win32-classes-reference.json') -Encoding utf8
