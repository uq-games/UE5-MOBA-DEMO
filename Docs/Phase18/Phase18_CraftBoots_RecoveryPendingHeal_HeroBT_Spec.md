# Phase 18 装备精简与合成体系、D 键「恢复」与虚血预览、敌方英雄 UE5 Behavior Tree 规范

> **文档定位**：本规范为《墨家机关道》1v1 MOBA Demo 的核心玩法收口阶段，聚焦 **做减法 + 补齐最后三块高价值闭环**：
> 1. **支柱一（18A · 装备系统精简与真实合成扣差价）**：将杂乱的 9 件散装精简为 **4 件基础低级装 + 3 双可合成高级鞋（共 7 件清爽目录）**，服务端实现真实的材料扫描、差价抵扣、原位替换升级（满 6 格有材料亦可直接合成），商店面板与左中快购自动显示实际差价；
> 2. **支柱二（18B · 通用 D 键「恢复」技能 + 血条“虚血”预览 + 受击立即打断）**：对标《王者荣耀》自带「恢复」技能，绑定 `D` 键，持续 4 秒回复生命与法力，**受到敌方英雄或防御塔/水晶伤害立即打断**；并在**头顶血条与底部 HUD 血条**同步显示半透明浅绿“虚血条（`PendingHealBar`）”，直观呈现可恢复到的目标血量，打断瞬间虚血条归零消失；
> 3. **支柱三（18C · 敌方 1v1 英雄 AI 迁入 UE5 `BehaviorTree + Blackboard`）**：将现有 296 行单函数定时器 [MobaHeroAIController.cpp](../../Source/MobaDemo/Private/AI/MobaHeroAIController.cpp) 升级为可视化 UE5 `BB_MobaHeroBot` + `BT_MobaHeroBot`，实现全项目三类 AI（兵线/仆从、野怪、敌方英雄）100% Behavior Tree 统一；补齐避开敌方水晶射程、残血优先按 D 恢复或吃己方塔后血包、自动合成高级鞋、远程走 A 拉扯；同时顺手修掉 Phase 17 遗留的 2 个微瑕（水晶背后仆从找建筑兜底、外塔血条避开顶部比分栏）；
> 4. **支柱四（18D · 编译审计、专项实机截图验收与全量历史回归门禁）**。
>
> **后续安排声明**：三英雄视觉/刀光/武器握持与海诺米莱狄动作大改留至紧随其后的 **Phase 19（美术表现巅峰大改）**，独立无头专服/客户端打包、弱网验真与 `README.md` 留至 **Phase 20（1.0 正式封版）**。本阶段聚焦玩法收口，不做海诺/米莱狄动画序列与刀光材质改动，保持职责高度内聚。
> **增量保留声明**：严禁执行 `git reset --hard` 或 `git clean`；严格保留 Phase 11~17 已验证的 12 GA 架构、`MobaPlayerController.cpp` 零英雄硬编码、Phase 15 纯 SFX 音效、Phase 16 六耳重塑动作与朱漆金箍棒、Phase 17 兵线/野怪 BT 与 MOBA 2-通道碰撞矩阵。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **18A（4 基础装 + 3 可合成高级鞋） → 18B（D 键「恢复」、受击打断与双端血条虚血条） → 18C（敌方英雄 `BT_MobaHeroBot` + 2 个微瑕修复） → 18D（资产装配回读、编译审计、专项 PIE 与 Phase 10~17 全量回归）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（全部修改后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件（所有装备 DataAsset、GE、GA、InputAction/IMC、BehaviorTree/Blackboard 与 UMG 控件修改必须通过 UE Python API 与 `MobaTools` C++ 工具完成并保存）；
   - 运行时音效保持 `TSoftObjectPtr<USoundBase>`，Dedicated Server 严禁创建音频或 UI/Widget 组件；
   - `MobaPlayerController.cpp` 严禁回退任何 `#include "Hero/..."` 具体英雄头文件或 `Cast<AMoba...>` / `IsA<AMoba...>()` 硬编码特判；
   - 新增网络同步字段必须规范注册 `DOREPLIFETIME` 并包含 `#include "Net/UnrealNetwork.h"`。

