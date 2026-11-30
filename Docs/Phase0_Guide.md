# MobaDemo Phase 0 架构说明、学习指南与交接文档

> **文档定位**：本文档用于向**新的教学/答疑聊天窗口**交接 Phase 0 上下文，同时作为开发者的 Phase 0 学习地图。
> **协作约束**：新聊天窗口在辅导 Phase 0 时必须同步遵守项目根目录 [AGENTS.md](../AGENTS.md) 中的所有架构红线与代码分工原则——**除非开发者明确要求“直接帮我补全”，否则不要直接写出 `// TODO(USER)` 的完整答案代码**，而是通过拆解底层原理、双端时序和 API 机制，引导开发者亲手完成并做严格的代码 Review。

---

## 1. Phase 0 当前工程状态快照

- **引擎版本**：Unreal Engine 5.9（`BuildSettingsVersion.Latest`、`EngineIncludeOrderVersion.Latest`）
- **插件配置**（[MobaDemo.uproject](../MobaDemo.uproject)）：已启用 `GameplayAbilities`、`PythonScriptPlugin`（Editor）、`EditorScriptingUtilities`（Editor）。
- **模块依赖**（[MobaDemo.Build.cs](../Source/MobaDemo/MobaDemo.Build.cs)）：
  - `PublicDependencyModuleNames`：`Core`、`CoreUObject`、`Engine`、`InputCore`、`EnhancedInput`、`GameplayAbilities`、`GameplayTags`、`GameplayTasks`、`NavigationSystem`、`AIModule`、`UMG`
  - `PrivateDependencyModuleNames`：`NetCore`
- **当前代码进度**：Phase 0 全部头文件声明、基础类框架、反射宏样板与 Native GameplayTags 已完成，核心 GAS 与网络同步函数内已预留分步 `// TODO(USER)` 注释；`MobaDemo Win64 Development` 编译与链接已验证 **0 Error** 通过（`MobaDemoEditor` 需在关闭编辑器或 Live Coding 刷新后重新构建）。

---

## 2. 已创建文件清单与职责总览

### 2.1 全局 Native GameplayTags
- [MobaGameplayTags.h](../Source/MobaDemo/Public/MobaGameplayTags.h) / [MobaGameplayTags.cpp](../Source/MobaDemo/Private/MobaGameplayTags.cpp)
- 命名空间：`MobaTags`（使用 `UE_DECLARE_GAMEPLAY_TAG_EXTERN` 与 `UE_DEFINE_GAMEPLAY_TAG` 注册，模块加载时自动注册到 Tag 管理器）：
  - 阵营：`Team_Blue` (`"Team.Blue"`)、`Team_Red` (`"Team.Red"`)
  - 状态：`State_Dead` (`"State.Dead"`)、`State_CrowdControl_Stun` (`"State.CrowdControl.Stun"`)
  - 数值传参：`Data_Damage` (`"Data.Damage"`)
  - 技能：`Ability_Attack_Basic`、`Ability_Skill_Q`、`Ability_Skill_W`、`Ability_Skill_E`
  - 冷却：`Cooldown_Skill_Q`、`Cooldown_Skill_W`、`Cooldown_Skill_E`
  - 表现层 Cue：`GameplayCue_Combat_Hit` (`"GameplayCue.Combat.Hit"`)、`GameplayCue_Status_Stun` (`"GameplayCue.Status.Stun"`)

### 2.2 Framework 层（`Source/MobaDemo/Public|Private/Framework/`）
| 类名 | 父类 / 接口 | 存在端 | 当前职责与状态 |
| :--- | :--- | :--- | :--- |
| `AMobaGameMode` | `AGameModeBase` | **仅 Dedicated Server** | 声明重写 `PostLogin` 与 `ChoosePlayerStart_Implementation`，内部留有 `// TODO(USER)` 负责分队与出生点匹配。 |
| `AMobaGameState` | `AGameStateBase` | Server + 所有 Client | 全局对局状态空骨架，后续放击杀统计、推塔/倒计时等全局同步状态。 |
| `AMobaPlayerController` | `APlayerController` | Server + 对应主控 Client | 构造函数开启 `bShowMouseCursor = true;`；预留 `TObjectPtr<UInputMappingContext> DefaultMappingContext` 属性。 |
| `AMobaPlayerState` | `APlayerState`, `IAbilitySystemInterface` | Server + 所有 Client | **英雄 GAS 数据宿主**：声明 `AbilitySystemComponent`、`AttributeSet` 及 `Replicated` 属性 `TeamTag`，已实现 `GetAbilitySystemComponent()`、`GetAttributeSet()`、`GetTeamTag()`、`SetTeamTag()`（带 `HasAuthority()` 保护）。构造函数与 `GetLifetimeReplicatedProps` 留有 `// TODO(USER)`。 |

