# Rune Vault · 符文地牢

用 UE 5.8.3 C++ 完成一个第三人称地牢探索项目。你可以单人闯关，也可以在局域网与最多三名队友合作。找钥匙打开内门，击败守卫和 Boss，升级换装后进入下一层。第二层的守护者被击败后，穿过出口完成本轮。

## 从零开始学 UE C++

已有 C++ 基础，先打开 [17 关实作主线](Workshop/README.md)，在仓库外从空工程开始。按 [学习大纲](Docs/学习大纲.md) 穿插调试与读改练习。[验证范围](Workshop/验证.md) 列出自动检查与手测的分界。每关都有可以当场验证的结果。学完基础版后，再从 [Gameplay 持续评估与进阶计划](Docs/Gameplay持续评估.md) 选一项独立实现。

[课程库](Course/README.md) 包含 74 节专题和两个独立练习。仓库根目录的 `Course/` 存放教材，编辑器中的 `/Game/Course` 对应主工程的 `Content/Course/` 资产。两个 .uproject 分别构建，学到哪个就打开哪个。

## 开始游玩

![符文地牢实机画面](Docs/Screenshots/RuneVault-HUD.png)

本仓库包含 UE 5.8.3 开发工程、游戏资源与教学文档。请将仓库克隆到名为 RuneVault 的目录，安装 UE 5.8 和 Visual Studio 的 C++ 游戏开发工具后打开工程。

```powershell
git clone https://github.com/SorryMaker84/mygame.git RuneVault
cd RuneVault
```

编译产物、玩家存档和本地测试日志不随仓库分发。使用 [验证脚本](Scripts/Verify.ps1) 的 `-Package` 参数生成 Development 版，或运行 [Shipping 打包脚本](Scripts/PackageShipping.ps1)。分享打包版时请保留整个 Windows 目录。在仓库根目录运行 `pwsh -File .\Scripts\AuditCourse.ps1` 可重新生成课程索引。

在 Windows 双击 [RuneVault.uproject](RuneVault.uproject)，用 UE 5.8.3 打开。初次打开时接受模块构建提示，然后单击工具栏的 **Play**。地图主体由 C++ 在运行时生成，编辑器里的静态关卡为空是正常的。

引擎安装路径不同或模块构建失败时，在工程目录运行 PowerShell。

```powershell
& 'C:\Program Files\Epic Games\UE_5.8\Engine\Build\BatchFiles\Build.bat' RuneVaultEditor Win64 Development "-Project=$PWD\RuneVault.uproject" -WaitMutex -NoHotReload
```

项目随附可打开的资产。若从仅包含源码的副本恢复，用 [验证脚本](Scripts/Verify.ps1) 重新生成课程蓝图和物品数据资产。

| 操作 | 按键 |
| --- | --- |
| 移动、镜头、缩放 | WASD、鼠标、滚轮 |
| 跳跃、跑步、切换蹲伏 | Space、左 Shift、V |
| 主动拾取 | 面向 2.6 米内无遮挡的物品按 G，也可直接走近 |
| 单人检查点 | F5 保存，F6 换槽，F9 读取。快捷键在地牢中使用，设置页请点按钮 |
| 三段轻击、重击 | 鼠标左键连续点按、鼠标右键。两次轻击命中后接重击可挑飞 |
| 符文弹、闪避、治疗、格挡 | Q、E 或左 Alt、R、F 或左 Ctrl |
| 背包、角色、地图、设置 | Tab、C、M、Esc。单人设置菜单会暂停游戏 |
| 使用对应背包槽位的消耗品 | 1–4 |

手柄左摇杆移动、右摇杆转镜头。扳机分别轻击和重击，面键可跳跃、发射符文弹、闪避和治疗，左肩键格挡，右肩键打开背包。菜单也可以用鼠标操作。

**第一次游玩**　先按 C 选职业。探索者攻防均衡，守卫减少 18% 受到的伤害、降低 10% 输出，术士增加 20% 输出、额外承受 12% 伤害。这些是未计装备和加点的初始值。获得经验前可回到起始区域更换。V 蹲伏时，在守卫视野外更容易隐蔽，释放技能会发出声响。Esc 设置页可调整总音量、分辨率、鼠标灵敏度，互换 Q 和 R 对应的技能，或进入主菜单。启动参数 `-VaultMainMenu` 可直接进入主菜单。

