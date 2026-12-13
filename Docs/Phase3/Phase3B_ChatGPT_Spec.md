# MobaDemo Phase 3B — ChatGPT 全量开发任务书（属性扩展、经济升级、6 格商店、血包与中立野怪）

> **用途**：交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 3B** 全量实现与验收。
> **前置必读**：[AGENTS.md](../../AGENTS.md)、[总路线图](../Master_Roadmap_Phase3B_to_6.md)、[Progress_Ledger.md](../Progress_Ledger.md)、[Phase3A_ChatGPT_Spec.md](./Phase3A_ChatGPT_Spec.md)。
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. Phase 3B 目标与跨阶段定位

本阶段在不推翻 Phase 3A 底座的前提下，补全 MOBA 的**成长、回复与野区争夺闭环**，同时为 Phase 5 三位新英雄提前打好属性基础：
1. **属性集与回复补齐**：新增 `Shield`（护盾优先抵消伤害）与 `AbilityPower`（法强），并实现泉水回血区与塔后回血包（对齐关卡现有 `Trigger_HealPack_*`）。
2. **补刀经济、等级经验与 6 格商店**：订阅 Phase 3A 的 `AMobaGameMode::OnCombatReward`，实现击杀/自然跳钱、等级成长与 `Server_PurchaseItem` / `Server_SellItem` RPC 商店闭环。
3. **中立野怪系统（中路两侧翼对称野区）**：新增 `Team.Neutral` 阵营、中立野怪脱战归位回血 AI，使用 `MonsterForSurvivalGame` 资产在中路 33m 广场草丛外侧建立 2 个对称野怪营地并掉落限时增益 Buff。

---

## 2. 硬性红线与容错约束

1. **严守 `AGENTS.md` 与解耦原则**：
   - 所有经济修改（加减金币、经验升级、买卖装备扣款与应用装备 GE）、血包拾取、野怪 AI 与脱战回血、Buff 施加**必须严格在 `HasAuthority()` 下执行**；
   - 严禁在 `Tick` 中调用 `Reliable` RPC；商店买卖 RPC（`Server_PurchaseItem` / `Server_SellItem`）属于低频离散 UI 交互，必须定义在具备客户端 Ownership 的 `AMobaPlayerController` 上并做完整服务端校验；
   - `Shield` 抵消伤害与 `IncomingDamage` 清零必须统一收敛在 `UMobaAttributeSet::PostGameplayEffectExecute`（`PreAttributeChange` 仅做 Clamp）；
   - 严禁在 C++ 使用 `ConstructorHelpers` 或 `SNew(...)`，所有图标、GE、粒子与商店面板排版均由蓝图/DataAsset/UMG 承担。
2. **可拓展性与容错要求**：
   - 护盾吸收后暴露可扩展钩子（如 `NotifyShieldAbsorbedDamage` 或多播委托，供 Phase 5A「心魔六耳」Q 护盾触发反击效果复用）；
   - 外部 `MonsterForSurvivalGame` 资产在挂载前先验证网格与骨骼动画序列加载无报错；若某段动画在 UE 5.9 存在异常，安全替换同包已验证序列或启用简明基础状态机并在 `Progress_Ledger.md` 记明。

---

## 3. 模块 1：属性扩展、护盾抵消与地图回血机制

### 3.1 `UMobaAttributeSet` 与 `UMobaGameplayAbility` 升级
1. **新增网络同步属性**（[MobaAttributeSet.h](../../Source/MobaDemo/Public/AbilitySystem/MobaAttributeSet.h) / [.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp)）：
   - `UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_Shield, Category = "Attributes|Vital") FGameplayAttributeData Shield;`
   - `UPROPERTY(BlueprintReadOnly, ReplicatedUsing = OnRep_AbilityPower, Category = "Attributes|Combat") FGameplayAttributeData AbilityPower;`
   - 在 `GetLifetimeReplicatedProps` 按 `DOREPLIFETIME_CONDITION_NOTIFY(..., COND_None, REPNOTIFY_Always)` 注册，并补齐 `OnRep_Shield` / `OnRep_AbilityPower`（`GAMEPLAYATTRIBUTE_REPNOTIFY`）。
   - `PreAttributeChange`：确保 `Shield >= 0.0f`、`AbilityPower >= 0.0f`。
