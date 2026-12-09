# RuneVault Gameplay 持续评估与进阶计划

> 2026-12-09 更新 · [17 关重建路线](../Workshop/README.md) 和 [逐关验证](../Workshop/验证.md)。新存档已保存钥匙状态，站在原地和离开后读档都应保留开门结果，不能再次发奖。旧记录按当时版本理解。

**最近复核**　2026-12-09　·　**玩法基线**　[9f445eb](https://github.com/SorryMaker84/mygame/tree/9f445eb28e3853af0cb4398df221a35a13821bfc)　·　**当前阶段**　基础版学习，进阶未启动

[学习大纲](学习大纲.md) · [课程与工程逐章对照](教学对照.md) · [既有验收证据](验收记录.md) · [架构与调试](架构与调试.md)

**结论**　这个 Demo 适合已有 C++ 基础的人学习 UE5 Gameplay 入门。它能让你沿着一次拾取、一次施法和一次读档，看到输入、规则、状态、复制和 UI 怎样协作。读懂现有实现后，还需要在陌生需求下独立做取舍、处理打断和失败、验证多人一致性，才能判断自己能否设计更复杂的系统。先完成[基础版毕业题](学习大纲.md#基础版毕业题)，再开下面的进阶任务。

## 原评估留档

以下为改课前对 Demo 教学价值的主观估计，满分 100。分数没有统计抽样基础，不能当作课节完成率、自动化通过率或个人能力。保留这一行便于日后复盘，后续变化记在末尾。

| 基础知识覆盖 | 功能深度 | GAS 学习价值 | 架构设计学习价值 | 教学循序渐进程度 | 商业项目实践价值 |
| --- | --- | --- | --- | --- | --- |
| 85 | 60 | 65 | 55 | 50 | 45 |

**较完整** 表示能沿真实输入追到可观察结果。**中等** 表示有可运行的代表路径，仍缺重要变体或异常验证。**较弱 / 不足** 表示需要自己补做设计或真实交付。该口径只用于本项目。

## 14 个方面逐项检查

表中“基础练习”只动现有功能。每次先说出预期，再用断点、画面或两端日志验证。最后一列用来决定毕业后的选题。

| 方面与原判断 | 现有证据与入口 | 基础练习与易错点 | 待深化 |
| --- | --- | --- | --- |
| Gameplay Framework · 较完整 | [GameMode](../Source/RuneVault/VaultGameMode.cpp) 裁决，GameState 存本轮公共状态，PlayerState 存个人成长 | OnPickup 观察金币和钥匙写入差异。客户端从复制状态取值 | 换 Pawn、切图、晚加入和重连时的归属 |
| Actor 与组件 · 较完整 | [Dungeon](../Source/RuneVault/VaultDungeon.cpp) 生成场景，[Pickup](../Source/RuneVault/VaultPickup.cpp) 处理一次消费 | 在 Collect 看 bConsumed，重入不能重复加分。隐藏模型不等于关闭碰撞 | 反复重建、异步回调和解绑验证 |
| Enhanced Input · 较完整 | [Character](../Source/RuneVault/VaultCharacter.cpp) 的 BuildInput、PawnClientRestart、InputTriggered | W、鼠标、Tab 各查一次。两个映射同时装入，菜单另有输入阻断 | 运行时改键、冲突和持久化 |
| 角色移动 · 中等 | [Movement](../Source/RuneVault/VaultMovementComponent.cpp) 支持冲刺保存移动，另有蹲伏和闪避 | 比较 Shift 和 E，区分移动预测、技能激活和 LaunchCharacter | 锁定转向、根运动、不同延迟下的纠正 |
| 战斗 · 中等 | [Combat](../Source/RuneVault/VaultCombatComponent.cpp) 扫掠、连击、格挡、硬直与投射物 | 比较轻击命中、挥空和受阻，记录扣血次数。视觉接触不保证命中 | 前摇、有效帧、后摇、取消和输入缓冲 |
| GAS · 中等 | [AbilityAction](../Source/RuneVault/VaultAbilityAction.cpp) 处理消耗、冷却、标签、任务与伤害计算 | 追一次闪避和一次被打断的 Q。区分能力结束和效果到期 | 自定义任务、叠层策略、预测与回滚 |
| 动画 · 中等 | [Anim](../Source/RuneVault/VaultAnim.cpp) 和 [动画练习](VaultHUD-动画与界面.md) | 比对轻击 Montage 通知和服务器扣血时点，别把二者当成同一次回调 | 受击方向、衔接、服务端可验证的命中窗口 |
| AI · 中等 | [Enemy](../Source/RuneVault/VaultEnemy.cpp)、[地牢专项](VaultDungeon.md) 有感知、行为树和分阶段首领 | 看黑板目标与遮挡，比较两层首领。目标存在不代表当前可攻击 | 远程节奏、队友协同、阶段中断和复位 |
| UI 与数据交互 · 较完整 | [Controller](../Source/RuneVault/VaultPlayerController.cpp) 订阅变化并构建快照，[Widget](../Source/RuneVault/VaultWidget.cpp) 展示 | 失去控制时先查焦点、面板和生命。重试后检查输入与血条恢复 | 重绑、无障碍、设备切换和异步反馈 |
| 背包与装备 · 中等 | [PlayerState](../Source/RuneVault/VaultPlayerState.cpp) 管理堆叠、消耗、穿脱和成长 | 穿脱两次，数值应回到原点。检查另一名玩家的私有数据 | 同类装备实例、词缀、套装和交易一致性 |
| 网络同步 · 中等 | [双客户端脚本](../Scripts/VerifyDedicated.ps1)、属性复制、RPC 和拥有者条件 | 对照两端个人进度与公共分。主机正常不能证明远端正常 | 迟到、断线恢复、拒绝预测与压力测试 |
| 存档与数据驱动 · 中等 | [SaveSubsystem](../Source/RuneVault/VaultSaveSubsystem.cpp)、[物品表](../Content/Data/Items.csv)、遭遇资产 | 写空槽后再读，辨认保存字段和重建对象。检查点未保存所有世界对象 | 明确已拾取物语义、迁移样本和坏档恢复 |
| Gameplay 架构设计 · 较弱 | [规则](../Source/RuneVault/VaultGameMode.cpp)、[展示协调](../Source/RuneVault/VaultPlayerController.cpp) 集中承担多项职责 | 画一次从触碰到 HUD 的依赖图，说明为什么个人数据和队伍数据分开 | 比较两套职责划分，并通过回归证明能独立替换 |
| 商业项目实战 · 不足 | [构建脚本](../Scripts/PackageShipping.ps1)、[性能实验](../Source/RuneVault/VaultPerformance.cpp) 和[演示材料](作品演示.md) | 记录构建配置、机器、输入规模和复现步骤。局部 CPU 样本不能代表整机帧率 | 异机交付、长时间运行、版本兼容、协作与发布流程 |

## 闪避追踪

从默认键 E 或左 Alt 入手。先找 [Character](../Source/RuneVault/VaultCharacter.cpp) 的 Dash 分支。[UVaultCombatComponent](../Source/RuneVault/VaultCombatComponent.h) 本身继承 UAbilitySystemComponent（ASC，技能系统组件）。能力规范 Spec 记录角色获授的能力，Gameplay Effect（GE）描述一次属性或持续状态变化。以下按逻辑分层，网络两端的堆栈需要分开观察。

```text
InputTriggered → 检查存活与面板 → UseAction → 查找 Spec → TryActivateAbility
    → 服务端 CanActivateAbility / ActivateAbility → CommitAbility
        → 扣 20 体力，启动 1.4 秒闪避冷却
        → ExecuteAction → LaunchCharacter，授予 0.32 秒 Evading
                        → MulticastAction → OnActionPerformed → PlayAction
        → EndAbility，定时效果继续各自计时
```

1. 在 [UseAction](../Source/RuneVault/VaultCombatComponent.cpp) 观察初始化、生命和 Spec。刚加入时能力可能还没有复制到本地。角色已经在输入层拦住的请求不会到这里。
2. 在 [ActivateAbility](../Source/RuneVault/VaultAbilityAction.cpp) 比较首次成功与立即重复按键。冷却中的请求可能在激活前就被拒绝。看 CanActivateAbility 和 HandleActionRejected，别只盯成功分支。
3. 对照 ExecuteAction 和 EndAbility。闪避动作提交后就结束能力，短时标签和冷却继续生效。体力会恢复，想看准确消耗要在提交前后读值。
4. 保持默认 Q/R 布局。符文弹用 WaitDelay 等待 0.18 秒，闪避会取消带符文弹能力标签的施法。比较正常完成、打断和冷却拒绝时是否产生弹体、是否扣资源。提交早于延迟，不要预设取消会退款。
5. 现有 ASC 跟随 Pawn，技能采用 ServerOnly。冲刺的移动预测不能证明 GAS 技能也有本地预测。死亡、换层、断线时旧任务和效果怎样清理，需要分别复测。

## 进阶任务池

**启动条件**　基础版毕业后一次只选一项。P0 优先，P1 可以按兴趣调整。每项先写规则、状态归属与失败行为，再做最小改动。下表全部为待办，已有部分功能见上表。

| 编号与状态 | 设计题 | 可验收的结果 |
| --- | --- | --- |
| P0-1　待开始 | 框架、输入与移动。列出出生、死亡、换 Pawn、换层各对象的存活期，拆一项控制器职责，明确菜单、硬直、死亡的输入优先级 | 连续重试和切层后无重复绑定，移动与镜头恢复，旧对象无法继续改 UI。给出改前改后依赖图 |
| P0-2　待开始 | 战斗与动画。设计前摇、命中、后摇、取消窗口和缓冲队列，再加锁定朝向、受击方向、韧性、霸体、击退与硬直优先级 | 先只做一段攻击。窗口外无伤害，窗口内同目标只算一次，取消后无残留。用动画通知标记时间，伤害由服务器校验，专服也要通过 |
| P0-3　待开始 | 深入 GAS。比较 Pawn 与 PlayerState 持有 ASC 的代价。按小步尝试 GameplayEvent、自定义 AbilityTask、标签互斥、持续与被动 GE、叠层刷新、数据化技能和 ExecutionCalculation | 每次只验证一个改变。保存正常、打断、死亡、重生四条记录，确认无重复授予与遗留任务。对照现有 MMC 的结果，再说明更换计算方式的收益 |
| P1-1　待开始 | AI、远程敌人与新 Boss。先写寻敌、距离、丢失目标和阶段切换规则 | 障碍后不持续命中，切阶段只执行一次，中断后能复位，双人切换目标可复现 |
| P1-2　待开始 | 装备、成长、任务和数据。先定义实例标识与持久化边界，再实现套装和奖励 | 重复穿脱无叠加污染，重复提交任务不重发奖励，读旧档有明确处理结果 |
| P1-3　待开始 | 多人、预测与性能。先记录现有延迟样本，再做一个可被服务器拒绝的预测技能 | 双客户端模拟延迟与丢包，拒绝后资源、位置和表现收敛。记录断线重入、重复请求及固定负载下的耗时分布 |

## 八个独立迁移题

以自己能写设计、实现、调试和复测为完成依据。先选一题，其他题可以长期保留。

- [ ] **冰冻技能**　重复冰冻按约定刷新或叠层，解冻后恢复原移动状态。
- [ ] **远程敌人**　能保持距离，失去视线后停止攻击并重新找目标。
- [ ] **装备套装**　达到件数才激活，脱下与读档后不重复加成。
- [ ] **翻滚取消攻击**　只在允许帧取消，取消后的攻击不能再造成伤害。
- [ ] **队友倒地救援**　区分倒地、救援中、复活和全灭，两人同时救只结算一次。
- [ ] **被动吸血**　按实际有效伤害回复，避免回复事件触发递归。
- [ ] **新多阶段 Boss**　在已有阶段机制上新增不同决策，验证跨阈值、重置和死亡打断。
- [ ] **任务与奖励**　同一任务只发一次，存读档与重新连接后仍保持一致。

## 维护方法与记录

每次完成一项或发现反例，补一行并更新对应模块和任务状态。状态依次为“待开始 → 实作中 → 已验证”，出现回归改为“需复查”。证据写提交、运行方式、步骤、预期和实际。日志在本机时保留关键数值和复现命令，避免只贴其他人打不开的路径。新增结论不覆盖上面的历史评分。

| 日期 / 版本 | 项目 | 状态与结果 | 证据和下一步 |
| --- | --- | --- | --- |
| 2026-12-09 · 9f445eb | 建立玩法基线 | 有基础版实现，个人掌握程度待验证 | [历史验收](验收记录.md)含单人、地牢、联机和打包。双客户端冒烟不能独立证明预测回滚或所有受击结果。下一步 A1 |
| YYYY-MM-DD · 提交号 | 任务编号 / 模块 | 原判断 → 新判断，实际现象 | 复现步骤、运行端、预期、实测、未覆盖条件、下一步 |