---

## 1. 支柱一 · 装备系统精简与 3 双高级鞋合成体系（Phase 18A）

### 1.1 精简目录设计（4 件基础装 + 3 双可合成高级鞋，共 7 件）
将 `/Game/Blueprints/Items/DA_Economy` 的 `Catalog` 精简为以下 **7 件定位清晰的装备**（保留旧资产文件在磁盘不误删，但从 `DA_Economy.Catalog` 中移除多余的 5 件旧散装，商店仅展示这 7 件）：

| 类别 | `ItemId` | 显示名 | 总价 | 合成配方 `RecipeComponents` | 属性效果（Infinite GE） | 图标 |
| :--- | :--- | :--- | :---: | :--- | :--- | :--- |
| **基础装 1** | `Item_IronSword` | 铁剑 | `300G` | 无 | 攻击 `+20` | 复用 `T_Item_IronSword` |
| **基础装 2** | `Item_SpellBook` | 秘典 | `300G` | 无 | 法强 `+35` | 复用 `T_Item_SpellBook` |
| **基础装 3** | `Item_ClothArmor` | 布甲 | `280G` | 无 | 护甲 `+25`，生命 `+150` | 复用 `T_Item_ClothArmor` |
| **基础装 4** | `Item_SwiftBoots` | 疾行靴 | `300G` | 无 | 移速 `+45` | 复用 `T_Item_SwiftBoots` |
| **高级鞋 1** | `Item_WarBoots` | 战神之靴 | `750G` | `Item_SwiftBoots` + `Item_IronSword` | 移速 `+70`，攻击 `+35` | 清晰图标（复用或生成 `T_Item_WarBoots`） |
| **高级鞋 2** | `Item_ArcaneBoots` | 秘法之靴 | `750G` | `Item_SwiftBoots` + `Item_SpellBook` | 移速 `+70`，法强 `+60`，法力 `+150` | 清晰图标（复用或生成 `T_Item_ArcaneBoots`） |
| **高级鞋 3** | `Item_GuardBoots` | 影忍之足 | `730G` | `Item_SwiftBoots` + `Item_ClothArmor` | 移速 `+70`，护甲 `+45`，生命 `+300` | 清晰图标（复用或生成 `T_Item_GuardBoots`） |

> **向后兼容约束**：保留 `Item_IronSword`、`Item_SpellBook`、`Item_ClothArmor`、`Item_SwiftBoots` 原 ID 与命名规范，确保 `Test10Scenes.py`、`Test15Scenes.py` 与既有推荐购买测试无缝通过。

### 1.2 真实装备合成与差价抵扣（`UMobaItemDefinition` & `UMobaInventoryComponent`）
1. 在 [MobaItemDefinition.h](../../Source/MobaDemo/Public/Economy/MobaItemDefinition.h) 中新增：
   - `UPROPERTY(EditDefaultsOnly, BlueprintReadOnly) TArray<FName> RecipeComponents;`（所需合成小件 `ItemId` 列表，基础装为空，3 双高级鞋各填 2 件小件）。
