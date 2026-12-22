# MobaDemo Phase 3A — ChatGPT 全量开发任务书（兵线小兵 + 防御塔 + 基地水晶胜负闭环）

> **用途**：本任务书用于交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 3A** 的全量 C++ 实现、解耦扩展、编译验证以及（在用户确认后的）编辑器资产装配与 2P Dedicated Server PIE 联调验证。
> **工程根目录**：`H:\UE5\Unreal Projects\MobaDemo`
> **引擎版本**：Unreal Engine 5.9（`BuildSettingsVersion.Latest`、`EngineIncludeOrderVersion.Latest`）
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. 任务背景与当前已重构底座

当前 `MobaDemo` 已完成 **Phase 0 ~ Phase 2B** 战斗闭环，并刚完成了按 [C++ 与蓝图职责解耦任务书](../Cpp_Blueprint_Decoupling_GPT_Spec.md) 的架构重构。**Phase 3A 必须建立在这套已解耦的新骨架之上增量演进，严禁退回旧的耦合写法。**

### 1.1 当前已就绪的底座（只读对接，禁止破坏）
- **战斗解耦接口**：
  - [MobaTeamAgentInterface.h](../../Source/MobaDemo/Public/Combat/MobaTeamAgentInterface.h)：`IMobaTeamAgentInterface`（`GetMobaTeamTag()` 与 `AreHostile()`），已将敌我阵营判断从 `AMobaCharacterBase` 抽离。
  - [MobaCombatAimInterface.h](../../Source/MobaDemo/Public/Combat/MobaCombatAimInterface.h)：`IMobaCombatAimInterface`（`GetCombatAimDirection()`），技能层通过控制器接口获取瞄准方向，已解除对 `AMobaPlayerController` 的依赖。
  - [MobaUnitDeathListener.h](../../Source/MobaDemo/Public/Combat/MobaUnitDeathListener.h)：`IMobaUnitDeathListener`（`HandleUnitDied()`），由 [AMobaGameMode](../../Source/MobaDemo/Public/Framework/MobaGameMode.h) 实现，统一收口单位死亡规则裁决。
- **技能与 GAS 底座**：
  - [MobaAbilitySystemComponent.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAbilitySystemComponent.h) / [MobaAttributeSet.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAttributeSet.h)：`IncomingDamage` Meta Attribute 护甲减伤与死亡触发通道。
  - [MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h)：轻量技能根基类，提供 `GetCastRange()`、`GetPreviewInfo()`、`CalculateSkillDamage()`、`ApplyDamageToTarget()`。
  - [MobaTargetedMontageAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaTargetedMontageAbility.h) / [MobaGA_MeleeSweep.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_MeleeSweep.h) / [MobaGA_AreaImpact.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_AreaImpact.h)：已泛化的定向蒙太奇、近战单体与圆形 AOE 原型。
- **角色、控制器与 UI 底座**：
  - [MobaCharacterBase.h](../../Source/MobaDemo/Public/Character/MobaCharacterBase.h)：已预留弱引用 `AbilitySystemComponent` / `AttributeSet` 设计，明确“非玩家单位由子类自身持有强引用”。
  - [MobaPlayerController.h](../../Source/MobaDemo/Public/Framework/MobaPlayerController.h) + [MobaClickMoveComponent.h](../../Source/MobaDemo/Public/Framework/MobaClickMoveComponent.h) + [MobaInputConfig.h](../../Source/MobaDemo/Public/Framework/MobaInputConfig.h)：已拆分为组件化本地控制与数据驱动输入。
  - [MobaHUDWidget.h](../../Source/MobaDemo/Public/UI/MobaHUDWidget.h) + [MobaHealthBarWidget.h](../../Source/MobaDemo/Public/UI/MobaHealthBarWidget.h)：已采用 ViewModel + `BlueprintImplementableEvent` 模式，UI 排版全部在 UMG 蓝图完成。
  - [MobaDemo.Build.cs](../../Source/MobaDemo/MobaDemo.Build.cs)：已引入 `AIModule`、`NavigationSystem`、`GameplayAbilities`、`GameplayTags`、`GameplayTasks`、`UMG`、`NetCore`。
- **地图既有锚点**（详见 [Cloudbridge1v1_Map_Handoff.md](../Cloudbridge1v1_Map_Handoff.md)）：
  - `/Game/Assets/Maps/L_Mojia1v1` 已预置 `PlayerStart_Blue/Red`、`MinionSpawn_Blue/Red`、`TurretSpot_Blue/Red`、`LaneWaypoint_Center` 及连续 `RecastNavMesh`。

### 1.2 Phase 3A 的核心目标
打通 1v1 MOBA **对线与拆塔推基地** 核心玩法闭环：
1. **多单位统一战斗接口升级**：让英雄、小兵、防御塔、基地水晶（以及未来 Phase 3B/4 的机械师仆从、野怪）走同一套阵营、受击、边缘距离与死亡结算管道，无硬编码类型分支。
2. **兵线小兵系统**：双方波次刷兵 → 沿中路寻路推进 → 自动索敌交战（近战 + 远程投射物）→ 死亡清理。
3. **防御塔与基地水晶系统**：独立 `AActor` 建筑承载 GAS → 塔后水晶受前置外塔保护（`State.Structure.Protected`）→ 防御塔经典仇恨优先级与远程投射物攻击 → 推掉外塔解锁水晶 → 摧毁水晶触发对局胜负结算。
4. **可扩展性预留**：为后续 **Phase 3B（经济金币/商店装备）** 与 **法师/机械师多英雄接入** 预留清晰事件钩子（如击杀奖励钩子、通用投射物载体、伤害通知事件），做到**后续接经济或新英雄时无需回头重构小兵与防御塔源码**。

---

## 2. 硬性架构红线与 C++/蓝图解耦约束（必须严格遵守）

