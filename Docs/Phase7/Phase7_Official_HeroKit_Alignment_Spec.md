# Phase 7 全自动实施规范：三英雄官方技能原文对齐（心魔六耳 · 海诺 · 米莱狄）

> **文档性质**：独立增量重构规范（Phase 7）。当前工程已完成 **Phase 0 ~ Phase 6** 并通过总验收（见 [Progress_Ledger.md](../Progress_Ledger.md)，功能主线基线 `c6b1e19` / 文档索引 `482e51e`）。本规范不推翻既有底层框架，而是在既有基线上将三名英雄的被动与 Q/W/E/回城机制严格对齐《王者荣耀》官方网站（`pvp.qq.com`）技能原文。

---

## 1. 文档定位、常驻全自动执行授权与 Pre-Flight 护栏

### 1.1 常驻全自动执行授权（Zero-Confirmation）
- 本文档面向执行 Agent **一次性完整授权**：从收到本文件起，按 **`7.0 → 7A → 7B → 7C → 7D`** 顺序全自动推进，**全程无需向用户请求确认**。
- 授权范围覆盖：
  1. C++ 源码增量修改与 UE 5.9 头文件/Build 规范维护；
  2. Unreal Build Tool（Win64 Development Editor）编译与 `Scripts/AuditPhase.py` 静态审计；
  3. Unreal Editor Python 资产装配脚本生成与保存（严禁直接修改磁盘二进制 `.uasset`/`.umap` 字节）；
  4. 2P Dedicated Server PIE 全量自动化验收与回归（日志归档于 `Saved/Phase7_Verification/`）；
  5. 验收通过后更新 [Progress_Ledger.md](../Progress_Ledger.md) 并执行本地 Git 分阶段提交。
- **唯一禁止项**：严禁执行 `git push` 或任何向远程仓库推送的操作。

### 1.2 Pre-Flight Git 保护（强制先检查）
开始修改任何文件前，先运行 `git status -sb` 记录工作区现场。当前工作区存在未提交的 Phase 6 视觉与地图润色改动（包括但不限于 `Content/Assets/Maps/L_Mojia1v1.umap`、`Content/Blueprints/Presentation/M_ArenaStone.uasset`、`M_Jade*.uasset`、`BP_Impact_*.uasset`、`Scripts/ArenaGallery.py`、`Scripts/MobaArenaLook.py` 等）：
- **严禁**执行 `git reset --hard`、`git clean` 或对上述视觉/地图文件执行 `git checkout --`；
- 如需清理提交流程，可先为现有未提交视觉润色资产打一个本地基线 commit（`chore(pre-phase7): checkpoint uncommitted Phase 6 arena visual polish`），或在每个子阶段仅显式 `git add` 该阶段改动文件，确保零误删。

### 1.3 已冻结的 Phase 0 ~ Phase 6 核心契约（严禁回退）
1. **ASC 与 AttributeSet 归属红线**：
   - 玩家英雄的 `UMobaAbilitySystemComponent` 与 `UMobaAttributeSet` 挂载在 `AMobaPlayerState`（`Mixed` 模式），`AMobaHeroCharacter` 弱引用持有，死亡/重生不清空旧 `AvatarActor` 或弱引用。
   - 非玩家单位（小兵、野怪、米莱狄机械仆从、飞行器、海诺锚点、防御塔与水晶）在自身 Actor 上强引用持有 ASC（`Minimal` 模式）。
2. **权威与伤害红线**：
   - 所有伤害统一经 `Data.Damage` `SetByCaller` → 非同步 Meta Attribute `IncomingDamage` → `UMobaAttributeSet::PostGameplayEffectExecute` 结算；`PreAttributeChange` 仅允许做 Clamp。
   - 服务端修改 `ReplicatedUsing` 属性后如需双端表现一致，按既定规则显式触发或由 `GAMEPLAYATTRIBUTE_REPNOTIFY` / 独立服务端逻辑闭环。
   - `Server` RPC 仅允许定义在具备客户端 Ownership 的 Actor/Component 上，严禁在 `Tick` 调用 `Reliable` RPC。
3. **输入与核心系统兼容**：
   - `B` 键保留给商店面板（`IA_Shop`），新增回城能力 **必须使用未占用按键 `T`**（`IA_Recall`）。
   - `AMobaSummonCharacter`（[MobaSummonCharacter.h](../../Source/MobaDemo/Public/Character/MobaSummonCharacter.h)）与 `UMobaSummonManagerComponent`（[MobaSummonManagerComponent.h](../../Source/MobaDemo/Public/AbilitySystem/MobaSummonManagerComponent.h)）是米莱狄机械仆从的共享基础设施；在移除心魔六耳旧版分身 W 后，**严禁删除或破坏该共享基类与组件**。
   - Phase 3B（经济、6 格商店、泉水/血包、对称双野怪）、Phase 4（草丛隐身、`IsNetRelevantFor` 真实视野剔除、客户端 `CanvasRenderTarget2D` 战争迷雾）、Phase 6（镜像小地图、再来一局 `ServerTravel`、战况播报与音效插槽、`UMobaCheatManager`）必须全量通过回归验收。

### 1.4 英雄等级 → 技能阶位映射约定（1 ~ 15 级自动成长体系）
本 Demo 采用 1 ~ 15 级全局英雄等级自动成长（`UMobaHeroLevelConfig`），当前无局内手动加点 UI。为严格执行官方按技能等级变化的公式，统一规定以下确定性映射函数（建议封装为 `UMobaGameplayAbility` 静态辅助函数 `GetSkillRankForHeroLevel(int32 HeroLevel, bool bUltimate)`）：
- **基础技能（Q / W，共 6 阶 `1..6`）**：
  `Rank = FMath::Clamp((HeroLevel + 1) / 2, 1, 6)`
  （Lv 1~2 → 1 阶；Lv 3~4 → 2 阶；Lv 5~6 → 3 阶；Lv 7~8 → 4 阶；Lv 9~10 → 5 阶；Lv 11~15 → 6 阶）
- **终极技能（E，共 3 阶 `1..3`）**：
  `Rank = (HeroLevel >= 12) ? 3 : ((HeroLevel >= 8) ? 2 : 1)`
  （Lv 1~7 → 1 阶；Lv 8~11 → 2 阶；Lv 12~15 → 3 阶）
- **Demo 数值基线校验**：执行前先核对现有 `GE_LiuEr_DefaultAttributes`、`GE_Hainuo_DefaultAttributes`、`GE_Milady_DefaultAttributes` 与 `GE_LevelUp` 的血量/攻击力/法强量级；**所有官方百分比、倍率、冷却、消耗、持续时间、上限与机制触发条件必须 100% 原文落实**，基础固定数值按官方公式填写（可在技能类暴露 `EditDefaultsOnly` 的 `DamageScale` / `HealScale` 默认 `1.0f`，如因既有 Demo 血池量级做过微调，必须在 `Progress_Ledger.md` 中明示并保持公式结构不变）。

---

## 2. 官方技能原文基准（100% 源自 `pvp.qq.com`）

### 2.1 心魔六耳（ID: `549`，孙悟空命格）
> 官方原文链接：https://pvp.qq.com/web201605/herodetail/m/xinmoliuer.html

- **被动 · 心魔凶焰**（冷却值：0，消耗：0）：
  > 心魔六耳普攻(每次命中2点)和基础技能会获得能量(上限60点)，可提升普攻和技能范围(最多25%)使用技能后强化下次普攻为四连击，前三击造成物理伤害(3次视为一次普攻行为)，最后一击造成物理伤害并突进一段距离
  > 使用回城后再次点击可骑乘筋斗云快速返回泉水，过程可被打断
  > 心魔六耳天生拥有20%暴击率和初始150%暴击效果
- **一技能 · 前尘断灭**（冷却值：`7.5(-0.3/Lv)`，消耗：`45`）：
  > 心魔六耳向指定方向劈击，造成物理伤害(视为普攻行为)，附带晕眩(0.5秒)和陷地(1秒减速)并获得15点能量，每命中一个目标获得回复(非英雄单位减半)
- **二技能 · 冲霄撼岳**（冷却值：`8/7.7/7.4/7.1/6.8/6.5`，消耗：`45`）：
  > 心魔六耳蓄力浮空(最多获得30点能量)，释放后位移至指定目标处劈击，造成170/204/238/272/306/340(+150%AD)物理伤害(视为普攻行为)，附带晕眩(0.5秒)和陷地(1秒减速)并获得15点能量
  > 取消蓄力返还20%冷却
