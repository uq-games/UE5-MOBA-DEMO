# MobaDemo C++ 与蓝图职责解耦及代码去耦合重构任务书

> **用途**：本任务书用于交给 **ChatGPT（Codex / 桌面端）** 分阶段执行 `MobaDemo` 项目的 **C++ / 蓝图职责分离** 与 **模块解耦重构**。
> **工程根目录**：`H:\UE5\Unreal Projects\MobaDemo`
> **引擎版本**：Unreal Engine 5.9（`BuildSettingsVersion.Latest`、`EngineIncludeOrderVersion.Latest`）
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. 文档定位、目标与重构红线

当前 `MobaDemo` 已经跑通 Phase 1（移动、俯视角相机、阵营分配）与 Phase 2A/2B（GAS 普攻/Q 技能、护甲结算、死亡与泉水复活、本地 HUD、追击普攻、飘字与范围指示器）。为了支撑后续 Phase 3 演进（多英雄如法师/机械师、W/E/R 多技能、小兵、野怪、防御塔、商店装备），需要先解决当前源码中积累的两类架构债务：

1. **大量适合放在蓝图 / UMG / DataAsset / GameplayCueNotify 资产中的内容被硬塞进了 C++**：包括手写 Slate 控件树、UWidget 布局、字体颜色与中文文案、`ConstructorHelpers` 硬编码特效/材质路径、运行时 `NewObject` 硬编码按键、相机/技能/视觉调优常量、纯数据型复活恢复 GE。
2. **类与模块之间存在过度耦合与上帝类膨胀**：`AMobaPlayerController` 承担 6 类职责且直接 `Cast` 具体技能子类；`UMobaGameplayAbility` 反向依赖 `AMobaPlayerController` 并把单一施法模型写死在基类；`AMobaCharacterBase` 截胡单个技能的 `GameplayCue` 并直接写入英雄 K/D 计分；`HeroCharacter` ↔ `GameMode` ↔ `PlayerState` ↔ `CharacterBase` 形成四向互相 `#include` 与回调环。

### 1.1 C++ 与蓝图 / 资产职责切分原则

| 所属层面 | 必须保留在 C++ 的内容 | 必须迁回蓝图 / UMG / DataAsset / 资产的内容 |
| :--- | :--- | :--- |
| **GAS 与战斗规则** | ASC/AttributeSet 归属与网络同步、Meta Attribute `IncomingDamage` 与护甲结算、TargetData 同步与服务端权威防作弊校验、Tag 驱动激活与通用技能原型骨架 | 具体技能数值（伤害、半径、前偏移、冷却/蓝耗 GE、附加状态 GE）、纯数据类 GE（如复活恢复）、`AnimMontage` 与 `AnimNotify` 事件配置 |
| **表现层（VFX / 飘字）** | 通用 `GameplayCueNotify` 触发时机与参数透传（如命中半径、敌我判定、伤害数值） | 粒子模板（Cascade/Niagara）、Decal 材质、贴图、颜色、缩放、持续时长、飘字字体/描边/飘动淡出动画（`WBP_*` + `GCN_*` + `BP_*`） |
| **UI（HUD / 血条）** | 绑定 ASC 属性委托 / Tag 委托 / GameState 名单与 PlayerState 委托的 ViewModel 数据桥接层 | 所有 UMG 控件树排版、锚点、尺寸、颜色、字体、本地化文案、技能槽位外观与冷却遮罩动效（`WBP_BattleHUD`、`WBP_DamageNumber`） |
| **输入与镜头** | 客户端预测寻路算法、拐角防贴墙转向平滑、本地输入触发桥接、相机跟随/缩放/平移数学逻辑 | 键位映射（`IMC_*`）、`InputAction`（`IA_*`）、技能输入映射表（`UMobaInputConfig` DataAsset）、相机俯视角/臂长/平滑系数/缩放区间（`BP_MobaCameraRig`） |
| **对局与实体关系** | 权威复活定时器调度、阵营敌我判断接口、移动阻塞权威拦截 | 出生点标签映射配置、英雄/小兵蓝图默认装配（`BP_MobaHeroCharacter`、`BP_MobaGamemode`、`BP_PlayerController`） |

> **项目内现有优良示范（重构时请严格对齐此风格）**：
> - [UMobaHealthBarWidget](../Source/MobaDemo/Public/UI/MobaHealthBarWidget.h) + `WBP_OverheadHealthBar`：C++ 只负责绑定 ASC 属性委托与刷新进度条/触发 `BlueprintImplementableEvent`，外观全在 UMG 蓝图。
> - [UAnimNotify_SendGameplayEvent](../Source/MobaDemo/Public/Animation/AnimNotify_SendGameplayEvent.h)：C++ 提供通用触发器，具体 `EventTag` 在蒙太奇编辑器装配。
> - [UMobaAttributeSet](../Source/MobaDemo/Public/AbilitySystem/MobaAttributeSet.h)：只包含纯属性同步、Clamp 与 Meta 伤害通道。

### 1.2 严禁破坏的架构红线（对齐根目录 `AGENTS.md`）

1. **ASC 与 AttributeSet 归属**：英雄的 `UMobaAbilitySystemComponent` 与 `UMobaAttributeSet` 必须挂载在 `AMobaPlayerState` 上；服务端在 `PossessedBy`、客户端在 `OnRep_PlayerState` 调用 `InitAbilityActorInfo(PS, this)`。非玩家单位（未来小兵/防御塔）挂在自身 `AActor`。
2. **权威边界隔离**：所有伤害结算、护甲计算、扣血、状态 Tag 施加（`State.Dead`、`State.CrowdControl.Stun`）、死亡判定、击杀/死亡计数与复活调度必须受 `HasAuthority()` 保护；所有 HUD、镜头、本地寻路预览、飘字与冲击波表现必须限制在客户端（`IsLocalController()` / `GetNetMode() != NM_DedicatedServer`）。
3. **伤害通道规范**：伤害必须通过非同步 Meta Attribute `IncomingDamage`（`Data.Damage` `SetByCaller`）流入 `UMobaAttributeSet::PostGameplayEffectExecute` 统一扣血和触发死亡；`PreAttributeChange` 仅做数值 Clamp，严禁包含业务逻辑。
4. **表现层同步规范**：持续状态特效必须走 `GameplayCue`（`GameplayCue.` 前缀），严禁使用 `NetMulticast` RPC；严禁在 `Tick` 等高频路径调用 `Reliable` RPC。
5. **C++ `OnRep_` 触发规则**：服务端修改 `ReplicatedUsing` 属性（如 `TeamTag`、`Kills`、`Deaths`、`RespawnEndTime`）后，若服务端或本地 Host 需要同步通知 UI/逻辑，必须显式调用 `OnRep_*` 或独立服务端逻辑。
6. **保留已验证的 Phase 1/2 稳定性设计**：
   - 保留 `AMobaHeroCharacter::RefreshMovementSpeed()` 的 `if (MoveSpeed > 0.0f)` 保护；
   - 严禁在死亡或 `UnPossessed` 时清空旧 Hero 身上的 `AbilitySystemComponent` / `AttributeSet` 弱引用或把 `ASC->AvatarActor` 置空（保证尸体阶段死亡动画与状态查询正常）；
   - 死亡后 `GetLivingCameraTarget()` 返回 `nullptr`，保持 `AMobaCameraRig` 原地自由观战行为不被破坏；
   - 严守 UE 5.9 零弃用 API（`SetAssetTags` / `GetAssetTags`、`GetDynamicSpecSourceTags`、`SetNetUpdateFrequency`、`TObjectPtr<T>`、`*.generated.h` 置于 `#include` 最末）。