1. **严格遵守根目录 [AGENTS.md](../../AGENTS.md) 与职责分离原则**：
   - **ASC 归属边界**：
     - 玩家英雄继续由 `AMobaPlayerState` 持有强引用，复制模式为 `EGameplayEffectReplicationMode::Mixed`。
     - **非玩家单位（小兵 `AMobaMinionCharacter`、防御塔 `AMobaTurretActor`、水晶 `AMobaNexusActor`）必须在自身 `AActor` 上直接创建并强引用持有 `UMobaAbilitySystemComponent` 与 `UMobaAttributeSet`**，复制模式统一设为 `EGameplayEffectReplicationMode::Minimal`，并调用 `InitAbilityActorInfo(this, this)`。
   - **权威边界隔离**：
     - 刷兵定时器、小兵 `AIController` 寻路与目标切换、防御塔目标选择与攻击发射、投射物命中判定、建筑保护锁解锁、死亡结算与胜负判定**必须严格在 `HasAuthority()` 下执行**。
     - 投射物外观、防御塔锁定指示光束/预警圈、建筑摧毁特效、胜负结算弹窗、头顶血条**必须仅在客户端表现**（`GetNetMode() != NM_DedicatedServer` / `IsLocalController()`）。
   - **伤害通道唯一性**：所有来自英雄、小兵、防御塔的伤害必须全部通过 `DamageEffectClass` + `Data.Damage` `SetByCaller` 注入目标 `IncomingDamage`，在 `UMobaAttributeSet::PostGameplayEffectExecute` 统一完成护甲减伤、扣血与死亡触发。
   - **C++ 与蓝图边界**：
     - **严禁**在 C++ 中使用 `ConstructorHelpers::FObjectFinder*` 硬编码网格、粒子、材质、音效或 Widget 路径；所有资产引用、GE、蒙太奇、数值配置必须通过 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)` 暴露给蓝图 / DataAsset。
     - **严禁**在 C++ 中用 `SNew(...)` 或 `RebuildWidget` 手写 UI 控件树；胜负画面、塔锁定提示等全部交由 UMG 蓝图实现 `BlueprintImplementableEvent`。
   - **网络带宽与 `OnRep_` 规则**：
     - **严禁**在 `Tick` 等高频路径调用 `Reliable` RPC；**严禁**使用 `NetMulticast` RPC 同步持续状态特效（如受保护护盾、塔锁定线，统一走属性 `ReplicatedUsing` 或 `GameplayCue`）。
     - 服务端修改 `ReplicatedUsing` 属性（如小兵/建筑 `TeamTag`、防御塔 `CurrentTarget`、`GameState` `MatchPhase`/`WinningTeamTag`）后，若单机/ListenServer 或本地需要响应，必须显式调用对应 `OnRep_*`。
2. **UE 5.9 零弃用 API**：
   - 使用 `SetAssetTags()` / `GetAssetTags()`、`GetDynamicSpecSourceTags()`、`SetNetUpdateFrequency()`、`TObjectPtr<T>`，头文件 `*.generated.h` 置于最末。
3. **二进制资产操作约束**：
   - 严禁在磁盘直接读写或篡改 `.uasset` / `.umap` 二进制文件；所有蓝图/DataAsset/GE/UMG 创建与地图放置必须在用户确认后通过 UE 5.9 编辑器、Unreal MCP 或编辑器 Python 脚本执行。

---

## 3. 模块 0：面向多单位类型的解耦底座升级（先改接口，再建实体）

> 在写小兵和防御塔之前，先将现有只认 `AMobaCharacterBase` 的战斗链路泛化到通用接口，避免后续处处 `Cast` 具体子类。

### 3.1 新增通用战斗单位接口 `IMobaCombatUnitInterface`
- **位置**：`Source/MobaDemo/Public/Combat/MobaCombatUnitInterface.h`（及 `.cpp` 如需静态辅助函数）
- **核心成员**（使用 `UINTERFACE(BlueprintType)` 或 C++ 接口配合 `BlueprintNativeEvent`，推荐纯虚 + 蓝图可读辅助，或统一与 `IMobaTeamAgentInterface` 保持同风格）：
  1. `bool IsUnitDead() const`：单位是否已死亡/被摧毁。
  2. `void HandleUnitDeath(AActor* KillerActor)`：权威端执行单位死亡/摧毁流程。
  3. `float GetCombatRadius() const`：单位受击碰撞半径（cm）。
     - **为什么必须有它**：防御塔与基地水晶胶囊体/碰撞体半径可达 `120~250 cm`。如果近战英雄/近战小兵依然按中心点距离 `Dist2D <= AttackRange` 判定，会出现“人已经贴到塔身上了却打不到塔”的经典 Bug。所有近战距离与追击距离判定必须改为**边缘距离**：`Dist2D(Attacker, Target) - Target->GetCombatRadius() <= AttackRange`（下限钳制 `>= 0`）。
  4. `FGameplayTag GetUnitTypeTag() const`：返回单位语义标签（`Unit.Hero`、`Unit.Minion.Melee`、`Unit.Minion.Ranged`、`Unit.Structure.Tower`、`Unit.Structure.Nexus`），供游戏模式裁决、仇恨权重、技能过滤使用。
  5. `bool IsTargetableForCombat() const`：是否可被敌方选中、索敌与伤害（例如：已死亡返回 `false`；带有 `State.Structure.Protected` 的后排防御塔/基地水晶返回 `false`）。
- **接入现有基类**：
  - `AMobaCharacterBase` 实现 `IMobaCombatUnitInterface`：`IsUnitDead()` 复用 `IsDead()`；`HandleUnitDeath()` 转发 `HandleDeath()`；`GetCombatRadius()` 默认读取胶囊体半径 `GetCapsuleComponent()->GetScaledCapsuleRadius()`；`GetUnitTypeTag()` 默认读取可配置的 `UPROPERTY(EditDefaultsOnly) FGameplayTag UnitTypeTag;`（`AMobaHeroCharacter` 默认 `Unit.Hero`）。

### 3.2 泛化既有战斗、死亡与仇恨通知链路
1. **升级 `IMobaUnitDeathListener`**：
   - 将 [MobaUnitDeathListener.h](../../Source/MobaDemo/Public/Combat/MobaUnitDeathListener.h) 中的 `HandleUnitDied(AMobaCharacterBase& Victim, AActor* KillerActor)` 泛化为 `HandleUnitDied(AActor& Victim, AActor* KillerActor)`。
   - 同步更新 `AMobaCharacterBase::HandleDeath` 与 `AMobaGameMode::HandleUnitDied` 签名。
2. **新增权威受击事件通知（为防御塔“保护友方英雄”仇恨提供解耦通道）**：
   - 问题：MOBA 经典规则是“敌方英雄在塔下攻击我方英雄时，防御塔立刻转火攻击该敌方英雄”。如果让 `MobaAttributeSet` 直接 `#include` 并遍历 `AMobaTurretActor`，会产生新的反向依赖。
   - **解耦方案**：新增轻量监听接口 `IMobaCombatEventListener`（或复用事件广播器放在 `Combat/` 或 `AMobaGameMode` 上）：
     - 在 `UMobaAttributeSet::PostGameplayEffectExecute` 实际对存活目标造成 `MitigatedDamage > 0.0f` 后（`HasAuthority()`），从 `Context.GetInstigator()` / `GetEffectCauser()` 解析攻击者 `AActor* Attacker`（若是 `PlayerState` 则取其 `GetPawn()`），单向通知 `GetWorld()->GetAuthGameMode()`（实现 `IMobaCombatEventListener::NotifyUnitDamaged(AActor& Victim, AActor* Attacker, float Damage)`）。
     - 或由防御塔向 `AMobaGameMode` / `UMobaCombatEventRouter` 注册弱引用回调：当 `Victim` 与 `Attacker` 均为有效英雄（或 `Victim` 属于 `Unit.Hero`）且伤害发生时，通知同阵营防御塔评估是否触发强制转火。**`MobaAttributeSet` 绝不允许 `#include` 任何防御塔或小兵头文件。**
