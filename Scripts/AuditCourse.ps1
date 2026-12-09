[CmdletBinding()]
param([string]$Course = (Join-Path (Split-Path $PSScriptRoot) 'Course'))
$ErrorActionPreference = 'Stop'
$Root = Split-Path $PSScriptRoot
$Course = (Resolve-Path -LiteralPath $Course).Path
$Prefix = [IO.Path]::GetRelativePath($Root, $Course).Replace('\','/')
$Modules = @(
    'Source/RuneVault/VaultPickup.cpp',
    "$Prefix/Projects/CppInventory/Inventory.cpp",
    'Source/RuneVault/VaultProgress.h',
    'Source/RuneVault/VaultDungeon.cpp',
    'Source/RuneVaultCourseEditor/VaultMemoryLesson.h',
    'Source/RuneVault/VaultCharacter.h',
    'Content/Course/Input/IMC_Explore.uasset',
    'Content/Course/WBP_VaultHUD.uasset',
    'Content/Course/Animation/ABP_VaultExplorer.uasset',
    'Source/RuneVault/VaultDungeonHazard.cpp',
    'Content/Course/BT_VaultGuard.uasset',
    'Scripts/VerifyDedicated.ps1',
    'Source/RuneVault/VaultAbilityAction.cpp',
    'Source/RuneVault/VaultCombatComponent.cpp',
    'Source/RuneVault/VaultBulletLab.cpp',
    'Source/RuneVault/VaultGameMode.cpp',
    'Docs/作品演示.md'
)
$Special = @{
    '01.01'='Docs/第一课.md'
    '01.02'="$Prefix/Projects/CodexPickup/CodexPickup.uproject"
    '04.03'="$Prefix/Projects/CodexPickup/Source/CodexPickup/PickupGameMode.cpp"
    '10.01'="$Prefix/Projects/CodexPickup/Source/CodexPickup/PickupToken.cpp"
    '03.01'='Source/RuneVaultCourseEditor/VaultMemoryLesson.h'
    '03.03'='Source/RuneVault/VaultPickup.h'
    '03.04'='Source/RuneVault/VaultPickup.h'
    '04.02'='Source/RuneVault/VaultMovementComponent.cpp'
    '06.01'='Source/RuneVault/VaultEncounter.h'
    '06.03'='Source/RuneVault/VaultPlayerController.cpp'
    '06.04'='Content/Course/BP_VaultExplorer.uasset'
    '07.02'='Content/Course/Input/IA_Interact.uasset'
    '07.03'='Source/RuneVault/VaultCharacter.cpp'
    '07.04'='Source/RuneVault/VaultCharacter.cpp'
    '08.02'='Source/RuneVault/VaultWidget.h'
    '08.03'='Source/RuneVault/VaultWidget.cpp'
    '08.04'='Source/RuneVault/VaultHUD.cpp'
    '09.02'='Source/RuneVault/VaultAnim.cpp'
    '09.03'='Content/Course/Animation/AM_VaultMelee.uasset'
    '09.04'='Content/Course/Animation/BS_VaultGroundSpeed.uasset'
    '10.02'='Source/RuneVault/VaultDungeonTests.cpp'
    '10.04'='Source/RuneVault/VaultAbilityBolt.cpp'
    '11.02'='Content/Course/BB_VaultGuard.uasset'
    '11.03'='Source/RuneVault/VaultEnemy.cpp'
    '11.04'='Source/RuneVault/VaultDungeonTests.cpp'
    '12.02'='Source/RuneVault/VaultPlayerState.cpp'
    '12.03'='Source/RuneVault/VaultMovementComponent.cpp'
    '13.02'='Source/RuneVault/VaultCombatComponent.cpp'
    '13.06'='Source/RuneVault/VaultAbilityAttributes.cpp'
    '13.07'='Source/RuneVault/VaultAbilityBolt.cpp'
    '14.01'='Source/RuneVault/VaultAbilityAttributes.h'
    '14.03'='Source/RuneVault/VaultAbilityAction.cpp'
    '14.05'='Source/RuneVault/VaultCombatTests.cpp'
    '15.01'='Scripts/Verify.ps1'
    '15.02'='Source/RuneVault/VaultPerformance.cpp'
    '16.01'='Docs/架构与调试.md'
    '16.02'='Source/RuneVault/VaultCharacter.cpp'
    '16.03'='Source/RuneVault/VaultCombatComponent.cpp'
    '16.04'='Source/RuneVault/VaultSaveSubsystem.cpp'
    '16.05'='Scripts/PackageShipping.ps1'
}
$rows = foreach ($chapter in 1..17) {
    $number = '{0:D2}' -f $chapter
    $dir = @(Get-ChildItem -LiteralPath $Course -Directory | Where-Object {
        $_.Name.StartsWith("$number-") -or ($chapter -eq 17 -and $_.Name -eq '就业指南')
    })
    if ($dir.Count -ne 1) { throw "Missing or ambiguous chapter $number" }
    $lessons = @(Get-ChildItem -LiteralPath $dir[0].FullName -File -Filter '*.md' | Where-Object Name -match '^\d\d-' | Sort-Object Name)
    if (!$lessons.Count) {throw "Empty chapter $number"}
    foreach ($lesson in $lessons) {
        $id = $number + '.' + $lesson.Name.Substring(0,2)
        $path = if ($Special.ContainsKey($id)) {$Special[$id]} else {$Modules[$chapter-1]}
        if (!(Test-Path -LiteralPath (Join-Path $Root $path) -PathType Leaf)) {throw "Missing example $path"}
        [pscustomobject]@{课节=$id; 教程=$lesson.BaseName.Substring(3); 教程文件=($Prefix+'/'+$dir[0].Name+'/'+$lesson.Name); 工程入口=$path; 章节说明=('Docs/教学对照.md 第'+$number+'章')}
    }
}
if ($rows.Count -ne 74 -or ($rows.课节 | Sort-Object -Unique).Count -ne 74) { throw 'Expected 74 distinct lesson IDs. Update the syllabus when adding or removing lessons.' }
$csv = $rows | ConvertTo-Csv -NoTypeInformation
[IO.File]::WriteAllText((Join-Path $Root 'Docs/课程入口.csv'), ($csv -join "`n") + "`n", [Text.UTF8Encoding]::new($true))
$index = @(
    '# 课节索引'
    ''
    '先按[学习大纲](学习大纲.md)选课。点击课名读原文，右列用于对照概念。章末独立案例可能需要另建工程或资产，实际实现范围见[教学对照](教学对照.md)。'
    ''
    '本页与 CSV 由 [AuditCourse.ps1](../Scripts/AuditCourse.ps1) 同步生成。脚本只核对文件路径和编号。'
    ''
    '| 编号 | 课文 | 项目对照入口 |'
    '| --- | --- | --- |'
    foreach ($row in $rows) {
        '| {0} | [{1}](../{2}) | [{3}](../{4}) |' -f $row.课节, $row.教程, $row.教程文件, ([IO.Path]::GetFileName($row.工程入口)), $row.工程入口
    }
)
[IO.File]::WriteAllText((Join-Path $Root 'Docs/课节索引.md'), ($index -join "`n") + "`n", [Text.UTF8Encoding]::new($false))
Write-Output "Verified $($rows.Count) lesson references across 17 topics. This checks paths only."