7. **二进制资产操作约束**：严禁在磁盘直接读写或修改 `.uasset` / `.umap` 二进制文件；所有蓝图/Widget/DataAsset/GE/GCN 资产创建与修改必须在用户确认后通过 UE 5.9 编辑器、Unreal MCP 或编辑器 Python 脚本完成。

---

## 2. 问题全景总览表（11 项重构任务，覆盖全部 Backlog 遗留项）

| 任务 ID | 优先级 | 问题分类 | 涉及核心文件 | 核心问题与现有 Backlog 对应 |
| :--- | :--- | :--- | :--- | :--- |
| **R1-1** | **P0** | 硬塞 C++ & 耦合 | [MobaCharacterBase.h](../Source/MobaDemo/Public/Character/MobaCharacterBase.h)、[.cpp](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp) | `HandleGameplayCue` 截胡并硬编码特判 `GameplayCue.Combat.SkillQImpact`（覆盖 `AI-P2B-01`） |
| **R1-2** | **P0** | 硬塞 C++ & 耦合 | [MobaCombatCueSprite.cpp](../Source/MobaDemo/Private/Presentation/MobaCombatCueSprite.cpp)、[MobaDamageNumber.cpp](../Source/MobaDemo/Private/Presentation/MobaDamageNumber.cpp)、[MobaSkillImpact.cpp](../Source/MobaDemo/Private/Presentation/MobaSkillImpact.cpp)、[MobaMoveFeedback.cpp](../Source/MobaDemo/Private/Presentation/MobaMoveFeedback.cpp) | `ConstructorHelpers` 硬编码资产路径、C++ `SNew` 手搓 Slate 飘字与图标、跨类魔法数依赖、未清定时器（覆盖 `AI-P2B-01`、`AI-P2B-02`） |
| **R1-3** | **P0** | 硬塞 C++ & 耦合 | [MobaHUDWidget.h](../Source/MobaDemo/Public/UI/MobaHUDWidget.h)、[.cpp](../Source/MobaDemo/Private/UI/MobaHUDWidget.cpp)、[MobaPlayerController.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) | `BuildNativeLayout()` 在 C++ 拼全套 UMG 控件树与中文文案，且写死单个 `SkillQText` 与 `Cooldown_Skill_Q` |
| **R1-4** | **P0** | 硬塞 C++ | [MobaCameraRig.h](../Source/MobaDemo/Public/Camera/MobaCameraRig.h)、[.cpp](../Source/MobaDemo/Private/Camera/MobaCameraRig.cpp)、[MobaPlayerController.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) | 相机参数硬编码在匿名 `namespace`；运行时 `NewObject` 硬编码 `Y`/`Space` 与 `IsInputKeyDown` 轮询方向键 |
| **R2-1** | **P0** | 架构过度耦合 | [MobaGameplayAbility.h](../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h)、[.cpp](../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp) | 公共基类写死“停步+瞄准+蒙太奇+Overlap”单一模板，且直接 `#include` 反向依赖 `AMobaPlayerController` |
| **R2-2** | **P0** | 硬塞 C++ & 耦合 | [MobaGA_BasicAttack.h](../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_BasicAttack.h)/[.cpp](../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_BasicAttack.cpp)、[MobaGA_SkillQ.h](../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_SkillQ.h)/[.cpp](../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_SkillQ.cpp) | 具体技能按 `SkillQ` 键位命名且写死单 `StunEffectClass` 与 Cue Tag，无法复用于 W/E/R 或新英雄 |
| **R2-3** | **P0** | 架构过度耦合 | [MobaPlayerController.h](../Source/MobaDemo/Public/Framework/MobaPlayerController.h)、[.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)、[MobaMoveFeedback.h](../Source/MobaDemo/Public/Presentation/MobaMoveFeedback.h) | 695 行上帝类承担 6 大职责，直接 `Cast<UMobaGA_BasicAttack>`/`Cast<UMobaGA_SkillQ>`，硬编码 Q 技能预瞄（覆盖 `AI-P2B-04`） |
| **R3-1** | **P1** | 架构过度耦合 | [MobaCharacterBase.cpp](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp)、[MobaHeroCharacter.cpp](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)、[MobaGameMode.cpp](../Source/MobaDemo/Private/Framework/MobaGameMode.cpp)、[MobaPlayerState.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp) | 四向循环引用；英雄 K/D 计分硬塞在 `CharacterBase`；`PlayerState` 反向调用 `GameMode` 定时器；`RespawnAt` 原子性瑕疵（覆盖 `AI-P2B-03`） |
| **R3-2** | **P1** | 硬塞 C++ | [MobaRespawnRestoreEffect.h](../Source/MobaDemo/Public/AbilitySystem/MobaRespawnRestoreEffect.h)、[.cpp](../Source/MobaDemo/Private/AbilitySystem/MobaRespawnRestoreEffect.cpp)、[MobaCharacterBase.cpp](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp) | 用 C++ 子类硬编码生成纯数据型 GE，且 `RespawnAt` 写死 `StaticClass()` |
| **R3-3** | **P2** | 架构过度耦合 | [MobaCharacterBase.cpp](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp)、[MobaGameMode.cpp](../Source/MobaDemo/Private/Framework/MobaGameMode.cpp) | `IsHostileTo` 强转 `AMobaCharacterBase` 排斥非 Character 单位；`FindTeamPlayerStart` 硬编码字符串分支 |
| **R3-4** | **P2** | 冗余与真源分散 | [MobaHeroCharacter.cpp](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)、[MobaCharacterMovementComponent.cpp](../Source/MobaDemo/Private/Character/MobaCharacterMovementComponent.cpp) | `AMobaHeroCharacter::IsDead()` 重复基类实现；移动阻塞 Tag 判断分散在两处；地面法线阈值 `0.55f` 散落 4 处（覆盖 `AI-P2B-04`） |

---

## 3. 阶段 R1（P0）— UI、表现层、相机与输入的资产化与去硬编码

> 建议优先执行阶段 R1，先将散落在 C++ 中的资产路径、Slate UI、硬编码调优常量与键位全部收归蓝图/资产。

### Task R1-1：移除 `AMobaCharacterBase::HandleGameplayCue` 单技能特判（含 `AI-P2B-01`）