3. **升级 `UMobaAttributeSet::PostGameplayEffectExecute`**：
   - 将原先 `Cast<AMobaCharacterBase>(Data.Target.GetAvatarActor())` 改为通用 `AActor* VictimActor = Data.Target.GetAvatarActor()` + `IMobaCombatUnitInterface* VictimUnit = Cast<IMobaCombatUnitInterface>(VictimActor)`：
     - 校验 `!VictimUnit->IsUnitDead()`；
     - 扣血前校验 `VictimUnit->IsTargetableForCombat()`（若带 `State.Structure.Protected` 等无敌保护，免疫本次伤害且不触发飘字）；
     - 生命归零后调用 `VictimUnit->HandleUnitDeath(Killer)`。
4. **泛化追击、瞄准与近战/AOE 技能**：
   - [MobaClickMoveComponent.h](../../Source/MobaDemo/Public/Framework/MobaClickMoveComponent.h) / [.cpp](../../Source/MobaDemo/Private/Framework/MobaClickMoveComponent.cpp)：
     - `ChaseTarget` 与 `CombatAimTarget` 从 `TWeakObjectPtr<AMobaCharacterBase>` 泛化为 `TWeakObjectPtr<AActor>`；
     - 右键点击判定条件改为：`IMobaTeamAgentInterface::AreHostile(Hero, HitActor)` && `CombatUnit && CombatUnit->IsTargetableForCombat() && !CombatUnit->IsUnitDead()`；
     - 追击停步距离改为比较 `Dist2D - TargetCombatRadius <= CastRange`；
     - `TraceCombatCursor`（[MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)）需确保射线能命中带敌方建筑碰撞的 `ECC_Visibility`（或专用战斗通道），不会打不到防御塔/水晶。
   - [MobaTargetedMontageAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaTargetedMontageAbility.h) / [MobaGA_MeleeSweep.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_MeleeSweep.cpp) / [MobaGA_AreaImpact.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_AreaImpact.cpp)：
     - 基类 `ResolveHit(AActor* SourceActor)` 或内部检测不强转 `AMobaCharacterBase`（允许小兵、未来召唤物甚至非 Character Actor 复用）；
     - `FindActorsInAimSphere`（及 Overlap 查询）从仅查 `ECC_Pawn` 扩展为同时兼容可受击建筑碰撞（例如传入可配置的 `TArray<TEnumAsByte<EObjectTypeQuery>>` 或 `OverlapMultiByObjectType` 包含 `ECC_Pawn` 与 `ECC_WorldDynamic`）；
     - 增加 `UPROPERTY(EditDefaultsOnly, Category = "Ability|Targeting") bool bCanHitStructures = true;`（或 `FGameplayTagContainer IgnoredTargetUnitTypes`），以及 `FGameplayTagContainer AdditionalEffectsBlockedUnitTypes`（例如：Q 技能默认可对小兵和英雄造成伤害与眩晕，但是否能伤塔/晕塔完全由配置决定——**通常眩晕 `GE_Status_Stun` 应跳过 `Unit.Structure`**，避免防御塔被晕）。
     - 近战范围检查统一计入 `TargetCombatRadius`（如 `Dist2D - TargetRadius <= AttackRange`）。

### 3.3 新增通用投射物载体 `AMobaProjectileBase`
- **位置**：`Source/MobaDemo/Public/Combat/MobaProjectileBase.h` / `Private/Combat/MobaProjectileBase.cpp`
- **设计定位**：同时服务 Phase 3A 的**远程小兵普攻**、**防御塔炮弹**，以及未来 Phase 3B/4 的**法师远程飞弹 / 英雄指向性投射物**。
- **关键机制（C++ 仅管运动与权威碰撞，表现全放蓝图）**：
  1. 网络同步：`bReplicates = true`、`SetReplicateMovement(true)`（或由服务器推算位置同步给客户端；对于 `HomingTarget` 可同步轻量状态 `HomingTargetActor` + `Speed` 让客户端平滑插值）。
  2. 支持两种飞行模式（`EMobaProjectileMode`）：
     - `HomingTarget`：追踪锁定目标（防御塔炮弹、远程小兵普攻），目标在飞行途中死亡/失效时优雅销毁。
     - `LinearDirection`（为法师/机械师预留）：沿水平方向定速飞行，按 `MaxRange` 自动销毁，命中首个有效敌方单位。
  3. **权威命中结算**：
     - 仅在 `HasAuthority()` 下判定命中（距离阈值命中或碰撞 Overlap）；
     - 校验目标存活、敌我关系（`IMobaTeamAgentInterface::AreHostile(InstigatorActor, Target)`）与 `IsTargetableForCombat()`；
     - 若配置了 `DamageEffectClass` 与 `DamageAmount`，由 `InstigatorASC` 构建带 `Data.Damage` `SetByCaller` 的 `FGameplayEffectSpecHandle`（保留真实 `Instigator` 以便防御塔/英雄击杀与塔仇恨正确归属！）应用到目标 ASC，并触发可选 `ImpactCueTag`。
  4. **纯蓝图表现**：C++ 不硬编码任何网格或粒子，只提供 `USceneComponent` / `USphereComponent` 根组件及 `BlueprintImplementableEvent OnProjectileLaunched()` / `OnProjectileImpacted(FVector HitLocation)`，由 `BP_Projectile_Minion`、`BP_Projectile_Turret` 在编辑器挂载粒子/Mesh。

### 3.4 新增 `MobaGameplayTags`
在 [MobaGameplayTags.h](../../Source/MobaDemo/Public/MobaGameplayTags.h) / [.cpp](../../Source/MobaDemo/Private/MobaGameplayTags.cpp) 新增原生标签：
- 单位类型：
  - `Unit_Hero`（`"Unit.Hero"`）
  - `Unit_Minion`（`"Unit.Minion"`）
  - `Unit_Minion_Melee`（`"Unit.Minion.Melee"`）
  - `Unit_Minion_Ranged`（`"Unit.Minion.Ranged"`）
  - `Unit_Structure`（`"Unit.Structure"`）
  - `Unit_Structure_Tower`（`"Unit.Structure.Tower"`）
  - `Unit_Structure_Nexus`（`"Unit.Structure.Nexus"`）