2. 在 [MobaInventoryComponent.h/.cpp](../../Source/MobaDemo/Private/Economy/MobaInventoryComponent.cpp) 中实现合成辅助与服务端权威交易：
   - **`int32 EffectiveCost(FName Id) const`**（双端可调用，供 UI 显示真实差价与服务端扣款共用）：
     - 统计 `EquippedItems` 中可抵扣的 `RecipeComponents` 匹配项（每件配方材料最多抵扣背包中 1 个对应实例）；
     - 实际价格 = `FMath::Max(0, Item->Cost - MatchedComponentsCostSum)`；
     - 例：已持有 `Item_SwiftBoots (300G)` + `Item_IronSword (300G)` 时，购买 `Item_WarBoots (750G)` 只需补差价 **`150G`**；仅持有 `Item_SwiftBoots (300G)` 时需补 **`450G`**；
   - **`bool CanPurchase(FName Id) const` & `Purchase(FName Id)`（服务端权威）**：
     - 格子校验：只要 `EquippedItems.Num() - MatchedIndices.Num() < 6` 即可购买（**即使 6 格已满，只要包里含有该高级鞋的至少 1 件合成材料，仍可合法合成，不卡死格子！**）；
     - 校验金币 `Wallet.Gold >= EffectiveCost(Id)`；
     - 原子移除所有被消耗小件的 `FActiveGameplayEffectHandle` 与 `EquippedItems` 槽位，应用高级鞋的永久 GE 并将高级鞋放回首个被替换小件的原槽位（或末尾），扣减差价金币，调用 `OnRep_Wallet()` 与 `OnRep_Inventory()`；
     - 出售高级鞋（`Sell(Index)`）按高级鞋总价 × `SellRefundRatio (0.7f)` 退款。
   - **更新 `Recommended()` 推荐逻辑**：
     - 物理英雄（六耳）推荐路径：`Item_IronSword` → `Item_SwiftBoots` → 合成 `Item_WarBoots` → 补核心基础装；
     - 法术英雄（海诺/米莱狄）推荐路径：`Item_SpellBook` → `Item_SwiftBoots` → 合成 `Item_ArcaneBoots` → 补核心基础装；
     - 商店槽位（`UMobaShopSlot`）与左中快购（`UMobaHUDWidget`）统一读取 `EffectiveCost(Id)` 显示实际应付金币（合成件可清晰标注合成差价与配方提示）。

---

## 2. 支柱二 · 通用 D 键「恢复」技能 + 血条“虚血”预览 + 受击立即打断（Phase 18B）

### 2.1 输入、Tag 与 GAS 技能实现（`UMobaGA_Recovery`）
1. **GameplayTag 扩展（`MobaGameplayTags.h/.cpp`）**：
   - `Ability.Utility.Recovery`（通用恢复技能输入与资产标签）；
   - `Cooldown.Utility.Recovery`（冷却标签，默认 `45s`）；
   - `State.Ability.Recovery`（持续恢复状态标签，用于 UI 虚血显示、受击打断判定与 Cue 驱动）；
   - `GameplayCue.Utility.Recovery`（持续型绿色柔和回血粒子与轻柔音效）。
2. **EnhancedInput 键位绑定**：
   - 新增 `/Game/Blueprints/Player/IA_Recovery`，在 `IMC_MobaDefault` 绑定 **`D` 键**，并在 `DA_MobaInputConfig` 映射到 `Ability.Utility.Recovery`；
   - 接入 `AMobaPlayerController` 通用技能触发路径（**严禁写任何英雄硬编码**，三英雄统一自动授予 `GA_Recovery`）。
3. **服务端权威逻辑（`UMobaGA_Recovery` + `AMobaHeroCharacter`）**：
   - **释放条件**：存活、非冷却、非比赛结束，**不要求停止移动**（边走边恢复，还原王者荣耀手感！）；
   - **效果参数**：持续 **`4.0s`**，每 **`1.0s`** 跳一次（共 4 跳），每跳回复 **`7% MaxHealth` + `5% MaxMana`**（合计最多恢复 **`28% MaxHealth` + `20% MaxMana`**），同步走 `UMobaRecoveryEffect::Restore(...)` 触发绿色回血飘字；
   - **受击立即打断（硬要求）**：
     - 监听 `AMobaGameMode::OnUnitDamaged(Victim, Attacker, Damage)`（或由 `AMobaHeroCharacter` / `UMobaGA_Recovery` 服务端回调）：
     - 只要处于恢复中的英雄受到**敌方英雄（含归属敌方英雄的召唤物/技能）或敌方防御塔/水晶**造成的有效伤害（`Damage > 0`），**立即移除恢复效果与 `State.Ability.Recovery` 标签、清零虚血预测值并结束恢复**！（小兵与野怪伤害不打断，符合经典 MOBA 对线恢复体验；死亡或比赛结束同样立即中止。）

