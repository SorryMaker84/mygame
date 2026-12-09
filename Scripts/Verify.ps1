[CmdletBinding()]
param(
    [string]$EngineRoot = 'C:\Program Files\Epic Games\UE_5.8',
    [int]$Port = 17877,
    [switch]$SkipBuild,
    [switch]$Visual,
    [switch]$Package
)
$ErrorActionPreference = 'Stop'

$Root = Split-Path -Parent $PSScriptRoot
$Project = Join-Path $Root 'RuneVault.uproject'
$Editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$Logs = Join-Path $Root ("Saved\Verification\" + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $Logs -Force | Out-Null

function Invoke-Batch($Executable, [string[]]$Arguments) {
    & $Executable @Arguments
    if ($LASTEXITCODE -ne 0) { throw "$Executable exited with $LASTEXITCODE." }
}

function Start-VaultProcess($Executable, [string[]]$Arguments, [string]$LogPath) {
    Start-Process -FilePath $Executable -ArgumentList ($Arguments + ('-abslog="{0}"' -f $LogPath)) -PassThru -WindowStyle Hidden
}

function Assert-VaultResult($Process, [string]$LogPath, [string]$Marker, [int]$Seconds = 100) {
    try {
        if (!$Process.WaitForExit($Seconds * 1000)) { throw "Timeout waiting for $Marker. See $LogPath" }
        if ($Process.ExitCode -ne 0 -or !(Test-Path -LiteralPath $LogPath) -or
            !(Select-String -LiteralPath $LogPath -Pattern $Marker -SimpleMatch -Quiet)) {
            throw "Failed verification for $Marker. Exit $($Process.ExitCode). See $LogPath"
        }
        Write-Output "$Marker verified."
    }
    finally {
        if (!$Process.HasExited) { $Process.Kill() }
    }
}

if (!$SkipBuild) {
    $Build = Join-Path $EngineRoot 'Engine\Build\BatchFiles\Build.bat'
    Invoke-Batch $Build @('RuneVaultEditor','Win64','Development',"-Project=$Project",'-WaitMutex','-NoHotReload')
    $AssetLog = Join-Path $Logs 'Assets.log'
    $Assets = Start-VaultProcess $Editor @(('"{0}"' -f $Project),'-run=VaultCourseAssets','-nullrhi','-unattended','-nosound','-NoSplash') $AssetLog
    if (!$Assets.WaitForExit(100000)) { $Assets.Kill(); throw "Asset generation timed out. See $AssetLog" }
    if ($Assets.ExitCode -ne 0) { throw "Course asset generation failed. See $AssetLog" }
    foreach ($Asset in @('BP_VaultExplorer','DT_VaultItemStudy','M_VaultSurface','DA_VaultEncounter','DT_VaultMonsters','WBP_VaultHUD','BT_VaultGuard','BB_VaultGuard',
        'Input\IMC_Explore','Input\IMC_Menu','Animation\ABP_VaultExplorer','Animation\BS_VaultGroundSpeed','Animation\AM_VaultMelee')) {
        if (!(Test-Path -LiteralPath (Join-Path $Root "Content\Course\$Asset.uasset"))) { throw "Missing course asset $Asset. See $AssetLog" }
    }
    $MemoryLog = Join-Path $Logs 'Memory.log'
    $Memory = Start-VaultProcess $Editor @($Project,'-run=VaultCourseAssets','-MemoryLesson','-nullrhi','-unattended','-nosound','-NoSplash') $MemoryLog
    Assert-VaultResult $Memory $MemoryLog 'VaultMemoryLesson PASS'
    Write-Output 'Editor assets and isolated GC lesson verified.'
}

$QuotedProject = '"{0}"' -f $Project
$Common = @('-game','-nullrhi','-unattended','-nosound','-NoSplash','-NoVSync','-NoScreenMessages')
$Checks = @(
    @{ Name = 'Solo'; Switch = '-VaultSmokeTest'; Marker = 'VaultSmokeTest PASS' },
    @{ Name = 'Dungeon'; Switch = '-VaultDungeonTest'; Marker = 'VaultDungeonTest PASS' },
    @{ Name = 'BulletLab'; Switch = '-VaultBulletLab'; Marker = 'VaultBulletLab PASS' },
    @{ Name = 'Profile'; Switch = '-VaultProfile'; Marker = 'RuneVaultProfile PASS' }
)

foreach ($Check in $Checks) {
    $Log = Join-Path $Logs ($Check.Name + '.log')
    $Flags = @($QuotedProject) + $Common + $Check.Switch
    if ($Check.Name -eq 'Profile') {
        $Trace = Join-Path $Logs 'RuneVault.utrace'
        $Flags += @('-trace=cpu,frame,bookmark',('-tracefile="{0}"' -f $Trace))
    }
    $Run = Start-VaultProcess $Editor $Flags $Log
    Assert-VaultResult $Run $Log $Check.Marker
    if ($Check.Name -eq 'BulletLab' -and @(Import-Csv -LiteralPath (Join-Path $Root 'Saved\Profiling\VaultBulletLab.csv')).Count -ne 360) {
        throw "Missing bullet simulation samples. See $Log"
    }
    if ($Check.Name -eq 'Solo' -and !(Select-String -LiteralPath $Log -Pattern 'VaultHealthCue executed' -SimpleMatch -Quiet)) {
        throw "Gameplay Cue did not execute. See $Log"
    }
    if ($Check.Name -eq 'Profile') {
        $Csv = Join-Path $Root 'Saved\Profiling\VaultMarkerComparison.csv'
        if (!(Test-Path -LiteralPath $Trace) -or (Get-Item -LiteralPath $Trace).Length -eq 0 -or @(Import-Csv -LiteralPath $Csv).Count -ne 120) {
            throw "Incomplete performance data. See $Log"
        }
    }
}

if ($Visual) {
    $VisualLog = Join-Path $Logs 'VisualSolo.log'
    $VisualRun = Start-VaultProcess $Editor (@($QuotedProject,'-game','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720','-unattended','-nosound','-NoSplash','-VaultSmokeTest')) $VisualLog
    Assert-VaultResult $VisualRun $VisualLog 'VaultSmokeTest PASS'

    $VisualOptions = @($QuotedProject,'-game','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720','-unattended','-nosound','-NoSplash','-NoScreenMessages','-VaultScreenshot')
    $ShotLog = Join-Path $Logs 'Screenshot.log'
    $ShotStarted = [DateTime]::UtcNow
    $ShotRun = Start-VaultProcess $Editor $VisualOptions $ShotLog
    $Screenshot = Join-Path $Root 'Saved\Verification\RuneVault-HUD.png'
    if (!$ShotRun.WaitForExit(90000)) { $ShotRun.Kill(); throw "Screenshot timed out. See $ShotLog" }
    if ($ShotRun.ExitCode -ne 0 -or !(Test-Path -LiteralPath $Screenshot) -or (Get-Item -LiteralPath $Screenshot).LastWriteTimeUtc -lt $ShotStarted) {
        throw "Screenshot capture failed. See $ShotLog"
    }
    Write-Output "Gameplay screenshot: $Screenshot"
}

$HostLog = Join-Path $Logs 'Host.log'
$ClientLog = Join-Path $Logs 'Client.log'
$HostGame = Start-VaultProcess $Editor (@($QuotedProject,'/Engine/Maps/Entry?listen',"-port=$Port",'-VaultNetworkHost') + $Common) $HostLog
try {
    $Deadline = (Get-Date).AddSeconds(75)
    do {
        if ($HostGame.HasExited) { throw "Host exited before opening the session. See $HostLog" }
        $Ready = (Test-Path -LiteralPath $HostLog) -and (Select-String -LiteralPath $HostLog -Pattern ('GameNetDriver.*listening on port {0}(?:\D|$)' -f $Port) -Quiet)
        if (!$Ready) { Start-Sleep -Milliseconds 400 }
    } while (!$Ready -and (Get-Date) -lt $Deadline)

    if (!$Ready) { throw "Listen server did not come online. See $HostLog" }
    $ClientGame = Start-VaultProcess $Editor (@($QuotedProject,"127.0.0.1:$Port",'-VaultNetworkClient') + $Common) $ClientLog
    Assert-VaultResult $ClientGame $ClientLog 'VaultNetworkClient PASS'
    Assert-VaultResult $HostGame $HostLog 'VaultNetworkHost PASS' 20
}
finally {
    if (!$HostGame.HasExited) { $HostGame.Kill() }
}

if ($Package) {
    $Automation = Join-Path $EngineRoot 'Engine\Build\BatchFiles\RunUAT.bat'
    $Archive = Join-Path $Root 'Releases'
    Invoke-Batch $Automation @('BuildCookRun',"-project=$Project",'-platform=Win64','-clientconfig=Development',
        '-build','-cook','-stage','-pak','-package','-archive',"-archivedirectory=$Archive",'-unattended','-nop4')

    if (!(Test-Path -LiteralPath (Join-Path $Archive 'Windows\RuneVault.exe'))) { throw 'Missing Windows bootstrap executable.' }
    $Game = Join-Path $Archive 'Windows\RuneVault\Binaries\Win64\RuneVault.exe'
    $PackagedLog = Join-Path $Logs 'Packaged.log'
    $PackagedRun = Start-VaultProcess $Game @('-VaultSmokeTest','-nullrhi','-unattended','-nosound','-NoSplash') $PackagedLog
    Assert-VaultResult $PackagedRun $PackagedLog 'VaultSmokeTest PASS'
    $PackagedDungeonLog = Join-Path $Logs 'PackagedDungeon.log'
    $PackagedDungeon = Start-VaultProcess $Game @('-VaultDungeonTest','-nullrhi','-unattended','-nosound','-NoSplash') $PackagedDungeonLog
    Assert-VaultResult $PackagedDungeon $PackagedDungeonLog 'VaultDungeonTest PASS'
    if ($Visual) {
        $PackagedVisualLog = Join-Path $Logs 'PackagedVisual.log'
        $PackagedVisualRun = Start-VaultProcess $Game @('-VaultSmokeTest','-VaultDefeatScreenshot','-windowed','-RenderOffscreen','-ResX=1280','-ResY=720','-unattended','-nosound','-NoSplash') $PackagedVisualLog
        Assert-VaultResult $PackagedVisualRun $PackagedVisualLog 'VaultSmokeTest PASS'
    }
}

Write-Output "Verification logs: $Logs"