### 2.3 AbilitySystem 层（`Source/MobaDemo/Public|Private/AbilitySystem/`）
| 类名 | 父类 | 当前职责与状态 |
| :--- | :--- | :--- |
| `UMobaAbilitySystemComponent` | `UAbilitySystemComponent` | 项目自定义 ASC 空子类骨架，后续扩展输入绑定、Tag 监听等。 |
| `UMobaAttributeSet` | `UAttributeSet` | 已声明 `Health`、`MaxHealth`、`Mana`、`MaxMana`、`AttackDamage`、`Armor`、`MoveSpeed`（带 `ReplicatedUsing` 与 `ATTRIBUTE_ACCESSORS`）及非同步 Meta 属性 `IncomingDamage`。`GetLifetimeReplicatedProps`、7 个 `OnRep_xxx`、`PreAttributeChange`、`PostGameplayEffectExecute` 留有 `// TODO(USER)`。 |

### 2.4 Character 层（`Source/MobaDemo/Public|Private/Character/`）
| 类名 | 父类 / 接口 | 当前职责与状态 |
| :--- | :--- | :--- |
| `AMobaCharacterBase` | `ACharacter`, `IAbilitySystemInterface` | 英雄与非玩家单位（小兵等）的公共基类。通过 `TWeakObjectPtr<UMobaAbilitySystemComponent>` 和 `TWeakObjectPtr<UMobaAttributeSet>` 访问实际组件，已实现 `GetAbilitySystemComponent()` 与 `GetAttributeSet()`。 |
| `AMobaHeroCharacter` | `AMobaCharacterBase` | 玩家英雄肉身骨架。重写 `PossessedBy`（服务端）与 `OnRep_PlayerState`（客户端），两者均留有 `// TODO(USER)` 完成 `InitAbilityActorInfo(PS, this)`。 |

---

## 3. 核心架构与底层机制导读（教学核心脉络）

### 3.1 Dedicated Server 下的角色与框架对象分布
在 Dedicated Server 模式中，不同对象存在于不同机器的内存中，这是理解权限边界（`HasAuthority()` vs `IsLocallyControlled()`）的前提：
- **仅 Server 存在**：`AMobaGameMode`（客户端拿到 `GetAuthGameMode()` 永远是 `nullptr`）。
- **Server + 所有 Client 存在**：`AMobaGameState`、所有玩家的 `AMobaPlayerState`、视野相关性内的 `AMobaHeroCharacter`。
- **Server + 仅对应 Owner Client 存在**：`AMobaPlayerController`（其他玩家在你的客户端上没有对应的 PlayerController）。

### 3.2 为什么英雄的 ASC / AttributeSet 挂载在 `AMobaPlayerState` 上？
1. **生命周期持久性**：MOBA 英雄会死亡、销毁、等待复活并重新 Spawn 一个新的 `AMobaHeroCharacter`，但等级、冷却、基础属性、击杀/经济不能丢失。`APlayerState` 在整个对局期间随玩家连接持续存在，不会随角色死亡而销毁。
2. **OwnerActor 与 AvatarActor 分离**：
   - `OwnerActor`：实际拥有 `UAbilitySystemComponent` 的 Actor（英雄为 `AMobaPlayerState`）。
   - `AvatarActor`：在世界中进行移动、碰撞、动画和受击表现的实体（英雄为 `AMobaHeroCharacter`）。
   - 双端通过 `ASC->InitAbilityActorInfo(PS, this)` 建立两者的映射。
3. **公共基类与弱引用设计**：
   - `AMobaCharacterBase` 使用 `TWeakObjectPtr` 而非 `CreateDefaultSubobject`，这样英雄可以引用 `PlayerState` 上的组件，未来小兵/野怪继承 `AMobaCharacterBase` 时则直接在自己身上 `CreateDefaultSubobject` 再赋值到基类弱引用，战斗和伤害接口完全统一。
