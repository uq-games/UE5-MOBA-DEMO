# MobaDemo Phase 2A — ChatGPT 全量开发任务书

> **用途**：本任务书交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 2A** 的全量 C++ 实现、工程细节补全、编译验证以及在必要时的编辑器资产/联调验证。
> **工程根目录**：`H:\UE5\Unreal Projects\MobaDemo`
> **引擎版本**：Unreal Engine 5.9（`BuildSettingsVersion.Latest`、`EngineIncludeOrderVersion.Latest`）
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. 任务背景与保留的现有底座

当前项目已经完成并验收通过 **Phase 0** 与 **Phase 1**，且已经搭好了 **Phase 2 初始 C++ 骨架**。**请务必在保留现有架构与骨架文件的基础上直接补全和升级，不要推倒重写已验收的 Phase 1 系统。**

### 1.1 已保留的 Phase 1 成果（只读/增量对接，严禁破坏）
- [MobaGameMode.cpp](../../Source/MobaDemo/Private/Framework/MobaGameMode.cpp)：`PostLogin` 根据蓝红现有人数均衡分配 `Team_Blue` / `Team_Red`；`ChoosePlayerStart_Implementation` 同时兼容 `Team_Blue`/`Team_Red` 与 `Team.Blue`/`Team.Red` 标签。
- [MobaCameraRig.h](../../Source/MobaDemo/Public/Camera/MobaCameraRig.h) / [MobaCameraRig.cpp](../../Source/MobaDemo/Private/Camera/MobaCameraRig.cpp)：客户端独立相机，支持 `Y` 切自由视角、`Space` 回锁、方向键平移、滚轮缩放以及死亡观战保留焦点。
- [MobaMoveFeedback.h](../../Source/MobaDemo/Public/Presentation/MobaMoveFeedback.h) / [MobaMoveFeedback.cpp](../../Source/MobaDemo/Private/Presentation/MobaMoveFeedback.cpp)：客户端地面点击/光标预览/终点 Decal 反馈。
- [MobaPlayerController.h](../../Source/MobaDemo/Public/Framework/MobaPlayerController.h) / [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)：`LocalController` 专属 EnhancedInput 寻路、拐角防贴墙转向平滑（`SmoothMoveDirection`）、`IsDead()` / `IsMovementBlocked()` 状态拦截。
- [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)：`AttachAbilitySystem` / `DetachAbilitySystem`、`MoveSpeed > 0` 保护的 `RefreshMovementSpeed()`（防初始零速窗口）。