- 状态与对局标签：
  - `State_Structure_Protected`（`"State.Structure.Protected"`）
  - `State_Match_Ended`（`"State.Match.Ended"`）
- 表现 Cue（可选）：
  - `GameplayCue_Structure_Destroyed`（`"GameplayCue.Structure.Destroyed"`）

---

## 4. 模块 1：兵线小兵系统（非玩家 ASC + 轻量 AI + 数据驱动刷兵）

### 4.1 小兵角色类 `AMobaMinionCharacter : public AMobaCharacterBase`
- **位置**：`Public/Character/MobaMinionCharacter.h` / `Private/Character/MobaMinionCharacter.cpp`
- **核心职责**：
  1. **自身持有强引用 ASC 与 AttributeSet**（严守红线，不挂在 PlayerState）：
     - `UPROPERTY(VisibleAnywhere, BlueprintReadOnly, Category = "GAS") TObjectPtr<UMobaAbilitySystemComponent> OwnedAbilitySystemComponent;`
     - `UPROPERTY() TObjectPtr<UMobaAttributeSet> OwnedAttributeSet;`
     - `OwnedAbilitySystemComponent->SetIsReplicated(true);`
     - `OwnedAbilitySystemComponent->SetReplicationMode(EGameplayEffectReplicationMode::Minimal);`
  2. **双端初始化**：
     - 构造函数或 `PostInitializeComponents()` 将基类的弱引用 `AbilitySystemComponent = OwnedAbilitySystemComponent`、`AttributeSet = OwnedAttributeSet` 接上；
     - 在 `BeginPlay()` 调用 `OwnedAbilitySystemComponent->InitAbilityActorInfo(this, this)`、`BindCombatStateCallbacks()`、`RefreshMovementSpeed()`、`BindHealthBarWidget()`；
     - 服务端额外执行：应用 `DefaultAttributesEffect`（Instant GE，从蓝图配置近战/远程属性）、授予 `StartupAbilities`（近战小兵配 `GA_Minion_MeleeAttack`，远程小兵配 `GA_Minion_RangedAttack`）。
  3. **阵营同步**：
     - `UPROPERTY(EditInstanceOnly, ReplicatedUsing = OnRep_TeamTag, BlueprintReadOnly, Category = "Team") FGameplayTag TeamTag;`
     - 覆写 `GetTeamTag()`；提供 `SetTeamTag()`（服务端设置后显式调用 `OnRep_TeamTag()`），`OnRep_TeamTag()` 可触发 `BlueprintImplementableEvent OnTeamTagUpdated` 供蓝图切换小兵材质颜色（蓝兵/红兵）。
  4. **死亡后尸体清理**：
     - 覆写 `HandleDeath()`（或通过 `CorpseLifeSpan = 2.5f`）：死亡播完动画后在服务端 `SetLifeSpan(CorpseLifeSpan)` 自动回收，防止战场堆积大量尸体 Actor。
  5. **默认配置**：
     - `AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;`
     - `AIControllerClass = AMobaMinionAIController::StaticClass();`（可蓝图覆写）。

### 4.2 远程小兵投射物攻击技能 `UMobaGA_RangedProjectileAttack : public UMobaTargetedMontageAbility`
- **位置**：`Public/AbilitySystem/Abilities/MobaGA_RangedProjectileAttack.h` / `Private/AbilitySystem/Abilities/MobaGA_RangedProjectileAttack.cpp`
- **设计定位**：通用远程普攻技能原型（远程小兵用，未来也能直接给远程英雄/机械师无人机复用）。
- **核心逻辑**：
  - 暴露属性：`ProjectileClass`（`TSubclassOf<AMobaProjectileBase>`）、`AttackRange`、`ProjectileSpeed`、`MuzzleOffset`；
  - `GetCastRange()` 返回 `AttackRange`；
  - `ResolveHit_Implementation`（仅服务端）：取当前锁定目标（可通过 `IMobaCombatAimInterface` 扩展 `GetCombatAimTarget()` 获取 AI 或玩家当前锁定目标，或沿瞄准方向寻敌），生成 `AMobaProjectileBase`（`HomingTarget` 模式），传入 `DamageEffectClass` 与 `CalculateSkillDamage()`。

### 4.3 小兵 AI 控制器 `AMobaMinionAIController : public AAIController, public IMobaCombatAimInterface`
- **位置**：`Public/AI/MobaMinionAIController.h` / `Private/AI/MobaMinionAIController.cpp`
- **运行边界**：`AAIController` 仅存在于服务端（Dedicated Server），客户端不运行任何 AI 逻辑。
- **核心行为（轻量定时器状态机，禁止在 Tick 中每帧全图扫描）**：
  1. **推进路径**：接收刷兵器注入的 `TArray<FVector> Waypoints`（至少包含中路交汇点 + 敌方外塔前点 + 敌方水晶前点），沿 `Waypoints` 调用 `MoveToLocation` 顺着 `RecastNavMesh` 推进。
  2. **周期性索敌扫描（`TargetScanInterval = 0.25f`）**：
     - 扫描半径 `AggroRadius`（如 `700.0f`）内的存活且 `IsTargetableForCombat()` 的敌方单位；
     - **MOBA 经典兵线仇恨优先级**（由高到低）：
       1. 正在攻击我方附近英雄的敌方小兵/英雄（或保留轻度呼救粘性，不死追进深塔）；
       2. 距离最近的敌方小兵（先清兵线）；
       3. 范围内的敌方建筑（防御塔/水晶）；
       4. 范围内的敌方英雄（距离最近）。
     - **脱战距离（`LeashDistance`）**：追击偏离当前推线锚点过远且目标不在射程内时，放弃追击回到兵线继续推进。
  3. **攻击与停步**：
     - 若有合法目标，计算边缘距离 `Dist2D - TargetCombatRadius`：
       - 大于普攻 `AttackRange`：调用 `MoveToActor`（或 `MoveToLocation`）靠近目标；
       - 小于等于 `AttackRange`：调用 `StopMovement()`，让小兵朝向目标，通过 `UMobaAbilitySystemComponent::TryActivateAbilityByInputTag(BasicAttackInputTag)` 触发普攻技能（注意：小兵在 `State.Dead` / `State.CrowdControl.Stun` / `State.Match.Ended` 时跳过）。
  4. **实现 `IMobaCombatAimInterface`**：
     - `GetCombatAimDirection()` 返回指向当前 `CurrentTarget` 的水平单位向量；同时提供 `GetCombatAimTarget()` 供远程普攻传递 `HomingTarget`。

