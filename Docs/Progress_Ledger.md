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

- **状态**　`[PASSED]` 本地提交 28e201c。开工基线 `2586464`。
- **属性与经济**　`UMobaAttributeSet` 同步 Shield / AbilityPower，`OnShieldAbsorbedDamage(Victim, Attacker, Amount)` 只在权威端触发。技能伤害新增 AbilityPowerScale。背包由 PlayerState 的 `UMobaInventoryComponent` 同步 Wallet、EquippedItems，六个独立 GE 句柄仅在服务端保存。PC 的 Server_PurchaseItem(FName) 和 Server_SellItem(int32) 经 Owner 与组件校验交易。GameMode::PayIncome / HandleCombatReward 读取 GameState.Economy 的 `UMobaEconomyConfig`，合并等级成长、奖励、目录与泉水开关。每秒 3 金，升级从 120 经验起每级递增 40，最多 15 级。
- **单位和关卡**　AMobaFountainRegenVolume / AMobaHealPackActor 对齐双边 PlayerStart、Trigger_HealPack。现有血包 Core、FX、Light 由可用性回调控制。AMobaNeutralCampSpawner 在 (0,±1370,80) 投影到导航 Z=10，15 秒首刷、45 秒重生。AMobaNeutralCreepCharacter / AMobaNeutralAIController 复用小兵动画、普攻及自有 ASC。Team.Neutral 复用原有有效标签不等即敌对规则，FindTarget 和兵线协防排除中立。河蟹另施加独立回蓝 GE，避免把常驻速度加成做成周期叠加。
- **资产**　以 `/Game/Blueprints/` 为根，Items/DA_Economy、Item_* 和 GE_* 共九套，Game/BP_MobaGameState、BP_HealPack，Player/IA_Shop、IMC_MobaDefault、BP_PlayerController，UI/WBP_BattleHUD、WBP_ShopSlot、WBP_OverheadHealthBar。B 键开关，点击商品购买，开店时点击背包出售。Minions/BP_Neutral_RiverCrab、BP_Neutral_Elite 使用已核验 TurtleShell / Beholder 及同骨架四段动画。AbilitySystem/GE_LevelUp、GE_Recovery、GE_RiverMana、GE_Buff_*、GE_*_DefaultAttributes、GameplayCues/GCN_Buff_Neutral、GCN_Pickup_Heal。GE_QA_Shield 仅用于测试。
- **验证**　`Saved/Phase3B_Verification/` 下 EditorBuild.log、Audit.txt、AssetAssembly.log、PIE.log、FinalChecks.txt 和 Moba*.png。UE 5.9 Development 编译零错误、零弃用警告，静态审计零命中。双客户端 DS PIE 最后有效场景共 75（36 + 2 + 37） 项。真实输入检查移动、Q 与开店，交易调用客户端 RPC，用服务器传送及伤害 GE 布置击杀等条件。日志保留早期测试脚本调整记录，原有 Greystone 示例蓝图 VR 节点、输入映射、AnimBP 除零、空粒子通知及引擎启动 Condition failed 日志仍存在。 到期后两个客户端的 Aura Actor 均隐藏、Owner 和 Parent 均为空，已符合引擎回收行为，Cascade 组件的 IsActive 仍为真，单独检查该标记会误报。详见 [复测说明](Phase3/Phase3B_Verification.md)。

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
