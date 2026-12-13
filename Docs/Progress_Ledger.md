# MobaDemo 跨阶段进度台账与实际契约记录（Progress Ledger）

> **使用规则**：
> - ChatGPT 每开始一个 Phase 前必须先读本台账确认最新源码与资产实际状态；
> - 每通过一个 Phase 的 4 道验收门禁后，必须在对应章节补充真实产物路径、契约变更（Contract Deltas）与验证记录。

---

## 已冻结的既有基线（Phase 0 ~ Phase 3A + 解耦重构）

### 1. 已验证核心接口与架构契约（不可破坏）
- **阵营接口**：`IMobaTeamAgentInterface`（[MobaTeamAgentInterface.h](../Source/MobaDemo/Public/Combat/MobaTeamAgentInterface.h)）— `GetMobaTeamTag()`、`IMobaTeamAgentInterface::AreHostile(First, Second)`。
- **瞄准接口**：`IMobaCombatAimInterface`（[MobaCombatAimInterface.h](../Source/MobaDemo/Public/Combat/MobaCombatAimInterface.h)）— 由 `AMobaPlayerController` 与 `AMobaMinionAIController` 实现，解耦技能层与控制器。
- **战斗单位接口**：`IMobaCombatUnitInterface`（[MobaCombatUnitInterface.h](../Source/MobaDemo/Public/Combat/MobaCombatUnitInterface.h)）— `IsUnitDead()`、`HandleUnitDeath()`、`GetCombatRadius()`、`GetUnitTypeTag()`、`IsTargetableForCombat()`、`EdgeDistance()`、`FindTarget()`。
- **死亡与事件通知**：
  - `IMobaUnitDeathListener`（[MobaUnitDeathListener.h](../Source/MobaDemo/Public/Combat/MobaUnitDeathListener.h)）— 由 `AMobaGameMode` 实现，统一裁决英雄/小兵/塔/水晶死亡。
  - `AMobaGameMode` 多播钩子：[MobaGameMode.h](../Source/MobaDemo/Public/Framework/MobaGameMode.h) 已暴露 `OnUnitDamaged(Victim, Attacker, Damage)`、`OnCombatReward(Victim, Killer, UnitType)` 及虚函数 `HandleCombatReward(...)`。
- **GAS 与单位归属**：
  - 英雄 ASC & AttributeSet 挂在 `AMobaPlayerState`（`Mixed` 模式），`AMobaHeroCharacter` 弱引用持有；**死亡/解除控制时不清空旧 Hero 弱引用或 `AvatarActor`**（`AI-P1-05`）。
  - 非玩家单位（`AMobaMinionCharacter`、`AMobaStructureBase` / `AMobaTurretActor` / `AMobaNexusActor`）自身强引用持有 ASC & AttributeSet（`Minimal` 模式）。
  - 伤害统一走 `Data.Damage` `SetByCaller` → `IncomingDamage` Meta Attribute → `UMobaAttributeSet::PostGameplayEffectExecute`。
- **通用投射物与技能原型**：
  - `AMobaProjectileBase`（[MobaProjectileBase.h](../Source/MobaDemo/Public/Combat/MobaProjectileBase.h)）支持 `HomingTarget` 与 `LinearDirection` 模式。
  - `UMobaGameplayAbility`（`GetCastRange()`、`GetPreviewInfo()`、`CalculateSkillDamage()`、`ApplyDamageToTarget()`）→ `UMobaTargetedMontageAbility` → `UMobaGA_MeleeSweep` / `UMobaGA_AreaImpact` / `UMobaGA_RangedProjectileAttack`。
- **输入、镜头与 UI ViewModel**：
  - `UMobaInputConfig` DataAsset 数据驱动输入；`UMobaClickMoveComponent`（寻路与边缘距离追击）；`UMobaCameraControlComponent` + `AMobaCameraRig`（蓝方 `-45°` / 红方 `+135°` 镜像俯视角，自由观察与死亡观战）。
  - `UMobaHUDWidget`、`UMobaHealthBarWidget`、`UMobaDamageNumberWidget` 均为纯 ViewModel + UMG 蓝图驱动。
- **Phase 3A 验证记录**：2026-12-10 于 `L_Mojia1v1` 2P Dedicated Server PIE 通过 36+2 项验收（日志归档于 `Saved/Phase3A_Verification`）。

---

## Phase 3B：经济系统、6 格商店、回血机制与中立野怪

- **状态**：`[PENDING]`
- **新增 / 修改 C++ 文件**：
  - *(待 ChatGPT 完成后填写)*
- **新增 / 修改编辑器资产**：
  - *(待 ChatGPT 完成后填写)*
- **契约变更与接口扩展（Contract Deltas）**：
  - *(例如：新增 `Shield` / `AbilityPower` 属性、`OnShieldAbsorbedDamage` 钩子、背包/商店组件或 RPC 签名等)*
- **门禁验证记录**（编译 / 红线审计 / PIE 日志与截图路径）：
  - *(待填写)*

---

## Phase 4：草丛隐身、Dedicated Server `IsNetRelevantFor` 视野与战争迷雾

- **状态**：`[PENDING]`
- **新增 / 修改 C++ 文件**：
  - *(待填写)*
- **新增 / 修改编辑器资产**：
  - *(待填写)*
- **契约变更与接口扩展（Contract Deltas，含对 Phase 3A/3B 单位重进视野的幂等修补）**：
  - *(待填写)*
- **门禁验证记录**：
  - *(待填写)*

---

## Phase 5A：多英雄 DataAsset、1v1 选人流程与「心魔六耳」

- **状态**：`[PENDING]`
- **新增 / 修改 C++ 文件**：
  - *(待填写)*
- **新增 / 修改编辑器资产**：
  - *(待填写)*
- **契约变更与接口扩展（Contract Deltas，含 `AMobaGameMode` 开局选人延后出生逻辑）**：
  - *(待填写)*
- **门禁验证记录**：
  - *(待填写)*

---

## Phase 5B：英雄「海诺」（双形态 + 印记联动 + 时空回溯）

- **状态**：`[PENDING]`
- **新增 / 修改 C++ 文件**：
  - *(待填写)*
- **新增 / 修改编辑器资产**：
  - *(待填写)*
- **契约变更与接口扩展（Contract Deltas）**：
  - *(待填写)*
- **门禁验证记录**：
  - *(待填写)*

---

## Phase 5C：英雄「米莱狄」（机械仆从军团 + 分裂飞行器 + 拆塔大招）

- **状态**：`[PENDING]`
- **新增 / 修改 C++ 文件**：
  - *(待填写)*
- **新增 / 修改编辑器资产**：
  - *(待填写)*
- **契约变更与接口扩展（Contract Deltas）**：
  - *(待填写)*
- **门禁验证记录**：
  - *(待填写)*

---

## Phase 6：小地图、再来一局闭环、音效插槽、调试命令与总验收

- **状态**：`[PENDING]`
- **新增 / 修改 C++ 文件**：
  - *(待填写)*
- **新增 / 修改编辑器资产**：
  - *(待填写)*
- **最终总验收报告路径**：
  - *(待填写)*
