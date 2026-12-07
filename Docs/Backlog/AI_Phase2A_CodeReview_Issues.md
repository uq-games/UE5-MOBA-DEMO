# AI Code Review 问题记录（Phase 2A）

> 本文记录对 Phase 2A 全量 C++ 源码的静态 Code Review 结果（基于 [AGENTS.md](../../AGENTS.md)、[Phase2A_ChatGPT_Spec.md](../Phase2/Phase2A_ChatGPT_Spec.md) 与 [AI_Phase1_CodeReview_Issues.md](AI_Phase1_CodeReview_Issues.md)）。
> **当前状态**：Phase 2B 已处理 AI-P2A-01 至 AI-P2A-05，补齐 AI-P2A-07 的前置，并记录 AI-P2A-06 的设计取舍。下列原始现象保留供源码精读。

---

## 一、亮点与规范核查通过项

1. **ASC 归属与双端权威边界严格合规**：
   - `AMobaPlayerState` 持有 `AbilitySystemComponent`（`EGameplayEffectReplicationMode::Mixed`）与 `AttributeSet`，并使用 `SetNetUpdateFrequency(100.0f)`（[MobaPlayerState.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerState.cpp#L8-L17)）。
   - 伤害、命中检测、`SetByCaller`、`HandleDeath`、K/D 统计、状态施加全部受 `HasAuthority()` 保护；无 `Tick` 内 `Reliable` RPC，无 `NetMulticast` 替代 `GameplayCue`。
2. **保留 Phase 1 稳定性成果（`AI-P1-05` / `AI-P1-06`）**：
   - `AMobaHeroCharacter::AttachAbilitySystem` 在收到空 `PlayerState` 时直接 `return`，`HandleDeath` 不清空 Hero 身上的 ASC/AttributeSet 弱引用（[MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L68-L90)）。
   - `RefreshMovementSpeed()` 保留 `if (MoveSpeed > 0.0f)` 保护，避免客户端属性复制抵达前的零速锁死窗口（[MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L122-L136)）。
3. **UE 5.9 零弃用 API**：
   - 正确使用 `SetAssetTags()` / `GetAssetTags()`、`AbilitySpec.GetDynamicSpecSourceTags()`、`FScopedAbilityListLock` 以及 `SetNetUpdateFrequency()`。
4. **`TargetData` 乱序处理与服务端安全校验扎实**：
   - `UMobaGameplayAbility::ActivateAbility` 在服务端绑定 `AbilityTargetDataSetDelegate` 后立即调用 `CallReplicatedTargetDataDelegatesIfSet`，妥善处理 `ServerSetReplicatedTargetData` 先于 `ServerTryActivateAbility` 到达的乱序场景，并设有 1 秒超时（[MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp#L51-L61)）。
   - `OnAimDataReceived` 校验结构体类型、`ContainsNaN()`、`IsNearlyZero(Z)`、`IsNormalized()`，且只接受单位方向，判定原点与射程完全由服务端自身读取（[MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp#L96-L117)）。
5. **Dedicated Server 蒙太奇与头顶 UI 细节到位**：
   - `AMobaCharacterBase::BeginPlay` 在 `NM_DedicatedServer` 下把 `VisibilityBasedAnimTickOption` 设为 `OnlyTickMontagesWhenNotRendered`，保证服务端能推进蒙太奇触发 `AnimNotify_SendGameplayEvent`（[MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L27-L31)）。
   - `UMobaHealthBarWidget` 在 `NativeDestruct` 中暂存弱引用并在 `NativeConstruct` 重新绑定，防止 `UWidgetComponent` 重建 Slate 控件时丢失属性监听（[MobaHealthBarWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHealthBarWidget.cpp#L69-L84)）。

---

## 二、问题、原因与修复状态

### [AI-P2A-01] `AMobaCombatCueSprite::ShowSprite` 向 `SImage` 传递裸指针且 Lambda 未判空 `GetWorld()`（高风险：GC / 悬垂指针崩溃）
- **已修复**。Slate 图像属性持有共享画刷，画刷持有纹理强引用。透明度回调使用弱 World 引用。`EndPlay`、Cue 移除和回收均清理 Widget。
- **位置**：[MobaCombatCueSprite.h](../../Source/MobaDemo/Public/Presentation/MobaCombatCueSprite.h#L43-L45)、[MobaCombatCueSprite.cpp](../../Source/MobaDemo/Private/Presentation/MobaCombatCueSprite.cpp#L48-L80)
- **现象与根因**：
  1. `SNew(SImage).Image(&SpriteBrush)` 将 `AMobaCombatCueSprite` 成员变量 `SpriteBrush` 的**裸指针**直接交给了底层 Slate 控件，同时构造时开启了 `bAutoDestroyOnRemove = true`，且未重写 `EndPlay` 调用 `ClearSprite()`。若目标销毁或 Cue Actor 被销毁而 Slate 仍有一帧绘制/销毁延迟，`SImage` 可能访问到已释放的 `SpriteBrush` 内存。
  2. `ColorAndOpacity_Lambda` 中只校验了 `const AMobaCombatCueSprite* SpriteCue = Cue.Get();`，未校验 `SpriteCue->GetWorld()` 是否有效，直接调用 `SpriteCue->GetWorld()->GetTimeSeconds()` 在关卡卸载或 Actor 销毁时存在空指针崩溃风险。
- **修复建议**：
  - 在 `AMobaCombatCueSprite` 重写 `EndPlay` 兜底调用 `ClearSprite()`；在 Lambda 内增加 `UWorld* World = SpriteCue ? SpriteCue->GetWorld() : nullptr;` 判空。
  - 更稳妥的做法是让自定义 Slate 控件或 `UUserWidget` 自行持有画刷副本（或改用 `UImage` 控件资产），避免将 UObject 成员变量地址裸传给 `SImage`。

---

### [AI-P2A-02] 无蒙太奇配置时，主控客户端未主动结束本地技能实例（中风险：双端状态不同步）
- **已修复**。无蒙太奇时双方立即结束各自实例。命中兜底仍由权威分支执行，主控端立即释放 `State.Combat.Casting`。
- **位置**：[MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp#L163-L170)
- **现象与根因**：
  - `if (!AttackMontage)` 分支仅在 `if (bAuthority)` 时调用 `OnMontageCompleted()`，非权威客户端（`!bAuthority`）直接 `return` 且未调用 `FinishAttack(false)`。
  - 若某衍生技能未配置 `AttackMontage`，主控客户端会一直保持技能 Active 并持有 `State.Combat.Casting`（锁死本地移动和下次施法），直到服务端 `EndAbility` 的 `ClientEndAbility` RPC 经过网络延迟到达后才解锁。
- **修复建议**：
  - `OnMontageCompleted()` 内部的 `ResolveHitOnce()` 本身已受 `HasAuthority(&CurrentActivationInfo)` 保护，可直接在 `!AttackMontage` 分支双端调用 `OnMontageCompleted()`（或客户端调用 `FinishAttack(false)`）。

---

### [AI-P2A-03] `AMobaCharacterBase::OnStunTagChanged` 仅服务端切换 `DisableMovement()`（中风险：双端移动模式时差与击飞扩展冲突）
- **已修复**。移动组件通过 `ConstrainInputAcceleration` 拦截眩晕期间的预测输入及服务端接收的加速度。眩晕移除无需写移动模式，重力与 Launch 保持有效。`MOVE_None` 由权威死亡流程设置并在复活时恢复。
- **位置**：[MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L164-L190)
- **现象与根因**：
  1. 眩晕标签到达时，双端均停止了速度，但只有 `HasAuthority()` 调用 `Movement->DisableMovement()` / `SetDefaultMovementMode()`。主控端依赖 `ACharacter::ReplicatedMovementMode` 同步 `MOVE_None`，而 GAS Tag 同步与移动组件状态同步走不同通道：眩晕结束瞬间若 `State.CrowdControl.Stun` 先消失而 `ReplicatedMovementMode` 晚一两帧才恢复 `MOVE_Walking`，主控端按下移动会短暂无法预测前进。
  2. 参考 Phase 1 [AI-P1-06](AI_Phase1_CodeReview_Issues.md#L52-L57) 结论，未来 Phase 2B/3 若加入击飞、击退等空中/强制位移状态，在眩晕回调直接切 `MOVE_None` / `SetDefaultMovementMode()` 会导致角色定格空中或覆盖原有移动模式。
- **修复建议**：
  - 由 `IsMovementBlocked()` 与控制器发令/追路检查拦截自主移动输入，或确保非强制位移类定身在可控条件内处理，避免与未来击飞状态互踩。

---

### [AI-P2A-04] 技能在冷却或蓝量不足时按键仍会打断右键自动寻路（中低风险：战斗手感问题）
- **已修复**。ASC 返回激活结果。Controller 在成功后才清空路径及连续寻路状态。
- **位置**：[MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L249-L264)、[MobaAbilitySystemComponent.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAbilitySystemComponent.cpp#L33-L53)
- **现象与根因**：
  - `UMobaAbilitySystemComponent::TryActivateAbilityByInputTag` 返回类型为 `void`，未向外告知 `TryActivateAbility` 是否成功。
  - `AMobaPlayerController::TryActivateHeroAbilityByTag` 无条件先执行 `bSuppressContinuousMove = true; StopAutoMove(); OnMoveEnded();` 再尝试激活技能。玩家长按右键走位时误按处于冷却或蓝量不足的技能，会导致英雄立刻原地停下且后续拖动无效，必须松开右键重新点击。
- **修复建议**：
  - 将 `TryActivateAbilityByInputTag` 改为返回 `bool`（返回 `TryActivateAbility(AbilitySpec.Handle)` 结果），在 `TryActivateHeroAbilityByTag` 中仅当激活返回 `true` 时再清理自动寻路状态。

---

### [AI-P2A-05] `GetCombatAimDirection` 指向敌人后方墙体/第二名敌人时回退旧朝向（低风险：瞄准手感细节）
- **已修复**。命中单位时取单位中心，墙面取命中点，两者均投影到水平面。Pawn 射线在 Visibility 阻挡处截止，兼容忽略 Visibility 的存活单位胶囊体。
- **位置**：[MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L266-L294)
- **现象与根因**：
  - 光标若先命中敌方角色，会忽略该角色向下重新做射线检测；但随后的判断仍要求 `Hit.bBlockingHit && Hit.ImpactNormal.Z >= 0.55f`。若重新检测打中了墙体侧面、防御塔侧面或第二个敌方角色的竖直胶囊体（法线 Z 小于 `0.55f`），整次鼠标瞄准会被判无效并回退到角色旧朝向 `GetActorForwardVector()`。
- **修复建议**：
  - 鼠标悬停在敌方 `AMobaCharacterBase` 上时可直接朝向该目标（或只校验 `Hit.bBlockingHit && !ToCursor.ContainsNaN()` 投影到 2D 水平面，无需对战斗瞄准强卡地面坡度法线 `ImpactNormal.Z >= 0.55f`）。

---

### [AI-P2A-06] 蒙太奇混出期锁定移动 + `TargetData` 失败时的资源预扣权衡（低风险：设计权衡）
- **已评估，保留现行规则**。普攻收招仍等待自然完成，确保结束兜底不会把中断的前摇当成有效命中。技能激活时仍预测提交消耗和冷却，服务端收到非法数据或等待超时时结束施法，已提交的资源按本期规则保留。独立的走砍窗口和退款策略可另做机制设计。
- **位置**：[MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp#L37-L41)、[MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp#L180-L185)
- **现象与根因**：
  1. `MontageTask` 刻意未绑定 `OnBlendOut` 而等待 `OnCompleted`，保证了混出期间被打断不会误发兜底伤害，但代价是整个收招及混出结束前角色一直带有 `State.Combat.Casting`，无法通过右键走砍取消后摇。
  2. `CommitAbility` 在等待 `TargetData` 之前执行，若客户端断网导致 `OnAimDataTimeout` 超时或发来非法向量被拦截，服务端已消耗掉蓝量与冷却。

---

### [AI-P2A-07] Phase 2B 扩展前置注意事项（低风险：未来功能接口预留）
- **已补齐**。`TeamTag`、`Kills`、`Deaths` 通过 OnRep 及委托刷新比分。眩晕仅请求取消带 `Ability.Combat.Interruptible` 的技能，GAS 的可取消性仍生效。复活清理由当前死亡持有的 GE 或 Loose Tag、停止死亡蒙太奇，并恢复死亡前的碰撞响应。
- **位置**：[MobaPlayerState.h](../../Source/MobaDemo/Public/Framework/MobaPlayerState.h#L58-L65)、[MobaGA_SkillQ.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGA_SkillQ.cpp#L63)、[MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L192-L211)
- **说明**：
  1. `AMobaPlayerState` 的 `TeamTag`、`Kills`、`Deaths` 当前仅标注 `Replicated` 而无 `ReplicatedUsing = OnRep_...`，Phase 2B 接入计分板 HUD 与血条敌我染色时需补全 `OnRep_` 回调与本地刷新委托（注意服务端改值不自动触发 C++ `OnRep_`）。
  2. `UMobaGA_SkillQ` 直接调用 `TargetASC->CancelAllAbilities()`，后续新增不可被打断大招或被动技能时需设置 `bIsCancelable = false` 或按 Tag 过滤取消。
  3. 需确认编辑器中 `DeathMontage` 资产关闭了 `Enable Auto Blend Out`（或由 AnimBP 监听 `State.Dead`），避免死亡动画播完后切回 Idle 站姿；Phase 2B 实现泉水复活时需清理 `PlayerState->ASC` 上的 `State.Dead` 与 `GE_State_Dead`。