4. **双端初始化异步时序**：
   - **服务端**：在 `AMobaHeroCharacter::PossessedBy(AController* NewController)` 中执行（此时 `PlayerState` 已关联）。
   - **客户端**：`PossessedBy` 不会在客户端调用；且网络包中 `HeroCharacter` 与 `PlayerState` 的创建顺序不保证谁先到达，因此客户端必须在 `AMobaHeroCharacter::OnRep_PlayerState()` 中安全执行 `InitAbilityActorInfo(PS, this)`。
5. **ReplicationMode 选型与 UE 5.9 API 注意事项**：
   - 当 ASC 挂载在 `PlayerState` 上时，必须使用 `EGameplayEffectReplicationMode::Mixed`（Owner 客户端接收完整 GameplayEffect 数据用于 UI/预测，其他 Simulated Proxy 客户端仅接收精简的 GameplayTag 与 GameplayCue）。
   - UE 5.5+ 起直接读写 `AActor::NetUpdateFrequency` 已被标记为 `UE_DEPRECATED`，UE 5.9 中应调用 `SetNetUpdateFrequency(100.0f);`。

### 3.3 属性同步、`OnRep_` 与伤害 Meta Attribute 闭环
1. **为什么 `AttributeSet` 属性要用 `REPNOTIFY_Always`**：
   - 使用 `DOREPLIFETIME_CONDITION_NOTIFY(UMobaAttributeSet, Prop, COND_None, REPNOTIFY_Always)`。
   - 当客户端启用 GAS 技能预测时，客户端可能提前把本地数值预测修改成了与服务端最终下发结果完全相同的值。若使用默认的 `REPNOTIFY_OnChanged`，引擎会认为“值没变”而跳过 `OnRep_`，导致 GAS 无法正确校准 `BaseValue` 与预测状态；因此必须使用 `REPNOTIFY_Always` 配合 `GAMEPLAYATTRIBUTE_REPNOTIFY` 宏。
2. **`PreAttributeChange` vs `PostGameplayEffectExecute` 的职责红线**：
   - `PreAttributeChange(Attribute, NewValue)`：修改 `CurrentValue` 前触发（双端均可能触发），**仅允许做 `FMath::Clamp` 边界限制**，禁止写扣血、死亡或任何业务逻辑，且它不会修改 `BaseValue`。
   - `PostGameplayEffectExecute(Data)`：仅在 Instant GameplayEffect 真正修改了 `BaseValue` 后在**服务端**触发。所有伤害通过非同步 Meta Attribute `IncomingDamage` 进入该函数：读取局部值 -> **立即清零 `IncomingDamage`** -> 算减伤与扣血并 Clamp `BaseValue` -> 判定死亡与击杀归属。

### 3.4 `AMobaGameMode::PostLogin` 与 `ChoosePlayerStart` 的隐藏时序陷阱
- 在 UE 5.9 `AGameModeBase::PostLogin(NewPlayer)` 源码中，`Super::PostLogin(NewPlayer)` 内部会在末尾依次调用 `HandleStartingNewPlayer` -> `RestartPlayer` -> `FindPlayerStart` -> `ChoosePlayerStart`。
- 因此，给 `AMobaPlayerState` 分配 `TeamTag` 的逻辑**必须写在 `Super::PostLogin(NewPlayer)` 调用之前**；否则执行到 `ChoosePlayerStart_Implementation` 时，`TeamTag` 尚未赋值，无法按阵营挑选出生点。
- 另外，`AGameModeBase::GetNumPlayers()` 在 `PostLogin` 时遍历 `PlayerControllerIterator`，已经包含了刚登录进来的 `NewPlayer`（第一个玩家为 1，第二个玩家为 2）。

---

## 4. Phase 0 分关学习与 `// TODO(USER)` 实操路线

建议按以下 4 个关卡逐个学习原理并填写代码，每完成一关交给教学聊天做 Code Review：

### 第 1 关：`AMobaPlayerState`（GAS 宿主与基础属性同步）
- **目标文件**：[MobaPlayerState.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp)
- **需要填写的函数**：
  1. `AMobaPlayerState::AMobaPlayerState()`：创建 `AbilitySystemComponent` 与 `AttributeSet`，开启复制，设置 `Mixed` 模式与 `SetNetUpdateFrequency(100.0f)`。
  2. `AMobaPlayerState::GetLifetimeReplicatedProps(...)`：保留 `Super`，使用 `DOREPLIFETIME` 注册 `TeamTag`。
