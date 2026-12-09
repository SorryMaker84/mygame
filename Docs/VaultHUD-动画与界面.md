# 界面与动画实作

## 运行时检查

1. 进入地牢后移动、冲刺和跳跃，确认脚步节奏以及待机、走路、奔跑、腾空姿势。
2. 使用轻击、重击或法术，观察角色动作及落在动作中间的短暂光效和提示音。确认血量、法力、耐力与技能冷却随玩法更新。
3. 按 Tab 打开物品栏。检查物品使用与装备按钮、角色加点、地图标记和设置。地图中的外墙、分隔墙和符文门与关卡布局对应。按 Esc 或 Tab 关闭界面，确认恢复镜头与移动控制。
4. 联机时观察另一名玩家。同一技能的权威效果只有一次，动作表现会在客户端上播放。

## 对照章节

| 章节 | 源码入口 | 可修改的练习 |
| --- | --- | --- |
| 06 蓝图交互 | [VaultHUD.h](../Source/RuneVault/VaultHUD.h)、[VaultAnim.h](../Source/RuneVault/VaultAnim.h) | 在蓝图读取 HUD 快照字段，绑定 OnActionNotify 发出表现反馈 |
| 08 UI | [VaultWidget.cpp](../Source/RuneVault/VaultWidget.cpp) | 修改生命条颜色，再用快照值验证界面更新。缩放窗口检查四角锚点 |
| 09 动画 | [VaultAnim.cpp](../Source/RuneVault/VaultAnim.cpp) | 将 GetCueStyle 中某一动作的 NotifyRatio 改为 0.5，观察声音和光效的时机变化 |
| 12 网络 | [VaultAnim.h](../Source/RuneVault/VaultAnim.h) | 连续触发同一动作，在另一客户端观察 Cue.Sequence 的更新 |
| 14 GAS | [VaultHUD.h](../Source/RuneVault/VaultHUD.h) | 从 ASC 活跃效果读取冷却，比较冷却结束与技能完全可用的条件 |

AVaultHUD 接收本地控制器整理的快照。各面板通过按钮向控制器发出请求。库存、属性与存档的实际操作仍由玩法层验证。单机设置页暂停玩法。关闭设置页或切换到其它标签后恢复。联机菜单保持世界运行，便于其他玩家继续行动。

`WBP_VaultHUD` 提供设计器布局，`UVaultWidget` 绑定命名控件并在运行时填充面板。`ABP_VaultExplorer` 继承 `UVaultCourseAnimInstance`，地面状态从 `GroundSpeed` 驱动 `BS_VaultGroundSpeed`，下落和倒地由状态机过渡。打开 `AM_VaultMelee` 可以编辑动作通知。其他动作沿用动态蒙太奇，单资源实例保留为回退路径。通知只负责提示音和光效。能力的伤害、消耗和冷却由权威逻辑处理，专用服务器无需更新骨骼姿势。

Content/Characters/Mannequins 使用 UE 5.8 安装目录模板提供的人形网格、材质、骨架及动画。保留原包路径以便加载模板依赖，玩法、界面和动画驱动由本项目的 C++ 源码实现。