### 2.2 血条“虚血（可恢复到的目标血量）”网络同步与双端 UI 渲染
1. **极简轻量网络同步（挂在 `AMobaHeroCharacter` 或 `AMobaPlayerState`，推荐挂在 `AMobaHeroCharacter` 与头顶血条同源）**：
   - 服务端权威同步字段（`DOREPLIFETIME`）：
     - `UPROPERTY(ReplicatedUsing=OnRep_PendingHeal) float PendingHealAmount = 0.f;`（当前剩余预计可恢复的血量，单位与 `Health` 一致）；
   - 生命周期严格精确：
     - 按下 D 键开启恢复瞬间：`PendingHealAmount = MaxHealth * 0.28f`（4 跳总预计恢复量）；
     - 每次 1 秒跳血结算后：`PendingHealAmount = RemainingTicks * (MaxHealth * 0.07f)`（随着真实血量上涨，虚血总量同步递减，视觉上**虚血右端稳稳停在“最终可恢复到的目标血量”位置，真实绿血条逐步向右吃掉虚血**！）；
     - 满 4 跳结束、血量已满、或**被敌方英雄/建筑打断**瞬间：服务端立刻置 `PendingHealAmount = 0.f` 并 `ForceNetUpdate()`，客户端虚血条瞬间归零隐藏！
2. **头顶血条（`WBP_OverheadHealthBar` / `UMobaHealthBarWidget`）与底部 HUD 血条（`WBP_BattleHUD` / `UMobaHUDWidget`）双端显示**：
   - 均新增 `UPROPERTY(meta=(BindWidgetOptional)) TObjectPtr<UProgressBar> PendingHealBar;`；
   - 层级位于 `HealthProgressBar` **正下方一层**（背景之上、主血条之下，与 `DamageLagBar` 同思路，互不遮挡）：
     - 当 `PendingHealAmount > 0.5f && CurrentHealth < MaxHealth` 时设为 `HitTestInvisible`；
     - `TargetRatio = FMath::Clamp((CurrentHealth + PendingHealAmount) / FMath::Max(1.f, MaxHealth), 0.f, 1.f)`；
     - `PendingHealBar->SetPercent(TargetRatio)`，填充色为醒目半透明浅翠绿/薄荷青绿（如 `FLinearColor(0.32f, 0.96f, 0.62f, 0.58f)`）；
     - 主血条覆盖 `0 .. CurrentHealth/MaxHealth`，露出右侧 `[CurrentHealth .. CurrentHealth + PendingHealAmount]` 这一段清晰通透的**虚血区**！
     - 当 `PendingHealAmount <= 0.5f` 或英雄死亡时立即 `Collapsed`。
3. **HUD 底部新增独立 D 键「恢复」槽位**：
   - 在 `WBP_BattleHUD` 底部技能栏（紧邻 `T` 回城键右侧或左侧紧凑排布，保持方案 B 国风边框协调）新增 `D` 键恢复技能槽（图标 + `D` 键标 + 冷却扇面/倒计时数字），自动走 `UMobaHUDWidget` 统一技能视图刷新逻辑。

---

## 3. 支柱三 · 敌方 1v1 英雄 AI 升级 UE5 Behavior Tree & 两处微瑕修复（Phase 18C）