- **关键知识点**：为什么需要 `SetIsReplicated(true)`、`Full / Mixed / Minimal` 三种同步模式的区别、`DOREPLIFETIME` 宏与 `Net/UnrealNetwork.h`。

### 第 2 关：`AMobaHeroCharacter`（双端 GAS ActorInfo 绑定）
- **目标文件**：[MobaHeroCharacter.cpp](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)
- **需要填写的函数**：
  1. `AMobaHeroCharacter::PossessedBy(AController* NewController)`：服务端从 `GetPlayerState<AMobaPlayerState>()` 获取组件、存入基类弱引用并调用 `InitAbilityActorInfo(PS, this)`。
  2. `AMobaHeroCharacter::OnRep_PlayerState()`：客户端在 `PlayerState` 复制到达后执行相同的引用缓存与 `InitAbilityActorInfo(PS, this)`。
- **关键知识点**：`OwnerActor` vs `AvatarActor`、`PossessedBy` 与 `OnRep_PlayerState` 的调用端与网络时序、`IsValid()` 防御编程。

### 第 3 关：`UMobaAttributeSet`（属性同步回调与伤害结算底座）
- **目标文件**：[MobaAttributeSet.cpp](../Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp)
- **需要填写的函数**：
  1. `GetLifetimeReplicatedProps`：为 7 个同步属性注册 `DOREPLIFETIME_CONDITION_NOTIFY(..., COND_None, REPNOTIFY_Always)`（严禁注册 `IncomingDamage`）。
  2. `OnRep_Health` 等 7 个回调：使用 `GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, Prop, OldProp);`。
  3. `PreAttributeChange`：仅对 `Health`（`[0, GetMaxHealth()]`）、`Mana`（`[0, GetMaxMana()]`）、`MoveSpeed`（`>= 0`）等做 `FMath::Clamp`。
  4. `PostGameplayEffectExecute`：Phase 0 可先实现基础结构——检查 `GetIncomingDamageAttribute()`、缓存后立即 `SetIncomingDamage(0.0f)`、扣减并 Clamp `Health`（及直接修改 `Health`/`Mana` 时的 Clamp），后续接入技能时再补充护甲计算、死亡 Tag 与击杀归属。
- **关键知识点**：`BaseValue` vs `CurrentValue`、预测校准机制、Meta Attribute 为什么不复制、`OnRep_` 在 C++ 服务端不自动触发的规则。

### 第 4 关：`AMobaGameMode`（1v1 阵营分配与出生点匹配）
- **目标文件**：[MobaGameMode.cpp](../Source/MobaDemo/Private/Framework/MobaGameMode.cpp)
- **需要填写的函数**：
  1. `AMobaGameMode::PostLogin`：在 `Super::PostLogin` 前根据当前人数给 `AMobaPlayerState` 分配 `MobaTags::Team_Blue` 或 `MobaTags::Team_Red`。
  2. `AMobaGameMode::ChoosePlayerStart_Implementation`：读取 `AMobaPlayerState::GetTeamTag()`，用 `TActorIterator<APlayerStart>` 匹配对应阵营的 `PlayerStartTag`。
- **关键知识点**：`AGameModeBase` 的纯服务端权威性、`PostLogin` 到 `ChoosePlayerStart` 的引擎调用链、`TActorIterator` 用法。

---

## 5. 配合联调所需的 UE 5.9 编辑器配置（暂作参考，写完 TODO 后再配）

1. 在 `Content/` 下创建对应蓝图派生类：`BP_MobaGameMode`、`BP_MobaGameState`、`BP_MobaPlayerController`、`BP_MobaPlayerState`、`BP_MobaHeroCharacter`，并在 `BP_MobaGameMode` 的 Class Defaults 中挂载其余四个蓝图类。
2. 在测试关卡的 `World Settings -> GameMode Override` 指定 `BP_MobaGameMode`。
3. 在关卡中放置两个 `APlayerStart`，将它们的 `Player Start Tag` 分别设置为与 `ChoosePlayerStart_Implementation` 一致的名称（如 `Team.Blue` 和 `Team.Red`）。
4. 创建 `InputMappingContext` 资产并赋值给 `BP_MobaPlayerController` 的 `DefaultMappingContext`（待输入阶段启用）。
