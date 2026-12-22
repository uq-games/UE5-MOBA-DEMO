# 1.0 源码复核索引

[架构报告](Architecture_Audit_Report.md) · [生成审计明细的脚本](../../Scripts/Audit20Architecture.py) · [本机逐文件记录](../../Saved/Phase20_Verification/Architecture.json)

覆盖 254 个文件，按文件主名合并为 144 行。文件链接后的数字是物理行数，包含空行和注释。注册点按源码中的 Add 语句统计，循环中的一次 Add 可能订阅多个属性。复制字段按声明所在头文件统计。

本表记录审阅关注点。运行时结论的范围以对应场景、断言和原始日志为准。对未挂入当前英雄授予表的旧蓝图，不声称验证了所有行为。

## Target 与模块构建规则

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaDemo.Build.cs](../../Source/MobaDemo/MobaDemo.Build.cs) 33 | — | — | 公开只暴露运行所需的 UE 模块，渲染和 Slate 实现保留在私有依赖中。 |
| [MobaDemo.Target.cs](../../Source/MobaDemo.Target.cs) 12 | — | — | 游戏只装入 MobaDemo。检查 Game 类型、Latest 构建与包含顺序。 |
| [MobaDemoEditor.Target.cs](../../Source/MobaDemoEditor.Target.cs) 13 | — | — | 编辑器再引入 MobaTools。运行时模块无需依赖编辑器。 |
| [MobaDemoServer.Target.cs](../../Source/MobaDemoServer.Target.cs) 12 | — | — | Server 类型和运行模块声明完整。是否有可用工具链另查 UBT 实测。 |
| [MobaTools.Build.cs](../../Source/MobaTools/MobaTools.Build.cs) 12 | — | — | 编辑器依赖均为本模块私有。允许工具依赖运行模块，禁止逆向链接。 |

## 运行模块和原生标签

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaDemo.cpp](../../Source/MobaDemo/MobaDemo.cpp) 29 | — | — | 运行模块启动与关闭配对。Development 探针在退出时撤销 Ticker。 |
| [MobaGameplayTags.h](../../Source/MobaDemo/Public/MobaGameplayTags.h) 160 · [MobaGameplayTags.cpp](../../Source/MobaDemo/Private/MobaGameplayTags.cpp) 172 | — | — | 原生标签和移动、施法、回城阻塞集合集中定义。持续表现保持 GameplayCue 前缀，受限状态使用同一清单。 |

## AI

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaHeroAIController.h](../../Source/MobaDemo/Public/AI/MobaHeroAIController.h) 53 · [MobaHeroAIController.cpp](../../Source/MobaDemo/Private/AI/MobaHeroAIController.cpp) 309 | — | — | 视野成立后再读取目标。转向、危险区和 MoveToLocation 留在服务端，失效目标即时重验。 |
| [MobaHeroBotCombat.cpp](../../Source/MobaDemo/Private/AI/MobaHeroBotCombat.cpp) 139 | — | — | 解释英雄给出的排序与延迟动作。技能决定蓄力瞄点，英雄返回撤退输入。控制器重验视野与危险区。 |
| [MobaHeroBotNodes.h](../../Source/MobaDemo/Public/AI/MobaHeroBotNodes.h) 53 · [MobaHeroBotNodes.cpp](../../Source/MobaDemo/Private/AI/MobaHeroBotNodes.cpp) 57 | — | — | 服务和任务通过拥有树的控制器执行。共享节点不跨 Pawn 缓存战斗状态。 |
| [MobaLaneNodes.h](../../Source/MobaDemo/Public/AI/MobaLaneNodes.h) 67 · [MobaLaneNodes.cpp](../../Source/MobaDemo/Private/AI/MobaLaneNodes.cpp) 66 | — | — | 服务刷新黑板，阻塞、攻击与推进由装饰器分流。保持 0.15 秒刷新周期。 |
| [MobaMinionAIController.h](../../Source/MobaDemo/Public/AI/MobaMinionAIController.h) 58 · [MobaMinionAIController.cpp](../../Source/MobaDemo/Private/AI/MobaMinionAIController.cpp) 315 | — | 1 | 解绑受伤广播并强制停止旧树。守塔扇形点、向前绕障和建筑兜底仍由兵线控制器负责。 |
| [MobaNeutralAIController.h](../../Source/MobaDemo/Public/AI/MobaNeutralAIController.h) 47 · [MobaNeutralAIController.cpp](../../Source/MobaDemo/Private/AI/MobaNeutralAIController.cpp) 221 | — | 1 | 独立处理仇恨、耐心、丢视野和返回。OnUnPossess 清理目标和伤害订阅。 |
| [MobaNeutralCamp.h](../../Source/MobaDemo/Public/AI/MobaNeutralCamp.h) 54 · [MobaNeutralCamp.cpp](../../Source/MobaDemo/Private/AI/MobaNeutralCamp.cpp) 124 | 4 | 1 | 锚点只初始化一次。野怪复制三项耐心状态，营地生成、重生时钟和死亡订阅在服务端。 |
| [MobaNeutralNodes.h](../../Source/MobaDemo/Public/AI/MobaNeutralNodes.h) 56 · [MobaNeutralNodes.cpp](../../Source/MobaDemo/Private/AI/MobaNeutralNodes.cpp) 61 | — | — | 黑板驱动警戒、追击、攻击、返回。只调用当前控制器，避免共享节点保存 Actor。 |