### 4.4 数据驱动波次刷兵 `UMobaLaneWaveData` + `AMobaLaneSpawner`
- **位置**：`Public/Framework/MobaLaneSpawner.h` / `Private/Framework/MobaLaneSpawner.cpp`（及 `UMobaLaneWaveData` 定义文件）
- **`UMobaLaneWaveData : public UDataAsset`**：
  - 定义结构体 `FMobaMinionSpawnEntry`：`TSubclassOf<AMobaMinionCharacter> MinionClass`、`int32 Count`；
  - `TArray<FMobaMinionSpawnEntry> WaveEntries`（例如默认配 2 近战 + 1 远程，后续加炮车只需改 DataAsset，不改一行 C++）。
- **`AMobaLaneSpawner : public AActor`**：
  - 仅在 `HasAuthority()` 运行；
  - 暴露配置：`TeamTag`（`Team.Blue` / `Team.Red`）、`TObjectPtr<UMobaLaneWaveData> WaveData`、`float InitialSpawnDelay = 3.0f`、`float WaveInterval = 30.0f`、`float IntraWaveSpawnInterval = 0.6f`、`TArray<TObjectPtr<AActor>> WaypointActors`（按推进顺序摆放的路标，兼容地图里的 `LaneWaypoint_Center`、敌方 `TurretSpot_*` 与水晶点位）；
  - 顺序延迟生成波次内小兵（错开出生点，避免卡死重叠），自动注入 `TeamTag` 与 `Waypoints`；
  - 对外提供 `StopSpawning()`（并在对局结束时自动停刷，且在 `EndPlay` 清理所有定时器）。

---

## 5. 模块 2：防御塔与基地水晶系统（`AMobaStructureBase` + 保护链 + 塔仇恨）

### 5.1 建筑基类 `AMobaStructureBase`
- **位置**：`Public/Structure/MobaStructureBase.h` / `Private/Structure/MobaStructureBase.cpp`
- **继承接口**：`public AActor, public IAbilitySystemInterface, public IMobaTeamAgentInterface, public IMobaCombatUnitInterface`
- **组件与属性**：
  1. `TObjectPtr<UCapsuleComponent>`（或 `UBoxComponent` / `USphereComponent`）作为根碰撞体（需阻挡 `ECC_Pawn`、响应鼠标 `ECC_Visibility` 以便右键点塔攻击，同时不影响相机 `ECC_Camera`）；
  2. `TObjectPtr<UStaticMeshComponent>`（网格体，配置在蓝图子类）；
  3. `TObjectPtr<UWidgetComponent> OverheadHealthBarComponent`（复用 `UMobaHealthBarWidget` + `WBP_OverheadHealthBar`，仅非 DedicatedServer 绑定）；
  4. **强引用 GAS 组件**：`OwnedAbilitySystemComponent`（`Minimal` 复制模式）+ `OwnedAttributeSet`，在 `PostInitializeComponents` / `BeginPlay` 完成 `InitAbilityActorInfo(this, this)`，服务端应用 `DefaultAttributesEffect`（Instant GE）；
  5. **阵营与类型配置**：`TeamTag`（`EditInstanceOnly` / `EditDefaultsOnly`，支持 `ReplicatedUsing`）、`UnitTypeTag`、`CombatRadius`（如外塔 `150.0f`、水晶 `220.0f`）；
  6. **建筑无敌保护链（核心解耦机制）**：
     - `UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Structure|Protection") TArray<TObjectPtr<AMobaStructureBase>> PrerequisiteStructures;`
     - 在 `BeginPlay()`（`HasAuthority()`）：检查 `PrerequisiteStructures` 中是否存在未摧毁的建筑。若存在，为自身 `OwnedAbilitySystemComponent` 挂上 `State.Structure.Protected`（使用配置好的无限时长 `ProtectedEffectClass` 或 Loose Tag），使后排水晶在外塔存活期间完全不可选定/免疫伤害；
     - 暴露 `RefreshProtectionState()`：每当场上有建筑被摧毁时，由 `AMobaGameMode`（或订阅了死亡事件的管理者）刷新所有下游建筑的保护状态——一旦前置外塔全部被摧毁，自动移除 `State.Structure.Protected`，水晶解锁可被攻击！
  7. **摧毁处理（`HandleUnitDeath`）**：
     - `HasAuthority()` + 幂等判断 `!IsUnitDead()`；
     - 挂 `State.Dead`、取消技能、禁用或调整碰撞（不再阻挡移动或点选）、触发 `GameplayCue.Structure.Destroyed`、调用 `OnStructureDestroyed()`（`BlueprintImplementableEvent` 供蓝图切废墟网格/播倒塌表现）、通知 `IMobaUnitDeathListener`（`AMobaGameMode`）。

### 5.2 防御塔 `AMobaTurretActor : public AMobaStructureBase`
- **位置**：`Public/Structure/MobaTurretActor.h` / `Private/Structure/MobaTurretActor.cpp`
- **核心设计**：防御塔不走移动也不需要复杂行为树，采用简洁权威的**服务端定时器驱动索敌与攻击**：
  1. **可配置属性**：
     - `AttackRange = 850.0f`（含塔身半径或从中心算起，文档需明确统一口径，推荐中心到目标边缘 `Dist2D - TargetCombatRadius <= AttackRange`）；
     - `AttackInterval = 1.2f`；
     - `TSubclassOf<AMobaProjectileBase> ProjectileClass`、`FVector MuzzleOffset = FVector(0.0, 0.0, 420.0)`；
     - `TSubclassOf<UGameplayEffect> DamageEffectClass`、`float BaseAttackDamage = 180.0f`。
  2. **经典 MOBA 防御塔仇恨优先级（`HasAuthority()`）**：
     - **规则 1（护主优先 / 立即转火）**：当敌方英雄在防御塔 `AttackRange` 内对我方英雄造成伤害时（通过模块 0.2 的权威伤害通知钩子），若防御塔存活且该攻击者在射程内，防御塔**立刻强制切换 `CurrentTarget` 为该敌方英雄**。
     - **规则 2（目标粘性）**：若当前 `CurrentTarget` 仍存活、`IsTargetableForCombat()` 且未离开 `AttackRange`，保持攻击当前目标，不随意换目标。
     - **规则 3（重新索敌权重）**：当前目标失效或出范围后，扫描范围内敌方有效目标，按优先级选取：**敌方小兵（含未来召唤物） > 敌方英雄**（同优先级取最近）。
  3. **客户端同步锁定表现（零 RPC）**：
     - 同步属性：`UPROPERTY(ReplicatedUsing = OnRep_CurrentTarget) TWeakObjectPtr<AActor> CurrentTarget;`（或 `TObjectPtr<AActor>`）。
     - 服务端变更 `CurrentTarget` 后显式调用 `OnRep_CurrentTarget()`；
     - `OnRep_CurrentTarget()` 在客户端触发 `UFUNCTION(BlueprintImplementableEvent) void OnTurretTargetChanged(AActor* NewTarget, bool bIsTargetingLocalPlayer);`，蓝图即可轻松实现参考游戏风格的“塔下红线瞄准/脚下红圈警告”，且完全零多余 RPC。
  4. **攻击发射**：
     - 每间隔 `AttackInterval`（注意防止空转或进范围立即首帧重置过于频繁，可用轻量扫描定时 + 攻击冷却时间戳控制），向 `CurrentTarget` 生成 `AMobaProjectileBase`（`HomingTarget` 模式），传入 `DamageEffectClass` 和 `BaseAttackDamage`（`Instigator = this`）。

