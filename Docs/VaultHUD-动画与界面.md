# 第一次跟进输入、界面与动画

本练习面向会写 C++、第一次用 UE 的读者。建议先在 [CodexPickup 拾取练习](../Course/Projects/拾取项目课程.md) 完成 0/3 到 3/3，再用 RuneVault 检查同一条输入、状态和显示链。下文的按键、资产和函数对应 RuneVault。

## 第一次从编辑器运行

1. 双击 `RuneVault.uproject`，首次弹出模块构建提示时按[工程首页](../README.md)处理。编辑器打开的 Entry 地图在运行前是空的。点击工具栏的 **Play**，`AVaultGameMode::StartPlay` 调用 `StartFloor`，地牢才由 `AVaultDungeon::BuildFloor` 生成。
2. 点击游戏画面取得焦点。按 W 移动、移动鼠标转镜头、按 V 蹲下再站起。按 Tab 打开背包，鼠标应该出现；背包打开期间会拦截 WASD 和转镜头。再按 Tab 应回到游戏。RuneVault 使用 Esc 打开设置或关闭当前面板，结束 PIE（编辑器内运行）请点工具栏的 **Stop**。鼠标被场景捕获时，按 Shift+F1 可先取回编辑器光标。
3. 从编辑器底部打开 **Output Log**，搜索 `RuneVault mode running`。同一次运行还应出现 `Vault input assets: 26 actions, explore + menu` 和 `RuneVault HUD created: class=WBP_VaultHUD_C designer bindings=yes`。地牢出现但某项日志缺少时，按下文分别检查输入或 HUD。

[默认地图](../Config/DefaultEngine.ini) · [运行入口 StartPlay 和 StartFloor](../Source/RuneVault/VaultGameMode.cpp) · [已有打包验收](验收记录.md)

## 练习一　换一个输入键

1. 结束 PIE。打开 **Content Drawer**（Ctrl+Space），从 **Content → Course → Input** 打开 `IMC_Explore`。在映射列表找到 `IA_Crouch` 对应的 V，将 V 临时改成未用的 B，保存资产。
2. 重新 Play，在入口检查 B 是否能切换站立和蹲伏，以及 V 是否不再触发。完成后把映射还原为 V 并保存。此练习只改输入资产，C++ 处理函数仍然相同。
3. 在源码中按这个顺序追踪一次。若输入无响应，先核对游戏是否获焦点、角色生命是否大于 0、是否仍开着面板，再检查资产名称和映射。

```text
物理按键 → IMC_Explore → IA_Crouch → 本地玩家增强输入
        → AVaultCharacter::InputTriggered → Crouch / UnCrouch
```

`AVaultCharacter::BuildInput` 用 `IA_` 后的名称识别控制枚举。`PawnClientRestart` 为当前本地玩家同时添加 `IMC_Explore`（优先级 0）与 `IMC_Menu`（优先级 10），`SetupPlayerInputComponent` 绑定事件。两套 Context 在菜单开关时持续有效。焦点由 Widget 管理，玩法动作还要通过 `BlocksGameplayInput`。地牢中 F5 保存、F6 换槽、F9 读取。打开设置后使用对应按钮。允许单人读档的败局界面另有 F6 换槽入口。

第 07 章的独立案例用 `IMC_Default`、一个 Axis2D 移动动作、左 Ctrl 蹲伏和 E 扫掠交互。RuneVault 的移动分为两个 Axis1D，V 蹲伏、G 主动拾取，E 用于闪避。练习 G 拾取时，保持角色碰撞体尚未接触物品，转动镜头对准 2.6 米内无遮挡的物品，再按 G。距离太近会先触发自动拾取。

[RuneVault 输入与主动拾取源码](../Source/RuneVault/VaultCharacter.cpp) · [第 07 章独立案例](../Course/07-输入系统/04-章节案例.md)

## 练习二　让真实游戏数据显示在蓝图控件上

1. 结束 PIE。在 **Content → Course** 打开 `WBP_VaultHUD`，切到 **Designer**，在 **Hierarchy** 选中 `HealthBar`。在 **Details** 中查找 **Fill Color and Opacity**，临时改成一种明显不同的颜色。点 **Compile** 和 **Save**。
2. 重新 Play，左下生命条应显示新颜色。受一次守卫或陷阱伤害，生命数字和填充比例应下降。施放治疗或使用消耗品后应回升。HUD 还会短暂显示生命变化浮字。核对颜色来自设计器，百分比和文字来自实时状态。完成后还原颜色。
3. 再按 Tab 开背包，对照 `UVaultWidget::RebuildInventory`。左上目标和左下进度条来自设计器。背包格子、设置和败局按钮由同一个原生 Widget 在运行时创建。缩小游戏窗口后，检查锚定四角的元素是否仍在屏内。