### 3.1 敌方英雄 AI 升级为 `BB_MobaHeroBot` + `BT_MobaHeroBot`
将现有 [MobaHeroAIController.cpp](../../Source/MobaDemo/Private/AI/MobaHeroAIController.cpp) 迁入标准 UE5 Behavior Tree 架构（与兵线 BT、野怪 BT 形成完整三套可视化行为树）：
1. **资产路径**：`/Game/Blueprints/AI/BB_MobaHeroBot`、`/Game/Blueprints/AI/BT_MobaHeroBot`（由 `MobaTools` 自动装配并在独立编辑器回读校验）。
2. **黑板键（`BB_MobaHeroBot`）**：`CombatTarget (Object)`、`MoveDestination (Vector)`、`HealPackActor (Object)`、`ActionMode (Enum/Int: Idle/Retreat/HealPack/Recall/Combat/Push)`、`bBlocked (Bool)`、`bShouldRecover (Bool)`、`bShouldRecall (Bool)`、`HealthRatio (Float)`。
3. **自定义 C++ 节点（`MobaHeroBotNodes.h/.cpp`）**：
   - **`UMobaBTS_HeroBotEvaluate : public UBTService`（`0.18s` 刷新）**：
     1. **自动按新合成体系买装**：调用 `PS->Inventory->Recommended()`，当 `Wallet.Gold >= PS->Inventory->EffectiveCost(Item->ItemId)` 时自动购买基础小件并**合成对应高级鞋**；
     2. **双防御建筑危险区判定（修复旧版漏判水晶）**：同时检测存活敌方外塔 **与敌方水晶**（射程 `820 cm`）的安全边界；无兵线扛塔/扛水晶或被塔/水晶锁定时立即触发后撤；
     3. **残血续航决策链**：
        - 安全位置血量 `< 65%` 且 D 键「恢复」就绪 → 主动施放 `Ability.Utility.Recovery`（并尽量拉开与敌方英雄距离避免被打断）；
        - 血量 `< 50%` 且己方塔后 `AMobaHealPackActor` 可用 → 优先走过去吃血包；
        - 血量 `< 32%` 且无血包/无恢复 → 退至安全处施放回城或走回泉水；
     4. **目标选择与远程拉扯**：保留残血小兵补刀权重 + 敌方英雄压制 + 敌方建筑推进；远程英雄（海诺远程态/米莱狄）在普攻冷却间隔或被近战贴脸时自动向安全侧微幅拉扯走位，不再原地站桩对撸；
     5. **保留并规整三英雄技能释放**：六耳 `Q/W(蓄力释放)/E/强普`、海诺 `Q/W/安全锚点 E`、米莱狄 `Q(自动二段分裂)/W/E` 均通过统一 `UMobaBTT_HeroBotCombat` 任务清晰调度。
   - **行为树分支结构（`BT_MobaHeroBot`）**：
     - `Root`（挂 `UMobaBTS_HeroBotEvaluate`）→ `Selector`：
       1. `Blocked`（死亡/硬控/比赛结束停步）
       2. `EmergencyRetreat`（避塔/避水晶/低血撤退，带 `FlowAbortMode = Both` 高优打断）
       3. `UseRecoveryOrHealPack`（D 键恢复 / 吃己方塔后血包 / 安全回城）
       4. `CombatAndPush`（`UMobaBTT_HeroBotCombat`：按射程放技能/普攻/走 A 推进）

