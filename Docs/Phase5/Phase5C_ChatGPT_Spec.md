# MobaDemo Phase 5C — ChatGPT 全量开发任务书（英雄 3：机械师 — 机械仆从军团、分裂飞行器与拆塔大招）

> **用途**：交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 5C** 全量实现与验收。
> **前置必读**：[AGENTS.md](../../AGENTS.md)、[总路线图](../Master_Roadmap_Phase3B_to_6.md)、[Progress_Ledger.md](../Progress_Ledger.md)、[Hainuo_Milady_AssetPlan.md](../Hainuo_Milady_AssetPlan.md)（务必读取 Phase 5A `AMobaSummonCharacter` 与 `UMobaSummonManagerComponent` 实际实现）。
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. Phase 5C 目标与资产清单

实装最后一位原型英雄 **「机械师（Milady）」**，重点验证召唤物上限控制、技能二段分裂、充能机制以及《王者荣耀》极具特色的**锁定英雄/防御塔集火引爆大招**：
- **已验证工程资产（详见 [Hainuo_Milady_AssetPlan.md](../Hainuo_Milady_AssetPlan.md)）**：
  - 英雄网格：`/Game/ParagonGadget/Characters/Heroes/Gadget/Meshes/Gadget`（基于已验证的 `Cast`、`Ability_Q` 等动作片段在 `/Game/Blueprints/Character/` 自建干净 `ABP_MobaMilady`；**严禁复用已知报 XRBase/输入节点编译错误的 `Gadget_AnimBlueprint`**）。
  - 地面机械仆从：`/Game/Assets/HeroPrototypes/Milady/GroundRobot/OriginalFBX/Quaternius_GroundAttendant`（含 `Idle`、`Running`、`Punch`、`Death` 动画）。
  - 空中飞行器：`/Game/ParagonGadget/Characters/Heroes/Gadget/Meshes/gadget_bot`（备选 `Quaternius_RobotEnemyFlying`），爆炸/附着特效可取 `/Game/ParagonGadget/FX/Abilities/VisionBot` 与 `StickyBomb`。
- **新增 Tags**：
  - `Hero.Milady`、`Unit.Summon.Mech`
  - `State.Ability.MiladyQActive`、`State.Mark.MiladyUlt`
  - `GameplayCue.Milady.Drone`、`GameplayCue.Milady.UltMark`、`GameplayCue.Milady.UltDetonate`

---

## 2. 模块 1：机械仆从军团（复用 Phase 5A `AMobaSummonCharacter`）

1. **`AMobaMiladyMechCharacter : public AMobaSummonCharacter`（或直接在 `AMobaSummonCharacter` 数据驱动配置）**：
   - `UnitTypeTag = MobaTags::Unit_Summon_Mech`，`TeamTag` 继承自机械师；
   - **属性继承与 AP 缩放**：生成时由服务端根据召唤者机械师当前的 `AbilityPower` 计算仆从属性（如 `MaxHealth = 240 + 0.35 * AP`、`AttackDamage = 35 + 0.25 * AP`、`MoveSpeed = 420`），通过动态 `SetByCaller` GE 或缩放表注入仆从自身的 `Minimal` ASC；
   - **全局上限与寿命**：单名机械师最多同时存在 **`5` 只** 地面机械仆从，每只默认存活 **`8.0s`**；由 `UMobaSummonManagerComponent` 严格维护上限——召唤第 6 只时先销毁最早存活的 1 只；
   - **集火 AI 优先级（`AMobaSummonAIController`）**：
     1. 优先锁定周围（如 `1000 cm` 内）身上带有 **`State.Mark.MiladyUlt`** 的敌方目标（**包含敌方防御塔！**）；
     2. 其次攻击附近敌方英雄/小兵/野怪；
     3. 周围无敌时沿当前推进方向（利用中路路标）自动向前推线进塔。
2. **被动：机械傀儡（击杀自动召唤）**：
   - 在机械师所在服务端监听 `AMobaGameMode::OnCombatReward`（或死亡回调）：
   - 当**机械师本人或她的任意机械仆从**击杀了敌方小兵、野怪或敌方英雄时，服务端在受害者死亡位置（投影到 `RecastNavMesh`）自动召唤 1 只机械仆从（同样受 `5` 只上限与 `8.0s` 寿命管理）。