### 1.2 已保留的 Phase 2 初始骨架文件（本次需补全并升级）
| 文件 | 当前状态 | Phase 2A 需要做的事 |
| :--- | :--- | :--- |
| [MobaDemo.Build.cs](../../Source/MobaDemo/MobaDemo.Build.cs) | 已加入 `GameplayAbilities`、`GameplayTags`、`GameplayTasks`、`UMG`、`Slate`、`SlateCore`、`NetCore` | 若使用 `AnimMontage` / `AbilityTask` 等所需额外模块按需检查即可，当前通常已足够 |
| [MobaGameplayTags.h](../../Source/MobaDemo/Public/MobaGameplayTags.h) / [.cpp](../../Source/MobaDemo/Private/MobaGameplayTags.cpp) | 已定义 14 个核心标签 | 可按需新增蒙太奇事件 Tag（如 `Event.Combat.BasicAttackHit`、`Event.Combat.SkillQHit` 等） |
| [MobaHealthBarWidget.h](../../Source/MobaDemo/Public/UI/MobaHealthBarWidget.h) / [.cpp](../../Source/MobaDemo/Private/UI/MobaHealthBarWidget.cpp) | 已完整实现基础绑定 | 检查并确保双端（含 Simulated Proxy）血蓝实时刷新无遗漏 |
| [MobaCharacterBase.h](../../Source/MobaDemo/Public/Character/MobaCharacterBase.h) / [.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp) | 含 `OverheadHealthBarComponent`、`BindHealthBarWidget`、`IsDead`；**`IsHostileTo` 与 `HandleDeath` 为 `TODO`** | 补全 `IsHostileTo`、`HandleDeath` 及死亡表现/碰撞处理细节 |
| [MobaPlayerState.h](../../Source/MobaDemo/Public/Framework/MobaPlayerState.h) / [.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp) | 含 `InitializeStartupAbilities`、`Kills`/`Deaths` 字段；**`GetLifetimeReplicatedProps` 留 `TODO`** | 补全 `Kills`/`Deaths` 同步注册（可按需补 `OnRep_` 或统计变化委托） |
| [MobaAbilitySystemComponent.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAbilitySystemComponent.h) / [.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAbilitySystemComponent.cpp) | **`GrantStartupAbilities` 与 `TryActivateAbilityByInputTag` 为 `TODO`** | 补全服务端授技与 UE 5.9 Tag 激活 |
| [MobaPlayerController.h](../../Source/MobaDemo/Public/Framework/MobaPlayerController.h) / [.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) | 已绑定 `BasicAttackAction`/`SkillQAction`；**`TryActivateHeroAbilityByTag` 为 `TODO`** | 补全施法停步与技能触发（可配合 `TargetData` 瞄准方向同步） |
| [MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h) / [.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp) | 含 `StartupInputTag`、`CalculateSkillDamage()`；**`ApplyDamageToTarget` 为 `TODO`** | 补全 `SetByCaller(Data.Damage)` 伤害下发与 `GameplayCue.Combat.Hit`；扩展蒙太奇/瞄准公共基类能力 |
| [MobaGA_BasicAttack.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_BasicAttack.h) / [.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_BasicAttack.cpp) | **`ActivateAbility` 为 `TODO`** | 补全并升级为“面向瞄准方向 + 蒙太奇/事件帧判定 + 兜底”的实战级普攻 |
| [MobaGA_SkillQ.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGA_SkillQ.h) / [.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_SkillQ.cpp) | **`ActivateAbility` 为 `TODO`** | 补全并升级为“蓝耗冷却提交 + 瞄准朝向 + 蒙太奇/事件帧 + 范围伤害与眩晕打断”的 Q 技能 |
| [MobaAttributeSet.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp) | `PostGameplayEffectExecute` 仅做了无护甲直接扣血，**护甲减伤与死亡触发留 `TODO`** | 补全护甲减伤公式与生命归零调用 `Victim->HandleDeath(KillerActor)` |

---

## 2. 硬性架构红线与 UE 5.9 工程约束（必须严格遵守）

1. **遵循根目录 [AGENTS.md](../../AGENTS.md) 的全部架构红线**（注意：本次由 ChatGPT 全量补全代码，暂不保留 `TODO(USER)` 留白，但仍需严守所有架构红线）：
   - **ASC 与 AttributeSet 归属**：英雄的 `UAbilitySystemComponent` 与 `UAttributeSet` 挂载在 `AMobaPlayerState` 上；双端 `PossessedBy` / `OnRep_PlayerState` 绑定。
   - **权威边界**：所有命中检测、伤害计算、扣血、护甲折算、状态标签施加（`State.Dead`、`State.CrowdControl.Stun`）、死亡与 K/D 结算必须严格受 `HasAuthority()` 保护；客户端严禁直接修改权威属性或独自判定伤害。
   - **伤害系统规范**：必须通过非同步 Meta Attribute `IncomingDamage`（经由 `Data.Damage` `SetByCaller`）流入 `UMobaAttributeSet::PostGameplayEffectExecute`，禁止在 `PreAttributeChange` 中编写业务逻辑。
   - **表现层规范**：瞬发受击表现使用 `GameplayCue.Combat.Hit`（`ExecuteGameplayCue`），持续眩晕表现使用绑定在 `GE_Status_Stun` 上的 `GameplayCue.Status.Stun`，**严禁使用 `NetMulticast` RPC 同步持续状态特效**。
   - **高频带宽约束**：严禁在 `Tick` 等高频路径调用 `Reliable` RPC。
2. **保留 Phase 1 已验证的稳定性设计**（参考 [AI_Phase1_CodeReview_Issues.md](../Backlog/AI_Phase1_CodeReview_Issues.md) 与 [Camera_Decoupling_And_Death_Spectate.md](../Backlog/Camera_Decoupling_And_Death_Spectate.md)）：
   - 保留 `AMobaHeroCharacter::RefreshMovementSpeed()` 的 `if (MoveSpeed > 0.0f)` 保护；
   - **禁止**在死亡或 `UnPossessed` 时清空旧 Hero 身上的 `AbilitySystemComponent` / `AttributeSet` 弱引用或强行把 `ASC->AvatarActor` 置空（保持 `AI-P1-05` 修复成果，以便尸体阶段仍可安全查询状态与播死亡动画）；
   - 死亡后让 `AMobaPlayerController::GetLivingCameraTarget()` 返回 `nullptr`，保持 `AMobaCameraRig` 原地停驻观战行为不被破坏。
