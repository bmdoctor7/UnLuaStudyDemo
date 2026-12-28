# GASBlaster FFA Multiplayer Shooter Demo (UE GAS + UnLua)

参考 `MultiPlayerNetGame (Blaster)` 设计的个人无阵营（Free-For-All）多人联机射击小 Demo，结合 **Unreal Engine Gameplay Ability System (GAS)** 与 **UnLua**，使用 UE 内置模板地图与基础几何体构建，所有代码与资源完全独立存放。

## 独立目录结构

- C++ 头文件: `Source/StudyDemo/Public/GASBlaster/`
- C++ 实现与自动化测试: `Source/StudyDemo/Private/GASBlaster/`
- UnLua 脚本: `Content/Script/GASBlaster/`
- UE 地图与输入资产: `Content/GASBlaster/`
  - FFA 竞技场地图: `/Game/GASBlaster/Maps/L_GASBlaster_FFA` (基于 `/Engine/Maps/Templates/Template_Default`)
  - EnhancedInput 资产: `/Game/GASBlaster/Input/IMC_GASBlaster` & `IA_GASBlaster_*`

## 核心架构对照 (Blaster -> GAS + UnLua)

| Blaster 原功能 | 本 Demo 实现方式 |
| --- | --- |
| Health / Shield / Speed / Jump | `UGASBlasterAttributeSet` + `UGASBlasterAbilitySystemComponent` (挂载在 `AGASBlasterPlayerState`，`Mixed` 复制模式) |
| Shield 先吸收伤害，溢出扣血 | `UGASBlasterAttributeSet::PostGameplayEffectExecute` 处理 `IncomingDamage` Meta-Attribute |
| Heal / Shield / Speed / Jump Buff | Native `UGameplayEffect`: `UGE_BlasterHeal`, `UGE_BlasterShield`, `UGE_BlasterSpeedBuff` (`State.Buff.Speed`), `UGE_BlasterJumpBuff` (`State.Buff.Jump`) |
| 开火 / 换弹 / 瞄准 / 投掷手雷 | GAS `UGameplayAbility` + UnLua 钩子: `UGA_BlasterFire`, `UGA_BlasterReload`, `UGA_BlasterAim`, `UGA_BlasterThrowGrenade` (带 GAS 5s 冷却 `Cooldown.Combat.Grenade`) |
| 武器数值、比赛规则、伤害公式、HUD 文案 | UnLua 热更脚本: `Config/WeaponConfig.lua`, `Config/MatchConfig.lua`, `GameMode/BlasterGameMode.lua`, `GAS/*.lua`, `UI/BlasterHUDController.lua` |
| UI 分层架构 (参考 Lyra CommonUI) | 极简 3 控件 CommonUI：`UGASBlasterPrimaryLayout` (`UI.Layer.Game` + `UI.Layer.Menu`)、`UGASBlasterHUDLayout` (战斗 HUD & 动态准星)、`UGASBlasterPauseMenu` (模态暂停菜单与输入路由切换) |
| 个人无阵营对战流程 | `AGASBlasterGameMode` (`WaitingToStart` -> `InProgress` -> `Cooldown` -> `RestartGame`), 服务端时间同步, `TopScoringPlayers` 领跑皇冠, 击杀播报与自动重生 |

## 如何运行

1. 在 Unreal Editor 中打开地图 `/Game/GASBlaster/Maps/L_GASBlaster_FFA`。
2. **多人联机测试 (推荐)**: 在 Play 按钮下拉菜单设置 `Number of Players = 2`（或更多），`Net Mode = Play As Listen Server`，点击 Play 即可体验完整 FFA 多人对战。
3. **单人快速体验**: 直接点击 Play，竞技场内置 2 个带独立 GAS 组件的几何体靶子（`GAS_TargetDummy`）、3 把武器拾取点与 5 个 Buff 刷新点，可立即测试开火、爆头、护盾吸收、手雷爆炸、换弹与拾取效果。

## 操作按键

- `W A S D`: 移动
- `Mouse`: 视角瞄准
- `Space`: 跳跃
- `C` / `Left Ctrl`: 蹲伏
- `Left Mouse Button`: 开火 (全自动/霰弹/弹道等离子)
- `Right Mouse Button`: 瞄准 (FOV 缩放 + GAS `UGE_BlasterAimSlow`)
- `R`: 换弹 (GAS `State.Combat.Reloading` 标签期间阻塞开火)
- `E`: 拾取地面武器 / 主副武器切换
- `G`: 投掷弹跳手雷 (GAS `Cooldown.Combat.Grenade` 冷却)
- `V`: 切换第三人称 / 第一人称视角
- `P` / `Esc`: 打开 / 关闭 CommonUI 暂停菜单（验证 `UI.Layer.Menu` 压栈与 `Game <-> Menu` 输入路由切换）