## AbilitySystem

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaAbilityCharges.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAbilityCharges.h) 39 · [MobaAbilityCharges.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAbilityCharges.cpp) 69 | 2 | — | 储量与本轮周期仅发给拥有者。服务端计时，HUD 按同步时间显示进度。 |
| [MobaAbilitySystemComponent.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAbilitySystemComponent.h) 51 · [MobaAbilitySystemComponent.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAbilitySystemComponent.cpp) 177 | — | — | 按输入标签搜索已授予规格。保留激活与费用、冷却查询的边界。 |
| [MobaAbilityTargeting.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaAbilityTargeting.cpp) 96 | — | — | 把可见目标选择、区域接触和远程普攻发射集中到能力查询实现。盲打范围技能保持原语义。 |
| [MobaAttributeSet.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAttributeSet.h) 136 · [MobaAttributeSet.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp) 282 | 15 | — | IncomingDamage 不复制。服务端按护盾与生命结算，通知归属和死亡。15 项普通属性检查 Always 及 GAS 通知。 |
| [MobaGA_AreaImpact.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_AreaImpact.h) 36 · [MobaGA_AreaImpact.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_AreaImpact.cpp) 98 | — | — | 按区域去重，施加连带效果前重新确认目标和 Avatar，防止死亡或移交后继续结算。 |
| [MobaGA_BasicAttack.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_BasicAttack.h) 17 · [MobaGA_BasicAttack.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_BasicAttack.cpp) 17 | — | — | 旧 GA_BasicAttack 的原生父类。当前三英雄未授予，仍须保证已有蓝图可加载。 |
| [MobaGA_MeleeSweep.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_MeleeSweep.h) 26 · [MobaGA_MeleeSweep.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_MeleeSweep.cpp) 37 | — | — | 保留明确目标约束，复用可见与可攻击判定。小兵近战仍使用权威命中。 |
| [MobaGA_RangedProjectileAttack.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_RangedProjectileAttack.h) 25 · [MobaGA_RangedProjectileAttack.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_RangedProjectileAttack.cpp) 7 | — | — | 共享发射逻辑，保留原蓝图射程、弹体类和发射点。 |
| [MobaGA_SkillQ.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_SkillQ.h) 25 · [MobaGA_SkillQ.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_SkillQ.cpp) 27 | — | — | 旧 GA_SkillQ 的原生父类。保留其额外效果配置以避免破坏资产。 |
| [MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h) 136 · [MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp) 168 | — | — | 共享费用、冷却和伤害 Spec。无对具体英雄、塔或 PC 类型的反向包含。 |
| [MobaNeutralBuff.h](../../Source/MobaDemo/Public/AbilitySystem/Effects/MobaNeutralBuff.h) 12 · [MobaNeutralBuff.cpp](../../Source/MobaDemo/Private/AbilitySystem/Effects/MobaNeutralBuff.cpp) 9 | — | — | 野怪奖励效果和 Cue 定义独立于野怪 AI，保持原生类名与时长。 |
| [MobaRecoveryEffect.h](../../Source/MobaDemo/Public/AbilitySystem/Effects/MobaRecoveryEffect.h) 14 · [MobaRecoveryEffect.cpp](../../Source/MobaDemo/Private/AbilitySystem/Effects/MobaRecoveryEffect.cpp) 33 | — | — | 公共生命与法力 SetByCaller GE。仅权威 ASC 发放，不依赖地图泉水 Actor。 |
| [MobaRespawnRestoreEffect.h](../../Source/MobaDemo/Public/AbilitySystem/MobaRespawnRestoreEffect.h) 13 · [MobaRespawnRestoreEffect.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaRespawnRestoreEffect.cpp) 21 | — | — | 复活专用 GE。与常规回血和伤害路径分开，保留复活流程对属性恢复的控制。 |
| [MobaSummonManagerComponent.h](../../Source/MobaDemo/Public/AbilitySystem/MobaSummonManagerComponent.h) 18 | — | — | PlayerState 组件以弱引用维护召唤队列。实现和召唤 Pawn 共处，淘汰爆炸后重算数量。 |
| [MobaTargetedMontageAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaTargetedMontageAbility.h) 145 · [MobaTargetedMontageAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaTargetedMontageAbility.cpp) 397 | — | 5 | 校验目标数据、预测键和超时。退出与重挂时解绑 TargetData、Montage 和 WaitGameplayEvent。 |

## Animation

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [AnimNotify_SendGameplayEvent.h](../../Source/MobaDemo/Public/Animation/AnimNotify_SendGameplayEvent.h) 20 · [AnimNotify_SendGameplayEvent.cpp](../../Source/MobaDemo/Private/Animation/AnimNotify_SendGameplayEvent.cpp) 26 | — | — | 本地接触表现和权威事件分开。检查 Notify 不在模拟端改属性。 |

## Camera

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaCameraControlComponent.h](../../Source/MobaDemo/Public/Camera/MobaCameraControlComponent.h) 56 · [MobaCameraControlComponent.cpp](../../Source/MobaDemo/Private/Camera/MobaCameraControlComponent.cpp) 158 | — | — | 本地缩放、锁定、拖拽与回中，经 PC 持有的 Enhanced Input 绑定管理。 |
| [MobaCameraRig.h](../../Source/MobaDemo/Public/Camera/MobaCameraRig.h) 65 · [MobaCameraRig.cpp](../../Source/MobaDemo/Private/Camera/MobaCameraRig.cpp) 115 | — | — | 控制本地镜头位置和视角。独立编译显式依赖 World。 |

## Character

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaCharacterBase.h](../../Source/MobaDemo/Public/Character/MobaCharacterBase.h) 145 · [MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp) 490 | — | 4 | 生命状态、碰撞恢复和头顶条生命周期。解绑四个标签、时间线和头顶组件。弱 ASC 不延长玩家状态寿命。 |
| [MobaCharacterMovementComponent.h](../../Source/MobaDemo/Public/Character/MobaCharacterMovementComponent.h) 14 · [MobaCharacterMovementComponent.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterMovementComponent.cpp) 25 | — | — | 硬控限制输入加速度。只在兵线前推时抑制反向 RVO 速度，不影响追击转身。 |
| [MobaHeroCharacter.h](../../Source/MobaDemo/Public/Character/MobaHeroCharacter.h) 114 · [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp) 416 | 4 | 3 | 服务端 PossessedBy 和客户端 OnRep_PlayerState 绑定同一所有者。预览、阶段动作和位移分工。 |
| [MobaMinionCharacter.h](../../Source/MobaDemo/Public/Character/MobaMinionCharacter.h) 71 · [MobaMinionCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaMinionCharacter.cpp) 134 | 2 | 1 | ASC 和属性集归自身。服务器授予技能，动画定时器与移速订阅分别在 EndPlay 清理。 |
| [MobaStagePlayback.h](../../Source/MobaDemo/Public/Character/MobaStagePlayback.h) 40 · [MobaStagePlayback.cpp](../../Source/MobaDemo/Private/Character/MobaStagePlayback.cpp) 71 | — | — | 拥有端按 GAS 预测键、片段和实例匹配确认。旧取消消息不得停掉同素材的下一次动作。 |
| [MobaSummonCharacter.h](../../Source/MobaDemo/Public/Character/MobaSummonCharacter.h) 25 · [MobaSummonCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaSummonCharacter.cpp) 102 | 1 | — | 生成前验证所属 Pawn、比赛和数量，延迟生成先赋队伍与召唤者。比赛结束走清理路径。 |

