# MobaDemo Phase 5B — ChatGPT 全量开发任务书（英雄 2：海诺 — 双形态、印记联动与命运回溯）

> **用途**：交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 5B** 全量实现与验收。
> **前置必读**：[AGENTS.md](../../AGENTS.md)、[总路线图](../Master_Roadmap_Phase3B_to_6.md)、[Progress_Ledger.md](../Progress_Ledger.md)、[Hainuo_Milady_AssetPlan.md](../Hainuo_Milady_AssetPlan.md)。
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. Phase 5B 目标与资产清单

在 Phase 5A 多英雄框架基础上实装 **英雄 2「海诺（Hainuo）」**，核心机制为**远程/近战双形态切换、被动印记共鸣追击、时空锚点回溯**：
- **已验证工程资产（详见 [Hainuo_Milady_AssetPlan.md](../Hainuo_Milady_AssetPlan.md)）**：
  - 英雄网格：`/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Meshes/Gideon`
  - 环首法杖：`/Game/Assets/HeroPrototypes/Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff`（在 `BP_Hero_Hainuo` 挂载到手部骨骼插槽，双端按需切换远/近持杖姿态或显隐材质光效）
  - 动画：`ParagonGideon` 目录下已验证 `Cast` / 攻击 / 移动序列；**严禁复用带 UE4 旧 Rig 节点报错的原始示例 AnimBP，请在 `/Game/Blueprints/Character/` 自建干净的 `ABP_MobaHainuo`**。
- **新增 Tags**：
  - `Hero.Hainuo`
  - `State.Form.Ranged`、`State.Form.Melee`
  - `State.Mark.Hainuo`、`State.Combat.Untargetable`
  - `GameplayCue.Hainuo.Anchor`、`GameplayCue.Hainuo.FormMelee`、`GameplayCue.Hainuo.Mark`、`GameplayCue.Hainuo.Recall`

---

## 2. 双形态核心架构（`State.Form.Ranged` vs `State.Form.Melee`）

1. **权威形态状态管理**：
   - 海诺出生时服务端默认赋予 `GE_Hainuo_FormRanged`（授予 `State.Form.Ranged`）；
   - 切换至近战形态时：移除 `GE_Hainuo_FormRanged`，应用 `GE_Hainuo_FormMelee`（授予 `State.Form.Melee`，同时提供额外 `MaxHealth` / `Armor` / `MoveSpeed` 加成与持久 `GameplayCue.Hainuo.FormMelee`）；
   - 切回远程形态时反向替换（`MaxHealth` 下降时依赖 `AttributeSet` Clamp `Health` 边界，**或按比例保持当前血量百分比，体验更合理**）。
2. **形态自动路由普攻（`UMobaGA_HainuoBasicAttack`）**：
   - **当拥有 `State.Form.Ranged`**：沿用 `AMobaProjectileBase`（`HomingTarget` 模式）发射蓝金远程法球（射程约 `650 cm`，`AD + AP` 混合或法术缩放，命中给目标挂 `State.Mark.Hainuo`）；
   - **当拥有 `State.Form.Melee`**：执行近战环形挥砍（类似 `MeleeSweep` / 扇形 `260 cm` 范围伤害，可同时命中多个近身目标，命中同样挂 `State.Mark.Hainuo`）。
   - 同时让 `GetCastRange()` 动态根据当前 `ASC->HasMatchingGameplayTag(State.Form.Melee)` 返回近战或远程射程，这样 Phase 2B 的**右键追击普攻自动适配海诺双形态**！

---

## 3. 技能组设计（GAS + Dedicated Server）

### 3.1 被动：命运洞察（`State.Mark.Hainuo`）
- 海诺的普攻、远程 Q 与近战 Q 命中敌方英雄/小兵/野怪时，服务端为其施加持续 `5.0s` 的 `GE_Hainuo_Mark`（授予 `State.Mark.Hainuo` 与头顶/周身 `GameplayCue.Hainuo.Mark`）。
- 仅用于记录印记与配合 Q 技能触发共鸣追击（不叠无限层伤害，保持简洁清晰）。

### 3.2 Q 技能：命刃·追芒（`UMobaGA_Hainuo_SkillQ`）
- **动态指示器**：远程形态返回 `Line`（长约 `950 cm`）；近战形态返回 `Circle`（半径 `300 cm`）。
- **激活（`LocalPredicted`，同步光标瞄准方向 `TargetData`）**：
  - **分支 A — 远程形态（`State.Form.Ranged`）**：
    1. 朝瞄准方向发射直线长矛投射物（`AMobaProjectileBase::LinearDirection`，AP 高额缩放）；
    2. 直线飞矛命中首个（或穿透路径上的）敌方单位后，造成主伤害并挂上 `State.Mark.Hainuo`；
    3. **印记联动追击**：服务端检测周边（例如 `900 cm` 内）所有**已带有 `State.Mark.Hainuo` 的其他敌方单位**（含草丛外或可见目标），从空中/命中点额外生成追踪飞矛（`HomingTarget` `AMobaProjectileBase`，约 `60%` 伤害）飞向这些带印记的目标！
  - **分支 B — 近战形态（`State.Form.Melee`）**：
    1. 在自身周围 `300 cm` 执行 `360°` 近战神杖环扫（`OverlapMulti` 去重），对命中敌方造成高额 AP 范围伤害并挂印记；
    2. 每命中 1 个敌方单位（命中英雄回血翻倍，存在上限封顶），通过 Instant Heal GE 恢复自身生命值！