2. **`PostGameplayEffectExecute` 护盾优先抵消链路**：
   - 折算护甲得出 `MitigatedDamage`（或 `RawMitigatedDamage`）后：
     1. 读取当前 `const float CurrentShield = GetShield();`
     2. 计算护盾吸收量 `const float AbsorbedByShield = FMath::Min(CurrentShield, MitigatedDamage);`
     3. 若 `AbsorbedByShield > 0.0f`，扣减 `SetShield(FMath::Max(CurrentShield - AbsorbedByShield, 0.0f));` 并触发一次护盾吸收事件通知（例如通过 `AMobaGameMode` 的轻量通知或 ASC/AttributeSet 委托，传递 `Victim`、`Attacker`、`AbsorbedByShield`）；
     4. 剩余溢出伤害 `const float HealthDamage = MitigatedDamage - AbsorbedByShield;`：仅当 `HealthDamage > 0.0f` 时扣除 `Health` 并触发实际扣血数值飘字（若伤害被护盾全额吸收，不扣血、视设计可触发 0 伤害或护盾吸收 Cue，且不触发 `HandleUnitDeath`）。
   - `Shield` 本身被 GE 直接修改时在 `PostGameplayEffectExecute` Clamp `>= 0.0f`。
3. **技能法强缩放接入**：
   - 在 [MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h) 新增 `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Ability|Damage") float AbilityPowerScale = 0.0f;`；
   - 更新 `CalculateSkillDamage()`：`BaseDamage + AttackDamage * AttackDamageScale + AbilityPower * AbilityPowerScale`。
4. **头顶血条护盾可视化兼容**：
   - `UMobaHealthBarWidget` 可选增加 `ShieldProgressBar`（`BindWidgetOptional`）或 `OnShieldChanged(float CurrentShield, float MaxHealth)` 事件，令双端头顶能看见白色/青色护盾条。

### 3.2 泉水回复区与塔后回血包
1. **泉水回复区（`AMobaFountainRegenVolume : public AActor`）**：
   - 挂载 `UBoxComponent`（只检测 `ECC_Pawn` 重叠）与 `TeamTag`（`Team.Blue` / `Team.Red`）；
   - 仅在 `HasAuthority()` 运行：以周期定时器（如 `0.5s`）对泉水范围内**同阵营且存活（`!IsUnitDead()`）**的英雄应用可配置周期回血回蓝 GE（例如每秒恢复 `15% MaxHealth` 与 `15% MaxMana`）。
2. **塔后回血包（`AMobaHealPackActor : public AActor`）**：
   - 对齐 `L_Mojia1v1` 既有标记 `Trigger_HealPack_Blue` / `Trigger_HealPack_Red` 位置摆放；
   - 同步属性：`UPROPERTY(ReplicatedUsing = OnRep_Availability) bool bIsAvailable = true;`（服务端修改后显式调用 `OnRep_Availability()`）；
   - 仅 `HasAuthority()` 检测英雄重叠（或玩家靠近拾取）：当 `bIsAvailable && IsValid(Hero) && !Hero->IsDead()` 且英雄当前未满血或未满蓝时，对其应用 `HealEffectClass`（例如瞬回 `200 HP + 100 Mana`），将 `bIsAvailable = false` 触发 `OnRep_Availability()` 隐藏光效，同时启动服务端重生定时器（如 `45.0s` 后恢复 `bIsAvailable = true`）。
   - 表现全由蓝图响应 `OnAvailabilityChanged(bool bAvailable)` 与拾取 `GameplayCue` 控制。

---

## 4. 模块 2：补刀经济、经验升级与 6 格装备商店

### 4.1 经济与等级成长数据（`AMobaPlayerState` + `UMobaHeroLevelConfig`）
1. **新增属性与同步**（推荐将核心逻辑封装为 `UMobaInventoryComponent` 或直接清晰组织在 `AMobaPlayerState` 上，两者皆可，需记录入 `Progress_Ledger.md`）：
   - `Gold`（`int32`，初始 `500`）、`Level`（`int32`，初始 `1`，上限 `15`）、`Experience`（`int32`，初始 `0`）、`NextLevelExp`（或由成长配置表计算）；
   - `EquippedItems`（固定上限 **6 格**，建议 `TArray<FMobaEquippedItemEntry>` 或 `TArray<FName>`，`ReplicatedUsing = OnRep_Inventory`）；
   - 所有同步字段修改后**服务端必须显式调用对应 `OnRep_*`**，触发 `OnEconomyChanged` / `OnInventoryChanged` 多播委托供 `UMobaHUDWidget` 刷新。