技能有资源成本和冷却。符文弹有 0.18 秒施法前摇，闪避或硬直可打断施法。它和治疗术共用 0.45 秒的短冷却。格挡最初的短窗口可以完全抵挡直接伤害。符文弹会被墙体和关闭的门挡住。已生效的灼烧会持续扣血，直到状态到期。背包中选择武器或护甲即可穿脱。级别提升后在角色面板分配属性点。小地图随探索标出房间。单人模式可在设置中写入或载入当前层的检查点。三个手动槽互相独立，一号槽沿用原来的文件。进入第二层时另写只读自动槽。要恢复自动进度，可在设置里切换到自动槽后读取。普通检查点按本轮种子重建当前层，再恢复成长、装备、资源和队伍积分。载入通关存档时保留已清空的地牢。

队伍全员倒下时会显示失败界面。单人可以按 F6 切换存档，直接重试或载入检查点，联机由主机重试。

## 两人联机

在编辑器中将 Play 的玩家数设为 2，Net Mode 设为 **Play As Listen Server**。两名玩家共同推进楼层，每位玩家各有背包。主机可重开本轮。检查点保存限定于单人模式。

在两个 Development 程序间联机时，主机打开控制台执行 HostVault。另一台机器执行 JoinVault 127.0.0.1（同一台电脑），或将地址替换为主机的局域网 IPv4。项目默认监听 UDP 7777。Shipping 版可使用启动参数连接。

## 课程与复测

在内容浏览器打开 `/Game/Course`。先看 Input 下的两个映射上下文，再看 WBP_VaultHUD、Animation 下的 ABP_VaultExplorer、BT_VaultGuard 及 BB_VaultGuard。怪物参数在 DT_VaultMonsters，DA_VaultEncounter 控制生成点偏移范围。地牢有固定墙体，敌人与部分物品的位置按本轮种子变化。

额外练习可在开发版控制台执行 `Vault.BulletLab`。本机运行 [独立服务端与双客户端验证](Scripts/VerifyDedicated.ps1) 时加 `-SimulateLag` 可模拟延迟与丢包。[Shipping 打包脚本](Scripts/PackageShipping.ps1) 归档到单独目录，保留 Development 测试包。

- [74 节课的课文与工程入口](Docs/课节索引.md) · [CSV](Docs/课程入口.csv) · [入口核查脚本](Scripts/AuditCourse.ps1)
- [作品演示与复盘](Docs/作品演示.md)
- [CodexTeach 逐章覆盖检查](Docs/教学对照.md)
- [技术架构与读代码顺序](Docs/架构与调试.md)
- [地牢、AI 和碰撞专项](Docs/VaultDungeon.md)
- [UI 和动画专项](Docs/VaultHUD-%E5%8A%A8%E7%94%BB%E4%B8%8E%E7%95%8C%E9%9D%A2.md)
- [本机验收记录](Docs/%E9%AA%8C%E6%94%B6%E8%AE%B0%E5%BD%95.md)
- [自动验证脚本](Scripts/Verify.ps1)

在项目目录运行 Scripts/Verify.ps1 检查源码构建、课程资产、单人循环、AI、性能采样与两个进程的联机复制。加 Visual 参数会验证真实 RHI 下的角色输入、跑步动画和暂停菜单，并生成截图。加 Package 参数会生成 Windows Development 包，并在打包版复跑单人场景。日志位于 Saved/Verification，性能 CSV 位于 Saved/Profiling。脚本使用独立自动化存档槽。

角色网格和动画来自本机 UE 第三人称模板的 Mannequin 资源，保留包路径以兼容其骨架和动画依赖。地牢、UI、技能和数据由本工程构建。

## 本地安装与更新

使用 PowerShell 7 执行 `Scripts/InstallLocal.ps1`。默认读取 Shipping 目录，复制到当前用户的 Programs/RuneVault。指定 `-Destination` 可以改选空目录。再次运行时只更新哈希不同的文件。加 `-VerifyOnly` 只校验。安装过程跳过调试符号与 Saved 目录，不清理旧文件。发布新版本时如有旧资源需要移除，使用新的空目录安装并先备份原存档。脚本不联网，不注册系统服务。