### 3.3 W 技能：命途行游（`UMobaGA_Hainuo_SkillW`）
- **指示器**：`Line`（沿鼠标方向突进，最大距离 `450 cm`）。
- **效果（服务端权威位移 + 自动切形态）**：
  1. 执行与六耳 W 同样安全的**碰撞扫掠/NavMesh 校验位移**，绝不穿墙或掉出悬空桥外；
  2. 落地瞬间，服务端扫描自身周围 `550 cm` 范围内是否存在敌方英雄：
     - **存在敌方英雄**：自动切换为 **近战形态**（赋予 `GE_Hainuo_FormMelee`，若原本不是近战则附加额外短暂护盾）；
     - **不存在敌方英雄**：自动切换为 **远程形态**（赋予 `GE_Hainuo_FormRanged` 并给予 `2.0s` 移速加成）；
  3. **锚点记录时机**：当海诺在远程形态激活或离开远点前（详见下节 E 技能），记录/更新时空锚点。

### 3.4 E 技能（大招）：命运回溯（`UMobaGA_Hainuo_SkillE`）
1. **时空记录点（`AMobaHainuoAnchor : public AActor`）**：
   - 仅服务端生成并管理（`bReplicates = true`，携带蓝金时空光环表现；**注意视野关联：`IsNetRelevantFor` 仅对持有视野的阵营可见，避免暴露海诺在草丛里留下的记录点**）；
   - 在海诺处于远程形态（或脱离近战切回远程时/每 `5s` 或每次在远程态释放技能时）于当前位置刷新记录点，保存：`RecordedLocation`、`RecordedHealth`、`RecordedTimestamp`（有效期如 `8.0s` 滚动更新，保证随时可用或仅在有有效记录点时高亮）。
2. **回溯激活与不可选中（`State.Combat.Untargetable`）**：
   - 接入 `IMobaCombatUnitInterface::IsTargetableForCombat()`：凡携带 `State.Combat.Untargetable` 的单位，敌方普攻、技能判定、追击、防御塔扫描一律跳过且免疫伤害；
   - 释放 E 时先校验存在有效 `AnchorActor`（若无记录点则不允许激活或原地触发短暂不可选中保命，推荐：`CanActivateAbility` 检查有效记录点并在 HUD 提示）；
   - 进入约 `1.0s` 短暂引导读条（期间挂 `State.Combat.Untargetable`，并播放 `GameplayCue.Hainuo.Recall`）；
   - 读条完成时（`HasAuthority()`）：
     1. 将海诺安全传送回 `AnchorLocation`（使用 `TeleportTo` + NavMesh 容错校验）；
     2. 生命值回溯：将 `Health` 恢复至 `FMath::Clamp(FMath::Max(GetHealth(), RecordedHealth), 1.0f, GetMaxHealth())`（即**只往高处回溯血量，残血回溯变满，满血不会被回扣成残血**）；
     3. 落地瞬间在回溯点周围 `380 cm` 触发时空冲击波，对附近敌方造成 AP 范围伤害；
     4. 清理本次记录点并进入大招冷却（如 `25s`）。
3. **可选加分项（可配置开关，容错不阻塞主流程）**：
   - `UPROPERTY(EditDefaultsOnly) bool bEnableTurretRecall = false;`（若开启且己方外塔在最近 `5s` 内被摧毁，大招可将最近被毁外塔以 `35%` 生命值重建复活并重新挂上水晶 `State.Structure.Protected` 锁——若时间/复杂度紧张可先预留接口开关并在 `Progress_Ledger.md` 注明）。

---

## 4. 明确排除范围（留到 Phase 5C / 6）

- 米莱狄机械仆从、飞行器与拆塔大招（Phase 5C）
- 小地图与再来一局切图（Phase 6）

---

## 5. 编译与 2P Dedicated Server PIE 验收清单（必过门禁）

| 验收项 | 操作与预期结果 | 实测状态 |
| :--- | :--- | :--- |
| **编译与红线审计** | `MobaDemoEditor Win64 Development` 0 Error、0 弃用警告；`ABP_MobaHainuo` 编译无错误，零 `ConstructorHelpers` / `SNew` | `[ ]` |
| **双形态自动切换** | 蓝方选 `Hainuo` 开局处于 `State.Form.Ranged`，右键点敌在远程射程停步射法球；朝红方英雄身边放 W 落点自动切换为 `State.Form.Melee` 且射程缩短、血量上限提升；向远处空地放 W 切回远程并加速 | `[ ]` |
| **被动印记 + 远程/近战 Q** | 远程 Q 命中带 `State.Mark.Hainuo` 的兵线/英雄群时，额外生成追踪飞矛打向周围被标记目标；近战 Q 命中目标时造成范围伤害并正确触发自身回血 | `[ ]` |
| **E 命运回溯闭环** | 远程在后方留下蓝金记录点 → 上前残血（例如剩 `150 HP`）→ 按 E 进入不可选中状态（敌方普攻/塔弹跳过伤害）→ 1s 后传回记录点、血量恢复到记录点高值（如 `550 HP`）、落点炸出范围伤害 | `[ ]` |
| **双英雄实战对线（六耳 vs 海诺）** | 1P 选 `LiuEr` vs 2P 选 `Hainuo` 在 `L_Mojia1v1` 完整对线交互：六耳 E 击飞眩晕能打断未进不可选中的海诺、海诺 W 拉开切形态、双方头顶血条/HUD 技能槽/草丛断流全部正常 | `[ ]` |

> 通过全部验收后，请将验证日志与截图保存至 `Saved/Phase5B_Verification/` 并更新 [Progress_Ledger.md](../Progress_Ledger.md)。