## Combat

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaCollision.h](../../Source/MobaDemo/Public/Combat/MobaCollision.h) 31 | — | — | 集中通道和对象查询。敌方活体命中查询与位移障碍查询分离。 |
| [MobaCombatAimInterface.h](../../Source/MobaDemo/Public/Combat/MobaCombatAimInterface.h) 23 | — | — | 面向玩家控制器和三套 AI 的目标与方向协议，不持有玩家或具体英雄类。 |
| [MobaCombatUnitInterface.h](../../Source/MobaDemo/Public/Combat/MobaCombatUnitInterface.h) 28 · [MobaCombatUnitInterface.cpp](../../Source/MobaDemo/Private/Combat/MobaCombatUnitInterface.cpp) 57 | — | — | 统一敌我、可选性、视野和边缘距离。区分锁定与已发生的区域接触。 |
| [MobaProjectileBase.h](../../Source/MobaDemo/Public/Combat/MobaProjectileBase.h) 95 · [MobaProjectileBase.cpp](../../Source/MobaDemo/Private/Combat/MobaProjectileBase.cpp) 207 | 1 | — | 权威弹道命中和伤害，终止时同步撞击。专服裁掉绘制体，保留场景根与运动。 |
| [MobaTeamAgentInterface.h](../../Source/MobaDemo/Public/Combat/MobaTeamAgentInterface.h) 23 · [MobaTeamAgentInterface.cpp](../../Source/MobaDemo/Private/Combat/MobaTeamAgentInterface.cpp) 14 | — | — | 过滤相同 Actor、无效队伍与未实现接口的对象。通过接口获取双方标签。 |
| [MobaUnitDeathListener.h](../../Source/MobaDemo/Public/Combat/MobaUnitDeathListener.h) 22 | — | — | 属性集通过接口通知实伤和死亡。死亡归属交由权威比赛逻辑。 |

## Diagnostics

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaPackageSmoke.h](../../Source/MobaDemo/Private/Diagnostics/MobaPackageSmoke.h) 27 · [MobaPackageSmoke.cpp](../../Source/MobaDemo/Private/Diagnostics/MobaPackageSmoke.cpp) 300 | — | — | Development 且显式开启。观察驱动、阵容、渲染与资源，核查模块，退出时移除全局 Ticker。 |

## Economy

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaInventoryComponent.h](../../Source/MobaDemo/Public/Economy/MobaInventoryComponent.h) 46 · [MobaInventoryComponent.cpp](../../Source/MobaDemo/Private/Economy/MobaInventoryComponent.cpp) 243 | 2 | — | 同步报价的临时 Item 由目录持有。核对六格抵扣、交易互斥、效果与背包的一致性。 |
| [MobaItemDefinition.h](../../Source/MobaDemo/Public/Economy/MobaItemDefinition.h) 47 | — | — | 保留稳定物品 ID、配方、GE 和商店配置的数据边界，客户端报价只供显示。 |
| [MobaRecovery.h](../../Source/MobaDemo/Public/Economy/MobaRecovery.h) 56 · [MobaRecovery.cpp](../../Source/MobaDemo/Private/Economy/MobaRecovery.cpp) 142 | 1 | — | 地图泉水与血包分开计时。拾取可用性由服务端修改并衔接显示。 |
| [MobaRewards.h](../../Source/MobaDemo/Private/Economy/MobaRewards.h) 15 · [MobaRewards.cpp](../../Source/MobaDemo/Private/Economy/MobaRewards.cpp) 71 | — | — | 一次解析攻击者与召唤来源，统一奖励和被动收入，角色类型通过接口归类。 |