- **三技能 · 十方俱焚**（冷却值：`45(-4.5/Lv)`，消耗：`140`）：
  > 心魔六耳化出身外化身，自身进入无法选中状态连续对随机敌人进行四连击，每次造成物理伤害；随后向移动指令方向蓄势冲刺，造成物理伤害(视为普攻行为)，并消耗能量强化最后一击的效果：
  > 消耗30能量：伤害提升25%并造成击退(无控制效果)
  > 消耗60能量：伤害提升50%并造成击退和击飞(持续0.5秒)
  > 蓄势阶段可被控制效果或其他技能打断，返还30%冷却

### 2.2 海诺（ID: `563`，命运之引）
> 官方原文链接：https://pvp.qq.com/web201605/herodetail/m/563.html
> *注：1v1 Demo 中无「朵莉亚」，不实现朵莉亚 Lv15 协同隐藏大招彩蛋。*

- **被动 · 命运洞察**（冷却值：0，消耗：0）：
  > 海诺根据命运指引，使用远程和近战两种状态战斗。远程：海诺凝集命运之力对远处的敌人攻击，额外附带法术伤害。近战：海诺挥动命刃对自身周围进行无死角打击，额外附带法术伤害。
- **一技能 · 命刃·追芒 / 旋击**（冷却值：`5(-0.2/Lv)`，消耗：`30(+5/Lv)`）：
  > 海诺技能命中敌人会对其叠加印记，持续7秒，每命中1个印记目标可减少0.2秒冷却(上限1秒)；
  > 远程：海诺用力掷出能量化的命运神杖，命中造成法术伤害。海诺还会对前方的印记目标额外再掷1次，造成同等伤害；
  > 近战：海诺掷出回旋飞行的命刃，命中造成法术伤害减速，持续2秒。海诺每命中1个印记目标可回复生命值；
  > 远程：多次命中同一目标时，后续只造成30%伤害。近战：最多回复3次，血量越低回复越高，最高获得2倍回复。
- **二技能 · 命途行游**（冷却值：`6(-0.2/Lv)`，消耗：`40(+5/Lv)`）：
  > 海诺向前穿行。若附近存在敌方英雄，则进入近战状态，回复点生命和提升等额生命上限；否则进入远程状态，增加移速，持续2秒。若位移前后状态一致，则回复/加速效果只生效50%
- **三技能 · 命运回溯**（冷却值：`80(-5/Lv)`，消耗：`80(+10/Lv)`）：
  > 海诺会在上一次远程状态最后的时间点留下记录。海诺展开领域，获得减伤，并回复点生命，期间处于霸体且不可移动的状态。1.5秒延迟后领域造成法术伤害并叠加印记，自身回溯至记录点。若领域内有己方防御塔，则将其回溯至5秒前状态。

### 2.3 米莱狄（ID: `504`，筑城者）
> 官方原文链接：https://pvp.qq.com/web201605/herodetail/m/504.html

- **被动 · 机械仆从**（冷却值：0，消耗：0）：
  > 每击杀一个敌方目标就会召唤一个持续8秒自动攻击敌人的仆从。仆从若未被击杀，生存期结束后自爆对附近敌人造成200(+30%法术攻击)法术伤害。
  > 机械仆从普通攻击：120(+17.1*英雄等级)(+25%法术攻击)法术伤害，生命：500(+107.1*英雄等级)(+110%法术攻击)，移速：450(+10%法术攻击)。
  > 机械仆从普通攻击的法术伤害，生命和移速受到米莱狄的法术攻击加成，机械仆从至多存在5个，超过上限时自动引爆更早的机械仆从。
- **一技能 · 空中力量**（冷却值：`8/7.6/7.2/6.8/6.4/6`，消耗：`60`）：
  > 米莱狄指挥飞行器朝指定方向飞出，对沿路的敌人进行扫射造成70/80/90/100/110/120（+7%法术加成）点法术伤害。飞行器连续攻击2次以后，下一次攻击将会对目标发射一枚导弹，造成140（+14%法术加成）点法术伤害。飞行器在飞行的过程中，米莱狄可以发出指令让飞行器进行一次分裂，变为2个飞行器进行攻击，分裂的飞行器造成80/92/104/116/128/140（+6%法术加成）点法术伤害如果敌人同时受到2个飞行器的攻击，将会被减速50%持续1.5秒。
- **二技能 · 强制入侵**（冷却值：`3`，消耗：`25`）：
  > 米莱狄标记一个位置，短暂时间后召唤两个机械仆从，落地时对附近敌人造成100/120/140/160/180/200（+20%法术加成）点法术伤害，并在1秒后激活，自动攻击附近的敌方单位，机械仆从存活至多8秒。每16/15.2/14.4/13.6/12.8/12秒储备一个机械仆从，至多储备3个。
- **三技能 · 浩劫磁场**（冷却值：`35/30/25`，消耗：`100`）：
  > 朝指定目标发出一颗信号装置，标记3秒并眩晕敌人0.75秒，每0.5秒造成80/120/160（+4%法术攻击）法术伤害并被减少30%移速，标记时间结束时爆炸对目标造成标记期间对其造成总伤害的25/37/50%法术伤害。目标被标记期间死亡会立即召唤三个仆从。大招开启时，范围内的友方机械仆从增加100%攻速和100%移速并立即冲向目标进行攻击。
  > 信号装置可对建筑释放但眩晕无效。

---

## 3. 子阶段 7.0：跨英雄公共战斗底座增量（Shared GAS & Combat Extensions）

本子阶段修改均位于公共模块，供 `7A` / `7B` / `7C` 复用。

### 3.1 `UMobaAttributeSet` 属性与结算扩展
文件：[MobaAttributeSet.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAttributeSet.h) / [MobaAttributeSet.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp)

1. **新增网络同步属性**（均加 `ReplicatedUsing=OnRep_xxx`、`ATTRIBUTE_ACCESSORS`、`DOREPLIFETIME_CONDITION_NOTIFY(..., COND_None, REPNOTIFY_Always)` 与 `GAMEPLAYATTRIBUTE_REPNOTIFY`）：
   - `CritChance`：`PreAttributeChange` 与 `PostGameplayEffectExecute` Clamp 到 `[0.0f, 1.0f]`，默认 `0.0f`；
   - `CritDamage`：`PreAttributeChange` 与 `PostGameplayEffectExecute` Clamp 到 `>= 1.0f`，默认 `1.5f`；
   - `Energy`：`PreAttributeChange` 与 `PostGameplayEffectExecute` Clamp 到 `[0.0f, GetMaxEnergy()]`，默认 `0.0f`；
   - `MaxEnergy`：`PreAttributeChange` 与 `PostGameplayEffectExecute` Clamp 到 `>= 0.0f`（当 `MaxEnergy` 下调时同步 Clamp `Energy`）；
   - `DamageReduction`：`PreAttributeChange` 与 `PostGameplayEffectExecute` Clamp 到 `[0.0f, 0.9f]`（免伤比例，例如 `0.45f` = 45% 免伤）；
   - `LifeSteal`：`PreAttributeChange` 与 `PostGameplayEffectExecute` Clamp 到 `[0.0f, 1.0f]`（物理/普攻吸血比例）。
2. **`PostGameplayEffectExecute` (`IncomingDamage` 分支) 更新**：
   - 在护甲减伤链中加入免伤乘区：
     ```cpp
     const float Reduction = FMath::Clamp(GetDamageReduction(), 0.0f, 0.9f);
     const float ArmorMitigation = 100.0f / (100.0f + FMath::Max(GetArmor(), 0.0f));
     const float MitigatedDamage = FMath::Min(
         PreviousHealth + GetShield(),
         LocalIncomingDamage * (1.0f - Reduction) * ArmorMitigation);
     ```
   - **普攻吸血（LifeSteal）闭环**：检查 `Data.EffectSpec.GetDynamicAssetTags().HasTag(MobaTags::Data_Damage_BasicAttack)`（或 Context/Spec 标签）；当命中存在实际生命损血 `HealthDamage > 0.0f` 且攻击方 ASC/AttributeSet 存在 `LifeSteal > 0.0f`、且受击方不为不可吸血建筑（可选：遵循常见 MOBA 或允许全目标，推荐明确：英雄/小兵/野怪均可吸血，建筑不吸血或通过统一常量控制并写明于台账）时，服务端直接给攻击方通过 `UMobaRecoveryEffect::Restore` 或安全回血回复 `HealthDamage * LifeSteal`。
   - 保持 `OnShieldAbsorbedDamage`、`OnUnitDamaged`（传入真实 `HealthDamage`）与死亡触发 `HandleUnitDeath(Attacker)` 契约不变。