### 5.3 基地水晶 `AMobaNexusActor : public AMobaStructureBase`
- **位置**：`Public/Structure/MobaNexusActor.h` / `Private/Structure/MobaNexusActor.cpp`
- **职责**：
  - 默认 `UnitTypeTag = MobaTags::Unit_Structure_Nexus`；
  - 在地图实例中将 `PrerequisiteStructures` 配为己方外防御塔；
  - 自身不主动攻击，被摧毁后通过 `AMobaGameMode::HandleUnitDied` 直接触发对局胜负结算。

---

## 6. 模块 3：对局胜负结算与未来经济扩展钩子

### 6.1 同步对局状态 `AMobaGameState`
- **位置**：[MobaGameState.h](../../Source/MobaDemo/Public/Framework/MobaGameState.h) / [MobaGameState.cpp](../../Source/MobaDemo/Private/Framework/MobaGameState.cpp)
- **新增同步状态**：
  - 定义枚举 `EMobaMatchPhase : uint8 { InProgress, Ended }`；
  - `UPROPERTY(ReplicatedUsing = OnRep_MatchResult) EMobaMatchPhase MatchPhase = EMobaMatchPhase::InProgress;`
  - `UPROPERTY(ReplicatedUsing = OnRep_MatchResult) FGameplayTag WinningTeamTag;`
  - `DECLARE_MULTICAST_DELEGATE_TwoParams(FOnMatchResultChanged, EMobaMatchPhase, FGameplayTag);`
  - `FOnMatchResultChanged OnMatchResultChanged;`
  - 服务端方法 `SetMatchResult(EMobaMatchPhase NewPhase, const FGameplayTag& InWinningTeamTag)`：修改后显式调用 `OnRep_MatchResult()` 并 `ForceNetUpdate()`。

### 6.2 `AMobaGameMode` 按 `UnitTypeTag` 分发裁决 + 经济扩展钩子
- **位置**：[MobaGameMode.h](../../Source/MobaDemo/Public/Framework/MobaGameMode.h) / [MobaGameMode.cpp](../../Source/MobaDemo/Private/Framework/MobaGameMode.cpp)
- **改造 `HandleUnitDied(AActor& Victim, AActor* KillerActor)`**：
  - 从 `IMobaCombatUnitInterface` 获取 `UnitTypeTag` 与 `IMobaTeamAgentInterface` 获取 `VictimTeamTag`，按类型清晰分发：
    1. **`Unit.Hero`**：沿用现有 K/D 结算与 5 秒复活调度（若比赛尚未结束）。
    2. **`Unit.Minion`**：触发奖励扩展钩子（暂不加金币逻辑，留钩子）。
    3. **`Unit.Structure.Tower`**：遍历场内 `AMobaStructureBase` 调用 `RefreshProtectionState()` 解锁后续水晶，并触发奖励扩展钩子。
    4. **`Unit.Structure.Nexus`**：判定获胜阵营（与被毁水晶相对的另一方阵营），调用 `EndMatch(WinningTeamTag)`。
- **对局结束 `EndMatch(const FGameplayTag& WinningTeamTag)`**：
  1. 幂等校验（若已 `Ended` 则忽略）；
  2. 清理所有英雄复活定时器（`RespawnTimers`）；
  3. 停止场内所有 `AMobaLaneSpawner` 刷兵，销毁或冻结未结束小兵与防御塔攻击（或通过为场内英雄/小兵/防御塔统一挂上 `State.Match.Ended` 标签 + 取消技能停移动）；
  4. 调用 `MobaGameState->SetMatchResult(EMobaMatchPhase::Ended, WinningTeamTag)`。
- **为 Phase 3B 经济系统预留钩子（零侵入扩展点）**：
  - 在 `AMobaGameMode`（或独立轻量 CombatEventRouter）声明：
    - `DECLARE_MULTICAST_DELEGATE_ThreeParams(FOnCombatRewardEvent, AActor& /*Victim*/, AActor* /*KillerActor*/, FGameplayTag /*UnitTypeTag*/);`
    - `virtual void HandleCombatReward(AActor& Victim, AActor* KillerActor, const FGameplayTag& UnitTypeTag) {}`
  - 这样后续做 Phase 3B 金币与补刀经济时，只需在 `GameMode` 挂接经济组件/实现此钩子即可，**无需改动小兵、防御塔或水晶任何源码**。
- **英雄复活与结束状态兼容**：
  - 将 `MobaTags::State_Match_Ended` 加入 `AMobaCharacterBase::HardMovementBlockedTags`（与 `UMobaGameplayAbility` 通用阻塞 Tag），确保对局结束后双方立刻停手定身等待结算展示。

### 6.3 战斗 HUD 胜负表现桥接 `UMobaHUDWidget`
- **位置**：[MobaHUDWidget.h](../../Source/MobaDemo/Public/UI/MobaHUDWidget.h) / [MobaHUDWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHUDWidget.cpp)
- **改动（严守 ViewModel 边界，不手写 UMG 控件）**：
  - 在 `BindGameState` 订阅 `AMobaGameState::OnMatchResultChanged`（并在 `UnbindRoster` / `NativeDestruct` 规范解绑）；
  - 新增 `UFUNCTION(BlueprintImplementableEvent, Category = "UI") void OnMatchEnded(bool bLocalPlayerWon, FGameplayTag WinningTeamTag);`；
  - 收到结束通知且 `OwnState` 有效时，比较 `OwnState->GetTeamTag() == WinningTeamTag` 计算 `bLocalPlayerWon` 并通知 `WBP_BattleHUD` 弹出“VICTORY / DEFEAT”结算界面（以及在 `BindGameState` 时处理已经结束的断线重连/迟到边界）。

---

## 7. 明确排除范围（留到 Phase 3B / Phase 4，本次不要做）

