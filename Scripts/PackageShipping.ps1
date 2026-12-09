[CmdletBinding()]
param([string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8')
$ErrorActionPreference = 'Stop'
$Root = Split-Path -Parent $PSScriptRoot
$Archive = Join-Path $Root 'Releases\Shipping'
$Tool = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
& $Tool BuildCookRun "-project=$Root\RuneVault.uproject" -platform=Win64 -clientconfig=Shipping -build -cook -stage -pak -package -archive "-archivedirectory=$Archive" -unattended -nop4
if ($LASTEXITCODE -ne 0) { throw "Shipping build exited $LASTEXITCODE" }
$Launcher = Join-Path $Archive 'Windows\RuneVault.exe'
if (!(Test-Path -LiteralPath $Launcher)) { throw "Missing Shipping launcher" }
Write-Output "Shipping build ready. $Launcher"