### 3.2 `MobaGameplayTags` 增量标签
文件：[MobaGameplayTags.h](../../Source/MobaDemo/Public/MobaGameplayTags.h) / [MobaGameplayTags.cpp](../../Source/MobaDemo/Private/MobaGameplayTags.cpp)

新增以下 Native GameplayTags：
- **控制与状态标签**：
  - `State.CrowdControl.Unstoppable`（霸体：免疫控制、减速、击飞、击退）
  - `State.CrowdControl.Root`（定身/不可移动：禁止移动输入与寻路位移，**不阻塞非移动型技能释放**）
  - `State.CrowdControl.Airborne`（击飞：禁止移动与主动技能释放，同 Stun 类硬控）
  - `State.Debuff.Slow`（通用减速父标签）
  - `State.Debuff.LiuErSunk`（六耳陷地 1s 减速，建议挂载在 `State.Debuff.Slow` 层级下或同时授予 `State.Debuff.Slow`）
  - `State.Debuff.HainuoSlow`（海诺近战 Q 2s 减速）
  - `State.Ability.LiuErWCharging`（六耳二技能立棍蓄力态）
  - `State.Ability.LiuErUltChanneling`（六耳大招蓄势冲刺前置可打断态）
  - `State.Ability.Recalling`（常规回城引导态）
  - `State.Ability.CloudRecall`（六耳筋斗云回城加速飞行态）
  - `State.Summon.Activating`（米莱狄 W 机械仆从落地后 1s 未激活期）
- **输入与数据标签**：
  - `Ability.Utility.Recall`（`T` 键回城技能）
  - `Data.Damage.BasicAttack`（标记「视为普攻行为」，用于暴击、吸血、普攻法球）
  - `Data.Damage.Crit`（标记本次伤害触发暴击，可用于飘字表现）
  - `Data.Mech.MoveSpeed`（米莱狄机械仆从 `UMobaMechStats` 动态移速注入）
- **GameplayCue 标签（必须以 `GameplayCue.` 开头）**：
  - `GameplayCue.LiuEr.PoleVault`
  - `GameplayCue.LiuEr.UltClones`
  - `GameplayCue.LiuEr.CloudRecall`
  - `GameplayCue.Hainuo.Domain`
  - `GameplayCue.Hainuo.TurretRewind`
  - `GameplayCue.Milady.MechExplode`

### 3.3 控制、霸体、定身与动态冷却工具
1. **硬控与定身分离（`AMobaCharacterBase` & `UMobaGameplayAbility`）**：
   - [MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp)：将 `State.CrowdControl.Root` 与 `State.CrowdControl.Airborne` 加入 `HardMovementBlockedTags`，确保定身或击飞期间 `IsHardMovementBlocked()` 返回 `true`（禁止右键移动、`UMobaCharacterMovementComponent` 速度与蓄力位移）。
   - [MobaGameplayAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaGameplayAbility.cpp)：将 `State.CrowdControl.Airborne` 加入 `ActivationBlockedTags`；**不要**将 `State.CrowdControl.Root` 加入通用 `ActivationBlockedTags`（海诺大招期间本身处于「霸体且不可移动」状态）。
   - 新增公共校验函数 `static bool CanApplyCrowdControl(const AActor* Target)`：检查目标是否有效、非建筑（部分控制如晕眩/击飞对建筑无效）且目标 ASC **不持有** `State.CrowdControl.Unstoppable`。所有施加晕眩、减速、击飞、击退、定身之处必须先经过该函数。
2. **动态冷却减免与比例返还（`UMobaAbilitySystemComponent`）**：
   - 文件：[MobaAbilitySystemComponent.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAbilitySystemComponent.h) / `.cpp`
   - 新增两个仅在权威端生效的核心方法：
     - `void ModifyCooldownByTag(FGameplayTag CooldownTag, float DeltaSeconds)`：查找持有 `CooldownTag` 的 ActiveGameplayEffect（通常仅 1 个），将其剩余时间减少/调整（`DeltaSeconds` 为负值表示缩短冷却）；若新剩余时间 `<= 0.0f` 则直接 `RemoveActiveGameplayEffect`，否则通过 GE Spec/ActiveGameplayEffect 修改周期与时长并调用 `MarkActiveGameplayEffectDirty()` + 触发网络同步通知，使客户端 HUD 同步刷新精确冷却。
     - `void RefundCooldownFraction(FGameplayTag CooldownTag, float Fraction)`：读取该冷却 GE 的当前总 Duration，调用 `ModifyCooldownByTag(CooldownTag, -Duration * FMath::Clamp(Fraction, 0.0f, 1.0f))`（专用于六耳 W 取消蓄力返还 20%、E 蓄势被打断返还 30%）。

### 3.4 「视为普攻行为」伤害管线与测试用确定性暴击开关
文件：[MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h) / `.cpp`

1. 新增辅助方法：
   - `bool ApplyBasicAttackDamage(AActor* TargetActor, float RawDamage, bool bCanCrit = true, bool* OutWasCrit = nullptr) const;`
   - `bool ApplyBasicAttackDamageWithCrit(AActor* TargetActor, float RawDamage, bool bForceCrit) const;`（用于六耳强化普攻「前三击视为一次普攻行为」时共享同一次暴击判定！）
   - 实现规则：
     - 从自身 ASC/AttributeSet 读取 `CritChance` 与 `CritDamage`（至少 `1.0f`）；
     - 若触发暴击：`FinalDamage = RawDamage * CritDamage`，并在 GE Spec 的动态标签中附带 `Data.Damage.Crit`；
     - 无论是否暴击，始终附带 `Data.Damage.BasicAttack` 标签，使 `PostGameplayEffectExecute` 统一触发普攻吸血（及未来法球逻辑）。
2. **`#if !UE_BUILD_SHIPPING` 确定性暴击钩子（用于 PIE 零随机波动验收）**：
   - 在 `UMobaAbilitySystemComponent`（或 `AMobaGameMode`）上增加仅非 Shipping 编译存在的控制枚举：`None`（真实按 `CritChance` 概率随机）、`ForceCrit`（必暴击）、`ForceNoCrit`（必不暴击），并可由 `UMobaCheatManager` / 测试脚本设置。默认线上逻辑为 `None`（按 `CritChance` 随机）。

### 3.5 召唤物上限挤出回调（`AMobaSummonCharacter` & `UMobaSummonManagerComponent`）
- 文件：[MobaSummonCharacter.h](../../Source/MobaDemo/Public/Character/MobaSummonCharacter.h) / [MobaSummonCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaSummonCharacter.cpp)
- 在 `AMobaSummonCharacter` 增加虚函数：`virtual void OnEvictedByCap() {}`；
- 在 `UMobaSummonManagerComponent::SpawnTrackedSummon` 清理超出 `Limit` 的最旧召唤物时，于 `Old->Destroy()` **之前**调用 `Old->OnEvictedByCap()`，让米莱狄第 6 个机械仆从顶掉第 1 个时能够精确触发自爆伤害，同时保持自然死亡/场终清理不误爆。

### 3.6 输入与 HUD 被动/状态展示扩展
- **`AMobaPlayerController`**：
  - 支持 `IA_Recall`（`T` 键）触发 `Ability.Utility.Recall`；如正在回城且操作英雄为 `AMobaLiuErCharacter`，发送 `Server_TriggerCloudRecall()`（或直接由技能二次激活逻辑处理）切换至筋斗云高速飞回泉水；
  - 支持六耳 W 蓄力阶段的「按住蓄力 + 松开释放 + 右键移动/取消」闭环：按下 W 进入蓄力；松开 W 触发 `Server_ReleaseLiuErW(CursorPoint)`；蓄力期间点击右键或取消键触发 `Server_CancelLiuErW()` 取消蓄力并返 20% 冷却（RPC 必须定义在具备客户端 Ownership 的 `AMobaPlayerController` 或已 Possess 的 `AMobaLiuErCharacter` 上，服务端严格校验 `Owner`、`Pawn == Hero`、未死亡且持有 `State.Ability.LiuErWCharging`）。
