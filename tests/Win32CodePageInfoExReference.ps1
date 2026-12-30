param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'Extended code-page information reference requires a Windows host.' }
$executable = Join-Path $env:RUNNER_TEMP 'Win32CodePageInfoExOriginal.exe'
$source = Join-Path $PSScriptRoot 'Win32CodePageInfoExOriginal.cpp'
$manifest = Join-Path $PSScriptRoot 'Win32Atoms.manifest'
& cl.exe /nologo /W4 /WX /EHsc /std:c++14 $source "/Fe:$executable"
if ($LASTEXITCODE -ne 0) { throw 'Extended code-page information caller compilation failed.' }
& mt.exe -nologo -manifest $manifest "-outputresource:$executable;#1"
if ($LASTEXITCODE -ne 0) { throw 'Extended code-page information manifest embedding failed.' }
$pages = @(& $executable --enumerate)
if ($LASTEXITCODE -ne 0 -or $pages.Count -lt 20) { throw 'Extended code-page enumeration failed.' }
$rows = [Collections.Generic.List[string]]::new()
$unresolved = [Collections.Generic.List[object]]::new()
foreach ($page in $pages) {
    $stdout = Join-Path $env:RUNNER_TEMP "code-page-ex-$page.stdout.txt"
    $stderr = Join-Path $env:RUNNER_TEMP "code-page-ex-$page.stderr.txt"
    $process = Start-Process -FilePath $executable -ArgumentList @('--page', $page) -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $finished = $process.WaitForExit(5000)
    if (-not $finished) { $process.Kill(); $process.WaitForExit() }
    $lines = @(Get-Content -LiteralPath $stdout)
    $values = @($lines | Where-Object { -not $_.StartsWith('# ') })
    if (-not $finished -or $process.ExitCode -ne 0) {
        $unresolved.Add([ordered]@{ codePage = [uint32]$page; timedOut = (-not $finished); exitCode = $process.ExitCode; progress = $lines; errors = @(Get-Content -LiteralPath $stderr) })
        Write-Host "# unresolved extended-information $page timedOut=$(-not $finished) exitCode=$($process.ExitCode)"
    }
    else {
        if ($values.Count -ne 7) { throw "Incomplete extended code-page query: $page" }
        foreach ($value in $values) { $rows.Add($value) }
    }
}
$sequencePages = @($pages | Where-Object {
    $page = [uint32]$_
    @($unresolved | Where-Object { $_.codePage -eq $page }).Count -eq 0
})
$sequence = @(& $executable --sequence @sequencePages)
if ($LASTEXITCODE -ne 0) { throw 'Extended code-page query sequence failed.' }
$initializationPages = @(50220, 50221, 50222, 50225, 50227, 50229, 52936, 54936, 57002)
$initialization = [Collections.Generic.List[object]]::new()
foreach ($first in $initializationPages) {
    $order = @($first) + @($initializationPages | Where-Object { $_ -ne $first })
    foreach ($api in @('info', 'lead', 'exw', 'exa')) {
        $arguments = @('--initialization', $api) + @($order | ForEach-Object { [string]$_ })
        $values = @(& $executable @arguments)
        if ($LASTEXITCODE -ne 0) { throw "Extended code-page initialization failed: $first $api" }
        $initialization.Add([ordered]@{ firstCodePage = [uint32]$first; firstApi = $api; cases = $values })
    }
}
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 extended code-page information'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    enumeratedCodePages = @($pages | ForEach-Object { [uint32]$_ })
    unresolved = $unresolved
    initializationSequences = $initialization
    sequenceCases = @($sequence | Where-Object { -not $_.StartsWith('# ') })
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