- 金币数值同步、补刀跳钱飘字、经济面板与商店购买装备（仅保留 `HandleCombatReward` / 委托钩子）。
- 野区野怪刷新与 Buff 效果、塔后回血包（`Trigger_HealPack_*`）、草丛隐身/视野战争迷雾。
- 多英雄选择界面、法师 / 机械师技能与资产接入（但投射物 `AMobaProjectileBase` 必须按本规范保留其扩展性）。
- 对局结束后的“再来一局 / 返回大厅”无缝切图流程（本阶段停留在胜利/失败结算状态即可）。

---

## 8. 配套 UE 5.9 编辑器资产配置与地图装配清单

> **注意**：严禁在磁盘直接修改 `.uasset` / `.umap` 文件！C++ 编译通过后，需在用户确认后通过 UE 5.9 编辑器、Unreal MCP 或编辑器 Python 脚本安全创建和摆位下列资产：

| 资产路径 / 场景对象 | 类型 / 父类 | 关键装配与数值参考 |
| :--- | :--- | :--- |
| `/Game/Blueprints/AbilitySystem/GE_State_Protected` | `UGameplayEffect`（Infinite） | 授予 `State.Structure.Protected` |
| `/Game/Blueprints/AbilitySystem/GE_MinionMelee_DefaultAttributes` | `UGameplayEffect`（Instant） | 例：`MaxHealth=450`、`Health=450`、`AttackDamage=28`、`Armor=5`、`MoveSpeed=350` |
| `/Game/Blueprints/AbilitySystem/GE_MinionRanged_DefaultAttributes` | `UGameplayEffect`（Instant） | 例：`MaxHealth=300`、`Health=300`、`AttackDamage=42`、`Armor=0`、`MoveSpeed=350` |
| `/Game/Blueprints/AbilitySystem/GE_Turret_DefaultAttributes` | `UGameplayEffect`（Instant） | 例：`MaxHealth=2500`、`Health=2500`、`Armor=30` |
| `/Game/Blueprints/AbilitySystem/GE_Nexus_DefaultAttributes` | `UGameplayEffect`（Instant） | 例：`MaxHealth=4000`、`Health=4000`、`Armor=20` |
| `/Game/Blueprints/Combat/BP_Projectile_Minion` | `AMobaProjectileBase` 蓝图子类 | 配静态球体/尾迹粒子，隐藏碰撞仅服务表现 |
| `/Game/Blueprints/Combat/BP_Projectile_Turret` | `AMobaProjectileBase` 蓝图子类 | 配能量球/光效，挂 `OnProjectileImpacted` 特效 |
| `/Game/Blueprints/AbilitySystem/GA_Minion_MeleeAttack` | `UMobaGA_MeleeSweep` 蓝图子类 | `StartupInputTag=Ability.Attack.Basic`、`AttackRange=140`、`DamageEffectClass=GE_Damage_SetByCaller` |
| `/Game/Blueprints/AbilitySystem/GA_Minion_RangedAttack` | `UMobaGA_RangedProjectileAttack` 蓝图子类 | `StartupInputTag=Ability.Attack.Basic`、`AttackRange=520`、`ProjectileClass=BP_Projectile_Minion`、`DamageEffectClass=GE_Damage_SetByCaller` |
| `/Game/Blueprints/Minions/BP_Minion_Melee` | `AMobaMinionCharacter` 蓝图子类 | `UnitTypeTag=Unit.Minion.Melee`，配骨架/蒙太奇/默认属性与普攻、头顶绑定 `WBP_OverheadHealthBar` |
| `/Game/Blueprints/Minions/BP_Minion_Ranged` | `AMobaMinionCharacter` 蓝图子类 | `UnitTypeTag=Unit.Minion.Ranged`，同上配远程默认属性与远程普攻 |
| `/Game/Blueprints/Minions/DA_LaneWave_Default` | `UMobaLaneWaveData` | `2 x BP_Minion_Melee` + `1 x BP_Minion_Ranged` |
| `/Game/Blueprints/Structures/BP_Turret_Blue` / `Red` | `AMobaTurretActor` 蓝图子类 | `TeamTag`、`UnitTypeTag=Unit.Structure.Tower`、`ProjectileClass=BP_Projectile_Turret`、`OnTurretTargetChanged` 红线/警告表现、`WBP_OverheadHealthBar` |
| `/Game/Blueprints/Structures/BP_Nexus_Blue` / `Red` | `AMobaNexusActor` 蓝图子类 | `TeamTag`、`UnitTypeTag=Unit.Structure.Nexus`、`WBP_OverheadHealthBar` |
| `/Game/Blueprints/UI/WBP_BattleHUD` | `UMobaHUDWidget` 蓝图子类 | 实现 `OnMatchEnded`：显示胜利（蓝/红方胜）或失败结算遮罩 |
| `L_Mojia1v1` 场景摆位 | 地图实例装配 | 放置蓝红 `BP_Turret_*`（对齐 `TurretSpot_*`）、蓝红 `BP_Nexus_*`（设置 `PrerequisiteStructures` 指向己方外塔）、蓝红 `AMobaLaneSpawner`（对齐 `MinionSpawn_*` 并填入路标序列） |

---

## 9. 编译与 2P Dedicated Server PIE 验收清单

完成后请执行并报告以下验证结果（严禁隐瞒警告或跳过失败项）：

1. **C++ 编译**：关闭编辑器后编译 `MobaDemoEditor Win64 Development`：
   - [ ] **0 Error**、**0 UE 5.9 弃用 API 警告**；
   - [ ] 检查头文件中无新增 `ConstructorHelpers`、无 `SNew`、无反向依赖（`MobaAttributeSet` / `MobaGameplayAbility` 不 `#include` 具体小兵/防御塔/玩家控制器）。
2. **2P Dedicated Server PIE 实测验证**（`/Game/Assets/Maps/L_Mojia1v1`，Dedicated Server + 2 Clients）：
   - [ ] **兵线推进与交火**：开局后蓝红双方在 `MinionSpawn_*` 按波次生成近战与远程小兵，沿 `RecastNavMesh` 向中路推进并在中路相遇交火；双方客户端均可看到小兵移动、攻击动作、远程飞弹与头顶血条扣减，小兵死亡后自动回收。
   - [ ] **玩家交互与边缘距离**：英雄右键点击敌方小兵、防御塔、解锁后的水晶均能自动追击到边缘射程内并挥出普攻（不出现贴脸打空气或必须走到塔心才能打到的情况）；Q 技能可对小兵造成伤害与眩晕，但不会眩晕防御塔。
   - [ ] **防御塔保护链**：外塔存活时，水晶身上带有 `State.Structure.Protected` 不可被选中和伤害；外塔被摧毁后，水晶保护自动解除并可被攻击。
   - [ ] **防御塔仇恨逻辑**：兵线进塔后塔优先打小兵；此时若敌方英雄在塔范围内攻击我方英雄，防御塔立刻转火攻击敌方英雄，且客户端可见锁定指示与防御塔弹道；离开射程或死亡后恢复索敌。
   - [ ] **水晶胜负闭环**：摧毁红方水晶后，`GameState` 同步 `MatchPhase = Ended`、`WinningTeamTag = Team.Blue`，双方刷兵停止、英雄定身禁用技能，蓝方 HUD 显示胜利、红方 HUD 显示失败。