- **`UMobaHUDWidget`**：
  - 通过 `RefreshPassive(Definition, ASC)` 与 `OnHeroPassiveOrFormUpdated(HeroId, StateTag, Stacks)` 向 `WBP_BattleHUD` 输出：
    - 六耳：当前能量（`0 ~ 60`）与范围增幅百分比（`0% ~ +25%`）；
    - 海诺：当前形态（`State.Form.Ranged` / `State.Form.Melee`）及是否存在有效回溯锚点；
    - 米莱狄：当前场上仆从数（`0 ~ 5`）、W 储备层数（`0 ~ 3`）与 Q 分裂待命提示。

---

## 4. 子阶段 7A：Hero 1「心魔六耳」官网全量重构

### 4.1 现状 vs 官网差异对照表
| 能力槽位 | 当前仓库实现（[MobaHeroSkill.h](../../Source/MobaDemo/Public/Hero/MobaHeroSkill.h) / `.cpp`） | 官网原文规范（必须对齐） |
| :--- | :--- | :--- |
| 被动·心魔凶焰 | 仅“技能后强化下次普攻为一次高伤普攻 +150 射程”；无暴击/能量/范围成长/四连击/筋斗云回城 | 天生 **20% 暴击率、150% 暴击效果**；普攻(`+2`)与基础技能攒**心能(上限 60)**，最多提升 **+25%** 普攻和技能范围；技能后下次普攻为**四连击**（前 3 击视为**一次普攻行为**，第 4 击物理伤害+突进）；回城二次点击**筋斗云**快速回泉（可打断） |
| 一技能·前尘断灭 | 旧实现占用“护盾 + 反击触发” | 指定方向劈击造成物理伤害（**视为普攻行为**），**0.5s 晕眩 + 陷地(1s 减速)**，获得 **15 能量**，每命中一个目标回复生命（**非英雄减半**）；**无蓄力阶段** |
| 二技能·冲霄撼岳 | 旧实现占用“位移留分身” | **蓄力浮空**（最多获 **30 能量**）；释放后位移至指定目标处劈击造成 `170(+34/Lv)(+150%AD)` 物理伤害（**视为普攻行为**），**0.5s 晕眩 + 陷地(1s 减速)**，获 **15 能量**；**取消蓄力返还 20% 冷却** |
| 三技能·十方俱焚 | 旧实现占用“跳劈击飞 + 标记” | 化出身外化身，自身**无法选中**对随机敌人**四连击**；随后向移动指令方向**蓄势冲刺**造成物理伤害（**视为普攻行为**），消耗 `30` 能量 **`+25%`伤害 + 击退(无控制)**，消耗 `60` 能量 **`+50%`伤害 + 击退 + `0.5s`击飞**；蓄势可被控制或其他技能打断，**返还 30% 冷却** |

### 4.2 关键重构与实现细则
1. **清理旧版六耳残留**：
   - 从 `AMobaLiuErCharacter` 与 `UMobaGA_LiuEr` 中移除旧版 `Guard` / `CounterEffect` / `CloneClass` / `State_Buff_LiuErShieldReactive` / `State_Buff_LiuErCounter` / `State_Mark_LiuEr` 逻辑（保留 `UMobaHeroSkill` 公共工具函数、`SafeDash`、`AMobaSummonCharacter` 供米莱狄使用）。
2. **心能与范围缩放（`AMobaLiuErCharacter`）**：
   - `GE_LiuEr_DefaultAttributes` 显式配置初始属性：`CritChance = 0.20f`、`CritDamage = 1.50f`、`Energy = 0.0f`、`MaxEnergy = 60.0f`。
   - 新增辅助函数 `float GetEnergyRangeScale() const`：读取当前 `Energy` 属性，返回 `1.0f + 0.25f * FMath::Clamp(Energy / 60.0f, 0.0f, 1.0f)`。
   - 六耳普攻、Q、W 的 `GetCastRangeFor`、`PreviewFor` 与服务端命中检测半径/距离统一乘以 `GetEnergyRangeScale()`。
   - 新增 `AddEnergy(float Delta)` / `ConsumeEnergy(float Amount)`（仅 `HasAuthority()` 修改 `UMobaAttributeSet::Energy`，并自动 Clamp 到 `[0, 60]`）。
3. **被动 · 强化普攻四连击与筋斗云回城**：
   - 释放 Q、W 或 E 成功后，服务端为六耳施加 `State.Buff.LiuErEnhancedAttack`（持续 `5.0s`）。
   - 下次普攻检测到 `State.Buff.LiuErEnhancedAttack` 时消耗该状态，进入 4 段连击序列（服务端定时器推进 4 个打击帧，总耗时约 `0.45s`，受 `Stun`/`Airborne`/`Dead` 打断）：
     - **第 1 ~ 3 击**：在激发第 1 击时统一判定一次 `bComboCrit = RollCrit()`，前 3 击共享本次暴击结果并带 `Data.Damage.BasicAttack`（实现「3 次视为一次普攻行为」），能量在首次命中敌方目标时共发放 **`+2`** 点（避免前 3 击变成 `+6` 点）；
     - **第 4 击**：独立视为普攻行为（单独判定暴击 + 吸血 + 命中再 `+2` 能量），同时沿当前目标/朝向执行一段安全突进（`SafeDash`，NavMesh 投影防穿出边界），造成高额物理伤害。
   - **筋斗云回城（`UMobaGA_Recall`）**：
     - 全英雄通用 `T` 键回城技能（`Ability.Utility.Recall`）：引导 `4.0s`（受移动指令或敌方伤害/硬控打断），引导完成传回己方泉水；
     - 当施法者为 `AMobaLiuErCharacter` 且处于 `State.Ability.Recalling` 期间再次按下 `T` 键时，触发筋斗云阶段（`State.Ability.CloudRecall` + `GameplayCue.LiuEr.CloudRecall`）：六耳以高速（例如 `1200 cm/s`）沿导航网格或直飞回泉水（不可越界、碰撞敌方硬控或受到敌方伤害立即中断结束）。
4. **一技能 · 前尘断灭（`Ability.Skill.Q`）**：
   - 冷却 `7.5f - 0.3f * (Rank - 1)`，蓝耗 `45.0f`，**瞬发劈击（无蓄力）**。
   - 命中扇形/矩形前方区域（距离与半径乘以 `GetEnergyRangeScale()`）：
     - 对每个有效敌方目标调用 `ApplyBasicAttackDamage` 造成物理伤害；
     - 通过 `CanApplyCrowdControl(Target)` 施加 `0.5s` `State.CrowdControl.Stun` 与 `1.0s` `State.Debuff.LiuErSunk`（`-35%` 移速）；
     - 只要命中 `>= 1` 个敌方单位，获得 `+15` 点能量（命中多目标只计一次或按官网“获得15点能量”规则发放 `+15`）；
     - **每命中一个目标回复生命**：英雄目标回复 `HealBase`（如 `60 + 10*(Rank-1) + 0.35*Bonus/AD`），非英雄目标（`Unit.Minion` / `Unit.Neutral` / `Unit.Summon`）严格按 **50% 减半**结算；建筑不触发回复。
5. **二技能 · 冲霄撼岳（`Ability.Skill.W`）**：
   - 冷却 `8.0f - 0.3f * (Rank - 1)`（`8.0 / 7.7 / 7.4 / 7.1 / 6.8 / 6.5`），蓝耗 `45.0f`。
   - **激活即提交蓝耗与冷却**（或进入蓄力时提交，从而取消蓄力可直接对 `Cooldown.Skill.W` 执行 `RefundCooldownFraction(0.20f)`；同时为避免未位移消耗全部冷却造成体验割裂，明确：进入蓄力消耗蓝量并开启冷却，取消蓄力立刻调用 `RefundCooldownFraction(Cooldown.Skill.W, 0.20f)`，严格符合「取消蓄力返还20%冷却」）：
     - **蓄力阶段**（最长 `1.5s`）：挂载 `State.Ability.LiuErWCharging`（阻塞移动指令与普攻）与 `GameplayCue.LiuEr.PoleVault`（表现层抬升骨架网格 Z 偏移，视觉立棍浮空），服务端以固定周期（如每 `0.05s`）递增能量，满蓄力上限 **`+30` 点能量**（受上限 60 约束）。
     - **取消分支**：蓄力期内玩家触发取消（右键/取消 RPC）或被敌方硬控打断 → 结束蓄力状态并执行 `RefundCooldownFraction(Cooldown.Skill.W, 0.20f)`。
     - **释放劈击分支**：松开 W 或蓄力满时间到达 → 沿指定方向（最大距离乘以 `GetEnergyRangeScale()`）通过 `SafeDash` 位移至目标点劈击，对落点范围内敌人造成 **`(170.0f + 34.0f * (Rank - 1)) + 1.50f * AD`** 物理伤害（`ApplyBasicAttackDamage`，视为普攻行为可暴击/吸血），施加 `0.5s` 晕眩 + `1.0s` 陷地减速，并额外获得 **`+15` 点能量**。