## Framework

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaAbilityInputComponent.h](../../Source/MobaDemo/Private/Framework/MobaAbilityInputComponent.h) 76 · [MobaAbilityInputComponent.cpp](../../Source/MobaDemo/Private/Framework/MobaAbilityInputComponent.cpp) 507 | — | — | 本地技能预览、蓄力、缓冲与取消。切 Pawn、过期、结束时释放定时器、目标和指示器。 |
| [MobaCheatManager.h](../../Source/MobaDemo/Public/Framework/MobaCheatManager.h) 18 · [MobaCheatManager.cpp](../../Source/MobaDemo/Private/Framework/MobaCheatManager.cpp) 115 | — | — | 开发命令经拥有者 PC 执行。联网默认关闭，服务端仍检查对局和 PlayerState，Shipping 不执行命令体。 |
| [MobaClickMoveComponent.h](../../Source/MobaDemo/Public/Framework/MobaClickMoveComponent.h) 110 · [MobaClickMoveComponent.cpp](../../Source/MobaDemo/Private/Framework/MobaClickMoveComponent.cpp) 572 | — | — | 路径、普攻命令和停止互斥。手动与自动选敌复用本地查询，更新循环不发可靠命令。 |
| [MobaCombatCursor.h](../../Source/MobaDemo/Private/Framework/MobaCombatCursor.h) 23 · [MobaCombatCursor.cpp](../../Source/MobaDemo/Private/Framework/MobaCombatCursor.cpp) 91 | — | — | 只在同步调用栈持有控制器与 Pawn 引用。统一命中、地面点与方向计算。 |
| [MobaGameMode.h](../../Source/MobaDemo/Public/Framework/MobaGameMode.h) 77 · [MobaGameMode.cpp](../../Source/MobaDemo/Private/Framework/MobaGameMode.cpp) 514 | — | — | 选人、开战、复活、重赛和死亡广播留在服务端。英雄兜底来自目录。 |
| [MobaGameState.h](../../Source/MobaDemo/Public/Framework/MobaGameState.h) 62 · [MobaGameState.cpp](../../Source/MobaDemo/Private/Framework/MobaGameState.cpp) 106 | 3 | — | 全局比赛时钟与结果复制。英雄目录来自类默认值。音频异步载入留在表现端。 |
| [MobaInputConfig.h](../../Source/MobaDemo/Public/Framework/MobaInputConfig.h) 32 | — | — | 由实际配置的六条输入映射驱动。目录和输入均经新进程检查。 |
| [MobaLaneSpawner.h](../../Source/MobaDemo/Public/Framework/MobaLaneSpawner.h) 59 · [MobaLaneSpawner.cpp](../../Source/MobaDemo/Private/Framework/MobaLaneSpawner.cpp) 64 | — | — | 按队伍和路线生成真实兵线，避免选人阶段提前计时。 |
| [MobaLocalTargeting.h](../../Source/MobaDemo/Private/Framework/MobaLocalTargeting.h) 15 · [MobaLocalTargeting.cpp](../../Source/MobaDemo/Private/Framework/MobaLocalTargeting.cpp) 89 | — | — | 本地吸附、普攻候选和选择顺序集中。服务端再次校验，不信任客户端目标。 |
| [MobaPlayerController.h](../../Source/MobaDemo/Public/Framework/MobaPlayerController.h) 135 · [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) 455 | — | — | 仅作输入、相机、HUD 与拥有者 RPC 协调。按绑定句柄释放，避免覆盖蓝图输入。 |
| [MobaPlayerState.h](../../Source/MobaDemo/Public/Framework/MobaPlayerState.h) 116 · [MobaPlayerState.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp) 152 | 7 | — | 持有玩家 ASC、属性集、背包和召唤管理。队伍、战绩和复活通知检查独立服务端衔接。 |

## Hero

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaHeroAnimInstance.h](../../Source/MobaDemo/Public/Hero/MobaHeroAnimInstance.h) 38 · [MobaHeroAnimInstance.cpp](../../Source/MobaDemo/Private/Hero/MobaHeroAnimInstance.cpp) 82 | — | — | 只做动作采样与动画驱动，类型拆出数据定义头。保持原蓝图父类。 |
| [MobaHeroDefinition.h](../../Source/MobaDemo/Public/Hero/MobaHeroDefinition.h) 64 | — | — | 目录保存 Pawn、启动技能、Gauge 和被动文案。保留资产软音频引用。 |

## Hero/Common

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaBotPlan.h](../../Source/MobaDemo/Private/Hero/Common/MobaBotPlan.h) 40 | — | — | 单次求值借用 ASC、属性与危险区回调。候选顺序和跟进行为不越过本次决策生命周期。 |
| [MobaGA_Recall.h](../../Source/MobaDemo/Public/Hero/Common/MobaGA_Recall.h) 34 · [MobaGA_Recall.cpp](../../Source/MobaDemo/Private/Hero/Common/MobaGA_Recall.cpp) 124 | — | — | 按能力查询是否具备腾云回程。退出时清理回城流程，消除逐步强制网络更新。 |
| [MobaGA_Recovery.h](../../Source/MobaDemo/Public/Hero/Common/MobaGA_Recovery.h) 32 · [MobaGA_Recovery.cpp](../../Source/MobaDemo/Private/Hero/Common/MobaGA_Recovery.cpp) 113 | — | 1 | 服务端每秒恢复，重估剩余可恢复量。结束时清状态、监听、计时与虚血。 |
| [MobaHeroSkill.h](../../Source/MobaDemo/Public/Hero/Common/MobaHeroSkill.h) 44 · [MobaHeroSkill.cpp](../../Source/MobaDemo/Private/Hero/Common/MobaHeroSkill.cpp) 196 | — | — | 英雄能力共用目标、扫掠、预览和再次按键接口。避免在输入代码中猜测具体技能。 |

