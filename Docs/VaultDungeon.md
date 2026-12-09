# 地牢构造、碰撞与原生行为树

本页把 CodexTeach 的 Actor 与组件、物理碰撞、AI、性能和地牢项目章节连到同一张运行关卡。先用单人游戏观察，再运行下面的检查。

## 场景是怎么生成的

[VaultDungeon.cpp](../Source/RuneVault/VaultDungeon.cpp) 的 `BuildFloor` 由服务器调用。它先关闭旧出口、清理上层对象，再用数据表选择敌人数量、金币奖励、陷阱伤害和周期。第一层的守卫领主有两个阶段，第二层的守护者有三个阶段。`DA_VaultEncounter` 引用 `DT_VaultMonsters`。更改生命值、感知距离和阶段数后重新开局。种子会随检查点保存。

| 内容 | 服务器行为 | 客户端如何看到 |
| --- | --- | --- |
| 地板和墙 | 构建可碰撞的几何 | 收到楼层编号后重建同一组实例 |
| 金币、药剂、符文钥匙、遗物 | 生成有权威的重叠触发器 | Actor 复制类型，模型在本机旋转。琥珀钥匙带镂空环柄和两个齿 |
| 中门与出口 | 检查权限和重叠，修改门的碰撞 | 收到门状态后刷新红绿材质、提示文字和位置 |
| 守卫与陷阱 | 运行状态机、伤害和物理脉冲 | 复制敌人状态、道具警示和木箱运动 |

✅ 修改 `FindFloorRow` 里第二层的 `TrapInterval`，重编译后对比两层的脉冲间隔。

❌ 从 Tick 反复重建房间。环境只有换层时重新生成，门打开时只更新两个门组件的状态。

## 重叠、阻挡与对象查询

[VaultPickup.cpp](../Source/RuneVault/VaultPickup.cpp) 中，球形碰撞负责重叠，静态网格负责显示。权威端检查角色身体、队伍和生命，再消费道具。测试用同一个角色重复穿过已拾取地点，奖励应只增加一次。

[VaultDungeonHazard.cpp](../Source/RuneVault/VaultDungeonHazard.cpp) 同时演示重叠与物理查询。重叠列表选中受伤玩家，物理对象查询找到真正开启模拟的木箱，周期脉冲给物体施加冲量。靠近进入红色方板，观察光效、血量与木箱位置。再跳过去观察，确认只有进入触发范围才扣血。

中间符文门初始阻挡 Visibility 通道。先尝试穿门，再到起点半边绕行取得琥珀色钥匙。取得钥匙后，门会抬起并关闭碰撞。清空本层敌人后才能进入最终出口。

## AI 的黑板和任务

[VaultEnemy.cpp](../Source/RuneVault/VaultEnemy.cpp) 在控制器接管角色时载入 `BT_VaultGuard` 和 `BB_VaultGuard`。根选择器优先尝试有目标装饰器的战斗序列，在攻击和追击之间选择，失去目标后返航并巡逻。周期 Service 更新目标与巡逻点，具体任务负责移动及动作。任务使用独立 Node Memory 并通过 `FinishLatentTask` 结束，免得多个守卫共用计时。任务类型配置存放在 `UPROPERTY` 的 Mode 字段，因为引擎复制运行模板时会保留反射属性。

```text
世界碰撞射线 -> 黑板 Target -> 任务选择 -> Chase / Attack
追击过的目标消失 -> 黑板 Engaged -> Return -> Patrol
Boss 受伤 -> GAS Health -> 阶段阈值 -> 变色、提速和远距离技能
```

Play 进入游戏，打开控制台，输入 `vault.DebugSight 1`。向西侧守卫靠近时，观察绿色视线、追击和攻击。后退到入口远侧等守卫返航，或绕到墙后观察视线变红。在 Play 中用控制台 `show Navigation` 检查当前导航覆盖。动态导航瓦片生成需要时间，路径暂不可用时短距离直接移动作为过渡。

✅ 用 `VaultDungeon_RebuildLayout` 和 `VaultEnemy_FindVisibleOpponent` 在 Unreal Insights 里看场景重建与感知范围。比较不同敌人数时使用同一地图和画质。

❌ 将客户端显示用的敌人阶段当成伤害判定。GAS 和 AI 都在权威端执行。

## 自动检查

从项目目录运行，替换为本机引擎路径。这个检查按实际物理和 AI 更新推进。

```powershell
$project = (Resolve-Path -LiteralPath .\RuneVault.uproject).Path
$engine = "C:\Program Files\Epic Games\UE_5.8"
& "$engine\Engine\Binaries\Win64\UnrealEditor-Cmd.exe" "$project" -game -nullrhi -unattended -nosound -VaultDungeonTest
```

成功时显示 `VaultDungeonTest PASS`。它检查动态导航投影、巡逻、追击、命中伤害、返回巡逻、门碰撞、陷阱伤害和木箱移动。Boss、楼层胜利和存档使用项目主验收入口。

- [ ] 看见服务更新目标后 AI 切换任务。
- [ ] 符文门在取钥匙前阻挡，之后允许通过。
- [ ] 看见陷阱影响玩家和可模拟物体。
- [ ] 能在 Trace 中定位楼层构造与 AI 感知。