6. **三技能 · 十方俱焚（`Ability.Skill.E`）**：
   - 冷却 `45.0f - 4.5f * (Rank - 1)`，蓝耗 `140.0f`。
   - **第一阶段（身外化身无法选中四连击）**：
     - 授予 `State.Combat.Untargetable` 与 `GameplayCue.LiuEr.UltClones`（在表现层播放分身幻影特效）；
     - 连续 `4` 次（间隔约 `0.15s`）在范围（按 `GetEnergyRangeScale()` 放大）内随机挑选可见敌方单位造成物理伤害（若范围内仅有 1 个敌人则 4 击均命中该敌人）。
   - **第二阶段（蓄势冲刺与可打断机制）**：
     - 移除 `State.Combat.Untargetable`，进入 `State.Ability.LiuErUltChanneling`（持续 `0.45s`）；
     - 绑定外部事件与 Tag 监听：若在此 `0.45s` 内受到 `State.CrowdControl.Stun` / `State.CrowdControl.Airborne` 或施放了 Q/W（`Ability.Skill.Q`/`W` 激活中断大招），立即中断大招并调用 `RefundCooldownFraction(Cooldown.Skill.E, 0.30f)`（返还 30% 冷却，不消耗能量也不执行冲刺）。
     - 若 `0.45s` 蓄势未被中断 → 读取当前方向（最近移动指令方向或当前朝向/鼠标方向），执行冲刺 `SafeDash`，判断当前能量：
       - `Energy >= 60.0f`：消耗 **`60.0f` 能量** → 终结一击 `ApplyBasicAttackDamage` 伤害 **× `1.50f` (+50%)**，对命中非建筑敌方单位施加 **击退位移（无晕眩）+ `0.5s` 击飞（`State.CrowdControl.Airborne` + 垂直 `LaunchCharacter`）**；
       - `Energy >= 30.0f && Energy < 60.0f`：消耗 **`30.0f` 能量** → 终结一击伤害 **× `1.25f` (+25%)**，施加 **纯击退位移（严禁附带晕眩、定身或击飞等硬控标签）**；
       - `Energy < 30.0f`：消耗 `0.0f` 能量 → 基础终结一击物理伤害。

---

## 5. 子阶段 7B：Hero 2「海诺」官网精准对齐

### 5.1 现状 vs 官网差异对照表
| 能力槽位 | 当前仓库实现（[MobaHainuo.h](../../Source/MobaDemo/Public/Hero/MobaHainuo.h) / `.cpp`） | 官网原文规范（必须对齐） |
| :--- | :--- | :--- |
| 被动·命运洞察 | 远程投射物 / 近战 360° AoE，仅按普攻物理伤害结算 | 远程：对远处敌人攻击，**额外附带法术伤害**；近战：对自身周围无死角打击，**额外附带法术伤害** |
| 一技能·命刃·追芒 / 旋击 | 印记仅 6s；无减 CD；远程命中才“分裂子矛且 60% 伤害”；近战每次固定回 80/40 且上限 200，无 2s 减速与残血翻倍 | 技能叠印记 **7s**，每命中 1 个印记目标 **-0.2s 冷却（上限 1s）**；远程：丢主神杖并**额外对前方每个印记目标再掷 1 把 100% 神杖**，**同目标后续命中只造成 30% 伤害**；近战：回旋命刃造成法伤 + **2s 减速**，命中印记目标回血（**最多 3 次，血越低越高最高 2 倍**） |
| 二技能·命途行游 | 近战切入加 80 护盾而非 MaxHealth+HP；无「状态一致减半(50%)」规则 | 前方穿行，附近有敌方英雄→切近战，**回复生命并提升等额生命上限**；否则→切远程，**增加 2s 移速**；**位移前后状态一致时，回复/加速效果减半(50%)** |
| 三技能·命运回溯 | 每 5s 记录一次且强制 8s 过期；开大用 `Untargetable` 且仍可移动；`bEnableTurretRecall=false` 未实现修塔 | 锚点记录**上一次处于远程状态的最后位置/状态**；领域持续 `1.5s`，期间**减伤 + 回复生命 + 霸体(`Unstoppable`) + 不可移动(`Root`)**（**不可用 `Untargetable`**）；1.5s 后造成伤害+印记并回溯至记录点；**领域内己方防御塔回溯至 5 秒前状态（含已毁塔复活与重新锁水晶）** |

### 5.2 关键重构与实现细则
1. **被动 · 命运洞察双形态普攻**：
   - 远程普攻命中时：除基础物理伤害外，附加法术系数伤害（`BaseMagic + APScale * AbilityPower`）；
   - 近战普攻（360° 环形扫击）：对范围内可见敌方造成普攻伤害并附加更高法术系数伤害；
   - **普攻不叠加「命运印记」**（原文明确：「海诺技能命中敌人会对其叠加印记」）。
2. **一技能 · 命刃·追芒 / 旋击（`Ability.Skill.Q`）**：
   - 冷却 `5.0f - 0.2f * (Rank - 1)`，蓝耗 `30.0f + 5.0f * (Rank - 1)`。
   - **共享印记与减 CD 规则**：
     - 每次 Q / E 命中敌人，施加或刷新 `State.Mark.Hainuo`（**Duration = `7.0f`**）。
     - 若受击者命中前已持有 `State.Mark.Hainuo`，计入本轮 `MarkedTargetsHit`，命中阶段对 `Cooldown.Skill.Q` 调用 `ModifyCooldownByTag(Cooldown.Skill.Q, -FMath::Min(MarkedTargetsHit * 0.2f, 1.0f))`。
   - **远程形态（命刃·追芒）**：
     - 创建一次施法共享的命中计数上下文 `TSharedPtr<TMap<TWeakObjectPtr<AActor>, int32>> CastHitCounts = MakeShared<...>()`；
     - 发射 1 根穿透/直线飞行的主神杖（沿 `AimDirection`）；同时检索海诺前方扇形/半圆射程内所有**可见且带有 `State.Mark.Hainuo` 的敌方单位**，向每个印记目标各额外发射 1 根满倍率（`100%`）子神杖，所有神杖共享 `CastHitCounts`：
       - 当任意一根神杖命中目标 `X` 时，查询 `int32& Count = (*CastHitCounts).FindOrAdd(X)`：若 `Count == 0` 造成 `100%` 技能伤害；若 `Count >= 1`（同目标在本次 Q 中后续再次被命中）严格造成 **`30%`** 伤害，然后 `Count++`。
   - **近战形态（命刃·旋击）**：
     - 围绕自身展开回旋命刃范围打击（可扩展为短时环形扫击），造成法术伤害 + 通过 `CanApplyCrowdControl` 施加 **`2.0s` 减速 `State.Debuff.HainuoSlow`（`-30%` 移速）**；
     - 遍历命中目标，筛选命中前已有 `State.Mark.Hainuo` 的敌方目标（最多计数 **3 次**）：按当前损失生命比例计算倍率 `HealMult = 1.0f + FMath::Clamp(1.0f - GetHealth() / FMath::Max(1.0f, GetMaxHealth()), 0.0f, 1.0f)`（满血 `1.0x`，残血接近 0 时最高 `2.0x`），汇总后回复生命，并刷新所有命中目标 `7.0s` 印记。
