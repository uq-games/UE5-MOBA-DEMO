# MobaDemo Phase 2B 学习交接

本文供后续精读源码、做 Code Review 和准备 UE 客户端及联机面试。先读 [AGENTS.md](../../AGENTS.md)、[Phase 2A 审查记录](../Backlog/AI_Phase2A_CodeReview_Issues.md) 和 [相机与英雄解耦](../Backlog/Camera_Decoupling_And_Death_Spectate.md)。以下路径均以当前源码为准。每次讲解一条链路，先让开发者复述客户端和服务端各自负责的步骤，再讨论异常时序。

## 一、审查时先验证的边界

- 英雄的 ASC 和 AttributeSet 由 `AMobaPlayerState` 持有，死亡与复活都沿用当前 Pawn 和 ASC。客户端通过 `OnRep_PlayerState` 接上已有属性与标签监听。
- `State.CrowdControl.Stun` 拦截自主加速度。死亡由服务端切换移动模式，复活时恢复，两个状态的退出机制分别核查。
- `HandleDeath` 只结算一次 K/D。检查 `PlayerState` 的复活定时器、弱 Pawn 引用和退出时清理，以及 `OnRep_` 在服务端显式调用的位置。
- 检查伤害 Cue 的 `RawMagnitude` 从哪里来，同时沿 Cue Actor、Slate 属性和纹理引用梳理退出 PIE 时的清理顺序。
- 检查右键追击只有一次成功激活。角色转向仍走 GAS TargetData，命中距离、阵营和伤害由服务器重新判定。

## 二、按真实运行链路精读

| 主题 | 运行链路 | 复述要点 |
|---|---|---|
| 死亡与复活 | `PostGameplayEffectExecute` → `HandleDeath` → `OnDeathConfirmed` → GameMode → `ScheduleRespawn` → `RespawnAt` | 在死亡时记录哪几项碰撞响应？Instant GE 怎样从目标抓取当前最大生命与最大法力？为何只清理由本次死亡持有的 GE 与 Loose Tag？ |
| 屏幕战斗 HUD | 本地 Controller 创建 `UMobaHUDWidget` → PlayerState 与 ASC → GameState 名单和比分委托 | 为什么自身属性和蓝红比分走不同的数据来源？冷却标签已存在但持续 GE 尚未到齐时 HUD 如何显示？ |
| 右键追击 | `OnMoveStarted` → `TraceCombatCursor` → `UpdateChase` → `UpdatePathToLocation` → GAS 普攻 | 为什么使用目标弱引用？路径仍可沿用 Phase 1 的局部路径与大范围导航投影。松开鼠标后，已点击目标如何继续追击？ |
| 命中与控制 | `IncomingDamage` → 护甲结算 → Hit Cue → 客户端伤害数字。Stun GE → 标签监听 → 选择性取消技能 | 为什么持续眩晕和受击瞬发 Cue 的生命周期不同？击飞期间为什么仍允许角色改变高度？ |
| 瞄准与预览 | 按下 Q → `UpdateSkillQPreview` → 本地 Decal。松开 Q → GAS 激活 → `TargetData` | Decal 圆心与真实 Q 判定怎样共享同一组技能参数？何处把世界位置转成水平单位向量？ |

源码入口从 [MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp)、[MobaPlayerState.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp)、[MobaHUDWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHUDWidget.cpp) 和 [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) 开始。向下追踪时再读 [MobaAttributeSet.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp)、[MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp) 和 [MobaCharacterMovementComponent.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterMovementComponent.cpp)。

## 三、模拟面试