## Hero/Hainuo

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaGA_HainuoBase.h](../../Source/MobaDemo/Public/Hero/Hainuo/Abilities/MobaGA_HainuoBase.h) 33 · [MobaGA_HainuoBase.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/Abilities/MobaGA_HainuoBase.cpp) 22 | — | — | 限制能力只在相容 Avatar 上使用。保留具体英雄资产参数。 |
| [MobaGA_Hainuo_Attack.h](../../Source/MobaDemo/Public/Hero/Hainuo/Abilities/MobaGA_Hainuo_Attack.h) 13 · [MobaGA_Hainuo_Attack.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/Abilities/MobaGA_Hainuo_Attack.cpp) 48 | — | — | 同一把杖的远程追踪弹和近战扫击。基础伤害后重新验证目标再施加附伤。 |
| [MobaGA_Hainuo_E.h](../../Source/MobaDemo/Public/Hero/Hainuo/Abilities/MobaGA_Hainuo_E.h) 20 · [MobaGA_Hainuo_E.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/Abilities/MobaGA_Hainuo_E.cpp) 62 | — | — | 主控预测领域起手，按键值确认同一实例。回溯与己方塔恢复由专服判定。 |
| [MobaGA_Hainuo_Q.h](../../Source/MobaDemo/Public/Hero/Hainuo/Abilities/MobaGA_Hainuo_Q.h) 13 · [MobaGA_Hainuo_Q.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/Abilities/MobaGA_Hainuo_Q.cpp) 104 | — | — | 长矛、印记附射和近战范围分别选取。回血复用通用 GE。 |
| [MobaGA_Hainuo_W.h](../../Source/MobaDemo/Public/Hero/Hainuo/Abilities/MobaGA_Hainuo_W.h) 15 · [MobaGA_Hainuo_W.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/Abilities/MobaGA_Hainuo_W.cpp) 75 | — | — | 主控预测位移动作。落点与形态由专服判定，UI 不写入形态。 |
| [MobaHainuoAnchor.h](../../Source/MobaDemo/Public/Hero/Hainuo/MobaHainuoAnchor.h) 31 · [MobaHainuoAnchor.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/MobaHainuoAnchor.cpp) 59 | 2 | — | 标记 Actor 自有 ASC。队伍可见，记录时刻仅发给拥有者，不靠客户端重新计算录制时间。 |
| [MobaHainuoBolt.h](../../Source/MobaDemo/Public/Hero/Hainuo/MobaHainuoBolt.h) 31 · [MobaHainuoBolt.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/MobaHainuoBolt.cpp) 64 | — | — | 弹体负责穿透和命运印记。命中先验敌我，建筑不叠英雄印记。 |
| [MobaHainuoCharacter.h](../../Source/MobaDemo/Public/Hero/Hainuo/MobaHainuoCharacter.h) 31 · [MobaHainuoCharacter.cpp](../../Source/MobaDemo/Private/Hero/Hainuo/MobaHainuoCharacter.cpp) 154 | 1 | — | 保留形态 GE、锚点生成与回溯。向 UI 暴露读接口，向机器人提供施法排序。 |

## Hero/LiuEr

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaGA_LiuErBase.h](../../Source/MobaDemo/Public/Hero/LiuEr/Abilities/MobaGA_LiuErBase.h) 36 · [MobaGA_LiuErBase.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuErBase.cpp) 103 | — | — | 共享棍击、命中去重、强化条件与受控目标过滤。 |
| [MobaGA_LiuEr_Attack.h](../../Source/MobaDemo/Public/Hero/LiuEr/Abilities/MobaGA_LiuEr_Attack.h) 22 · [MobaGA_LiuEr_Attack.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuEr_Attack.cpp) 63 | — | — | 基础攻击和强化跃击分别确认选择和接触。位移与表现在不同端驱动。 |
| [MobaGA_LiuEr_E.h](../../Source/MobaDemo/Public/Hero/LiuEr/Abilities/MobaGA_LiuEr_E.h) 13 · [MobaGA_LiuEr_E.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuEr_E.cpp) 40 | — | — | 读取技能范围、权威震地命中与击飞。通过 Cue 传递表现。 |
| [MobaGA_LiuEr_Q.h](../../Source/MobaDemo/Public/Hero/LiuEr/Abilities/MobaGA_LiuEr_Q.h) 11 · [MobaGA_LiuEr_Q.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuEr_Q.cpp) 14 | — | — | 通过统一预览尺寸执行前方棍击，不再维护第二份伤害逻辑。 |
| [MobaGA_LiuEr_W.h](../../Source/MobaDemo/Public/Hero/LiuEr/Abilities/MobaGA_LiuEr_W.h) 37 · [MobaGA_LiuEr_W.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuEr_W.cpp) 131 | — | — | 蓄力、松开、追击改向与退出各有明确入口。预览和落点共用扫掠。 |
| [MobaGoldenStaffActor.h](../../Source/MobaDemo/Public/Hero/LiuEr/MobaGoldenStaffActor.h) 17 · [MobaGoldenStaffActor.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/MobaGoldenStaffActor.cpp) 43 | — | — | 立棍和巨棒是本地表现。造型更新与碰撞、伤害计算解耦。 |
| [MobaLiuErCharacter.h](../../Source/MobaDemo/Public/Hero/LiuEr/MobaLiuErCharacter.h) 18 · [MobaLiuErCharacter.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/MobaLiuErCharacter.cpp) 58 | — | — | 心能、强化普攻与战斗策略在英雄内部。回程能力通过通用接口查询。 |

## Hero/Milady

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaGA_MiladyBase.h](../../Source/MobaDemo/Public/Hero/Milady/Abilities/MobaGA_MiladyBase.h) 20 · [MobaGA_MiladyBase.cpp](../../Source/MobaDemo/Private/Hero/Milady/Abilities/MobaGA_MiladyBase.cpp) 16 | — | — | 英雄类型校验保留在具名能力层，避免通用框架获知英雄细节。 |
| [MobaGA_Milady_Attack.h](../../Source/MobaDemo/Public/Hero/Milady/Abilities/MobaGA_Milady_Attack.h) 20 · [MobaGA_Milady_Attack.cpp](../../Source/MobaDemo/Private/Hero/Milady/Abilities/MobaGA_Milady_Attack.cpp) 7 | — | — | 与远程兵共用发射实现，保留机械师能力父类与投射物默认值。 |
| [MobaGA_Milady_E.h](../../Source/MobaDemo/Public/Hero/Milady/Abilities/MobaGA_Milady_E.h) 13 · [MobaGA_Milady_E.cpp](../../Source/MobaDemo/Private/Hero/Milady/Abilities/MobaGA_Milady_E.cpp) 24 | — | — | 单目标服务端重验距离和视野，信号装置负责到达时机。 |
| [MobaGA_Milady_Q.h](../../Source/MobaDemo/Public/Hero/Milady/Abilities/MobaGA_Milady_Q.h) 16 · [MobaGA_Milady_Q.cpp](../../Source/MobaDemo/Private/Hero/Milady/Abilities/MobaGA_Milady_Q.cpp) 41 | — | — | 分裂输入、预览与二段可用性在技能内，HUD 只读取能力结果。 |
| [MobaGA_Milady_W.h](../../Source/MobaDemo/Public/Hero/Milady/Abilities/MobaGA_Milady_W.h) 18 · [MobaGA_Milady_W.cpp](../../Source/MobaDemo/Private/Hero/Milady/Abilities/MobaGA_Milady_W.cpp) 57 | — | — | 服务端投影落点、扣充能、范围去重及空投。预测端不生成仆从。 |
| [MobaMiladyCharacter.h](../../Source/MobaDemo/Public/Hero/Milady/MobaMiladyCharacter.h) 63 · [MobaMiladyCharacter.cpp](../../Source/MobaDemo/Private/Hero/Milady/MobaMiladyCharacter.cpp) 372 | — | 4 | 标记伤害归集、仆从上限和飞行器控制归英雄。动画、比赛、奖励及伤害事件按来源解除。 |
| [MobaMiladyDroneActor.h](../../Source/MobaDemo/Public/Hero/Milady/MobaMiladyDroneActor.h) 69 · [MobaMiladyDroneActor.cpp](../../Source/MobaDemo/Private/Hero/Milady/MobaMiladyDroneActor.cpp) 276 | 2 | — | 飞行终点只初始复制。脉冲按序号刷新，结束只强制更新一次并停 Tick。 |
| [MobaMiladyMechCharacter.h](../../Source/MobaDemo/Public/Hero/Milady/MobaMiladyMechCharacter.h) 47 · [MobaMiladyMechCharacter.cpp](../../Source/MobaDemo/Private/Hero/Milady/MobaMiladyMechCharacter.cpp) 175 | — | 1 | 权威属性 GE、阵亡与自爆分流。激活标签驱动黑板，显式标记优先，未开战营地不吸引仆从。 |
| [MobaSignalDevice.h](../../Source/MobaDemo/Public/Hero/Milady/MobaSignalDevice.h) 18 · [MobaSignalDevice.cpp](../../Source/MobaDemo/Private/Hero/Milady/MobaSignalDevice.cpp) 28 | — | — | 信号装置命中后由拥有者建立磁场。保留目标和英雄归属检查。 |

