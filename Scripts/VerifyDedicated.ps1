[CmdletBinding()]
param([string]$EngineRoot='C:\Program Files\Epic Games\UE_5.8', [int]$Port=17918, [switch]$SimulateLag)
$ErrorActionPreference = 'Stop'
$root = Split-Path $PSScriptRoot
$dir = Join-Path $root ('Saved\Verification\Dedicated-' + (Get-Date -Format 'yyyyMMdd-HHmmss'))
New-Item -ItemType Directory -Path $dir -Force | Out-Null
$editor = Join-Path $EngineRoot 'Engine\Binaries\Win64\UnrealEditor-Cmd.exe'
$children = @{}
function Start-Node($name, $flags) {
    $params = @(('"{0}\RuneVault.uproject"' -f $root)) + $flags + @('-nullrhi','-nosound','-unattended','-NoSplash', ('-abslog="{0}\{1}.log"' -f $dir,$name))
    $children[$name] = Start-Process $editor -ArgumentList $params -PassThru -WindowStyle Hidden
}
function Wait-Marker($name, $pattern) {
    $deadline = (Get-Date).AddSeconds(110)
    $log = Join-Path $dir "$name.log"
    do {
        if ((Test-Path $log) -and (Select-String -Path $log -Pattern $pattern -Quiet)) {return}
        if ($children[$name].HasExited) {break}
        Start-Sleep -Milliseconds 350
    } while ((Get-Date) -lt $deadline)
    throw "Missing $pattern in $log"
}
try {
    Start-Node Server @('/Engine/Maps/Entry','-server',"-port=$Port",'-VaultNetworkHost')
    Wait-Marker Server "GameNetDriver.*listening on port $Port\b"
    $options = @("127.0.0.1:$Port",'-game','-VaultNetworkClient','-VaultCheckPrivacy')
    if ($SimulateLag) { $options += @('-PktLag=80','-PktLoss=2') }
    Start-Node A $options
    Start-Node B $options
    Wait-Marker Server 'VaultDedicated PASS'
    foreach ($name in @('A','B','Server')) {
        if ($name -ne 'Server') { Wait-Marker $name 'Vault privacy PASS' }
        if (!$children[$name].WaitForExit(25000) -or $children[$name].ExitCode -ne 0) {throw "$name did not exit normally. $dir"}
    }
    Write-Output "Dedicated server and two clients PASS. $dir"
} finally {
    foreach ($child in $children.Values) {if (!$child.HasExited) {$child.Kill()}}
}