```text
技能或受伤 → 战斗组件属性变化 → AVaultPlayerController::RefreshHUD
          → FVaultHUDSnapshot → AVaultHUD::SetSnapshot
          → UVaultWidget::Present / UpdateStats → 已上屏的控件
```

`AVaultHUD::EnsureWidget` 创建本地实例并调用 `AddToPlayerScreen`。`UVaultWidget::BindHUDTree` 接收 `BindWidgetOptional` 命名控件，并按名称找到三根资源条。生成器会保留现有 `WBP_VaultHUD`。改 `BuildHUDTree` 中的默认颜色只影响原生回退或新生成的蓝图，练习应改实际使用的设计器资产。想跟踪实时值，在 `RefreshHUD` 或 `UpdateStats` 加断点，查看控制器生成的快照。

第 08 章的独立案例把 HUD、背包和主菜单拆成三个 WBP，由 `UIManager` 管理，且允许背包打开时继续移动。RuneVault 使用一个 HUD 根 WBP，背包和地图会挡住本地角色控制。单人设置与主菜单暂停世界，联机时其他玩家仍可继续行动。

[HUD 创建](../Source/RuneVault/VaultHUD.cpp) · [本地数据汇总](../Source/RuneVault/VaultPlayerController.cpp) · [控件更新](../Source/RuneVault/VaultWidget.cpp) · [第 08 章独立案例](../Course/08-UI系统/04-章节案例.md)

## 练习三　区分移动姿势、攻击时间轴与伤害

1. 打开 **Content → Course → Animation → ABP_VaultExplorer**，进入 **AnimGraph**。展开状态机查看地面、腾空和倒地分支。另开同目录的 `BS_VaultGroundSpeed`，移动预览采样点，比较速度轴上的待机、走路和跑步。三个样本位置为 0、185、460 cm/s。
2. 运行 PIE，在动画蓝图工具栏的调试对象下拉框选中正在运行的玩家实例。观看角色待机、按 W、按 Shift+W 和起跳时的姿势。源头是 `UVaultCourseAnimInstance::NativeUpdateAnimation`，它用 `TryGetPawnOwner` 读取速度和下落状态。满速 W 已能达到跑步样本。要单独看走路序列，用 Blend Space 的 185 cm/s 预览点。
3. 结束 PIE，打开同目录的 `AM_VaultMelee`，找到通知轨上的 `VaultFeedback`。记下原位置，再把通知拖向时间轴后段，保存后 Play，点鼠标左键比较声光提示与手部动作的相对时点。可以先朝空处挥击，再对敌人试一次。正常左键读取此 Montage。要比较动态蒙太奇的通知时点，可改 `GetCueStyle` 里符文弹的 `NotifyRatio`，重编译后发射符文弹。完成后还原改动。

```text
移动 → MovementComponent → AnimInstance → AnimGraph / Blend Space → 姿势
技能 → GAS 权威结果 ┬→ 伤害、消耗、冷却
                   └→ 表现信号 → Montage → Notify → 本地声光
```

`UVaultAnimMotionComponent::AttachVisual` 加载 AnimBP 并赋给网格。若加载不到 AnimBP，则用原生 SingleNode 实例。`GetOrCreateMontage` 优先加载轻击资产，为其他带动作的技能生成动态 Montage。移动通知只改变提示时点。权威伤害由技能逻辑执行，声音和灯光从 `UVaultAnimNotify::Notify` 进入 `EmitNotify`。第 09 章独立案例中的按武器选序列、通知内伤害检测和上下身分层是独立练法。

[动画运行时代码](../Source/RuneVault/VaultAnim.cpp) · [动画资产生成器](../Source/RuneVaultCourseEditor/VaultAnimAssets.cpp) · [第 09 章独立案例](../Course/09-动画系统/04-章节案例.md)

## 验收

- [ ] 改 B 后用 B 蹲伏，恢复 V 后原按键生效。
- [ ] 蓝图颜色改变后血条填充仍随生命值变化。
- [ ] 走、跑、起跳、落地时能解释姿势从哪里来，并找得到正在运行的动画实例。
- [ ] 移动轻击通知后能分辨声光时点和权威伤害。自动烟测覆盖 HUD 命名绑定、跑步状态与菜单后控制恢复。动作品质、音量听感和实体手柄需要人工检查。