## 10. 云桥竞技场的实际装配与表现调参

在 UE 5.9 打开 `/Game/Assets/Maps/L_Mojia1v1`。Play 设置选择 **Play As Client**、玩家数 **2**，勾选 **Run Under One Process**。地图中两组 `CombatTurret`、`CombatNexus` 和 `LaneSpawner` 分别归属蓝红两方。

| 想调什么 | 编辑器位置 | 当前行为 |
| --- | --- | --- |
| 双方镜头与自由平移 | `/Game/Blueprints/Camera/BP_MobaCameraRig`，`BP_PlayerController.CameraControl` | 俯角 55°，蓝方偏航 −45°，红方在此基础上转 180°。每个客户端读取自己的 PlayerState。两方从自家基地推向敌方时都从左下走向右上。Y 切换跟随，方向键按屏幕方向平移，空格回到英雄，滚轮缩放。 |
| 第一波的时间与数量 | 地图中的 `LaneSpawner_Blue/Red`，`/Game/Blueprints/Minions/DA_LaneWave_Default` | 开局 3 秒后出兵，每 30 秒一波；每方 2 近战、1 远程，同波内错开 0.6 秒。 |
| 兵种外观与动作 | `BP_Minion_Melee`、`BP_Minion_Ranged` | 两方分别使用 Dawn、Dusk 网格。每个兵种独立配置待机、跑动、攻击和死亡动画。服务端复制攻击序号，客户端播放动作，尸体默认保留 2.5 秒。 |
| 弹道、命中与拆塔 | `BP_Projectile_Minion`、`BP_Projectile_Turret`、`BP_Turret_*`、`BP_Nexus_*` | 兵弹与塔弹各自配置速度、尾迹和命中粒子。塔的光束随锁定目标移动。建筑被摧毁时播放一次爆发，关闭对应地图装饰、导航阻挡体的运行时碰撞和血条。关卡沿用已烘焙的导航网格。 |
| 施法与命中反馈 | `GA_SkillQ`、`GCN_Combat_SkillQImpact`、`GCN_Combat_Hit`、`WBP_DamageNumber` | Q 配地面冲击圈与粒子。受击的伤害飘字显示护甲减免后的实际数值。 |
| 敌我识别与结算 | `WBP_OverheadHealthBar`、`WBP_BattleHUD` | 双方各自看到友军绿血条、敌军红血条。顶部蓝红分数按阵营显示。水晶摧毁后，各客户端按自己的阵营选择胜利或失败面板，并在 0.38 秒内渐入暗色背景和结算标题。 |

塔射程按塔心到目标碰撞边缘计算，默认 850 cm。英雄普攻与追击使用相同的目标边缘口径。关卡中外塔使用 230 cm 受击半径，水晶使用 550 cm 受击半径，以匹配原有底座和导航障碍。后续调整美术尺寸时，请一起核对场景碰撞和攻击距离。

英雄的 ASC 留在 PlayerState；小兵和建筑各自持有 ASC。修改兵种、波次、投射物和 HUD 使用上述蓝图或 DataAsset。后续添加补刀经济可订阅 GameMode 的 `OnCombatReward`。

### 2026-12-10 双客户端验收记录

UE 5.9 编译 `MobaDemoEditor Win64 Development` 通过，最终编译记录中没有 C++ 错误或弃用警告。`MobaAttributeSet` 和 `MobaGameplayAbility` 没有反向引用具体小兵、塔或玩家控制器，运行时模块未检出 `ConstructorHelpers` 或 `SNew`。

| 实测场景 | 结果 |
| --- | --- |
| 蓝红双方视角 | 在各自客户端把英雄前方 300 cm 的兵线点投影到屏幕，两边均向右上。两边分别解锁、向屏幕上方平移再回中，均回到自己的英雄。两端友军血条均为绿，敌军均为红。 |
| 兵线 | 首波每方各 2 近战、1 远程。服务端自然推线交火；两个客户端都检测到攻击动画、远程弹道和头顶血条。死亡小兵在服务端与两个客户端均被回收。 |
| 本地输入与权威命中 | 测试从蓝方窗口投影并点选目标，通过 Enhanced Input 注入实际移动/施法动作。英雄能追击并普攻小兵、外塔和已解锁水晶。Q 对小兵造成伤害和眩晕，对塔造成伤害且未施加眩晕。 |
| 仇恨与保护 | 两端均显示塔锁定进塔小兵，敌方英雄伤害守方英雄后光束转向攻击者。独立应用保护 GE 能赋予保护标签。外塔存活时水晶保持 4000 HP，外塔倒下后水晶可受击。 |
| 蓝方获胜 | 服务端和两个客户端同步 `Ended / Team.Blue`。P1 显示胜利，P2 显示失败。英雄均收到比赛结束标签，再经过一个完整波次间隔没有新兵。 |
| 红方获胜 | 重新开局摧毁蓝方外塔和水晶，蓝方窗口显示失败，红方窗口显示胜利。 |

主场景最终 **36 项通过**，反向结算 **2 项通过**。测试使用服务端传送与注入伤害来布置塔仇恨和拆水晶的场景。兵线首轮交火、英雄点选、技能伤害以及两个客户端的 UI 均经过实际游戏路径。验证过程中修复了小兵属性首次复制早于 `BeginPlay` 引发的断言；点选普攻携带目标引用，服务端在命中时复核敌我、攻击范围和边缘距离。早期测试曾将已经死亡的英雄用于点塔，或把已脱离控制器的小兵传送到仅服务端可见的位置。最终用例等待正常复活并核对客户端目标位置后再输入。

本机记录保存在 `Saved/Phase3A_Verification`，其中 `FinalChecks.txt` 是最后两局的逐项结果，`PIE.log` 包含同次编辑器进程中的诊断与重跑，另附编译日志和蓝方开局、胜利截图。验证覆盖同进程 Dedicated Server PIE。独立进程打包、断线重连与性能基准尚未实测。

编辑器加载资源时仍会报告 Greystone 示例角色蓝图的旧 VR 节点和输入映射错误/警告、`ABP_MobaGreystone` 初始化时的除零警告，以及旧出场蒙太奇的空粒子通知。KiteDemo 的两项场景网格另有重新保存物理数据的烘焙提示。新检出的工作区还需要本机使用的 Paragon 与场景美术资源，部分资源目录由 Git 忽略。