3. **二技能 · 命途行游（`Ability.Skill.W`）**：
   - 冷却 `6.0f - 0.2f * (Rank - 1)`，蓝耗 `40.0f + 5.0f * (Rank - 1)`。
   - 位移前记录 `const bool bWasMelee = ASC->HasMatchingGameplayTag(State_Form_Melee);`。
   - 执行 `SafeDash(*Hero, 450.0f)` 后检测目标落点附近 `550.0f` 内是否存在可见敌方英雄（`AMobaHeroCharacter` 且 `UMobaVisionSubsystem::CanSee`）：存在则 `bTargetMelee = true`，否则 `bTargetMelee = false`。
   - 计算折减系数：`const float Scale = (bWasMelee == bTargetMelee) ? 0.5f : 1.0f;`。
   - **进入近战 branch (`bTargetMelee == true`)**：
     - 切换至 `State.Form.Melee`；**彻底移除旧版 80 护盾代码**（`ShieldTimer` / `Absorbed`）；
     - 施加近战形态 GE 或直接通过持续/形态 GE 为海诺提升 **`MaxHealth += BonusMaxHP * Scale`**，并**回复等额生命 `HealAmount = BonusMaxHP * Scale`**（脱离近战或切回远程时同步扣除临时附加的 `MaxHealth` 并按安全规则 Clamp `Health >= 1` 或等比例维持）。
   - **进入远程 branch (`bTargetMelee == false`)**：
     - 切换至 `State.Form.Ranged`；
     - 施加 `2.0s` 移速增益 GE（基础移速加成如 `+40%`，当本来就是远程时按 `Scale = 0.5f` 仅生效 `+20%`）。
4. **三技能 · 命运回溯与己方防御塔 5 秒回溯（`Ability.Skill.E`）**：
   - 冷却 `80.0f - 5.0f * (Rank - 1)`，蓝耗 `80.0f + 10.0f * (Rank - 1)`。
   - **锚点记录规则重构**：
     - `AMobaHainuo` 在**处于远程形态且存活可用**时，周期性（或每次在远程释放移动/技能并最终离开远程前）将 `Anchor` 刷新在当前海诺位置（取消此前僵硬的 `Anchor->SetLifeSpan(8.0f)` 在近战战斗期间自动销毁的问题，改为：**只要切入近战前存在远程记录，该锚点就持久保留直至回溯消耗、切换回远程重新开始记录或海诺死亡**）。
     - 保留 `AMobaHainuoAnchor::IsNetRelevantFor` 的真实阵营视野过滤。
   - **1.5s 命运领域引导状态**：
     - 激活 E 时在当前位置生成命运领域表现（`GameplayCue.Hainuo.Domain`）；
     - 服务端给海诺施加 1.5s 领域 Buff GE：
       - **减伤**：赋予 `DamageReduction`（如 `+0.45f`）；
       - **回复生命**：立即/持续回复生命；
       - **霸体**：授予 `State.CrowdControl.Unstoppable`；
       - **不可移动**：授予 `State.CrowdControl.Root`（禁止移动，仍可被攻击——**彻底移除旧版 `State.Combat.Untargetable`**！）。
   - **1.5s 延迟结算（时间点 `T + 1.5s`）**：
     1. 对领域半径（如 `420.0f`）内所有敌方单位造成法术伤害并施加 **`7.0s` `State.Mark.Hainuo`**；
     2. 将海诺瞬移回溯至 `Anchor->RecordedLocation`（NavMesh 投影兜底），恢复为 `State.Form.Ranged`，清理消耗本次 `Anchor`；
     3. **己方防御塔 5 秒回溯（`AMobaTurretActor` + `AMobaStructureBase`）**：
        - 在 [MobaTurretActor.h](../../Source/MobaDemo/Public/Structure/MobaTurretActor.h) 中建立纯服务端循环历史缓冲 `TArray<FMobaTurretSnapshot>`（每 `0.5s` 采样一次 `{ double Timestamp; float Health; bool bDestroyed; }`，保留最近 `7.0s` 记录）；
        - 领域结算时检查所有在领域半径内且与海诺同阵营的 `AMobaTurretActor`（严格只针对 `Unit.Structure.Tower`，**禁止对 `AMobaNexusActor` 生效**）：
          - 查找 `Now - 5.0f` 附近的快照（或最接近的 `<= Now - 5.0f` 记录）；
          - 若 5 秒前快照处于存活状态且（当前血量更低 或 当前已摧毁）：
            - 若防御塔当前仍在场存活：直接恢复 `Health = Snapshot.Health`；
            - **若防御塔在 5 秒内刚被摧毁**：调用 `AMobaTurretActor::RewindFromHistory(const FMobaTurretSnapshot&)` 复活防御塔（`bDestroyed = false`，移除 `State.Dead`，恢复碰撞、网格与血条可见性，重新启动 `ScanTimer`，播放 `GameplayCue.Hainuo.TurretRewind`），并遍历同阵营所有 `AMobaStructureBase` 调用 `RefreshProtectionState()`，**让己方水晶重新恢复 `State.Structure.Protected` 保护锁**！
        - **关键双端表现重构**：改造 `AMobaStructureBase::OnRep_Destroyed()` 使其具备**双向幂等切换**能力（`bDestroyed == true` 时关闭碰撞并隐藏；`bDestroyed == false` 时恢复 `BlockAllDynamic` 碰撞、可见性与血条显示），保证客户端同步复活与护盾状态零偏差。

---

## 6. 子阶段 7C：Hero 3「米莱狄」官网精准对齐

### 6.1 现状 vs 官网差异对照表
| 能力槽位 | 当前仓库实现（[MobaMilady.h](../../Source/MobaDemo/Public/Hero/MobaMilady.h) / `Drone.cpp` / `Mech.cpp`） | 官网原文规范（必须对齐） |
| :--- | :--- | :--- |
| 被动·机械仆从 | 仆从属性写死 `240+0.35*AP` / `35+0.25*AP`、未注移速加成；自然到期与被敌方击杀均未实现自爆逻辑 | 击杀敌方召唤 **8s** 仆从（上限 **5 个**）；攻击 `120+17.1*Lv+25%AP`、生命 `500+107.1*Lv+110%AP`、移速 `450+10%AP`；**仅在生存期自然结束或超出 5 个上限被顶掉时自爆**（`200+30%AP` 法伤），**被敌方击杀不自爆** |
| 一技能·空中力量 | 缺少「连击 2 次后第 3 次发导弹」；子机直接单机 1.5s 减速且第二架伤害莫名打折 `50%` | 扫射 `70/80/90/100/110/120(+7%AP)`；**连续攻击 2 次后下次发射导弹 `140(+14%AP)`**；分裂为 2 个小飞行器 `80/92/104/116/128/140(+6%AP)`；**仅当敌人同时受到 2 个分裂飞行器攻击时减速 `50%` 持续 `1.5s`** |
| 二技能·强制入侵 | 落地后立即激活直接打人；充能写死 5s；未对齐官方数值 | **CD 3s / 蓝耗 25**，落地造成 `100/120/140/160/180/200(+20%AP)` 法伤并召 2 个仆从，**1 秒后才激活攻击**（`8s` 寿命）；储备周期 `16/15.2/14.4/13.6/12.8/12s`（上限 **3 个**） |
| 三技能·浩劫磁场 | 瞬发无飞行信号装置；缺少 0.5s×6 跳 `30%` 减速；爆伤混入 `BaseBurst` 且只统计“米莱狄和仆从”而非“标记期间总伤害” | 向目标发射**信号装置投射物**；命中标记 **3s** + **晕眩 0.75s**（建筑无效）；每 `0.5s` 造成 `80/120/160(+4%AP)` 法伤并**减速 30%**；大招开启时范围友方仆从 **+100% 攻速和 +100% 移速**并立即冲锋集火；3s 结束爆炸造成**期间对其造成总伤害的 `25%/37%/50%`** 法伤；期间死亡立即招 **3 个**仆从 |

### 6.2 关键重构与实现细则
1. **被动 · 机械仆从属性与精准自爆条件（`MobaMiladyMech.cpp` & `MobaSummonCharacter`）**：
   - 在 `AMobaMiladyMechCharacter` 读取召唤者 `HeroLevel` 与 `AbilityPower`，注入 `UMobaMechStats`（新增 `Data.Mech.MoveSpeed` 覆盖 `MoveSpeed`）：
     - Attack：`120.0f + 17.1f * HeroLevel + 0.25f * AP`
     - Health / MaxHealth：`500.0f + 107.1f * HeroLevel + 1.10f * AP`
     - MoveSpeed：`450.0f + 0.10f * AP`
   - 保持上限 `5`、最大寿命 `8.0f`（通过 `UMobaSummonManagerComponent::SpawnTrackedSummon` 管理）。
   - **严格区分自爆条件**（新增成员 `bool bKilledByEnemy = false`、`bool bMatchEndingCleanup = false`、`bool bExploded = false`）：
     - 若被敌方攻击致死（`HandleDeath`）：标记 `bKilledByEnemy = true`，**禁止自爆**；
     - 若处于局终清理或 Hero 切换/控制器清理（`bMatchEndingCleanup = true`）：**禁止自爆**；
     - 仅在 **自然寿命 `8.0s` 到期**（可在 `LifeSpan` 到期前 `0.05s` 设置内部过期自爆 Timer，或在 `Destroyed` / `OnEvictedByCap()` 且 `!bKilledByEnemy && !bMatchEndingCleanup` 时）调用 `TriggerMechSelfDestruct()`：对周围半径 `240.0f` 敌方造成 `200.0f + 0.30f * AP` 法术伤害（通过 `SummonerActor` 的 Damage GE 走标准 `IncomingDamage` 结算）并触发 `GameplayCue.Milady.MechExplode`。
   - 击杀召唤规则：当米莱狄或她自己的机械仆从直接击杀敌方非己方召唤物目标（英雄、小兵、野怪）时，在尸体附近召唤 1 个机械仆从（注意避免击杀敌方机械仆从无限连锁，显式排除 `Unit.Summon`）。