1. 用同一个 Pawn 复活时，客户端依据哪两个信号恢复角色表现和移动？信号先后抵达会发生什么？
2. 如果玩家死亡后掉线或换了 Pawn，旧定时器回调为什么无法把新 Pawn 送回泉水？
3. 简述 GAS 的 Mixed 复制。为什么敌方头顶可看到蓝量，Q 冷却倒计时却由拥有者读取自己的持续 GE？
4. 主控客户端可提交移动加速度。服务端在哪个引擎路径上也会做眩晕约束？为什么不在眩晕结束时写回 `MOVE_Walking`？
5. 一个 40 HP 目标受到护甲折算后本可造成 50 点的攻击。飘字显示什么，谁负责生成，网络上发送了哪些已有数据？
6. 为什么点击敌人后移动鼠标也不会把这次追击普攻改成当前鼠标方向？服务器又为何仍可能判定挥空？
7. 解释 `SImage`、共享画刷、强纹理引用和弱 World 引用各自负责的生命周期。

## 四、轻量复习实验

1. 在双客户端 PIE 对蓝方扣蓝后击杀红方，观察 Q 冷却、红方的复活倒计时和两个屏幕比分。等待复活后确认红方的位置与血蓝。
2. 分别在锁定相机和自由相机下重复一次。记录死亡观战阶段和复活后的相机位置，再按空格核对回锁。
3. 右键点击射程外的敌人。自动移动途中分别按 S 和点地，然后第三次让它走到射程内。对照右键地面时的普通导航。
4. 按住 Q 移动光标，同屏观察方向指示。释放后再次按住，在冷却期间尝试右键走位。分别读 `GetCombatAimDirection` 和 `TryActivateHeroAbilityByTag` 的提前返回条件。

## 五、默认装配

- `BP_MobaGamemode` 复用原生 5 秒复活定时，`UMobaRespawnRestoreEffect` 提供 Instant 恢复。地图的 `PlayerStartTag` 兼容 `Team_Blue`、`Team_Red` 与点分标签。
- `BP_PlayerController` 默认使用原生 `UMobaHUDWidget`。Q 复用原来的 Digital Action，按住预瞄、松开施放。范围 Decal 复用 `M_MobaMoveFeedback`。
- `GCN_Combat_Hit` 继续使用 Phase 2A 火花贴图，原生 Cue 会在存在正数伤害时另起本地数字。眩晕保持由 `GE_Status_Stun` 管理持续 Cue。
- Q 命中帧发布 `GameplayCue.Combat.SkillQImpact`。角色在各客户端生成落地粒子和半径与判定一致的短闪环，根据与本地玩家的阵营关系选蓝或红。火花和落地粒子沿用工程已有 Cascade 模板，使用 UE 5.9 的 `CascadeRuntime` 与 `UCascadeFunctionLibrary`。
- 表现设计参考《王者荣耀》的战场阅读顺序。先明确施法范围，再通过短时的外圈和粒子强调生效帧。 [战场信息优化公告](https://www.taptap.cn/moment/15212728088002635)

## 六、验收记录

2026-12-07 在 `L_Mojia1v1` 实测一台 Dedicated Server 和两个客户端的 PIE 会话，共 35 项通过。脚本通过 Enhanced Input 和实际光标射线驱动技能及寻路，在临时测试世界摆位。红方的最大生命和法力临时调为 720/360，以验证复活 GE 读取当前上限。服务器与两个客户端得到同一复活截止时间，红、蓝方分别验证了锁定和自由视角下的复活行为。

- Q 在护甲 20 时扣除 126.67，双方各收到一条数字。一次普攻击杀仅余 40 HP 的目标时，双方显示 40。
- Q 冷却和缺蓝两种情况下均继续执行原右键路线。眩晕期间普攻前摇被取消，服务端 Launch 仍使英雄进入下落移动。
- Q 环在两个客户端使用相同的 200 cm 前向偏移和 300 cm 半径。材质的显示半径按 `M_MobaMoveFeedback` 的环形遮罩校准。落地粒子和表现 Actor 都在客户端回收。

日志位于 `Saved/Logs/Phase2B-2P-PIE.log`。战斗截图位于 `Saved/Screenshots/WindowsEditor/Phase2B-QImpact00000.png`。