## Presentation

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaAfterimage.h](../../Source/MobaDemo/Public/Presentation/MobaAfterimage.h) 31 · [MobaAfterimage.cpp](../../Source/MobaDemo/Private/Presentation/MobaAfterimage.cpp) 110 | — | — | 只在可渲染端复制短时骨骼姿势。死亡、出视野和超时回收。 |
| [MobaBattleAudio.h](../../Source/MobaDemo/Public/Presentation/MobaBattleAudio.h) 26 · [MobaBattleAudio.cpp](../../Source/MobaDemo/Private/Presentation/MobaBattleAudio.cpp) 59 | — | — | 从软引用音库选择已加载音频，限制播放端。实际产物由日志和事件分类核对。 |
| [MobaCombatCueSprite.h](../../Source/MobaDemo/Public/Presentation/MobaCombatCueSprite.h) 55 · [MobaCombatCueSprite.cpp](../../Source/MobaDemo/Private/Presentation/MobaCombatCueSprite.cpp) 117 | — | — | 瞬时与持续精灵共用显示入口。移除、复用与销毁时清定时器及状态。 |
| [MobaCuePalette.h](../../Source/MobaDemo/Public/Presentation/MobaCuePalette.h) 63 · [MobaCuePalette.cpp](../../Source/MobaDemo/Private/Presentation/MobaCuePalette.cpp) 136 | — | — | 目录持有表现资源，单次粒子按组件 PSO 设置决定是否使用池。 |
| [MobaDamageNumber.h](../../Source/MobaDemo/Public/Presentation/MobaDamageNumber.h) 43 · [MobaDamageNumber.cpp](../../Source/MobaDemo/Private/Presentation/MobaDamageNumber.cpp) 165 | — | — | 伤害与奖励飘字保留本地投影、堆叠和回收，不影响服务端数值。 |
| [MobaGCN_Armament.h](../../Source/MobaDemo/Public/Presentation/MobaGCN_Armament.h) 50 · [MobaGCN_Armament.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_Armament.cpp) 194 | — | — | 武器按手骨挂载，切态更新附魔。死亡、复活、离开视野和重赛另有专项。 |
| [MobaGCN_CombatHit.h](../../Source/MobaDemo/Public/Presentation/MobaGCN_CombatHit.h) 33 · [MobaGCN_CombatHit.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_CombatHit.cpp) 108 | — | — | 方向性爆点、强化和暴击从伤害参数取值。单帧多次飘字独立验证。 |
| [MobaGCN_GroundImpact.h](../../Source/MobaDemo/Public/Presentation/MobaGCN_GroundImpact.h) 31 · [MobaGCN_GroundImpact.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_GroundImpact.cpp) 125 | — | — | 本地路由地面冲击、体积层和特定技能道具。不在这里触发权威伤害。 |
| [MobaGCN_Neutral.h](../../Source/MobaDemo/Public/Presentation/MobaGCN_Neutral.h) 15 · [MobaGCN_Neutral.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_Neutral.cpp) 24 | — | — | 野怪增益的粒子表现独立于 AI。持续 Cue 移除时停粒子并解除附着。 |
| [MobaGCN_Sigil.h](../../Source/MobaDemo/Public/Presentation/MobaGCN_Sigil.h) 62 · [MobaGCN_Sigil.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_Sigil.cpp) 462 | — | 1 | 保留 Cue 入口与共用生命周期。停止、复用和退出均解绑时间线及子层。 |
| [MobaGrip.h](../../Source/MobaDemo/Public/Presentation/MobaGrip.h) 20 | — | — | 武器局部握持变换为数据值，动作采样和运行时挂接使用同一约定。 |
| [MobaMoveFeedback.h](../../Source/MobaDemo/Public/Presentation/MobaMoveFeedback.h) 80 · [MobaMoveFeedback.cpp](../../Source/MobaDemo/Private/Presentation/MobaMoveFeedback.cpp) 149 | — | — | 移动反馈留在客户端。短时反馈不写入复制状态。 |
| [MobaSigilLayers.h](../../Source/MobaDemo/Public/Presentation/MobaSigilLayers.h) 55 · [MobaSigilLayers.cpp](../../Source/MobaDemo/Private/Presentation/MobaSigilLayers.cpp) 177 | — | 1 | 锚点导向按归属、可见性和距离刷新，原根组件精确解绑。磁场组件与材质由反射字段持有。 |
| [MobaSkillImpact.h](../../Source/MobaDemo/Public/Presentation/MobaSkillImpact.h) 67 · [MobaSkillImpact.cpp](../../Source/MobaDemo/Private/Presentation/MobaSkillImpact.cpp) 106 | — | — | 技能命中表现由 Cue 路由，寿命和显示效果保持独立。 |
| [MobaSkillIndicator.h](../../Source/MobaDemo/Public/Presentation/MobaSkillIndicator.h) 79 · [MobaSkillIndicator.cpp](../../Source/MobaDemo/Private/Presentation/MobaSkillIndicator.cpp) 205 | — | — | 本地预览组件使用技能输出的状态。不会参与命中判定或服务端复制。 |
| [MobaSlashArc.h](../../Source/MobaDemo/Public/Presentation/MobaSlashArc.h) 45 · [MobaSlashArc.cpp](../../Source/MobaDemo/Private/Presentation/MobaSlashArc.cpp) 239 | — | — | 连续曲面与材质随存续时间更新。无旧分段直棒回退路径。 |
| [MobaStatusTimeline.h](../../Source/MobaDemo/Public/Presentation/MobaStatusTimeline.h) 77 · [MobaStatusTimeline.cpp](../../Source/MobaDemo/Private/Presentation/MobaStatusTimeline.cpp) 258 | 2 | 3 | 服务端按实际效果和状态变化重建时钟。检查三类 ASC 监听和解除路径。 |
| [MobaStrikeEffects.cpp](../../Source/MobaDemo/Private/Presentation/MobaStrikeEffects.cpp) 112 | — | — | 根据动作通知和武器局部发光点生成接触表现，避免代理端重复结算。 |
| [MobaVolumeBatch.cpp](../../Source/MobaDemo/Private/Presentation/MobaVolumeBatch.cpp) 53 | — | — | 按表现层管理实例化组件和局部姿势。缓存网格边界以复用变换。 |
| [MobaVolumeFX.h](../../Source/MobaDemo/Public/Presentation/MobaVolumeFX.h) 60 · [MobaVolumeFX.cpp](../../Source/MobaDemo/Private/Presentation/MobaVolumeFX.cpp) 427 | — | — | 体积效果只编排表现层和时间，不保存独立的战斗状态。 |

