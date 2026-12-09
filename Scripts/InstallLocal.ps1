[CmdletBinding()]
param(
    [string]$Source = (Join-Path (Split-Path $PSScriptRoot) 'Releases\Shipping\Windows'),
    [string]$Destination = (Join-Path $env:LOCALAPPDATA 'Programs\RuneVault'),
    [switch]$VerifyOnly
)
$ErrorActionPreference = 'Stop'
$Root = (Resolve-Path -LiteralPath $Source).Path.TrimEnd('\')
$Target = [IO.Path]::GetFullPath($Destination).TrimEnd('\')
if ($Target.StartsWith($Root+'\',[StringComparison]::OrdinalIgnoreCase) -or
    $Root.StartsWith($Target+'\',[StringComparison]::OrdinalIgnoreCase) -or $Root -eq $Target) {
    throw 'Source and destination must be separate directories.'
}
if (!(Test-Path -LiteralPath "$Root\RuneVault.exe") -or !(Test-Path -LiteralPath "$Root\RuneVault\Content\Paks")) {
    throw "Incomplete build in $Root"
}
$Files = @(Get-ChildItem -LiteralPath $Root -Recurse -File | Where-Object {
    $_.FullName.Substring($Root.Length+1) -notmatch '^(RuneVault\\Saved\\|Manifest_DebugFiles_)|\.pdb$'
})
if ((Test-Path -LiteralPath $Target) -and !(Test-Path -LiteralPath "$Target\.runevault-install") -and
    (Get-ChildItem -LiteralPath $Target -Force | Select-Object -First 1)) {
    throw 'Choose an empty installation folder or a previous RuneVault installation.'
}
if (!$VerifyOnly) {
    New-Item -ItemType Directory -Force -Path $Target | Out-Null
    Set-Content -LiteralPath "$Target\.runevault-install" -Value 'RuneVault'
}
$Changed = 0
foreach ($File in $Files) {
    $Relative = $File.FullName.Substring($Root.Length+1)
    $Path = Join-Path $Target $Relative
    $Hash = (Get-FileHash -LiteralPath $File.FullName -Algorithm SHA256).Hash
    if ((Test-Path -LiteralPath $Path -PathType Leaf) -and (Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -eq $Hash) {continue}
    if ($VerifyOnly) {throw "Missing or changed file $Relative"}
    New-Item -ItemType Directory -Path (Split-Path $Path) -Force | Out-Null
    Copy-Item -LiteralPath $File.FullName -Destination $Path -Force
    if ((Get-FileHash -LiteralPath $Path -Algorithm SHA256).Hash -ne $Hash) {throw "Copy verification failed for $Relative"}
    ++$Changed
}
Write-Output "RuneVault installation verified. $($Files.Count) files, $Changed copied. $Target\RuneVault.exe"