---

## 3. 模块 2：通用能力充能机制 + 机械师技能组

### 3.1 技能充能系统（供 W 技能「强制入侵」使用）
- 在 `UMobaAbilitySystemComponent` 或专门的轻薄组件中实现可扩展的多层充能机制（如 `FMobaAbilityChargeState` 同步数组，或利用 `UGameplayEffect` 堆叠层数 + 充能恢复计时）：
  - W 技能最大充能 **`3` 层**（每次施放消耗 1 层，当层数 `< 3` 时后台按 `CooldownDuration` 自动恢复 1 层直到回满）；
  - 当层数 `>= 1` 时即可施放（带极短施法内置间隔 `0.5s` 防止误连点）；
  - 在 `UMobaHUDWidget` 的 `FMobaSkillSlotViewState` 增加 `int32 CurrentCharges = 0;` / `int32 MaxCharges = 0;`（兼容无充能技能保持 `0`），在 `WBP_BattleHUD` 上直观显示 W 技能剩余层数与下一层充能进度。

### 3.2 技能组详情（GAS + Dedicated Server）

1. **普攻（`UMobaGA_MiladyBasicAttack`）**：
   - 继承 `UMobaGA_RangedProjectileAttack`，远程魔法飞弹（`AttackRange = 680 cm`），支持相位 2B 的右键追击普攻。

2. **Q 技能：空中支援（`UMobaGA_Milady_SkillQ` — 二段分裂）**：
   - **指示器**：`Line`（长约 `1050 cm`）。
   - **阶段 1（首次按 Q）**：
     - 提交蓝耗与冷却，同步鼠标瞄准方向 `TargetData`；
     - 服务端在机械师位置生成一个可复制的飞行器 Actor（`AMobaMiladyDroneActor`，使用 `gadget_bot` 外观），沿水平瞄准方向以固定速度飞行（如 `650 cm/s`，最长飞行 `1.6s`），每隔 `0.25s` 在正下方 `160 cm` 半径范围对敌方单位造成 AP 伤害；
     - 在飞行器存活期间，服务端为机械师赋予 `State.Ability.MiladyQActive`（指向这架活跃飞行器），并在客户端提示可再次按 Q。
   - **阶段 2（二段按 Q 分裂）**：
     - 当机械师身上带有 `State.Ability.MiladyQActive` 时，再次按下 `Q` 键触发分裂 RPC/GameplayEvent（不重复扣蓝、不二次触发冷却）：
     - 服务端将原飞行器分裂为**左右呈 `±18°` 夹角的 `2` 架子飞行器**加速飞完剩余航程，子飞行器攻击附带短暂减速 GE（如 `1.0s -25% MoveSpeed`），若同一目标同时被两架子飞行器扫到，第二架伤害略微衰减（如 `50%`）。
     - 若未按二段分裂，原飞行器飞到最大航程后自然消散并清除 `State.Ability.MiladyQActive`。

3. **W 技能：强制入侵（`UMobaGA_Milady_SkillW` — 充能定点召唤）**：
   - **指示器**：`TargetLocationCircle`（最大施法距离 `750 cm`，落地圆半径 `180 cm`）。
   - **效果（服务端）**：
     1. 检查并消耗 1 层充能（启动后台自动充能恢复）；
     2. 校验同步过来的目标点，钳制在最大施法距离内并投影到 `RecastNavMesh`（避免把仆从召唤到高空或桥外虚空里！）；
     3. 播放空投/召唤粒子（`GameplayCue`），落地对 `180 cm` 内敌方单位造成 AP 范围伤害，并在落点左右微偏移生成 **`2` 只**机械仆从（遵循 5 只总上限回收最老只的规则）。