## Structure

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaNexusActor.h](../../Source/MobaDemo/Public/Structure/MobaNexusActor.h) 12 · [MobaNexusActor.cpp](../../Source/MobaDemo/Private/Structure/MobaNexusActor.cpp) 15 | — | — | 水晶继承建筑碰撞及可攻击规则，结算由服务端统一处理。 |
| [MobaStructureBase.h](../../Source/MobaDemo/Public/Structure/MobaStructureBase.h) 90 · [MobaStructureBase.cpp](../../Source/MobaDemo/Private/Structure/MobaStructureBase.cpp) 192 | 2 | — | 自有 ASC 与属性集。同步摧毁与回溯状态，专服移除渲染和 UI，保留实体阻挡。 |
| [MobaTurretActor.h](../../Source/MobaDemo/Public/Structure/MobaTurretActor.h) 79 · [MobaTurretActor.cpp](../../Source/MobaDemo/Private/Structure/MobaTurretActor.cpp) 231 | 1 | 1 | 重验防守目标、射程与可见性。目标变化才强制更新。结束解绑受伤事件。 |

## Tests

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaSoloSmoke.cpp](../../Source/MobaDemo/Private/Tests/MobaSoloSmoke.cpp) 62 | — | — | 既有编辑器目标内的单人测试入口，显式参数启动，回调弱绑定 World。 |

## UI

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaBattleDock.cpp](../../Source/MobaDemo/Private/UI/MobaBattleDock.cpp) 187 | — | — | 商店、快购和装备展示读取正式报价。去掉无关野怪头文件。 |
| [MobaDamageLag.h](../../Source/MobaDemo/Public/UI/MobaDamageLag.h) 46 | — | — | 掉血拖尾为局部显示状态，最大生命变化不制造假伤害。 |
| [MobaDamageNumberWidget.h](../../Source/MobaDemo/Public/UI/MobaDamageNumberWidget.h) 21 · [MobaDamageNumberWidget.cpp](../../Source/MobaDemo/Private/UI/MobaDamageNumberWidget.cpp) 36 | — | — | 表现层接收飘字数值。无需访问服务器伤害计算。 |
| [MobaHUDWidget.h](../../Source/MobaDemo/Public/UI/MobaHUDWidget.h) 140 · [MobaHUDWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHUDWidget.cpp) 523 | — | 19 | 协调控件与数据订阅。保留蓝图入口，按原世界和原控制器撤销订阅及两个计时器。 |
| [MobaHealPreview.h](../../Source/MobaDemo/Private/UI/MobaHealPreview.h) 17 | — | — | 头顶及底部血条共用预计生命比例，限制在当前生命与上限之间。 |
| [MobaHealthBarWidget.h](../../Source/MobaDemo/Public/UI/MobaHealthBarWidget.h) 126 · [MobaHealthBarWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHealthBarWidget.cpp) 302 | — | 11 | 按 Avatar 绑定耐心、恢复量、状态与属性。解除时清监听和计时器。 |
| [MobaHeroSelect.cpp](../../Source/MobaDemo/Private/UI/MobaHeroSelect.cpp) 174 | — | — | 选人、锁定和英雄仪表读取目录。只保留具体状态标签与视觉材质参数的映射。 |
| [MobaMinimapWidget.h](../../Source/MobaDemo/Public/UI/MobaMinimapWidget.h) 66 · [MobaMinimapWidget.cpp](../../Source/MobaDemo/Private/UI/MobaMinimapWidget.cpp) 337 | — | — | 仅绘制可见单位和合法标记。以弱引用处理观察端与拖动，在销毁时停止刷新。 |
| [MobaOverhead.cpp](../../Source/MobaDemo/Private/UI/MobaOverhead.cpp) 187 | — | — | 头顶状态图标、能量与印记按可见性显示。标签样式留在 UI。 |
| [MobaOverheadLayout.h](../../Source/MobaDemo/Private/UI/MobaOverheadLayout.h) 12 · [MobaOverheadLayout.cpp](../../Source/MobaDemo/Private/UI/MobaOverheadLayout.cpp) 169 | — | — | 单独计算屏幕安全区与边缘避让。投影结果可直接用实机像素复核。 |
| [MobaShopSlot.h](../../Source/MobaDemo/Public/UI/MobaShopSlot.h) 25 · [MobaShopSlot.cpp](../../Source/MobaDemo/Private/UI/MobaShopSlot.cpp) 58 | — | 1 | 按钮在构建时绑定、销毁时解除。请求经拥有者 PC 发送。 |
| [MobaSkillBarView.h](../../Source/MobaDemo/Private/UI/MobaSkillBarView.h) 13 · [MobaSkillBarView.cpp](../../Source/MobaDemo/Private/UI/MobaSkillBarView.cpp) 45 | — | — | 单次时间快照计算费用、冷却、充能和二段可用性。时长裁剪只用于显示。 |
| [MobaSkillSlotViewState.h](../../Source/MobaDemo/Public/UI/MobaSkillSlotViewState.h) 40 | — | — | 保留原反射类型与蓝图事件数据，按值传递单槽状态。 |