2. **自然跳钱与奖励结算**：
   - 在 `AMobaGameMode`（`InProgress` 期间）启动自然跳钱定时器（如每秒 `+3` 金币给所有未结束对局的 `AMobaPlayerState`）；
   - 订阅或实现 `AMobaGameMode::HandleCombatReward(AActor& Victim, AActor* Killer, FGameplayTag UnitType)`：
     - 解析真实击杀玩家 `AMobaPlayerState* KillerPS`（兼容 `Killer` 是英雄、`PlayerState` 或未来召唤物/小兵；若击杀者为小兵或防御塔，不发补刀金币；对英雄击杀发放额外金币如 `300` 金 + 经验）；
     - 默认参考奖励（通过 `UPROPERTY(EditDefaultsOnly)` 配置表可调，不写死）：
       - `Unit.Minion.Melee`：`45` 金 / `60` 经验；
       - `Unit.Minion.Ranged`：`55` 金 / `70` 经验；
       - `Unit.Neutral.Crab`：`80` 金 / `90` 经验；
       - `Unit.Neutral.Elite`：`140` 金 / `150` 经验；
       - `Unit.Structure.Tower`：`250` 金 / `200` 经验（全队或击杀方英雄）；
       - `Unit.Hero`：`300` 金 / `220` 经验。
   - **升级机制**：`AddExperience` 达到阈值时循环升级至 `MaxLevel = 15`，每次升级通过服务端施加一条 `Infinite`（或累积属性）成长 GE，提升 `MaxHealth`、`MaxMana`、`AttackDamage`、`AbilityPower`、`Armor`，并按增加量同步抬高当前 `Health` / `Mana`（不会把残血直接回满，符合 MOBA 常识）。

### 4.2 装备 DataAsset 与 6 格商店 RPC（决定 4A）
1. **`UMobaItemDefinition : public UPrimaryDataAsset`**（`Public/Economy/MobaItemDefinition.h`）：
   - `FName ItemId`
   - `FText DisplayName`
   - `FText Description`
   - `UPROPERTY(EditDefaultsOnly) int32 Cost = 300;`
   - `UPROPERTY(EditDefaultsOnly) float SellRefundRatio = 0.7f;`
   - `UPROPERTY(EditDefaultsOnly) TObjectPtr<UTexture2D> Icon;`
   - `UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> ItemEffectClass;`（`Infinite` GE，可修改 AD / AP / Armor / MaxHealth / MaxMana / MoveSpeed 等属性）
   - `UPROPERTY(EditDefaultsOnly) FText StatSummary;`
2. **推荐配置 8~10 件代表性装备资产**（`Content/Blueprints/Items/`，注册到 `AMobaGameState` 或 `UMobaItemCatalog` DataAsset 供客户端商店显示与服务端权威查表）：
   - 物理输出：`Item_IronSword`（+20 AD，300 金）、`Item_ShadowBlade`（+55 AD / +5% 移速，900 金）；
   - 法术强度：`Item_SpellBook`（+35 AP，300 金）、`Item_ArcaneStaff`（+95 AP / +200 MaxMana，950 金）；
   - 防御生命：`Item_ClothArmor`（+25 Armor，280 金）、`Item_VitalCrystal`（+250 MaxHealth，320 金）、`Item_TitanPlate`（+450 MaxHealth / +60 Armor，950 金）；
   - 机动续航：`Item_SwiftBoots`（+45 MoveSpeed，350 金）、`Item_ManaPendant`（+300 MaxMana / +30 AP，600 金）。
