# AI Code Review 问题记录（Phase 2B）

> 本文记录对 Phase 2B 全量 C++ 源码的核查结果（基于 [AGENTS.md](../../AGENTS.md)、[Phase2B_Study_Handoff.md](../Phase2/Phase2B_Study_Handoff.md) 与 [AI_Phase2A_CodeReview_Issues.md](AI_Phase2A_CodeReview_Issues.md)）。
> **当前状态**：已归档待后续清理与 Phase 3 演进前重构（当前暂未改动源码）。

---

## 一、架构红线与 Phase 2A 修复核查结论

1. **Phase 2A 遗留问题验证**：`AI-P2A-01`（共享画刷 + 强纹理引用 + 弱 World 引用）、`AI-P2A-02`（无蒙太奇双端同步结束）、`AI-P2A-03`（`ConstrainInputAcceleration` 拦截输入并保留重力/击飞）、`AI-P2A-04`（仅技能激活成功后打断自动寻路）、`AI-P2A-05`（敌方目标/墙体 2D 水平瞄准）、`AI-P2A-07`（`TeamTag`/`Kills`/`Deaths` `OnRep_`、选择性取消 `Ability.Combat.Interruptible`、同 Pawn 复活还原）均已在代码中规范落地。
2. **Phase 2B 红线合规**：
   - 同 Pawn 原地复活复用 `PlayerState` ASC/AttributeSet，仅清除本次死亡持有的 `ActiveDeathEffect` 或 `bAddedLooseDeadTag`。
   - 服务端修改 `TeamTag`、`Kills`、`Deaths`、`RespawnEndTime` 后均显式调用对应 `OnRep_*` 函数。
   - `BattleHUD`、`AMobaDamageNumber`、`AMobaSkillImpact`、`AMobaMoveFeedback` 严格限制于客户端表现层，不触发多余网络 RPC。

---

## 二、待优化与重构问题清单

### [AI-P2B-01] `AMobaCharacterBase::HandleGameplayCue` 单技能特判 & C++ 硬编码特效路径（中风险：可扩展性与资源解耦问题）
- **位置**：[MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L54-L85)、[MobaCombatCueSprite.cpp](../../Source/MobaDemo/Private/Presentation/MobaCombatCueSprite.cpp#L38-L40)、[MobaSkillImpact.cpp](../../Source/MobaDemo/Private/Presentation/MobaSkillImpact.cpp#L36-L41)
- **现象与根因**：
  1. `AMobaCharacterBase::HandleGameplayCue` 直接通过 `if (CueTag != MobaTags::GameplayCue_Combat_SkillQImpact)` 截胡处理了 Q 技能冲击环，而未做成独立 `GameplayCueNotify` 资产；后续若新增 W/E/R 等多技能冲击表现，极易把公共角色基类写成臃肿的 `if/else` 分发器。
  2. `AMobaCombatCueSprite` 构造函数通过 `ConstructorHelpers::FObjectFinderOptional` 硬编码加载 `P_Wukong_Impact`，`AMobaSkillImpact` 构造函数硬编码加载 `M_MobaMoveFeedback` 与 `p_GroundSlam_StaffImpact`，后续切换英雄或调整特效必须修改并重编 C++。
- **修复建议（交由后续编辑器脚本 + C++ 重构执行）**：
  - 抽象通用 `UMobaGCN_GroundImpact`（继承 `UGameplayCueNotify_Static` / `AGameplayCueNotify_Actor`），暴露 `UPROPERTY(EditDefaultsOnly)` 配置槽（粒子、环材质、颜色、持续时长、高度偏移与敌我染色开关）。
  - 在编辑器 `/Game/Blueprints/AbilitySystem/GameplayCues/` 目录下为 Q（及后续 W/E/R）建立独立的 `GCN_*` 蓝图资产进行装配，并移除 `AMobaCharacterBase::HandleGameplayCue` 中的单技能特判及 C++ `ConstructorHelpers` 特效路径硬编码。

---

### [AI-P2B-02] `AMobaCombatCueSprite::Recycle` / `OnRemove_Implementation` / `EndPlay` 未显式清理 `FinishTimerHandle`（中低风险：对象池复用定时器串台隐患）
- **位置**：[MobaCombatCueSprite.cpp](../../Source/MobaDemo/Private/Presentation/MobaCombatCueSprite.cpp#L69-L95)
- **现象与根因**：
  - `OnExecute_Implementation` 启动了 `FinishTimerHandle` 定时回调 `K2_EndGameplayCue`，但 `OnRemove_Implementation`、`Recycle()` 与 `EndPlay()` 仅调用 `ClearSprite()`，未显式调用 `ClearTimer(FinishTimerHandle)`。
  - 若在定时器尚未到期前因提前移除或回收进入对象池并迅速被下一轮 Cue 复用，残留的旧 `FinishTimerHandle` 到期后可能误触发 `K2_EndGameplayCue()` 提前掐断新一次表现。
- **修复建议**：
  - 在 `ClearSprite()`（或 `Recycle()` / `OnRemove_Implementation` / `EndPlay()`）中安全判断 `GetWorld()` 后显式调用 `World->GetTimerManager().ClearTimer(FinishTimerHandle);`。

---

### [AI-P2B-03] `AMobaCharacterBase::RespawnAt` 末尾死亡校验前已执行传送与属性回满（低风险：异常叠加态原子性瑕疵）
- **位置**：[MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L170-L211)
- **现象与根因**：
  - `RespawnAt` 先执行了 `TeleportTo` 和应用 `UMobaRespawnRestoreEffect` 回满血蓝，最后在第 203 行才判断 `if (IsDead()) return false;`。若未来存在外部机制额外叠加了 `State.Dead` 导致此处依然判死，英雄会出现“已满血蓝并传回泉水，却仍处于死亡状态且不恢复移动模式”的不一致状态。
- **修复建议**：
  - 若未来支持多源 `State.Dead`，应在清除死亡效果阶段确保状态一致性，或将回血与传送置入状态可完全确认解除之后的提交阶段。

---

### [AI-P2B-04] `OnStunTagChanged` 地面瞬间惯性滑步 & `EndPlay` 指针置空卫生细节（低风险）
- **位置**：[MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp#L256-L273)、[MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp#L106-L109)
- **现象与根因**：
  1. `OnStunTagChanged` 移除 `StopMovementImmediately()` 后，跑动中瞬间被晕会依地面摩擦力短距离滑停（若未来需要“受控即零延迟定死水平位移但保留 Z 轴击飞”，可在地面状态清零 `Velocity.X/Y` 同时保留 `Velocity.Z`）。
  2. `AMobaPlayerController::EndPlay` 调用 `MoveFeedback->Destroy()` 后未将 `MoveFeedback` 置为 `nullptr`。