3. **UE 5.9 API 规范（零弃用警告）**：
   - 使用 `SetAssetTags()` / `GetAssetTags()`，禁止使用已弃用的 `AbilityTags`；
   - 使用 `AbilitySpec.GetDynamicSpecSourceTags()`，禁止使用已弃用的 `AbilitySpec.DynamicAbilityTags`；
   - 使用 `SetNetUpdateFrequency()`，禁止直接访问 `NetUpdateFrequency`；
   - 成员变量遵守 `TObjectPtr<T>` 规范，`*.generated.h` 置于 `#include` 最末。
4. **二进制资产操作约束**：
   - 严禁在磁盘直接读写或篡改 `.uasset` / `.umap` 二进制文件；
   - 如需创建/修改 Blueprint、GameplayEffect、GameplayCue、Widget、InputAction、AnimMontage 等编辑器资产，**必须在获得用户确认后**通过 UE 5.9 编辑器操作、Unreal MCP 或编辑器 Python 脚本安全生成。

---

## 3. Phase 2A 必须补全与强化的具体功能细节

### 3.1 敌我阵营判定与 K/D 战绩同步
- **`AMobaCharacterBase::IsHostileTo(const AActor* OtherActor) const`**：
  - 严格校验 `IsValid(OtherActor)`、`OtherActor != this`、双方均是 `AMobaCharacterBase` 且双方 `GetTeamTag().IsValid()`；只有双阵营有效且不相等时才返回 `true`（杜绝自伤、友军误伤、未分队误伤）。
- **`AMobaPlayerState` 战绩同步**：
  - 在 `GetLifetimeReplicatedProps` 中用 `DOREPLIFETIME` 注册 `Kills` 和 `Deaths`。

### 3.2 服务端授技与 UE 5.9 Tag 驱动输入激活
- **`UMobaAbilitySystemComponent::GrantStartupAbilities`**：
  - 仅在 `IsOwnerActorAuthoritative()` 下执行，对有效技能构建 `FGameplayAbilitySpec(AbilityClass, 1)`，将 `UMobaGameplayAbility::StartupInputTag` 写入 `AbilitySpec.GetDynamicSpecSourceTags().AddTag(...)`，调用 `GiveAbility(AbilitySpec)`。
- **`UMobaAbilitySystemComponent::TryActivateAbilityByInputTag`**：
  - 使用 `FScopedAbilityListLock ActiveScopeLock(*this)` 遍历 `GetActivatableAbilities()`，匹配 `GetDynamicSpecSourceTags().HasTagExact(InputTag)`（并兼容 `GetAssetTags().HasTagExact(InputTag)`）；未激活时调用 `TryActivateAbility(AbilitySpec.Handle)`。
- **`AMobaPlayerController::TryActivateHeroAbilityByTag`**：
  - 仅在 `IsLocalController()` 下执行；校验英雄存活且未被眩晕（由 GAS `ActivationBlockedTags` 兜底，但前置判死与停步体验更好）；施法/普攻前先调用 `StopAutoMove()` 中止右键自动寻路，再触发 `TryActivateAbilityByInputTag(InputTag)`。

### 3.3 技能瞄准方向同步（`FGameplayAbilityTargetData`）
- MOBA 中玩家按下普攻或 Q 技能时，期望英雄朝**当前鼠标指向的地面世界坐标方向**挥砍/施法，而不是只朝角色旧面朝方向。
- **要求实现**：
  1. 在 `AMobaPlayerController`（或基类技能本地激活前置逻辑）提供获取当前鼠标地面落点/朝向的辅助函数（仅 `IsLocalController()` 读取 `GetHitResultUnderCursorByChannel(..., ECC_Visibility, ...)`，投影到英雄水平面算出安全单位方向向量；若鼠标未命中地面则返回角色当前朝向）。
  2. 在 `UMobaGameplayAbility` 中封装 **Client-to-Server `FGameplayAbilityTargetData` 同步机制**：
     - 主控客户端（`IsLocallyControlled()`）在激活技能时构建 `FGameplayAbilityTargetData_LocationInfo`（或 `SingleTargetHit`），调用 `ASC->CallServerSetReplicatedTargetData(...)` 发送给服务端；
     - 服务端在权威分支通过 `ASC->AbilityTargetDataSetDelegate(...)` + `CallReplicatedTargetDataDelegatesIfSet(...)` 接收目标位置/方向（注意处理“TargetData 比 ActivateAbility 先到”与“后到”两种网络乱序情况，以及单机/ListenServer 兜底）；
     - 服务端校验接收到的方向向量有效性（防止 NaN / 零向量 / 非法输入），在攻击/施法前让英雄水平朝向目标方向（`SetActorRotation` 仅改 Yaw，主控端本地可同步预转向以保证手感）。