- **现状位置**：
  - [MobaCharacterBase.h#L22,L31-L32](../Source/MobaDemo/Public/Character/MobaCharacterBase.h#L22)
  - [MobaCharacterBase.cpp#L16,L54-L85](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L54-L85)
- **问题分析**：
  - `AMobaCharacterBase` 实现 `IGameplayCueInterface` 并重写 `HandleGameplayCue`，硬编码判断 `CueTag != MobaTags::GameplayCue_Combat_SkillQImpact`，在角色基类内部做地面射线检测并直接 `SpawnActor<AMobaSkillImpact>`。
  - 这导致公共角色基类依赖具体表现类 `MobaSkillImpact.h`，并且一旦新增 W/E/R 或其他英雄技能就会把角色基类变成臃肿的 `if/else` 分发器。
- **改造方案**：
  1. 新增通用 GameplayCue 通知类 `UMobaGCN_GroundImpact`（继承 `UGameplayCueNotify_Static`，放在 `Public/Presentation/` 或 `Public/AbilitySystem/GameplayCues/`）：
     - 暴露 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Impact")`：
       - `TSubclassOf<AMobaSkillImpact> ImpactActorClass`
       - `float GroundTraceHalfHeight = 240.0f`
       - `float GroundZOffset = 3.0f`
       - `float MinSurfaceNormalZ = 0.55f`
       - `ECollisionChannel TraceChannel = ECC_WorldStatic`（或 `FCollisionObjectQueryParams` 静态地面检测）
     - 重写 `OnExecute_Implementation(AActor* MyTarget, const FGameplayCueParameters& Parameters) const`：
       - 仅在 `World && World->GetNetMode() != NM_DedicatedServer && IsValid(ImpactActorClass)` 下执行；
       - 以 `Parameters.Location` 上下做射线检测落点；
       - 通过 `World->GetFirstPlayerController()` 与 `MyTarget`（或 `Parameters.Instigator`）判断敌我 `bHostile`；
       - 使用 `RF_Transient` 生成 `ImpactActorClass` 并调用 `PlayImpact(Parameters.RawMagnitude, bHostile)`。
  2. 在 `AMobaCharacterBase` 中**彻底删除** `IGameplayCueInterface` 继承、`HandleGameplayCue` 声明与实现、以及 `#include "Presentation/MobaSkillImpact.h"`。
  3. 编辑器侧在 `/Game/Blueprints/AbilitySystem/GameplayCues/` 创建 `GCN_Combat_SkillQImpact`（继承 `UMobaGCN_GroundImpact`，挂载 Tag `GameplayCue.Combat.SkillQImpact`，指定 `ImpactActorClass = BP_SkillImpact`）。

### Task R1-2：清除表现层 `ConstructorHelpers` 路径、手搓 Slate 控件与跨类魔法数（含 `AI-P2B-01`、`AI-P2B-02`）

- **现状位置**：
  - [MobaCombatCueSprite.h](../Source/MobaDemo/Public/Presentation/MobaCombatCueSprite.h) / [MobaCombatCueSprite.cpp#L14-L137](../Source/MobaDemo/Private/Presentation/MobaCombatCueSprite.cpp#L14-L137)
  - [MobaDamageNumber.h](../Source/MobaDemo/Public/Presentation/MobaDamageNumber.h) / [MobaDamageNumber.cpp#L7-L67](../Source/MobaDemo/Private/Presentation/MobaDamageNumber.cpp#L7-L67)
  - [MobaSkillImpact.h](../Source/MobaDemo/Public/Presentation/MobaSkillImpact.h) / [MobaSkillImpact.cpp#L8-L83](../Source/MobaDemo/Private/Presentation/MobaSkillImpact.cpp#L8-L83)
  - [MobaMoveFeedback.h](../Source/MobaDemo/Public/Presentation/MobaMoveFeedback.h) / [MobaMoveFeedback.cpp#L9-L221](../Source/MobaDemo/Private/Presentation/MobaMoveFeedback.cpp#L9-L221)
- **问题分析**：
  1. **硬编码资产路径（`ConstructorHelpers`）**：`MobaCombatCueSprite.cpp#L38-L40` 写死 `P_Wukong_Impact`；`MobaSkillImpact.cpp#L36-L41` 写死 `M_MobaMoveFeedback` 与 `p_GroundSlam_StaffImpact`；`MobaMoveFeedback.cpp#L51-L58` 写死 `M_MobaMoveFeedback`。切换英雄皮肤、替换 Niagara 粒子或迁移资产目录均会导致资源加载失败且必须重编 C++。
  2. **职责混杂与单 Tag 特判**：`AMobaCombatCueSprite` 原本应只负责头顶状态/受击 Sprite，却在 `OnExecute_Implementation` 硬编码判断 `Parameters.MatchedTagName == MobaTags::GameplayCue_Combat_Hit`，顺带生成 `AMobaDamageNumber` 和受击粒子。
  3. **对象池定时器泄露（`AI-P2B-02`）**：`MobaCombatCueSprite.cpp#L69-L70` 启动了 `FinishTimerHandle`，但 `OnRemove_Implementation`、`Recycle()`、`EndPlay()` 仅调用 `ClearSprite()`，未显式清理 `FinishTimerHandle`。
  4. **C++ 手搓 Slate 样式与动画**：`MobaCombatCueSprite.cpp#L111-L125` 手写 `FMobaCueBrush` + `SNew(SImage)` + 透明度 Lambda；`MobaDamageNumber.cpp#L37-L61` 用 `SNew(STextBlock)`、`FCoreStyle::GetDefaultFontStyle` 手写描边字体和 `Tick` 抛物线位移，美术和策划无法在 UMG 编辑器调整飘字字体、暴击变色、缩放曲线。
  5. **跨类引用魔法数**：`MobaSkillImpact.cpp#L8,L56` 为了调用 `AMobaMoveFeedback::GetRingProjectionSize` 而 `#include "Presentation/MobaMoveFeedback.h"`，且该方法内部硬编码了材质内部 UV 参数 `OuterRadiusFraction = 0.805`。
- **改造方案**：
  1. **零 `ConstructorHelpers`**：删除上述 3 个文件中所有 `ConstructorHelpers::FObjectFinder*` 调用，全部改为 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)` 资产引用槽，在对应蓝图子类中赋值。
  2. **拆分 `AMobaCombatCueSprite` 与 `AMobaGCN_CombatHit`**：
     - `AMobaCombatCueSprite` 专注头顶 Sprite/Widget 表现（可用于 `GCN_Status_Stun` 等）：
       - **必修 `AI-P2B-02`**：在 `ClearSprite()`（或 `Recycle()` / `OnRemove_Implementation` / `EndPlay()`）中安全获取 `GetWorld()` 并显式调用 `World->GetTimerManager().ClearTimer(FinishTimerHandle);`。
       - 将 `SNew(SImage)` 替换为可选 `TSubclassOf<UUserWidget> SpriteWidgetClass`（或简单 `UImage` 绑定 `UTexture2D* Sprite`），动画/闪烁优先交由 UMG Widget 或材质/蓝图控制，移除 `FMobaCueBrush` 与 Slate 硬编码。
     - 将受击飘字与粒子剥离到独立的受击 Cue 类（如 `AMobaGCN_CombatHit`，继承 `AMobaCombatCueSprite` 或 `UGameplayCueNotify_Static`），暴露 `DamageNumberClass`（`TSubclassOf<AMobaDamageNumber>`）、`DamageNumberOffset`、`HitParticles`、`HitParticleOffset`、`HitParticleScale` 等 `EditDefaultsOnly` 属性；在 `GCN_Combat_Hit` 蓝图配置，不再在基类里写 `if (MatchedTagName == GameplayCue_Combat_Hit)`。
  3. **`AMobaDamageNumber` 迁回 UMG 蓝图驱动**：
     - 新增轻薄基类 `UMobaDamageNumberWidget : public UUserWidget`（暴露 `UFUNCTION(BlueprintImplementableEvent, Category = "UI") void OnShowDamage(float DamageAmount)`，也可提供 `BindWidgetOptional` 的 `UTextBlock* DamageText` 自动格式化兜底）。
     - `AMobaDamageNumber` 标记 `UCLASS(Blueprintable, NotPlaceable)`，暴露 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly)`：`TSubclassOf<UMobaDamageNumberWidget> DamageWidgetClass`、`float LifeSpan = 0.82f`、`float RiseDistance = 86.0f`（若飘动改由 UMG WidgetAnimation 控制，`RiseDistance` 可设为 0 并禁用 Actor Tick）。
     - `ShowDamage()` 仅创建/初始化 `DamageWidgetClass` 并调用 `OnShowDamage(Damage)`，彻底删除 `SNew(STextBlock)` 与 `FCoreStyle` 硬编码。
  4. **`AMobaSkillImpact` 与 `AMobaMoveFeedback` 属性化并解除互相引用**：
     - `AMobaSkillImpact` 标记 `UCLASS(Blueprintable, NotPlaceable)`，暴露 `RingMaterial`、`ImpactParticleTemplate`、`FriendlyTint`、`HostileTint`、`RingDuration`、`ActorLifeSpan`、`DecalDepth`、`OuterRadiusFraction`、`ParticleReferenceRadius`、`TintParameterName`、`StrengthParameterName` 为 `EditDefaultsOnly` 属性。
     - `AMobaMoveFeedback` 标记 `UCLASS(Blueprintable)`，将匿名 `namespace` 中的材质引用、颜色（`ClickTint`、`DestinationTint`、`RedirectedTint`）、缩放、时长、透明度、材质参数名、`OuterRadiusFraction`、`MinGroundNormalZ` 全部提升为 `EditDefaultsOnly` 属性。
     - 地面环投影公式 `FVector(Depth, Radius / OuterRadiusFraction, Radius / OuterRadiusFraction)` 提取到轻量公共工具（或各自根据自身 `OuterRadiusFraction` 计算），彻底移除 `MobaSkillImpact.cpp` 对 `MobaMoveFeedback.h` 的 `#include`。
  5. 检查 [MobaDemo.Build.cs](../Source/MobaDemo/MobaDemo.Build.cs)：移除所有手写 `SNew(...)` 后，`Slate`/`SlateCore` 若无直接引用可保留按需或清理；`CascadeRuntime` 在 Paragon Cascade 粒子完全迁移至 Niagara 前保留。

### Task R1-3：`UMobaHUDWidget` 取消 C++ 拼控件树，重构为数据驱动 ViewModel + `WBP_BattleHUD`

- **现状位置**：
  - [MobaHUDWidget.h#L16-L63](../Source/MobaDemo/Public/UI/MobaHUDWidget.h#L16-L63)
  - [MobaHUDWidget.cpp#L21-L148,L235-L328](../Source/MobaDemo/Private/UI/MobaHUDWidget.cpp#L21-L148)
  - [MobaPlayerController.cpp#L40](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L40)
- **问题分析**：
  1. `RebuildWidget()` + `BuildNativeLayout()` 在 C++ 里手动创建 `UCanvasPanel`、`UBorder`、`USizeBox`、`UVerticalBox`、`UTextBlock`、`UProgressBar`，并硬编码锚点、内边距、背景色、字体、进度条填充色和中文格式化字符串（`"蓝方  {0}   :   {1}  红方"`、`"{0} 秒后复活"`、`"Q   法力不足"`），UI 无法在 UMG Designer 中可视化编辑。
  2. `MobaPlayerController` 构造函数写死 `BattleHUDClass = UMobaHUDWidget::StaticClass()`。
  3. 仅支持写死的 `SkillQText` 和 `MobaTags::Ability_Skill_Q` / `Cooldown_Skill_Q`，后续加 W/E/R 技能或替换英雄技能组必须改 C++。
- **改造方案**：
  1. **删除 C++ 布局构造**：移除 `RebuildWidget()`、`BuildNativeLayout()` 以及 `MobaHUDWidget.cpp` 中所有 `#include "Components/Border.h"` / `CanvasPanel` / `SizeBox` / `VerticalBox` / `CoreStyle.h`、颜色常量与中文文案。
  2. **升级为 ViewModel 事件驱动基类**（对齐 `UMobaHealthBarWidget` 模式）：
     - 定义通用技能槽位状态结构体 `FMobaSkillSlotViewState`（`USTRUCT(BlueprintType)`）：
       - `FGameplayTag InputTag`
       - `bool bGranted`
       - `bool bIsReady`
       - `bool bIsOnCooldown`
       - `float CooldownRemaining`
       - `float CooldownDuration`
       - `bool bCanAffordCost`
       - `bool bBlockedByOwnerState`
     - 保留可选 `BindWidgetOptional` 的 `HealthBar` / `ManaBar`（自动同步 `SetPercent`），并新增供 `WBP_BattleHUD` 实现的 `BlueprintImplementableEvent`：
       - `OnScoreUpdated(int32 BlueKills, int32 RedKills)`
       - `OnAttributesUpdated(float Health, float MaxHealth, float Mana, float MaxMana)`
       - `OnRespawnStateUpdated(bool bIsRespawning, float RemainingSeconds)`
       - `OnSkillSlotUpdated(const FMobaSkillSlotViewState& SlotState)`
  3. **多技能槽位泛型化**：
     - 在 `UMobaHUDWidget` 中使用 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "UI|Skills") TArray<FGameplayTag> TrackedSkillInputTags;` 替代写死的 Q 技能检查；
     - 在 `UMobaAbilitySystemComponent` 新增通用查询函数（如 `GetAbilityCooldownRemainingAndDuration(const FGameplayTag& InputTag, float& OutRemaining, float& OutDuration)`），通过 `UGameplayAbility::GetCooldownTags()` 动态查询技能冷却 Tag，不再在 HUD 里硬编码 `MobaTags::Cooldown_Skill_Q`；
     - 冷却/状态 Tag 监听改为监听 ASC 通用冷却 Tag 变化或对 `TrackedSkillInputTags` 对应的动态冷却 Tag 集合注册委托（注意做好 `UnbindPlayerState` 解绑）。
  4. **移除默认裸类赋值**：删除 `MobaPlayerController.cpp#L40` 的 `BattleHUDClass = UMobaHUDWidget::StaticClass();`（如未配置 `BattleHUDClass` 则安全跳过并打 Warning 提示在 `BP_PlayerController` 指定 `WBP_BattleHUD`）。

### Task R1-4：`AMobaCameraRig` 参数资产化 & 镜头输入统一迁回 EnhancedInput 资产

- **现状位置**：
  - [MobaCameraRig.h](../Source/MobaDemo/Public/Camera/MobaCameraRig.h) / [MobaCameraRig.cpp#L7-L33](../Source/MobaDemo/Private/Camera/MobaCameraRig.cpp#L7-L33)
  - [MobaPlayerController.h#L107-L115](../Source/MobaDemo/Public/Framework/MobaPlayerController.h#L107-L115) / [MobaPlayerController.cpp#L55,L164-L185,L209-L212](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L164-L185)
- **问题分析**：
  1. `MobaCameraRig.cpp#L7-L15` 把 `FollowResponse`、`FollowCutDistance`、`PanSpeed`、`MinZoomLength`、`MaxZoomLength`、`ZoomStep` 写死在匿名 `namespace`；`CameraBoom` 的 `VisibleAnywhere` 未标 `BlueprintReadOnly`，且 `MobaPlayerController` 直接 `SpawnActor<AMobaCameraRig>` 生成裸 C++ 类，无法用蓝图子类 `BP_MobaCameraRig` 调参。
  2. `AMobaPlayerController::BindCameraInput` 用 `NewObject<UInputMappingContext>` 和 `NewObject<UInputAction>` 在代码里硬编码 `EKeys::Y` 与 `EKeys::SpaceBar`；自由平移在 `UpdateCameraManager` 中调用旧版 `IsInputKeyDown(EKeys::Right/Left/Up/Down)` 轮询，玩家无法通过 `IMC_MobaDefault` 统一改键。
- **改造方案**：
  1. `AMobaCameraRig` 标记 `UCLASS(Blueprintable)`：
     - 将 `FollowResponse`、`FollowCutDistance`、`PanSpeed`、`MinZoomLength`、`MaxZoomLength`、`ZoomStep`、`DefaultArmLength` 等全部转为 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera")`；
     - `CameraBoom` 与 `TopDownCamera` 标为 `VisibleAnywhere, BlueprintReadOnly`，支持在 `BP_MobaCameraRig` 的 Details 面板直接调整俯视角与臂长。
  2. 在控制器（或 R2-3 拆出的相机控制组件）中：
     - 暴露 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Camera") TSubclassOf<AMobaCameraRig> CameraRigClass;`（若为空可安全兜底 `AMobaCameraRig::StaticClass()`）。
     - 新增 EnhancedInput 配置槽：`ToggleCameraLockAction`、`RecenterCameraAction`、`CameraPanAction`（`Axis2D`），在 `SetupInputComponent` 中按标准 `EnhancedInput->BindAction` 绑定（`CameraPanAction` 监听 `Triggered` / `Completed` 写入缓存的 `PanInputDirection`）。
     - **彻底删除** `CameraMappingContext`、`ToggleCameraAction`、`RecenterCameraAction` 运行时 `NewObject` 创建代码，以及 `IsInputKeyDown(EKeys::*)` 轮询逻辑。

---

## 4. 阶段 R2（P0）— 技能系统与 PlayerController 架构解耦（多英雄/多技能底座）

> 本阶段解决核心战斗层与控制器层的反向耦合与上帝类膨胀，为后续 W/E/R 技能与多英雄（如法师/机械师）扩展铺平道路。

### Task R2-1：拆分 `UMobaGameplayAbility` 臃肿基类，解除对 `AMobaPlayerController` 的反向依赖

- **现状位置**：
  - [MobaGameplayAbility.h#L18-L85](../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h#L18-L85)
  - [MobaGameplayAbility.cpp#L13,L31-L253](../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp#L31-L253)
- **问题分析**：
  1. `UMobaGameplayAbility` 作为所有技能的根基类，却在 `ActivateAbility` 里写死了单一流程：**停步 -> 客户端发送瞄准方向 `TargetData` -> 转向 -> 播蒙太奇 -> `WaitGameplayEvent` -> 球体 `Overlap`**。未来开发瞬发 Buff、移动施法（不打断移动）、地面定点召唤（如机械师机械仆从）、多段投射物（如法师远程法球）或 AI 小兵技能时，不得不绕开甚至推翻基类。
  2. `MobaGameplayAbility.cpp#L13,L63-L65` 直接 `#include "Framework/MobaPlayerController.h"` 并 `Cast<AMobaPlayerController>` 调用 `GetCombatAimDirection`，使 GAS 技能层强耦合具体玩家控制器类。
  3. `ApplyDamageToTarget`、`FindPawnOverlaps` 等核心辅助方法未暴露为 `BlueprintCallable`，`ResolveHit` 不是 `BlueprintNativeEvent`，导致蓝图技能很难复用 C++ 权威伤害通道。
- **改造方案**：
  1. **引入瞄准接口解除反向依赖**：
     - 新增 `UMobaCombatAimInterface` / `IMobaCombatAimInterface`（如 `Public/Combat/MobaCombatAimInterface.h`），提供：
       - `virtual FVector GetCombatAimDirection(const APawn& Avatar) const = 0;`
       - （可选预留）`virtual bool GetCombatAimLocation(const APawn& Avatar, FVector& OutLocation) const { return false; }`
     - 由 `AMobaPlayerController`（及未来的 AIController）实现该接口；`UMobaGameplayAbility` / 子类仅通过 `Cast<IMobaCombatAimInterface>(ActorInfo->PlayerController.Get())` 获取方向，彻底删除 `#include "Framework/MobaPlayerController.h"`。
  2. **基类职责分层**：
     - **第一层：`UMobaGameplayAbility`（轻量通用根基类）**：
       - 保留并泛化：`StartupInputTag`、`DamageEffectClass`、`BaseDamage`、`AttackDamageScale`、`CalculateSkillDamage()`、`ApplyDamageToTarget()`（改为 `UFUNCTION(BlueprintCallable, Category = "Ability|Damage")`）、通用阻塞 Tag（`State.Dead`、`State.CrowdControl.Stun`）。
       - **新增通用查询接口**（供追击与指示器系统查询，消除外部对具体子类的 `Cast`）：
         - `UFUNCTION(BlueprintPure, Category = "Ability|Targeting") virtual float GetCastRange() const { return CastRange; }`
         - `FMobaAbilityPreviewInfo`（`USTRUCT(BlueprintType)`，含 `bool bHasPreview`、`EMobaAbilityPreviewType PreviewShape`（Circle/Directional/None）、`float Range`、`float Radius`、`float ForwardOffset`）及 `virtual bool GetPreviewInfo(FMobaAbilityPreviewInfo& OutInfo) const;`
     - **第二层：`UMobaTargetedMontageAbility : public UMobaGameplayAbility`**（承接现有定向挥砍/施法同步模板）：
       - 承接 `AttackMontage`、`HitEventTag`、`bool bStopMovementOnActivate = true`、`bool bOrientToAimDirection = true`、`AimDataTimeoutSeconds`（转为 `EditDefaultsOnly` 属性）。
       - 承接 `TargetData` 方向同步、`PlayMontageAndWait`、`WaitGameplayEvent`、超时兜底、`GetAttackCenter`、`FindPawnOverlaps`（可暴露给蓝图）。
       - `ResolveHit(AMobaCharacterBase* SourceCharacter)` 改为 `UFUNCTION(BlueprintNativeEvent)`，允许 C++ 子类覆写或纯蓝图技能直接覆写命中结算并调用 `ApplyDamageToTarget`。

### Task R2-2：泛化具体技能 C++ 类，消除按 Q 键命名的硬编码技能类

- **现状位置**：
  - [MobaGA_BasicAttack.h](../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_BasicAttack.h) / [.cpp](../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_BasicAttack.cpp)
  - [MobaGA_SkillQ.h](../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_SkillQ.h) / [.cpp](../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_SkillQ.cpp)
- **问题分析**：
  - `UMobaGA_SkillQ` 以槽位快捷键 `SkillQ` 命名，构造函数写死 `StartupInputTag = MobaTags::Ability_Skill_Q`、`HitEventTag = MobaTags::Event_Combat_SkillQHit`、`GameplayCue_Combat_SkillQImpact` 以及单一的 `StunEffectClass`，无法直接复用到 W/E/R 技能或其他英雄的圆形 AOE 技能。
- **改造方案**：
  1. 提炼语义化通用技能原型（继承自 `UMobaTargetedMontageAbility`）：
     - **`UMobaGA_MeleeSweep`**：前方球体/扇形检测最近存活敌方单体并造成伤害（原 `UMobaGA_BasicAttack` 逻辑），覆写 `GetCastRange()` 返回 `AttackRange`。
     - **`UMobaGA_AreaImpact`**：前方偏移 `SkillForwardOffset` + 半径 `SkillRadius` 球体检测去重敌方群体，配置：
       - `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Area") FGameplayTag ImpactCueTag;`（不再写死 `GameplayCue_Combat_SkillQImpact`）
       - `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Area") TArray<TSubclassOf<UGameplayEffect>> AdditionalTargetEffects;`（支持在伤害后附加眩晕/减速/灼烧等多种 GE，不再限定单个 `StunEffectClass`）
       - 覆写 `GetPreviewInfo()` 返回圆形预览参数（`SkillRadius`、`SkillForwardOffset`）。
  2. **蓝图资产兼容性保护（重要）**：
     - 现有 `/Game/Blueprints/AbilitySystem/GA_BasicAttack.uasset` 与 `GA_SkillQ.uasset` 的父类分别是 `UMobaGA_BasicAttack` 与 `UMobaGA_SkillQ`。
     - **推荐方案**：保留 `UMobaGA_BasicAttack : public UMobaGA_MeleeSweep` 与 `UMobaGA_SkillQ : public UMobaGA_AreaImpact` 作为极薄的兼容壳类（或先在 `Config/DefaultEngine.ini` 正确配置 `+ActiveClassRedirects` 并经用户确认在编辑器重保存蓝图后再移除旧壳类），确保不破坏现有 `.uasset` 父类引用。
     - 将原本构造函数里写死的参数全部允许在蓝图覆盖（例如 `GA_SkillQ` 蓝图上确认配置 `ImpactCueTag = GameplayCue.Combat.SkillQImpact`、`AdditionalTargetEffects = [GE_Status_Stun]`）。

### Task R2-3：拆分 `AMobaPlayerController` 上帝类，消除对具体技能子类的 `Cast`（含 `AI-P2B-04`）

- **现状位置**：
  - [MobaPlayerController.h](../Source/MobaDemo/Public/Framework/MobaPlayerController.h)
  - [MobaPlayerController.cpp#L2-L3,L28-L31,L106-L109,L300-L327,L449-L488,L535-L689](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L449-L488)
  - [MobaMoveFeedback.h](../Source/MobaDemo/Public/Presentation/MobaMoveFeedback.h) / [.cpp#L45-L49,L163-L195](../Source/MobaDemo/Private/Presentation/MobaMoveFeedback.cpp#L163-L195)
- **问题分析**：
  1. `MobaPlayerController.cpp` 长达 695 行，集齐：**输入绑定、右键寻路与转向平滑、追击状态机、Q 技能预瞄、相机控制、HUD 创建** 6 大职责。
  2. 直接 `#include "AbilitySystem/Abilities/MobaGA_BasicAttack.h"` 与 `"AbilitySystem/Abilities/MobaGA_SkillQ.h"`，并在 `UpdateChase()` 中 `Cast<UMobaGA_BasicAttack>` 读取 `GetAttackRange()`、在 `UpdateSkillQPreview()` 中 `Cast<UMobaGA_SkillQ>` 读取 `GetSkillForwardOffset()` / `GetSkillRadius()` 并硬编码检查 `MobaTags::Cooldown_Skill_Q`——这导致控制器强绑定到具体技能实现类与单个 Q 键。
  3. 调优参数一半是 `UPROPERTY`，一半藏在匿名 `namespace`（`ContinuousGoalChangeDistance`、`SteeringResponse`、`MaxSteeringLagDegrees`、`ChaseUpdateInterval`）。
  4. `AMobaMoveFeedback` 同时负责移动点击/路径反馈与技能范围指示器。
  5. `EndPlay` 调用 `MoveFeedback->Destroy()` 后未将 `MoveFeedback` 置为 `nullptr`（`AI-P2B-04`）。
- **改造方案**：
  1. **数据驱动技能输入资产 `UMobaInputConfig`**：
     - 新建 `UMobaInputConfig : public UDataAsset`，包含 `TArray<FMobaAbilityInputBinding>`：
       - `TObjectPtr<UInputAction> InputAction`
       - `FGameplayTag InputTag`
       - `bool bPreviewOnHoldActivateOnRelease = false`（兼容普攻按下即放 & Q/W/E 按住预瞄、松手施法两种模式）
     - `AMobaPlayerController` 仅暴露 `TObjectPtr<UMobaInputConfig> InputConfig;` 与 `FGameplayTag BasicAttackInputTag`（默认 `Ability.Attack.Basic`，也可配成蓝图可编辑）；`SetupInputComponent` 循环绑定 `InputConfig`，彻底删除 `BasicAttackAction`、`SkillQAction` 与 `OnSkillQStarted/Completed/Canceled`。
  2. **彻底移除对具体技能子类的 `Cast`**：
     - 删除 `#include "MobaGA_BasicAttack.h"` 与 `#include "MobaGA_SkillQ.h"`。
     - 追击时只获取基类 `const UMobaGameplayAbility* BasicAttack = ASC->GetAbilityByInputTag(BasicAttackInputTag)` 并调用虚函数 `BasicAttack->GetCastRange()`。
     - 预瞄时通过 `ActivePreviewInputTag` 获取基类 `const UMobaGameplayAbility* Ability = ASC->GetAbilityByInputTag(ActivePreviewInputTag)`，调用 `Ability->GetPreviewInfo(PreviewInfo)` 获取范围和偏移，并通过 `UMobaAbilitySystemComponent::CanActivateAbilityByInputTag` / 通用冷却查询（基于 `Ability->GetCooldownTags()`）判断 `bReady`。
  3. **按职责拆分为本地组件**（挂在 `AMobaPlayerController` 上，仅在 `IsLocalController() && GetNetMode() != NM_DedicatedServer` 时初始化运行）：
     - **`UMobaClickMoveComponent`（`UActorComponent`）**：
       - 接管点击寻路（`IssueMoveToCursor`、`UpdatePathToLocation`、`FollowCachedPath`、`SmoothMoveDirection`）、右键选敌追击（`UpdateChase`、`CancelChase`）与 `MoveFeedback` 生命周期（含 `EndPlay` 销毁后指针置 `nullptr` 修复 `AI-P2B-04`）。
       - 将原匿名 `namespace` 的 4 个寻路/追击常量提升为 `EditDefaultsOnly` 属性；暴露 `TSubclassOf<AMobaMoveFeedback> MoveFeedbackClass`（可选默认兜底）。
     - **`UMobaCameraControlComponent`（`UActorComponent`）**：
       - 接管 `AMobaCameraRig` 生成与销毁、`bLockCameraToHero`、`ToggleCameraLock`、`RecenterCamera`、`Zoom` 与自由视角平移输入。
  4. **剥离技能指示器 `AMobaSkillIndicator`**：
     - 将 `SkillRangeDecal`、`ShowSkillRange`、`HideSkillRange` 从 `AMobaMoveFeedback` 中拆出为独立轻量 Actor `AMobaSkillIndicator`（为未来矩形/扇形技能指示器预留扩展空间），`AMobaMoveFeedback` 只负责移动点击、悬停预览与目的地 Decal。
  5. 拆分后 `AMobaPlayerController` 仅负责：HUD 创建与 `PlayerState` 绑定、EnhancedInput 路由分发、`IMobaCombatAimInterface` 鼠标瞄准实现、协调各组件（代码量控制在约 200~280 行内）。

---

## 5. 阶段 R3（P1 / P2）— 死亡/复活/阵营/移动规则收口与杂项清理

### Task R3-1：打破 `CharacterBase` ↔ `HeroCharacter` ↔ `GameMode` ↔ `PlayerState` 四向循环依赖，修复 `RespawnAt` 原子性（含 `AI-P2B-03`）

- **现状位置**：
  - [MobaCharacterBase.cpp#L11,L148-L211](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L148-L211)
  - [MobaHeroCharacter.cpp#L4,L42-L48](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L42-L48)
  - [MobaGameMode.cpp#L119-L135](../Source/MobaDemo/Private/Framework/MobaGameMode.cpp#L119-L135)
  - [MobaPlayerState.cpp#L5-L6,L129-L163](../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp#L129-L163)
- **问题分析**：
  1. **四向依赖环**：`MobaCharacterBase.cpp` 引 `MobaPlayerState.h` 直接调用 `AddDeath()`/`AddKill()`；`MobaHeroCharacter.cpp` 引 `MobaGameMode.h` 调用 `ScheduleHeroRespawn`；`MobaGameMode.cpp` 又调用 `MobaPlayerState::ScheduleRespawn`；`MobaPlayerState.cpp` 反过来 `#include "MobaGameMode.h"` 与 `"MobaHeroCharacter.h"` 在 `TryCompleteRespawn` 里调用 `GameMode->TryRespawnHero(*Hero)`。
  2. **计分规则放错层**：K/D 统计硬塞在所有单位的基类 `AMobaCharacterBase::HandleDeath` 中，未来加入小兵/野怪/防御塔时，击杀小兵绝不能算作 `AddKill()`。
  3. **`RespawnAt` 原子性瑕疵（`AI-P2B-03`）**：`RespawnAt` 先执行了 `TeleportTo` 和应用满血满蓝恢复 GE，直到第 203 行清除本次死亡标记后才检查 `if (IsDead()) return false;`。若存在外部叠加 `State.Dead` 源，会留下“已满血传回泉水却仍处于死亡态且不恢复移动模式”的脏状态。
- **改造方案**：
  1. **收敛为单向规则流（Character 发事件 -> GameMode 统一裁决）**：
     - `AMobaCharacterBase::HandleDeath` 只负责单位自身的死亡态切换（施加 `DeathEffectClass` / 兜底 Tag、取消技能、死亡碰撞与表现），最后广播权威死亡事件（如 `OnUnitDied` 委托或向 `AuthGameMode` 单向报告 `HandleUnitDied(this, KillerActor)`），**彻底删除** `AMobaCharacterBase` 中的 `AddDeath()` / `AddKill()` 计分逻辑。
     - `AMobaGameMode` 集中处理对局规则：
       - `HandleUnitDied(AMobaCharacterBase* Victim, AActor* KillerActor)`：若受害者是 `AMobaHeroCharacter`（有有效 `AMobaPlayerState`），记受害者 `AddDeath()`、合法敌方英雄击杀者 `AddKill()` 并启动复活倒计时（小兵/防御塔则走各自的金币/推塔逻辑，天然解耦）。
       - **复活定时器收归 `AMobaGameMode`**：由 `AMobaGameMode` 统一管理英雄复活定时器（按 `TWeakObjectPtr<AMobaHeroCharacter>` / `FTimerHandle` 映射，在 `EndPlay` 清理），仅通知 `AMobaPlayerState::SetRespawnEndTime(ServerEndTime)` 用于向客户端同步倒计时。
       - **`AMobaPlayerState` 瘦身为纯数据状态载体**：移除 `ScheduleRespawn`、`TryCompleteRespawn`、`PendingRespawnHero`、`RespawnTimer` 以及对 `MobaGameMode.h` 和 `MobaHeroCharacter.h` 的 `#include`。
  2. **修复 `RespawnAt` 原子性（`AI-P2B-03`）**：
     - 在真正执行最终提交前校验或管理所有死亡 Tag 移除逻辑：若发现存在非本次死亡管理的残留 `State.Dead` 来源，或恢复后仍为 `IsDead()`，应保证位置、血蓝与死亡效果回滚一致（或前置判断不存在外部不可移除的 `State.Dead` 阻塞复活条件），确保不会出现“满血传回泉水却卡死”的状态。

### Task R3-2：`UMobaRespawnRestoreEffect` 资产化为 `GE_RespawnRestore`

- **现状位置**：
  - [MobaRespawnRestoreEffect.h](../Source/MobaDemo/Public/AbilitySystem/MobaRespawnRestoreEffect.h) / [.cpp](../Source/MobaDemo/Private/AbilitySystem/MobaRespawnRestoreEffect.cpp)
  - [MobaCharacterBase.cpp#L4,L178-L179](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L178-L179)
- **问题分析**：项目里 `GE_HeroDefaultAttributes`、`GE_Damage_SetByCaller`、`GE_State_Dead` 等全部在蓝图配置，唯独复活回血回蓝在 C++ 里写了一个 `UMobaRespawnRestoreEffect` 子类并硬编码 `StaticClass()`。
- **改造方案**：
  1. 在 `AMobaCharacterBase` 新增 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "GAS|State") TSubclassOf<UGameplayEffect> RespawnRestoreEffectClass;`（与 `DeathEffectClass` 完全对称）。
  2. `RespawnAt` 改为读取 `RespawnRestoreEffectClass`（若未配置可在过渡期 fallback 或输出明确的 Error 日志提醒装配）。
  3. 编辑器创建 `/Game/Blueprints/AbilitySystem/GE_RespawnRestore`（Instant GE，使用 Attribute Based `Target.MaxHealth` Override `Health`、`Target.MaxMana` Override `Mana`）并装配到 `BP_MobaHeroCharacter` 后，可移除 `UMobaRespawnRestoreEffect` 文件。

### Task R3-3：阵营判定接口化 & 出生点 Tag 映射配置化

- **现状位置**：
  - [MobaCharacterBase.cpp#L97-L113](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L97-L113)
  - [MobaGameMode.cpp#L11-L40](../Source/MobaDemo/Private/Framework/MobaGameMode.cpp#L11-L40)
- **问题分析**：
  1. `AMobaCharacterBase::IsHostileTo` 强制 `Cast<AMobaCharacterBase>(OtherActor)`，未来防御塔、基地水晶、草丛守卫、召唤物（非 `ACharacter`）无法参与统一敌我判定。
  2. `FindTeamPlayerStart` 硬编码 `Team_Blue` / `Team_Red` 字符串兼容分支。
- **改造方案**：
  1. 新增 `IMobaTeamAgentInterface`（`GetTeamTag()`），由 `AMobaCharacterBase`（及未来塔/召唤物）实现；`IsHostileTo` 改为通过接口获取对方阵营 Tag（必要时兼容无阵营/中立野怪规则）。
  2. `AMobaGameMode` 增加 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Match|Team") TMap<FGameplayTag, FName> TeamPlayerStartTagAliases;`，在蓝图 defaults 或构造函数初始化默认映射（`Team.Blue -> Team_Blue`、`Team.Red -> Team_Red`），消除硬编码 `if/else`。

### Task R3-4：清理零碎重复与状态真源分散（含 `AI-P2B-04` 细节）

- **现状位置**：
  - [MobaHeroCharacter.cpp#L62-L75](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L62-L75)
  - [MobaCharacterMovementComponent.cpp#L6-L17](../Source/MobaDemo/Private/Character/MobaCharacterMovementComponent.cpp#L6-L17)
  - [MobaCharacterBase.cpp#L256-L273](../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L256-L273)
  - [MobaPlayerController.cpp#L525,L566](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L525) 与 [MobaMoveFeedback.cpp#L149,L175](../Source/MobaDemo/Private/Presentation/MobaMoveFeedback.cpp#L149)
- **改造方案**：
  1. **删除冗余覆写**：删除 `AMobaHeroCharacter::IsDead()`（与基类 `AMobaCharacterBase::IsDead()` 完全重复）。
  2. **收口移动阻塞 Tag 真源**：将 `AMobaHeroCharacter::IsMovementBlocked()` 与 `UMobaCharacterMovementComponent::ConstrainInputAcceleration()` 分散硬编码的阻塞 Tag 收敛到 `AMobaCharacterBase`（提供 `FGameplayTagContainer HardMovementBlockedTags` / `MoveCommandBlockedTags` 或统一查询方法 `IsHardMovementBlocked()` / `IsMoveCommandBlocked()`），避免未来加 `State.CrowdControl.Root` 时漏改一处。
  3. **可选控制定身细节（`AI-P2B-04`）**：评估在 `OnStunTagChanged` 触发时若角色处于地面行走状态，是否清零水平速度 `Velocity.X/Y` 同时保留 `Velocity.Z`（避免跑动中被晕后滑步，同时保留未来击飞表现）。
  4. **统一可行走地面法线阈值**：消除 `0.55f` 魔法数在 `PlayerController` 与 `MoveFeedback` 中的 4 处重复，抽为可配置属性。

---

## 6. 配套 UE 5.9 编辑器资产配置清单

> **注意**：严禁在磁盘直接修改 `.uasset` 文件！所有下表资产需在 C++ 编译成功后，由用户确认并在 UE 5.9 编辑器中创建/更新（或经用户许可后通过 Unreal MCP / 编辑器 Python 脚本批量装配）。

| 资产路径 | 操作 | 父类 / 类型 | 关键配置项 |
| :--- | :--- | :--- | :--- |
| `/Game/Blueprints/AbilitySystem/GameplayCues/GCN_Combat_SkillQImpact` | 新建 | `UMobaGCN_GroundImpact` | 绑定 Tag `GameplayCue.Combat.SkillQImpact`；`ImpactActorClass = BP_SkillImpact` |
| `/Game/Blueprints/AbilitySystem/GameplayCues/GCN_Combat_Hit` | 更新 | `AMobaGCN_CombatHit` | 装配 `DamageNumberClass = BP_DamageNumber`、`HitParticles = P_Wukong_Impact`、`Sprite = T_MobaCombatHit` |
| `/Game/Blueprints/AbilitySystem/GE_RespawnRestore` | 新建 | `GameplayEffect`（Instant） | Modifier 1：`Health` Override = `AttributeBased(Target.MaxHealth)`；Modifier 2：`Mana` Override = `AttributeBased(Target.MaxMana)` |
| `/Game/Blueprints/UI/WBP_BattleHUD` | 新建 | `UMobaHUDWidget` | 制作顶部比分条、复活倒计时、底部血蓝进度条（`HealthBar`/`ManaBar`）与技能槽位；实现 `OnScoreUpdated`、`OnAttributesUpdated`、`OnRespawnStateUpdated`、`OnSkillSlotUpdated` |
| `/Game/Blueprints/UI/WBP_DamageNumber` | 新建 | `UMobaDamageNumberWidget` | 制作飘字文本与上飘淡出 `WidgetAnimation`，在 `OnShowDamage` 中触发 |
| `/Game/Blueprints/Presentation/BP_DamageNumber` | 新建 | `AMobaDamageNumber` | `DamageWidgetClass = WBP_DamageNumber`、`LifeSpan = 0.82` |
| `/Game/Blueprints/Presentation/BP_SkillImpact` | 新建 | `AMobaSkillImpact` | 配置 `RingMaterial = M_MobaMoveFeedback`、`ImpactParticleTemplate = p_GroundSlam_StaffImpact`、敌我染色、持续时长 |
| `/Game/Blueprints/Presentation/BP_MoveFeedback` | 新建 | `AMobaMoveFeedback` | 配置 `M_MobaMoveFeedback`、点击/目标/重定向颜色、缩放、动画时长 |
| `/Game/Blueprints/Presentation/BP_SkillIndicator` | 新建 | `AMobaSkillIndicator` | 配置 `M_MobaMoveFeedback`、就绪/冷却颜色、`OuterRadiusFraction` |
| `/Game/Blueprints/Camera/BP_MobaCameraRig` | 新建 | `AMobaCameraRig` | 在 `CameraBoom` 配置俯视角度 `(-55, -90, 0)` 与初始臂长 `1350`，并在 Details 配置跟随/平移/缩放范围 |
| `/Game/Blueprints/Player/IA_ToggleCameraLock`、`IA_RecenterCamera`、`IA_CameraPan` | 新建 | `InputAction` | `Toggle`/`Recenter` 为 Digital(Bool)，`CameraPan` 为 Axis2D；加入 `IMC_MobaDefault`（对应 `Y`、`Space`、方向键） |
| `/Game/Blueprints/Player/DA_MobaInputConfig` | 新建 | `UMobaInputConfig` | 条目 1：`IA_BasicAttack -> Ability.Attack.Basic`（按下激活）；条目 2：`IA_SkillQ -> Ability.Skill.Q`（按住预瞄、松手激活） |
| `/Game/Blueprints/Player/BP_PlayerController` | 更新 | `AMobaPlayerController` | 装配 `BattleHUDClass = WBP_BattleHUD`、`CameraRigClass = BP_MobaCameraRig`、`MoveFeedbackClass = BP_MoveFeedback`、`SkillIndicatorClass = BP_SkillIndicator`、`InputConfig = DA_MobaInputConfig` 与 3 个镜头 IA |
| `/Game/Blueprints/Character/BP_MobaHeroCharacter` | 更新 | `AMobaHeroCharacter` | 装配 `RespawnRestoreEffectClass = GE_RespawnRestore` |
| `/Game/Blueprints/AbilitySystem/GA_SkillQ` | 更新 | `UMobaGA_SkillQ`（或 `UMobaGA_AreaImpact`） | 确认配置 `ImpactCueTag = GameplayCue.Combat.SkillQImpact`、`AdditionalTargetEffects = [GE_Status_Stun]` |

---

## 7. 分阶段执行策略与回归验收标准

为控制重构风险，建议严格按 **R1 -> 编译 & PIE 验证 -> R2 -> 编译 & PIE 验证 -> R3 -> 编译 & PIE 验证** 三步增量推进，每步结束保持可编译、可联机运行。

### 7.1 静态代码自检标准（全部阶段完成后）

在 `Source/MobaDemo` 目录检索以下项，结果必须全部清零：
- `ConstructorHelpers::FObjectFinder`：0 处
- `SNew(`（手写 Slate 控件）：0 处
- `BuildNativeLayout` / `IsInputKeyDown`：0 处
- `Framework/` 与 `UI/` 目录中出现具体技能类名（`MobaGA_BasicAttack` / `MobaGA_SkillQ`）或硬编码单技能逻辑（`Cooldown_Skill_Q` / `OnSkillQ`）：0 处
- `UMobaPlayerState` 中出现 `#include "Framework/MobaGameMode.h"` 或 `#include "Character/MobaHeroCharacter.h"`：0 处
- `AMobaCharacterBase` 中出现 `IGameplayCueInterface` / `HandleGameplayCue`：0 处

### 7.2 编译与 2P Dedicated Server PIE 回归 Checklist

1. **编译验证**：关闭 UE 编辑器后编译 `MobaDemoEditor Win64 Development`，必须 **0 Error**、**0 UE 5.9 弃用 API 警告**。
2. **双客户端 PIE 验证**（地图 `/Game/Assets/Maps/L_Mojia1v1`，`Play As Client`，`Number of Players = 2`）：
   - [ ] 右键点击地面寻路、按住连续寻路、`S` 急停，点击/悬停/终点 Decal 正常显示且受 `BP_MoveFeedback` 参数控制；
   - [ ] 右键点击敌方英雄自动追击，进入普攻射程自动停步面向目标挥砍，命中后经护甲公式折算扣血、`WBP_DamageNumber` 飘字、粒子受击、头顶与左下角血条双端实时刷新；
   - [ ] 按住 Q 键在地面显示 `BP_SkillIndicator` 范围圈（就绪/冷却/缺蓝不同颜色），松手朝鼠标方向施放，`GCN_Combat_SkillQImpact` 触发地面冲击波，敌方被眩晕 1.5s 且正在释放的普攻/技能被打断；
   - [ ] 顶部 `WBP_BattleHUD` 实时同步蓝红击杀比分、己方血蓝条、Q 技能冷却倒计时与复活倒计时；
   - [ ] 击杀后受害者进入 `State.Dead`、停止移动、相机 `BP_MobaCameraRig` 原地停驻观战（`Y`/`Space`/方向键/滚轮通过 `IMC_MobaDefault` 正常工作）；复活倒计时结束后在对应阵营 `PlayerStart` 满血满蓝复活，锁屏玩家自动回锁，自由视角玩家保持自由观察。