## Vision

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaFogOfWarActor.h](../../Source/MobaDemo/Public/Vision/MobaFogOfWarActor.h) 27 · [MobaFogOfWarActor.cpp](../../Source/MobaDemo/Private/Vision/MobaFogOfWarActor.cpp) 132 | — | 1 | 客户端画布更新事件成对注册和解除。画面遮罩与网络相关性分开。 |
| [MobaVision.h](../../Source/MobaDemo/Public/Vision/MobaVision.h) 69 · [MobaVision.cpp](../../Source/MobaDemo/Private/Vision/MobaVision.cpp) 252 | — | 1 | 权威计算双方视野，处理草丛和显形。核对可见性转换与 ASC 重新绑定。 |

## MobaTools

| 源文件和行数 | 复制字段 | 委托注册 | 职责和复核要点 |
|---|---:|---:|---|
| [MobaAnimTools.h](../../Source/MobaTools/MobaAnimTools.h) 61 · [MobaAnimTools.cpp](../../Source/MobaTools/MobaAnimTools.cpp) 164 | — | — | 保留原编辑器蓝图库入口，文件只维护动画蓝图、动作与蒙太奇制作。 |
| [MobaAudioTools.h](../../Source/MobaTools/MobaAudioTools.h) 32 · [MobaAudioTools.cpp](../../Source/MobaTools/MobaAudioTools.cpp) 183 | — | — | 编辑器音频制作和检查入口。运行时无工具模块依赖。 |
| [MobaClothFit.cpp](../../Source/MobaTools/MobaClothFit.cpp) 50 | — | — | 编辑器布料权重和 LOD 对齐检查。角色运行仍采用已实测的网格配置。 |
| [MobaGripTools.h](../../Source/MobaTools/MobaGripTools.h) 38 · [MobaGripTools.cpp](../../Source/MobaTools/MobaGripTools.cpp) 279 | — | — | 编辑器骨骼采样与持杖动作制作。运行时不带求解器。 |
| [MobaHeroGraph.cpp](../../Source/MobaTools/MobaHeroGraph.cpp) 392 | — | — | 英雄动画蓝图编译与图节点配置，使用拆出的 AnimInstance 定义。 |
| [MobaMetricTools.h](../../Source/MobaTools/MobaMetricTools.h) 82 · [MobaMetricTools.cpp](../../Source/MobaTools/MobaMetricTools.cpp) 354 | — | 5 | 按 World 隔离探针和计时，逐项释放伤害、动作、能力和 Tick 事件。 |
| [MobaMotionProfile.cpp](../../Source/MobaTools/MobaMotionProfile.cpp) 47 | — | — | 采样原始动画骨骼层级，缺失轨道使用参考姿态，避免运行时重复扫描。 |
| [MobaNetTools.h](../../Source/MobaTools/MobaNetTools.h) 23 · [MobaNetTools.cpp](../../Source/MobaTools/MobaNetTools.cpp) 84 | — | — | 真实 NetDriver 的出站参数、传输计数和 RTT 采集。模拟仅限当前 PIE。 |
| [MobaProbeTools.cpp](../../Source/MobaTools/MobaProbeTools.cpp) 57 | — | — | PIE 权威夹具与技能、伤害读数独立于动画制作，复用 World 级探针。 |
| [MobaRetiming.cpp](../../Source/MobaTools/MobaRetiming.cpp) 207 | — | — | 编辑器动作重采样和通知对齐。时间误差由读回与实际接触验证。 |
| [MobaToolsModule.cpp](../../Source/MobaTools/MobaToolsModule.cpp) 98 | — | 2 | UE 5.9 自动化测试本地化适配仅限特定测试。两个原生事件在模块关停时移除。 |
| [MobaTreeProbe.cpp](../../Source/MobaTools/MobaTreeProbe.cpp) 65 | — | — | 读取运行中的行为树和实际碰撞响应，独立于制作代码。 |
| [MobaTreeTools.h](../../Source/MobaTools/MobaTreeTools.h) 30 · [MobaTreeTools.cpp](../../Source/MobaTools/MobaTreeTools.cpp) 179 | — | — | 通过 UE 编辑器对象接口组装和核查行为树，保留共享节点结构。 |
| [MobaViewportTools.cpp](../../Source/MobaTools/MobaViewportTools.cpp) 139 | — | — | PlaySession、Slate 输入和原始截图集中管理。异步写图只持有像素与路径值。 |