3. **服务端权威买卖 RPC**（`AMobaPlayerController`）：
   - `UFUNCTION(Server, Reliable) void Server_PurchaseItem(FName ItemId);`
   - `UFUNCTION(Server, Reliable) void Server_SellItem(int32 SlotIndex);`
   - **服务端校验清单**：
     - 对局处于 `InProgress`；`PlayerState` 与 `ASC` 有效；
     - 可配置开关 `bool bRequireFountainForShop = false`（默认关闭方便中路随时演示测试，开启时验证英雄当前位于己方泉水区）；
     - 购买：`ItemId` 存在于权威 `ItemCatalog`、`Gold >= ItemDef->Cost`、已装备格子 `< 6`；扣款后通过 `ASC->ApplyGameplayEffectSpecToSelf` 施加 `ItemEffectClass`，并将返回的 `FActiveGameplayEffectHandle` 存在服务端对应的格子结构体里；
     - 出售：`SlotIndex` 合法（`0..Num-1`），先移除对应 `FActiveGameplayEffectHandle`（立即退回装备属性并依赖 `AttributeSet` Clamp 生命/蓝上限），按 `FMath::RoundToInt(Cost * SellRefundRatio)` 返还金币，移除该格并显式 `OnRep_Inventory` + `OnRep_Gold`。

### 4.3 HUD 经济与商店 ViewModel 扩展
- 在 [MobaHUDWidget.h](../../Source/MobaDemo/Public/UI/MobaHUDWidget.h) 绑定 `PlayerState` 的经济/背包/等级委托，暴露 `BlueprintImplementableEvent`（`OnEconomyUpdated`、`OnInventoryUpdated`、`OnShopToggled`），并在 `WBP_BattleHUD` 实现金币、等级、经验条、6 格背包及快捷商店开关面板（如 `B` 键或点击商店按钮开关，仅 `IsLocalController()` 操作，**禁止在 C++ 手写任何 `SNew` 控件**）。

---

## 5. 模块 3：中立野怪系统（决策 1A）

### 5.1 中立阵营规则与 Tag
- 在 `MobaGameplayTags` 新增：`Team.Neutral`、`Unit.Neutral`、`Unit.Neutral.Crab`、`Unit.Neutral.Elite`、`GameplayCue.Buff.Neutral`。
- 更新 `IMobaTeamAgentInterface::AreHostile(First, Second)`：
  - 若任一方无有效 `TeamTag`，返回 `false`；
  - 若双方都是 `Team.Neutral`，返回 **`false`**（野怪之间不自相残杀）；
  - `Team.Neutral` 与 `Team.Blue` / `Team.Red` 互为敌对（返回 `true`）。
- 确保小兵 AI（`AMobaMinionAIController`）和防御塔（`AMobaTurretActor`）的索敌过滤逻辑**默认忽略 `Unit.Neutral`**（小兵推线只打红/蓝敌方单位，不会跑到野区抢打野怪），同时英雄的普攻和技能可以正常打野怪。

### 5.2 野怪基类 `AMobaNeutralCreepCharacter` 与 `AMobaNeutralAIController`
- 继承 `AMobaMinionCharacter`（自带 `Minimal` ASC 与 `UMobaAttributeSet`、`IMobaCombatUnitInterface`），`AutoPossessAI = PlacedInWorldOrSpawned`，默认 `TeamTag = MobaTags::Team_Neutral`。
- **脱战归位与快速回血状态机（仅 Server）**：
  1. `Idle`：停留在营地锚点 `CampHomeLocation`，**不主动攻击路过未攻击它的单位**；
  2. `Engaged`：通过订阅 `AMobaGameMode::OnUnitDamaged`（或覆盖受击回调），记录攻击者 `AggroTarget` 并追击至普攻射程挥击；
  3. `Returning`（`LeashRadius` 默认约 `750 cm`）：当野怪离 `CampHomeLocation` 超过 `LeashRadius`、或目标死亡/不可选中/丢失有效追踪时，清空仇恨、免疫持续受击追击并沿 NavMesh 走回 `CampHomeLocation`，期间每秒快速回满生命（如每秒 `+35% MaxHealth`），回到锚点附近后切回 `Idle` 并回满血蓝。