4. **E 技能（大招）：浩劫磁场（`UMobaGA_Milady_SkillE` — 锁人 & 锁塔集火引爆）**：
   - **指示器**：`SingleTarget`（最大施法距离 `750 cm`）。
   - **目标校验（非常关键）**：
     - 主控端将光标下或最靠近光标的**敌方目标**通过 `TargetData`（目标 Actor 引用 + 施法方向）发给服务端；
     - 服务端严格复核：目标有效、`AreHostile(Caster, Target)`、距离 `<= CastRange`、`Target->IsTargetableForCombat()`（**能锁定敌方英雄，也能锁定已解除保护的敌方防御塔/水晶；受 `State.Structure.Protected` 保护的水晶绝不允许锁定！**）。
   - **效果（服务端权威闭环）**：
     1. 若目标为非建筑单位（如英雄/野怪），施加短暂眩晕（`0.75s` `GE_Status_Stun`）并打断技能；若目标为 `Unit.Structure`，**跳过眩晕**；
     2. 给目标挂上持续 **`3.0s`** 的 `GE_Milady_UltMark`（授予 `State.Mark.MiladyUlt` 与明显的磁场倒计时特效 `GameplayCue.Milady.UltMark`）；
     3. 立即刷新场内所有存活的己方机械仆从，令其优先冲向并集火该被标记目标（提高攻速/移速激励）；
     4. **伤害累计监听**：在 `3.0s` 持续期间，服务端订阅 `AMobaGameMode::OnUnitDamaged`，凡是**来自机械师本人或她的机械仆从**对该被标记目标造成的有效伤害，按比例（如 `35%`）累计进该标记的 `AccumulatedBonusDamage`；
     5. **引爆结算**：`3.0s` 倒计时结束时（或目标在 `3.0s` 内被提前击杀时，清理监听避免泄露），移除 `State.Mark.MiladyUlt` 并对目标触发最终引爆伤害（`BaseDamage + AP * Scale + AccumulatedBonusDamage`，通过标准 `IncomingDamage` Meta 属性走护甲减伤）+ `GameplayCue.Milady.UltDetonate`；若引爆直接击杀目标（或目标在标记期间死亡），额外在原地召唤 **`3` 只**机械仆从！

---

## 4. 明确排除范围（留到 Phase 6）

- 小地图图标与点击小地图看视野（Phase 6）
- 结算界面“再来一局 / 重开选人”循环（Phase 6）
- 全局演示作弊控制台命令（Phase 6）

---

## 5. 编译与 2P Dedicated Server PIE 验收清单（必过门禁）

| 验收项 | 操作与预期结果 | 实测状态 |
| :--- | :--- | :--- |
| **编译与红线审计** | `MobaDemoEditor Win64 Development` 0 Error、0 弃用警告；`ABP_MobaMilady` 编译无错误，未复用坏掉的 `Gadget_AnimBlueprint` | `[ ]` |
| **被动召唤与 5 只上限** | 机械师击杀小兵自动生成 1 只机械仆从；连续放 W + 击杀达到 6 只以上时，场上始终最多 5 只且最老的 1 只被自动销毁；8 秒到期自然消散不给敌方发金币 | `[ ]` |
| **Q 二段分裂飞行器** | 首次按 Q 飞出 `gadget_bot` 扫射路径敌人造成伤害；飞行途中再按 Q 成功分裂为左右两架加速扫射并施加减速，双端视觉同步无闪烁 | `[ ]` |
| **W 充能与 NavMesh 安全投放** | W 默认有 3 层充能，连放 2 次后 HUD 显示剩 `1/3` 且后台计时恢复；朝桥外点击放 W 时落点安全钳制在桥面 NavMesh 内生成 2 只仆从 | `[ ]` |
| **E 锁英雄与锁塔集火引爆** | 对敌方英雄放 E：目标短暂眩晕、挂 `State.Mark.MiladyUlt`、周边机械仆从转火攻击、3 秒结束引爆出含累计加成的二次伤害；对外塔放 E：不眩晕塔但正常挂标记、仆从集体扑上去拆塔、3 秒后塔身吃下大招引爆伤害；对受保护水晶放 E 被正确拒绝 | `[ ]` |
| **三英雄混战回归** | 三位英雄（`LiuEr`、`Hainuo`、`Milady`）任意两两在 2P PIE 对局（含草丛/视野/商店/野怪/推塔）无崩溃、无技能卡死、无定时器泄露 | `[ ]` |

> 通过全部验收后，请将验证日志与截图保存至 `Saved/Phase5C_Verification/` 并更新 [Progress_Ledger.md](../Progress_Ledger.md)。