2. **一技能 · 空中力量（`MobaMiladyDrone.cpp`）**：
   - 冷却 `8.0f - 0.4f * (Rank - 1)`，蓝耗 `60.0f`。
   - **主飞行器与第 3 击导弹**：
     - 飞行器沿直线飞行并定期扫射周围敌人，造成 `70.0f + 10.0f * (Rank - 1) + 0.07f * AP` 法术伤害，同时累加攻击计数 `StrafeHitCount`；
     - 每当连续完成 **`2` 次扫射攻击**（`StrafeHitCount % 3 == 2` 时或第 3 次进攻脉冲），向当前最优先范围内可见敌方发射一枚追踪导弹（`AMobaProjectileBase` / `BP_MiladyMissile`），命中造成 **`140.0f + 0.14f * AP`** 法术伤害。
   - **二次释放分裂与双飞同时命中减速**：
     - 飞行过程中米莱狄再次按下 Q 调用 `Server_SplitDrone`：主飞行器销毁并在剩余射程上沿 `±18°` 扇面分裂出 **2 个子飞行器**（共享同一 `TSharedPtr<TMap<TWeakObjectPtr<AActor>, uint8>> SplitHitMask` 位掩码：`ChildIndex = 0` 记 bit `0x1`，`ChildIndex = 1` 记 bit `0x2`）。
     - 每次子飞行器脉冲造成 `80.0f + 12.0f * (Rank - 1) + 0.06f * AP` 法术伤害（移除旧代码中误加的 `0.5x` 减半）。
     - 当目标 `Enemy` 的掩码满足 `(Mask & 0x3) == 0x3`（即**确实同时受到 2 个分裂飞行器攻击**）时，为其施加 **`1.5s` `50%` 减速**（`State.Debuff.MiladySlow` 经 `CanApplyCrowdControl` 校验）；仅被其中一个子飞行器擦到**绝对不能触发减速**！
3. **二技能 · 强制入侵（`MobaMilady.cpp` & `MobaAbilityCharges.cpp`）**：
   - 技能本身冷却 `3.0f`，蓝耗 `25.0f`。
   - `UMobaAbilityCharges` 最大层数 `3`，恢复周期随米莱狄当前 Q/W 阶位动态计算：`Period = 16.0f - 0.8f * (Rank - 1)`（即 `16 / 15.2 / 14.4 / 13.6 / 12.8 / 12` 秒；同时为 `#if !UE_BUILD_SHIPPING` 提供可由测试设置的恢复时间缩放开关以加速 PIE 自动化验收）。
   - 施放时校验并投影光标落点，落地触发 `GameplayCue.Milady.Drop`，对落点半径内敌人造成 `100.0f + 20.0f * (Rank - 1) + 0.20f * AP` 法术伤害，生成 `2` 个机械仆从。
   - **落地 1.0 秒后激活**：生成后立即为该 2 个仆从施加 `1.0s` `State.Summon.Activating`（期间 `AMobaSummonAIController` 停驻原地不寻路、不索敌、不攻击），1 秒结束后自动激活追踪攻击；总生存上限保持 `8.0s`。
4. **三技能 · 浩劫磁场（`MobaMilady.cpp` & `MobaMiladyMech.cpp`）**：
   - 冷却 `35.0f - 5.0f * (Rank - 1)`（`35 / 30 / 25` 秒），蓝耗 `100.0f`。
   - **信号装置投射物**：释放 E 时发射追踪型信号装置投射物（支持锁定敌方英雄或敌方防御塔/水晶）；命中后触发以下闭环：
     1. 施加 `3.0s` `State.Mark.MiladyUlt` + `GameplayCue.Milady.UltMark`；若目标非建筑，通过 `CanApplyCrowdControl` 施加 **`0.75s` 晕眩**；建筑仅挂标记与后续磁场干扰，**不施加晕眩**；
     2. 启动 `0.5s` 间隔周期伤害定时器（共 `6` 跳）：每 `0.5s` 造成 `80.0f + 40.0f * (UltRank - 1) + 0.04f * AP` 法术伤害，并在 `3.0s` 内对非建筑目标施加 **`30%` 减速**；
     3. **机械仆从狂暴与立即冲锋**：标记成功时，收集周围范围内所有存活的己方机械仆从，施加持续 `3.0s` 的强化效果（`AttackInterval * 0.5f` 即 **+100% 攻速**，并叠加 **+100% 移速**），并立刻调用 `AI->FocusNow()` 优先锁定并冲向该被标记目标（AI 索敌优先级：若范围内有 `State.Mark.MiladyUlt` 目标则最高优先攻击，包含被大招锁定的防御塔！）；
     4. **期间总伤害记录与延迟爆破**：监听 `AMobaGameMode::OnUnitDamaged` 累计目标在 3 秒内受到的**全部真实损血总额** `AccumulatedTotalDamage`（对齐官方「对其造成总伤害的 25/37/50%」，**不再使用旧版无关的 `BaseBurst`，也不限制只算米莱狄自己的伤害**）；3 秒期满时引爆造成 `AccumulatedTotalDamage * Ratio`（`UltRank 1/2/3` 分别对应 `0.25f / 0.37f / 0.50f`）法术伤害并播放 `GameplayCue.Milady.UltDetonate`；
     5. **斩杀奖励**：目标在 `3.0s` 标记期间或被大招引爆直接击杀，立即在目标位置额外召唤 **3 个**机械仆从。

---

## 7. 子阶段 7D：资产清单、4 道验收门禁、台账更新与 Git 收尾

### 7.1 编辑器资产创建与更新清单（通过 Editor Python 自动装配）
- **DataAssets & Hero Definitions**：
  - 更新 `/Game/Blueprints/Heroes/DA_Hero_LiuEr`、`DA_Hero_Hainuo`、`DA_Hero_Milady` 中的 `AbilityDisplayMap`（名称与描述严格同步上述官网技能文本）与 `StartupAbilities`（补充通用的 `GA_Recall`）。
  - 更新 `GE_LiuEr_DefaultAttributes`（`CritChance=0.20`、`CritDamage=1.50`、`Energy=0`、`MaxEnergy=60`）。
- **GameplayAbilities & GameplayEffects (`/Game/Blueprints/AbilitySystem/...`)**：
  - 通用：`GA_Recall`（`T` 键回城）。
  - 六耳：更新 `GA_LiuEr_Attack`、`GA_LiuEr_Q`、`GA_LiuEr_W`、`GA_LiuEr_E` 及 `GE_LiuEr_Stun`（0.5s）、`GE_LiuEr_Sunk`（1.0s 减速）、`GE_LiuEr_EnhancedAttack`、`GE_LiuEr_WCharging`、`GE_LiuEr_UltUntargetable`、`GE_LiuEr_Knockup`（0.5s 击飞）；清理废弃 `GE_LiuEr_Guard`、`GE_LiuEr_Counter` 与 `BP_Summon_LiuErClone` 引用。
  - 海诺：更新 `GA_Hainuo_Attack`、`GA_Hainuo_Q`、`GA_Hainuo_W`、`GA_Hainuo_E`，更新 `GE_Hainuo_Mark`（7.0s）、`GE_Hainuo_MeleeSlow`（2.0s 30% 减速）、`GE_Hainuo_WMeleeMaxHP`（近战加血上限与回血）、`GE_Hainuo_WRangedHaste`（2.0s 移速）、`GE_Hainuo_Domain`（1.5s 减伤+霸体+定身，无 Untargetable）。
  - 米莱狄：更新 `GA_Milady_Q`、`GA_Milady_W`、`GA_Milady_E`，新增/完善导弹投射物 `BP_MiladyMissile`、信号装置投射物 `BP_MiladySignalDevice`、`GE_Milady_Slow50`（1.5s 50%）、`GE_Milady_UltSlow30`（3.0s 30%）、`GE_Milady_UltStun`（0.75s）、`GE_Milady_MechFrenzy`（3.0s +100% AS/+100% MS）、`GE_Summon_Activating`（1.0s）。
