param([Parameter(Mandatory = $true)][string]$Output)
$ErrorActionPreference = 'Stop'
if (-not $IsWindows) { throw 'The registry reference requires the Windows system APIs.' }
Add-Type -Path @((Join-Path $PSScriptRoot 'Win32RegistryOriginal.cs'), (Join-Path $PSScriptRoot 'Win32OriginalCaller.cs'))
$rows = [Win32RegistryOriginal]::Run()
[ordered]@{
    operatingSystem = [Environment]::OSVersion.ToString()
    pointerSize = [IntPtr]::Size
    source = 'Windows advapi32 system implementation'
    cases = @($rows)
} | ConvertTo-Json -Depth 8 | Set-Content -LiteralPath $Output -Encoding utf8
