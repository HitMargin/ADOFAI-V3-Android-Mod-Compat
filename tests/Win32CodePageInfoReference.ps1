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
$pages = @(& $executable --enumerate)
if ($LASTEXITCODE -ne 0 -or $pages.Count -lt 20) { throw 'Code-page enumeration failed.' }
$rows = [Collections.Generic.List[string]]::new()
$unresolved = [Collections.Generic.List[object]]::new()
foreach ($page in $pages) {
    $stdout = Join-Path $env:RUNNER_TEMP "code-page-$page.stdout.txt"
    $stderr = Join-Path $env:RUNNER_TEMP "code-page-$page.stderr.txt"
    $process = Start-Process -FilePath $executable -ArgumentList @('--page', $page) -PassThru -NoNewWindow -RedirectStandardOutput $stdout -RedirectStandardError $stderr
    $finished = $process.WaitForExit(5000)
    if (-not $finished) { $process.Kill(); $process.WaitForExit() }
    $lines = @(Get-Content -LiteralPath $stdout)
    foreach ($line in $lines) {
        Add-Content -LiteralPath $rawOutput -Value $line -Encoding utf8
        if ($line.StartsWith('# ')) { Write-Host $line }
        else { $rows.Add($line) }
    }
    if (-not $finished -or $process.ExitCode -ne 0) {
        $registry = Get-ItemPropertyValue -LiteralPath 'HKLM:\SYSTEM\CurrentControlSet\Control\Nls\CodePage' -Name $page -ErrorAction SilentlyContinue
        $unresolved.Add([ordered]@{ codePage = [uint32]$page; timedOut = (-not $finished); exitCode = $process.ExitCode; registryValue = $registry; progress = @($lines | Where-Object { $_.StartsWith('# ') }); errors = @(Get-Content -LiteralPath $stderr) })
        Write-Host "# unresolved code-page $page timedOut=$(-not $finished) exitCode=$($process.ExitCode) registry=$registry"
    }
}
foreach ($line in @(& $executable --acp)) { $rows.Add($line) }
if ($LASTEXITCODE -ne 0 -or $rows.Count -lt 60) { throw "Code-page information native caller failed, rows=$($rows.Count)." }
$sequenceArguments = @('--sequence') + @($pages | ForEach-Object {
    $page = [uint32]$_
    if (@($unresolved | Where-Object { $_.codePage -eq $page }).Count -gt 0) { 'v' + $page }
    else { [string]$page }
})
$sequence = @(& $executable @sequenceArguments)
if ($LASTEXITCODE -ne 0) { throw 'In-process code-page query sequence failed.' }
$sequenceRows = @($sequence | Where-Object { -not $_.StartsWith('# ') })
$initialization = [Collections.Generic.List[object]]::new()
$initializationPages = @(50220, 50221, 50222, 50225, 50227, 50229, 52936, 54936, 57002)
foreach ($first in $initializationPages) {
    $order = @($first) + @($initializationPages | Where-Object { $_ -ne $first })
    foreach ($entry in @('info', 'lead')) {
        $arguments = @("--$entry-initialization") + @($order | ForEach-Object { [string]$_ })
        $values = @(& $executable @arguments)
        if ($LASTEXITCODE -ne 0) { throw "Code-page initialization sequence failed: first=$first entry=$entry" }
        $values | Add-Content -LiteralPath $rawOutput -Encoding utf8
        $initialization.Add([ordered]@{
            firstCodePage = [uint32]$first
            firstApi = $entry
            cases = @($values | Where-Object { -not $_.StartsWith('# ') })
        })
    }
}

[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows kernel32 code-page information'
    sourceCommit = $env:GITHUB_SHA
    ansiCodePage = 65001
    nativeCallerSha256 = (Get-FileHash -LiteralPath $source -Algorithm SHA256).Hash.ToLowerInvariant()
    manifestSha256 = (Get-FileHash -LiteralPath $manifest -Algorithm SHA256).Hash.ToLowerInvariant()
    enumeratedCodePages = @($pages | ForEach-Object { [uint32]$_ })
    unresolved = $unresolved
    initializationSequences = $initialization
    sequenceCases = $sequenceRows
    cases = $rows
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