### 3.4 蒙太奇驱动命中时机（`PlayMontageAndWait` + `WaitGameplayEvent`）
- 项目 `Content/Assets/Heroes/Greystone/Animations/` 已包含现成资产：`Attack_PrimaryA_Montage`、`Attack_PrimaryB_Montage`、`Attack_PrimaryC_Montage`、`Ability_Q`、`Death`、`Stun_Start`、`Stun_Idle` 等。
- **要求实现**：
  1. 普攻（`UMobaGA_BasicAttack`）与 Q 技能（`UMobaGA_SkillQ`）支持配置 `TObjectPtr<UAnimMontage>`（含可选多段/随机蒙太奇或单蒙太奇）与触发命中的 `FGameplayTag`（例如 `Event.Combat.BasicAttackHit`、`Event.Combat.SkillQHit`，可在 `MobaGameplayTags` 声明）。
  2. 激活并 `CommitAbility` 成功后，使用 `UAbilityTask_PlayMontageAndWait` 播放蒙太奇，配合 `UAbilityTask_WaitGameplayEvent` 监听对应挥砍帧事件再在服务端执行判定与扣血。
  3. 当蒙太奇被打断（如被 Q 技能眩晕触发 `CancelAllAbilities()`）或取消时，在 `OnInterrupted` / `OnCancelled` 中干净结束技能，**绝不触发未挥出的伤害**。
  4. **防死锁兜底**：若当前蓝图暂未配置蒙太奇，或蒙太奇资产暂未添加对应的 `AnimNotify_SendGameplayEvent` 通知，当蒙太奇 `OnCompleted` / `OnBlendOut` 结束时或无蒙太奇时必须有安全兜底，确保技能不会永远卡在 Active 状态导致无法再次攻击/施法。

### 3.5 服务端权威判定、`SetByCaller` 伤害与护甲减伤
- **`UMobaGameplayAbility::ApplyDamageToTarget`**：
  - 严格在 `HasAuthority(&CurrentActivationInfo)` 下执行：构建 `MakeOutgoingGameplayEffectSpec(DamageEffectClass, GetAbilityLevel())` -> `AssignTagSetByCallerMagnitude(MobaTags::Data_Damage, DamageAmount)` -> `ApplyGameplayEffectSpecToTarget` -> `TargetASC->ExecuteGameplayCue(MobaTags::GameplayCue_Combat_Hit, SpecHandle.Data->GetEffectContext())`。
- **`UMobaGA_BasicAttack`**：
  - `LocalPredicted`；服务端以角色前方偏移（沿同步后的瞄准朝向）执行 `OverlapMultiByChannel(..., ECC_Pawn, Sphere)`，过滤 `!Candidate->IsDead() && SourceChar->IsHostileTo(Candidate)` 且水平距离在 `AttackRange` 内，选取**最近敌方目标**造成 `CalculateSkillDamage()` 伤害。
- **`UMobaGA_SkillQ`**：
  - `LocalPredicted`；通过 `CommitAbility` 提交蓝耗（`GE_Cost_SkillQ`）与冷却（`GE_Cooldown_SkillQ`）；服务端以瞄准朝向前方 `SkillForwardOffset` 为圆心、`SkillRadius` 为半径执行球体检测，使用 `TSet<AMobaCharacterBase*>` 去重，对所有存活敌方目标：
    1. 施加 `CalculateSkillDamage()` 伤害；
    2. 若目标未死亡且 `StunEffectClass` 有效，应用 `StunEffectClass`（授予 `State.CrowdControl.Stun` 与持续 `GameplayCue.Status.Stun`）并调用 `TargetASC->CancelAllAbilities()` 立即打断其正在释放的技能/蒙太奇。
