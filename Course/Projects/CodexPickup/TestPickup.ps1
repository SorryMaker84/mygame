[CmdletBinding()]
param(
    [ValidateRange(1, 1000)][int]$Expected = 3,
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8'
)
$ErrorActionPreference = 'Stop'
$Project = Join-Path $PSScriptRoot 'CodexPickup.uproject'
$Editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Folder = Join-Path $PSScriptRoot 'Saved\Verification'
New-Item -ItemType Directory -Force -Path $Folder | Out-Null
$Log = Join-Path $Folder ("Pickup-{0}.log" -f [guid]::NewGuid())
$Flags = @('"{0}"' -f $Project) + @('-game','-nullrhi','-unattended','-nosound','-NoSplash',
    '-PickupSmokeTest',"-PickupExpected=$Expected",('-abslog="{0}"' -f $Log))
$Game = Start-Process -FilePath $Editor -ArgumentList $Flags -PassThru -WindowStyle Hidden
if (!$Game.WaitForExit(120000)) {
    $Game.Kill()
    throw "Pickup timeout. See $Log"
}
$Marker = "PickupSmokeTest PASS: $Expected/$Expected"
if ($Game.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Log) -or
    !(Select-String -LiteralPath $Log -SimpleMatch $Marker -Quiet)) {
    throw "Expected $Marker. See $Log"
}
Write-Output "$Marker ($Log)"