### 3.2 顺手修复 Phase 17 验收记录的 2 个微瑕
1. **[MobaMinionAIController.cpp](../../Source/MobaDemo/Private/AI/MobaMinionAIController.cpp#L95-L101) `NextGoal()` 水晶背后兜底**：若沿 `Forward` 方向找不到任何存活敌方建筑（例如米莱狄把仆从空投在敌方水晶背后），自动回退选取场上距离最近的存活敌方建筑，绝不发呆。
2. **外塔头顶血条防顶部比分栏遮挡**：在 [MobaHealthBarWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHealthBarWidget.cpp) 中，对屏幕投影后落入顶部比分栏矩形禁区（如屏幕顶部 `Y < 76px` 且靠近水平中轴）的建筑血条做轻量向下夹紧（Clamp），消除 [P17_01](../../Saved/Phase17_Verification/P17_01_MidWaveCleared_PushToTower.png) 中外塔血条左端被顶部比分栏微压的视觉瑕疵。

---

## 4. 支柱四 · 专项实机验收、编译审计与全量回归门禁（Phase 18D）

全部改动完成后，按顺序执行以下完整校验并在 `Saved/Phase18_Verification/` 输出报告与 1920×1080 实机截图：

1. **资产装配回读、编译、静态审计与中文启动冒烟**：
   - 运行 `Scripts/Assemble18WrapUp.py` 装配并保存：`DA_Economy`（4 基础装 + 3 可合成高级鞋）、`IA_Recovery` / `IMC_MobaDefault`（D 键）/ `DA_MobaInputConfig`、`GA_Recovery` / `GE_Recovery_Active` / `GE_CD_Recovery` / `GCN_Recovery`、`WBP_BattleHUD`（D 槽位 + 底部虚血条）& `WBP_OverheadHealthBar`（头顶虚血条）、`BB_MobaHeroBot` & `BT_MobaHeroBot`；新进程独立回读全部资产零缺失；
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 18 Build` → **0 Error、0 弃用警告**；
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**；
   - `Scripts/TestEditorStartup.py` 全通过。
2. **Phase 18 专项双端专服 PIE 验收（`Scripts/Test18CraftRecoveryBotBT.py`）**：
   - **场景 1 · 装备精简（7 件）与高级鞋差价合成（含满 6 格合成）**：
     - 校验 `DA_Economy.Catalog` 恰好为 7 件（4 基础装 + 3 高级鞋）；
     - 蓝方先买 `Item_IronSword (300G)` + `Item_SwiftBoots (300G)`，再点击购买 `Item_WarBoots (750G)`：硬断言仅扣差价 **`150G`**、背包长度由 2 合并为 1、原两件小件被替换为 `Item_WarBoots` 且最终属性准确等于 `MoveSpeed +70 / AttackDamage +35`（无旧小件残留叠加！）；
     - 填满 6 格（含 `Item_SwiftBoots`）后合成 `Item_GuardBoots`：硬断言满格合成成功且总格数仍 `<= 6`；
     - 抓取商店与合成后装备栏实机图：**`P18_01_Shop7Items_And_CraftedBoots.png`**。
   - **场景 2 · D 键「恢复」+ 双端血条“虚血”预览 + 受敌方英雄伤害立即打断**：
     - 压低蓝方英雄血量至 ~50%，通过真实 D 键输入激活 `Ability.Utility.Recovery`：
       - 硬断言服务端挂上 `State.Ability.Recovery`、`PendingHealAmount > 0`，客户端**头顶血条与底部 HUD 血条的 `PendingHealBar` 均可见且百分比等于 `(CurrentHP + PendingHealAmount) / MaxHP > HealthProgressBar`**；
       - 抓取虚血清晰可见实机图：**`P18_02_Recovery_PendingHealBar_Visible.png`**；
       - 等待 1~2 跳确认真实血量上涨且虚血剩余量递减（总目标线稳定）；
       - 随后让红方英雄攻击蓝方一次：硬断言 **`State.Ability.Recovery` 立即移除、`PendingHealAmount` 立刻归 `0`、头顶与底部 `PendingHealBar` 立刻折叠隐藏，且后续不再继续跳血**；
       - 抓取打断后实机图：**`P18_03_Recovery_Interrupted_CleanBars.png`**。
   - **场景 3 · 敌方 1v1 英雄 `BT_MobaHeroBot` 实战验收（SoloBot 专服模式）**：
     - 启动 SoloBot 对局，硬断言敌方英雄控制器 `BrainComponent` 为运行中的 `UBehaviorTreeComponent` 且加载了 `BT_MobaHeroBot`；
     - 验证 AI 英雄能：自动购买基础装并合成高级鞋、在血量偏低时主动施放 D 键恢复或走去吃己方塔后血包、识别敌方水晶射程主动后撤不白送、正常对线补刀/施放技能与玩家交锋；
     - 验证米莱狄把 W 仆从丢在敌方水晶背后也能掉头打水晶；
     - 抓取实机图：**`P18_04_HeroBot_BT_CombatAndRecovery.png`**、**`P18_05_TowerBar_ClearOfScoreboard.png`**。
3. **全量历史回归（零回退硬门禁）**：
   - 完整跑通并全过：`Test17AIBTPatienceCollision.py`（47）、`Test16LiuErAnim.py`（43）、`Test15AudioAndCloth.py`（45 + `Verify15Voices.py`）、`Test14ComboAINexus.py`（47）、`Test13FeelAndVFX.py`（71）、`Test12Polish.py`（121）、`Test11Overhaul.py`（70）、`Test10Core.py`（149）、`TestKeyboard.py`（58，含新增 D 键校验）。
4. **验收画廊、进度台账与本地里程碑 Git 提交**：
   - 运行 `python Scripts/Report18.py` 生成 `Saved/Phase18_Verification/index.html`，逐张肉眼检查全部 5+ 张 1920×1080 专项实机图与历史回归图；
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md)；
   - 按 `18A` → `18B` → `18C` → `18D` 分段提交本地 Git Commit（**严禁 `git push`**），验收无误后汇报交付。