- **GameplayCues**：
  - 新增/注册：`GCN_LiuEr_PoleVault`、`GCN_LiuEr_UltClones`、`GCN_LiuEr_CloudRecall`、`GCN_Hainuo_Domain`、`GCN_Hainuo_TurretRewind`、`GCN_Milady_MechExplode`。
- **Input & UI**：
  - 新增 `/Game/Blueprints/Player/IA_Recall`（绑定 `T` 键至 `IMC_MobaDefault` 与 `DA_MobaInputConfig`，保留 `B` 键为 `IA_Shop`）；
  - 更新 `WBP_BattleHUD` 的被动状态文本与槽位更新钩子（显示六耳心能 0~60、海诺形态与锚点、米莱狄仆从数与 W 充能层数）。

### 7.2 4 道硬性验收门禁（全部通过方可收尾）
1. **门禁 1：UE 5.9 Win64 Development Editor 编译**
   - 要求：`0 Error`，零 UE 5.9 弃用 API 警告（归档至 `Saved/Phase7_Verification/EditorBuild.log`）。
2. **门禁 2：静态代码审计**
   - 要求：运行 `Scripts/AuditPhase.py`（检查 `TObjectPtr`、网络同步、`ConstructorHelpers`、`SNew`、红线违规等），`0 violations`（归档至 `Saved/Phase7_Verification/Audit.txt`）。
3. **门禁 3：编辑器资产装配与保存校验**
   - 要求：零缺失引用、`BP_MobaGameState.HeroCatalog` 含齐三英雄、既有的 `L_Mojia1v1` 美术润色成果完全保留（归档至 `Saved/Phase7_Verification/AssetAssembly.log`）。
4. **门禁 4：2P Dedicated Server PIE 自动化双端验收（`Saved/Phase7_Verification/FinalChecks.txt`）**
   必须覆盖以下全量断言（均需在双客户端 DS PIE 实测通过）：
   - **心魔六耳专项（≥12 项）**：
     1. 初始 `CritChance == 0.20f`、`CritDamage == 1.50f`、`Energy == 0`、`MaxEnergy == 60`；
     2. 普攻命中每次 `+2` 能量，上限截断 `60`；满 `60` 能量时普攻与技能范围精确提升 `+25%`；
     3. 开启确定性暴击钩子验证普攻与「视为普攻行为」技能精确触发 `1.5x` 暴击与吸血；
     4. 技能后强化普攻四连击：前 3 击共享 1 次普攻行为判定（总计 `+2` 能量且共享暴击），第 4 击独立物理伤害+突进（NavMesh 防出界）并再 `+2` 能量；
     5. Q 前尘断灭无蓄力瞬发、`0.5s` 晕眩、`1.0s` 陷地减速、`+15` 能量、命中英雄与小兵回复（验证小兵回复严格为英雄的 `50%`）；
     6. W 冲霄撼岳蓄力期间最高涨至 `+30` 能量；取消蓄力不位移并精确返还 `20%` 冷却；释放位移劈击造成 `(+150%AD)` 物理伤害 + `0.5s` 晕眩 + 陷地减速 + `+15` 能量；
     7. E 十方俱焚阶段 1 获得 `Untargetable` 并完成 4 连击；阶段 2 蓄势期间被晕眩或释放其他技能打断，精确返还 `30%` 冷却；
     8. E 满打完冲刺按能量档位：`30` 能量触发 `+25%` 伤害 + 击退且**无晕眩/无硬控**；`60` 能量触发 `+50%` 伤害 + 击退 + `0.5s` 击飞（`Airborne`）；
     9. `T` 键回城读条与二次点击触发 `State.Ability.CloudRecall` 筋斗云加速回泉水，且受敌方伤害被打断。
   - **海诺专项（≥12 项）**：
     10. 远程与近战普攻均附加法术伤害，且近战为 360° 范围打击；普攻不挂印记；
     11. Q/E 命中挂 `7.0s` `State.Mark.Hainuo`；每命中 1 个已标记目标减少 Q `0.2s` 冷却（上限 `1.0s`）；
     12. 远程 Q 对前方每个已标记目标额外发射 1 把 `100%` 神杖，且同一目标本轮后续命中严格只造成 `30%` 伤害；
     13. 近战 Q 附加 `2.0s` 减速，命中已标记目标回复生命（最多计算 3 次，且低血量下测试验证回复量相对满血最高接近 `2.0x`）；
     14. W 位移切入附近有敌方英雄→进近战并**提升生命上限与回复等额血量（不再给护盾）**；无敌方英雄→进远程并获 `2.0s` 移速加成；同形态再次释放 W 时回复/移速效果严格减半（`50%`）；
     15. E 锚点始终记录并保留上一次远程形态位置；开大期间获得减伤 + 回血 + `Unstoppable`（阻挡敌方晕眩）+ `Root`（阻塞移动），且**未挂 `Untargetable` 仍可被普攻命中**；
     16. `1.5s` 后领域造成法术伤害 + 挂 `7s` 印记，海诺安全回溯至远程锚点；
     17. **己方防御塔 5 秒回溯专项（双场景均通过）**：(a) 残血防御塔恢复至 5 秒前高血量；(b) **5 秒内刚被摧毁的己方防御塔成功复活恢复碰撞/索敌，且己方水晶重新获得 `State.Structure.Protected`**；(c) 己方水晶本身免疫回溯。
   - **米莱狄专项（≥12 项）**：
     18. 击杀敌方小兵/野怪/英雄生成 1 个 `8s` 机械仆从（上限 `5`）；攻/血/移速按 `HeroLevel` 与 `AP` 动态计算验证；
     19. 机械仆从 8 秒自然到期触发 `200+30%AP` 自爆；召唤第 6 个顶掉第 1 个时第 1 个立刻触发自爆；**被敌方击杀的仆从不触发自爆**；
     20. Q 主飞行器连续 2 次扫射后，第 3 次向目标发射追踪导弹 `BP_MiladyMissile` 造成 `140+14%AP` 法伤；
     21. Q 分裂后：单架子飞行器命中目标造成 `80(+12/Lv)+6%AP` 伤害且**不触发减速**；**两架子飞行器同时命中同一目标**触发 `1.5s` `50%` 减速；
     22. W `3s` 冷却、`3` 层储备、`25` 蓝耗；落点范围伤 + 召 2 个仆从，且新仆从前 `1.0s` 处于 `State.Summon.Activating` 不攻击，1 秒后才开始自动索敌；
     23. E 发射信号装置投射物命中后：`3.0s` 标记、非建筑 `0.75s` 晕眩（防御塔免疫晕眩）、`0.5s×6` 持续法伤 + `30%` 减速；
     24. E 开启期间范围友方仆从获得 `+100%` 攻速与 `+100%` 移速加成并立刻集火标记目标；
     25. E 3 秒结束爆破精准结算期间目标所受**总伤害**的 `25%/37%/50%`；期间击杀目标额外立即召唤 `3` 个仆从。
   - **全量回归**：
     26. Phase 3B `B` 键商店买卖与双对称野怪正常；Phase 4 草丛隐身、`IsNetRelevantFor` 断通道与迷雾纹理正常；Phase 6 小地图与 `ServerTravel` 再来一局重选英雄对局无崩溃无泄漏。

### 7.3 进度台账更新与本地 Git 检查点
- 在 **4 道门禁 100% 通过后**，更新 [Progress_Ledger.md](../Progress_Ledger.md)，追加 **Phase 7（7.0 ~ 7D）** 真实代码路径、契约变更与 `Saved/Phase7_Verification/` 验收数据；
- 按里程碑创建清晰的本地 Git Commit（例如 `feat(phase7.0): ...`、`feat(phase7a): ...`、`feat(phase7b): ...`、`feat(phase7c): ...`、`docs(phase7): update ledger and verification logs`）；
- **严禁 `git push`**。