- **击杀 Buff 奖励**：
  - 配置 `UPROPERTY(EditDefaultsOnly) TSubclassOf<UGameplayEffect> KillBuffEffectClass;`：击杀者若为有效英雄（通过 `Killer` 解析到 `PlayerState` ASC），在 `HandleDeath` / `HandleCombatReward` 给击杀英雄施加限时增益 Buff GE（持续如 `45s` 并带 `GameplayCue.Buff.Neutral` 环绕表现）。

### 5.3 野怪营地刷怪器与 `L_Mojia1v1` 摆位（决策 1A）
- 新增 `AMobaNeutralCampSpawner : public AActor`：仅服务端运行，配置 `CreepClass`、`InitialSpawnDelay = 15.0f`、`RespawnDelay = 45.0f`、`LeashRadius = 750.0f`；营地野怪全部死亡后启动重生倒计时。
- 在 `/Game/Assets/Maps/L_Mojia1v1` **中路 33m 宽阔广场上下两侧草丛外侧**各放置 1 个对称营地（确保在已烘焙的 `RecastNavMesh` 覆盖范围内，必要时微调静态位置确保 `ProjectPointToNavigation` 成功）：
  - **北侧营地（机关河蟹 `BP_Neutral_RiverCrab`）**：使用 `/Game/Assets/Minions/MonsterForSurvivalGame/Mesh/PBR/TurtleShell_SK`，击杀奖励金币 + 经验 + **风行 Buff**（`+45 MoveSpeed`、持续微弱回蓝）；
  - **南侧营地（深渊魔眼精英 `BP_Neutral_Elite`）**：使用 `/Game/Assets/Minions/MonsterForSurvivalGame/Mesh/PBR/Beholder_SK`（若该骨架动画存在兼容异常，回退使用同目录 `Mushroom_SK`），击杀奖励更高金币 + 经验 + **狂怒 Buff**（`+20 AttackDamage`、`+35 AbilityPower`）。

---

## 6. 明确排除范围（留到 Phase 4 / 5 / 6）

- 草丛隐身、视野半径、战争迷雾与 `IsNetRelevantFor` 网络断流（Phase 4）
- 英雄选择界面与钟无艳/心魔六耳/海诺/米莱狄技能（Phase 5）
- 装备合成配方树（Phase 3B 只做单件直购与出售）
- 小地图 UI（Phase 6）

---

## 7. 编译与 2P Dedicated Server PIE 验收清单（必过门禁）

| 验收项 | 操作与预期结果 | 实测状态 |
| :--- | :--- | :--- |
| **编译与红线审计** | `MobaDemoEditor Win64 Development` 0 Error、0 弃用警告；零 `ConstructorHelpers`、零 `SNew`、零 `Tick` `Reliable` RPC | `[ ]` |
| **护盾优先抵消** | 给英雄施加 `Shield = 100`，受 `MitigatedDamage = 60` 攻击后 `Shield = 40`、`Health` 不变并触发护盾吸收钩子；再受 `MitigatedDamage = 70` 后 `Shield = 0`、`Health` 扣除 `30` | `[ ]` |
| **泉水与血包** | 残血进泉水快速回血回蓝；踩塔后 `HealPack` 后立刻回血蓝、光效隐藏，等待冷却结束重新出现并可再次拾取 | `[ ]` |
| **补刀、升级与商店 RPC** | 英雄补刀小兵/野怪获得对应金币与经验并成功升级涨属性；小兵互杀不给英雄加钱；客户端买装备扣钱加属性、买满 6 格拒绝第 7 件、金币不足拒绝购买；卖掉装备正确移除 GE 属性并退还 70% 金币 | `[ ]` |
| **野怪 AI、脱战与 Buff** | 野怪开局待机不主动打人；英雄打它后反击，把野怪引出 `LeashRadius` 后自动放弃追击跑回营地并快速回满血；击杀河蟹/精英怪后英雄获得金币、经验、Buff 属性加成及 `GameplayCue.Buff.Neutral` 表现，营地倒计时后重新刷怪 | `[ ]` |
| **Phase 3A 回归** | 兵线推线、小兵不跑去打野怪、外塔仇恨与保护锁、水晶摧毁结算全部正常 | `[ ]` |

> 通过全部验收后，请将验证日志与截图保存至 `Saved/Phase3B_Verification/` 并更新 [Progress_Ledger.md](../Progress_Ledger.md)。