- **`UMobaAttributeSet::PostGameplayEffectExecute`**：
  - 读取 `IncomingDamage` 后立即清零；
  - 仅在权威端执行护甲减伤：`MitigatedDamage = LocalIncomingDamage * (100.0f / (100.0f + FMath::Max(GetArmor(), 0.0f)))`；
  - 扣减 `Health` 并 `Clamp(0, MaxHealth)`；
  - 若新生命值 `<= 0.0f`，从 `Data.EffectSpec.GetEffectContext().GetInstigator()`（必要时回退 `GetEffectCauser()`）解析击杀者并调用 `Victim->HandleDeath(KillerActor)`。

### 3.6 死亡闭环与头顶血条 UI
- **`AMobaCharacterBase::HandleDeath(AActor* KillerActor)`**：
  - `HasAuthority()` + `!IsDead()` 幂等校验；
  - 通过 `DeathEffectClass`（或兜底 `AddReplicatedLooseGameplayTag`）赋予 `MobaTags::State_Dead`；
  - `ASC->CancelAllAbilities()`、`GetCharacterMovement()->StopMovementImmediately()`；
  - 双端表现与碰撞收尾（注意：可禁用胶囊体对 Pawn/Visibility 的阻挡以便不挡路，但不要破坏骨架呈现死亡状态，且不要清空 `Hero` 的 ASC/AttributeSet 弱引用）；
  - 统计结算：本单位 `AMobaPlayerState->AddDeath()`，兼容解析 `KillerActor` 为 `AMobaPlayerState` 或 `APawn` 后调用击杀者 `AddKill()`。
- **头顶血条（`UMobaHealthBarWidget` + `OverheadHealthBarComponent`）**：
  - 确保蓝方与红方各自客户端上的**己方和敌方**英雄头顶均正常显示实时血条/蓝条，受伤/耗蓝即时更新（非 DedicatedServer 执行，Simulated Proxy 也在 `OnRep_PlayerState` -> `BindHealthBarWidget()` 正确绑定）。

---

## 4. 明确排除范围（留到 Phase 2B，本次不要做）

- 死亡倒计时与泉水复活循环（死后保持死亡状态供验收与相机观战即可）
- 屏幕底部英雄技能栏 / 冷却倒计时 / 击杀比分 HUD
- 右键点击敌方英雄自动追击并触发普攻
- 伤害飘字与 Q 技能地面施法范围指示器 Decal

---

## 5. 编译与 2P Dedicated Server PIE 验收清单

完成后请完成以下自检并附上结果：
1. **代码编译**：关闭项目编辑器后编译 `MobaDemoEditor Win64 Development`，必须 **0 Error**、**0 UE 5.9 弃用 API 警告**。
2. **UE 5.9 编辑器资产就绪**（需经用户确认后执行编辑器脚本或说明配置清单）：
   - `GE_Damage_SetByCaller`、`GE_Cost_SkillQ`、`GE_Cooldown_SkillQ`、`GE_Status_Stun`、`GE_State_Dead`；
   - `GCN_Combat_Hit`、`GCN_Status_Stun`；
   - 普攻与 Q 技能使用的 `AnimMontage`（含 Notify 事件，注意可基于现有 `Greystone` 动画资产配置或保持原型兼容）；
   - `GA_BasicAttack`、`GA_SkillQ`、`WBP_OverheadHealthBar`、`IA_BasicAttack`、`IA_SkillQ` 及 `BP_MobaHeroCharacter` / `BP_PlayerController` / `IMC_MobaDefault` 装配。
3. **2P Dedicated Server PIE 实测验证**（`/Game/Assets/Maps/L_Mojia1v1`，`Play As Client`，`Number of Players = 2`）：
   - [ ] 双方普攻与 Q 技能均能朝鼠标瞄准方向触发，且受 `CommitAbility`（蓝耗/冷却）与 `State.CrowdControl.Stun` / `State.Dead` 阻塞；
   - [ ] 敌方客户端能同步看到攻击蒙太奇、受击 `GameplayCue.Combat.Hit`、持续 1.5s 的 `GameplayCue.Status.Stun` 以及头顶血条/蓝条变化；
   - [ ] 被 Q 眩晕期间无法右键移动与放技能，正在前摇的技能会被打断且不造成伤害；
   - [ ] 伤害按护甲公式正确折算（如 `Armor = 20` 时实际伤害约为名义伤害的 $100/120$）；
   - [ ] 血量归零后进入 `State.Dead`、停止移动、不可再被重复击杀，`PlayerState` 的 `Kills`/`Deaths` 双端同步递增，`AMobaCameraRig` 原地保持观察。
