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

- **状态**　`[PASSED]` 本地提交 cdbbab0。
- **服务端**　`UMobaVisionComponent` 由 CharacterBase、StructureBase 创建，子类调半径。UMobaVisionSubsystem::Update 每 0.1 秒判定，AMobaCharacterBase::IsNetRelevantFor 查询真实连接所属 PS 的阵营。失去视野主动关闭对应动态 Actor 通道以绕过 RelevantTimeout，恢复时 ForceNetUpdate。AMobaBushVolume 采用区域集合和稳定 ID 处理重叠。提交技能与 GameMode::NotifyUnitDamaged 触发 2 秒显形，支持 State.Vision.TrueSight。
- **契约调整**　服务器筛选塔与小兵索敌、普攻目标，塔下同帧突进受击时补采一次视野。范围技能可盲打，已发射投射物保持普通相关性。重用现有 Hero 绑定快照、幂等死亡表现、Minion 的 PostInitializeComponents 和追击弱引用失效清理，暴露 IsChasing / GetLockedTarget 供检查。建筑保持全局相关，按视野隐藏血条和受击表现，建筑 ASC 和双方 PS 数据仍会同步。
- **客户端与资产**　地图上 Bush_1…4 对齐既有 Trigger_Bush_*，范围半径 (340,130,110)，MobaFog 挂载 AMobaFogOfWarActor。新增 RenderCore 依赖，以各客户端独立 MID 绑定 VisionMap 渲染目标（512×160，20 Hz），避免跨 PIE 世界共享纹理。更新 /Game/Blueprints/Game/BP_MobaGameState，新增 AbilitySystem/GE_State_Revealed、Vision/M_BushVeil、Vision/PP_MobaFogOfWar。InBush 使用 ASC 复制松散标签。
- **验证**　`Saved/Phase4_Verification/` 保存 EditorBuild.log、Audit.txt、AssetAssembly.log、PIE.log、FinalChecks.txt 与四张截图。UE 5.9 编译零错误零弃用，静态检查零命中。双客户端 DS PIE 共 75 项，含 Phase 3A 回归 36+2、商店、三次进出草、双端贴图像素、死亡重入及塔仇恨。因实际草丛在塔射程外，塔丢失目标场景仅在 PIE 临时平移草丛。[测试方法与范围](Phase4/VisionVerification.md)。

---

## Phase 5A：多英雄 DataAsset、1v1 选人流程与「猴子」

- **状态**　`[PASSED]` 本地提交 cef9643。
- **新增 / 修改 C++**　Hero/MobaHeroDefinition（含可选 UMobaHeroLevelConfig）、Hero/MobaHeroSkill、Character/MobaSummonCharacter、AbilitySystem/MobaSummonManagerComponent、UI/MobaHeroSelect 及独立 Editor 模块 MobaTools。扩展 MobaGameMode、GameState、PlayerState、PlayerController、HeroCharacter、LaneSpawner、NeutralCamp、InventoryComponent、MobaGameplayTags、GameplayAbility、TargetedMontageAbility、ClickMove、SkillIndicator、HUDWidget。
- **编辑器资产**　/Game/Blueprints 下的 Heroes/DA_Hero_LiuEr、Character/BP_Hero_LiuEr、ABP_MobaLiuEr、Character/LiuEr/AM_LiuEr_*、Minions/BP_Summon_LiuErClone、BP_CloneAI、AbilitySystem/LiuEr 的 GA/GE 及 GameplayCues 中的三种 GCN。更新 BP_MobaGameState、DA_Economy、IMC_MobaDefault、DA_MobaInputConfig、IA_SkillW/E、WBP_BattleHUD。
- **契约**　GameState.HeroCatalog 由蓝图默认值提供，MatchResult.Phase 新增 HeroSelect，双锁或 30 秒后由 GameMode 生成所选 Pawn 并启动计时器。PlayerState.Summons 管理 SpawnTrackedSummon(Class, Transform, Summoner, Type, Limit, LifeSeconds)，类型沿用 UnitTypeTag，队伍沿用 InitializeLane。UMobaHeroSkill 共用目标数据、服务端命中帧和预览，动态普攻距离用 GetCastRangeFor(ASC)。猴子四个技能共用 UMobaGA_LiuEr，Q 监听 OnShieldAbsorbedDamage，E 独立 1 秒眩晕 GE。原范围 Q 回归由猴子 E 覆盖，猴子 Q 另测。
- **验证**　Win64 Development Editor 编译成功，静态审计零违规。L_Mojia1v1 双端专服 PIE 共 159 项通过（含各局选人检查），详见 [Phase5A_Verification](Phase5/Phase5A_Verification.md) 与 Saved/Phase5A_Verification/FinalChecks.txt。用 UMG 按钮事件、Enhanced Input、受控传送和 GE 驱动，未做物理鼠标或打包验证。

---

## Phase 5B：英雄「法师」（双形态 + 印记联动 + 时空回溯）

- **状态**　`[PASSED]` 本地提交 ff07fc2。
- **代码**　Hero/MobaHainuo 定义 AMobaHainuo、AMobaHainuoAnchor、AMobaHainuoBolt、UMobaGA_Hainuo 和 AMobaGCN_Sigil。MobaGameplayTags、CharacterBase、ProjectileBase、Vision、HeroSkill、GameplayAbility、PlayerController 和 HUD 共同接入。
- **资产**　/Game/Blueprints 下新增 Heroes/DA_Hero_Hainuo、Character/BP_Hero_Hainuo、BP_HainuoAnchor、ABP_MobaHainuo、Character/Hainuo 动作、Combat/BP_HainuoOrb、Spear、Echo，AbilitySystem/Hainuo 中的 GA、GE 和 GameplayCues 目录的五个通知。修改 BP_MobaGameState.HeroCatalog。原 Gideon 动作实际引用 ParagonGideon_Recovered 骨架，选用同骨架的 Recovered/Gideon 网格，hand_l 挂 Hainuo_PrototypeStaff。
- **契约**　原投射物在命中后调用虚函数 OnServerHit，直线飞矛按可见印记目标去重追击。SafeDash 共用 15 cm 步进。PreviewFor 和 GetCastRangeFor 显式传入 ASC。State.Combat.Untargetable 通过 IsTargetableForCombat 同时保护追击、弹道与 IncomingDamage。锚点独立 ASC，Vision.bDynamicMarker 加入草丛和通道关闭，半径 0，8 秒有效。回溯沿用统一的起手提交消耗和冷却。可选重建外塔仅预留关闭的 bEnableTurretRecall。
- **验证**　Win64 Development Editor 编译零错误零弃用，审计零违规。L_Mojia1v1 双端 DS PIE 共 146 项，详见 [Phase5B_Verification](Phase5/Phase5B_Verification.md) 和 Saved/Phase5B_Verification。英雄专项 19、双英雄对线 13、猴子 24、兵线与两种胜负 41+7、视野 42。

---

## Phase 5C：英雄「机械师」（机械仆从军团 + 分裂飞行器 + 拆塔大招）

- **状态**　`[PASSED]` 本地提交 64bb4a9。
- **代码**　Hero/MobaMilady、MobaMiladyDrone、MobaMiladyMech、AbilitySystem/MobaAbilityCharges。扩展 CombatAimInterface、TargetedMontageAbility、PlayerController、GameMode、LaneSpawner、MinionAIController、MinionCharacter、MobaHainuo 内的通用 GCN、GameplayTags 和 HUD。
- **资产**　/Game/Blueprints/Heroes/DA_Hero_Milady 注册到 BP_MobaGameState，Character/BP_Hero_Milady、ABP_MobaMilady、Milady 动作，Combat/BP_MiladyDrone、BP_MiladyMissile，Minions/BP_Summon_MiladyMech 和 M_MechAlloy，AbilitySystem/Milady 下的 GA/GE、GameplayCues/GCN_Milady_*。沿用现有三槽 HUD，显示 W 充能和 Q 二次施放提示。
- **契约**　UMobaAbilityCharges 在所属连接同步层数和下一层截止时间。仅使用光标数据的技能延迟到 TargetData 校验后提交，服务端重投影 W 并复核 E。子机共享弱引用命中记录。AI 控制器接管会改写 Owner，奖励在广播前经 SummonerActor 解析。集火监听 OnUnitDamaged，计入实际损血的 35%，死亡、引爆或结算清理。5 只上限，8 秒寿命，W 每 5 秒恢复一层。
- **验证**　UE 5.9 Editor 零编译错误零弃用，静态审计零违规。L_Mojia1v1 专服双端 PIE 243 项，含三组配对、视野、经济和兵线回归。机器人导入材质在蓝图局部替换，补测结果取 MechReview.log。详见 [Phase5C_Verification](Phase5/Phase5C_Verification.md) 与 Saved/Phase5C_Verification/FinalChecks.txt。

---

## Phase 6：小地图、再来一局闭环、音效插槽、调试命令与总验收

- **状态**　`[PASSED]` 本地提交 c6b1e19。功能基线 `2586464`，全程仅做本地提交。
- **代码及资产**　UI/MobaMinimapWidget、Framework/MobaCheatManager、CameraControl、HUD、GameMode、PlayerController、PlayerState、LaneSpawner、GameplayTags、GameplayAbility、AttributeSet、StructureBase、GCN_CombatHit 和编辑器 MobaTools。新增 /Game/Blueprints/UI/WBP_Minimap，更新 WBP_BattleHUD、Game/BP_MobaGamemode 的备用角色和 Vision/M_BushVeil 的布料、形变用途。保留 L_Basic 默认入口，可通过 Scripts/OpenMobaArena.ps1 打开对战地图。
- **契约调整**　小地图使用与迷雾一致的 X ±8500 和 Y ±2600，镜像投影并过滤全局相关的敌方建筑。重开走控制器 Reliable RPC，仅结算后接受，默认 1.5 秒后发起相对 ServerTravel，保留 PIE 监听端口，双端自动重连重新选人。战况与音效走本地或单次 Client 通知，插槽默认可空。非 Shipping 调试入口在服务端校验，MobaSetLevel 只向上补等级。专服开发包另需 -MobaDemoCheats。
- **验证**　Win64 Development Editor 编译零错误零弃用，Source 静态审计零命中。2P DS PIE 共 13 组 296 项，含同次 PIE 双局 50 项、选人超时和全套前序回归。材质补测覆盖其中 105 项，计数不重复。Saved/Phase6_Verification 下有构建和审计日志、PIE.log、VeilReview.log、FullRunChecks.txt、FinalChecks.txt 和 26 张截图。详见[总报告、操作与限制](Phase6/Final_Verification.md)。

## Phase 7 三英雄技能对齐与双端回归

- **状态**　`[PASSED]` 2026-12-13。先以 `843630f` 单独保存原有视觉润色。对照该提交，地图、英雄外观、材质、打击特效和场景摆放脚本均无变化。原检查点所含文件中仅调整了 `Scripts/Test4.py` 和 `Scripts/Test6.py` 的测试条件。
- **7.0**　`e840452` 在 `Source/MobaDemo/Private/AbilitySystem/` 下更新 MobaAttributeSet、MobaAbilitySystemComponent、Abilities/MobaGameplayAbility 与 MobaTargetedMontageAbility，配套修改 Public 头文件、MobaGameplayTags、Character、Combat 和 UI/MobaHeroSelect。加入暴击、心能、吸血、免伤、阶位冷却和可选目标过滤，保留 PlayerState 持有英雄 ASC 及 IncomingDamage 结算。
- **7A**　`7cd36f1` 修改 `Source/MobaDemo/Private/Hero/MobaHeroSkill.cpp`、`Framework/MobaPlayerController.cpp` 和对应蓝图。猴子改为 60 点心能、四连击、撑杆蓄力和分段大招。通用 T 回城，猴子可二次 T 乘云，B 仍为商店。
- **7B**　`cad885c` 修改 `Hero/MobaHainuo.cpp`、`Structure/MobaStructureBase.cpp` 和 `Structure/MobaTurretActor.cpp`。法师实现双形态、7 秒印记、追加神杖及领域锚点。己方塔按 5 秒前快照恢复生命、碰撞和索敌，水晶恢复保护且自身不回溯。
- **7C**　`035ec87` 修改 `Hero/MobaMilady*.cpp`、`AbilitySystem/MobaAbilityCharges.cpp` 和 `AI/MobaMinionAIController.cpp`。机械师使用共享召唤系统，区分到期、顶替与敌杀，双机同轮命中减速，信号标记按实际损血汇总爆破。W 三层储备，充能按阶位变化。
- **7D**　`cd1c786` 更新 `Source/MobaTools/`，新增 `Scripts/Assemble7.py`、`Scripts/PIE7.py`、`Scripts/Test7.py` 并更新回归与归档脚本。装配 `/Game/Blueprints/` 下的三英雄定义、GA、GE、六个 GCN、投射物及输入配置。HUD 复用 PassiveLabel。重启编辑器核对 HeroCatalog 三人、15 个初始技能及 6 个 GCN，所需引用齐全。
- **验收**　UE 5.9 MobaDemoEditor Win64 Development 编译 0 错误、0 弃用警告，静态审计 0 违规。`/Game/Assets/Maps/L_Mojia1v1` 单进程 2P Dedicated Server PIE 共 16 组 343 项通过，含商店、对称野怪、迷雾、草丛、镜像小地图和 ServerTravel 两局回归。首次再战因测试传送落点不可用中止，改为同距离选空位后整组重跑通过。原始日志、分组断言和 19 张截图在 `Saved/Phase7_Verification/`。详见[验收记录、数值选择、受控测试条件和遗留警告](Phase7/Phase7_Verification.md)。

## Phase 7 三英雄技能特效增量

- **状态**　`[PASSED]` 2026-12-13，功能与资产提交 `8f53d8e`。地图和视觉润色基线中 38 个文件相对 `f6104ea` 均无变化。
- **实现**　`Source/MobaDemo/Private/Presentation/MobaCuePalette.cpp`、MobaSkillImpact、MobaGCN_GroundImpact 与 Hero 下猴子、法师、飞行器接入 18 种样式。新增 GameplayCue.LiuEr.Rush 和 GameplayCue.Hainuo.Sweep。修复塔回溯事件缺少位置、半径以及锚点和飞行器拥有者看不到提示的问题。配置入口为 BP_MobaGameState.CombatEffects，资产位于 `/Game/Blueprints/Presentation/CombatFX/`。
- **验收**　UE 5.9 编译零错误零弃用，审计零违规，单进程 2P DS PIE 专项 8 组 201 项全部通过。field 和 rush 使用 0.5 倍 PIE 时间。日志、断言和 24 张截图位于 `Saved/PhaseVFX_Verification/`。详见[技能表现、复现命令与测试边界](Phase7/CombatFX_Verification.md)。

## Phase 8：参考游戏对标技能指示器与三英雄战斗特效重做

- **状态**　`[PASSED]` 2026-12-13。基线 `b23524d`，本地 main 提交 `09e390a`、`e9c7292`、`e881276`。未改地图、场景润色、Paragon 模板、伤害结算、冷却及服务端目标校验。未新增 RPC 或复制字段。
- **8A**　`Source/MobaDemo/` 下的 MobaGameplayAbility、MobaSkillIndicator、MobaPlayerController、MobaHeroSkill 支持 FMobaIndicatorState、四个主贴花层和六个复用星标。直线双轨与分裂虚线、落点准星、蓄力进度、法师形态预判和单点锁定使用独立材质。机械师 E 空目标保留射程，光标附近 140 cm 内的辅助候选仍经服务端复核。猴子 Q 只在预览副本上改成箭头。资产为 `/Game/Blueprints/Presentation/BP_SkillIndicator` 和 `Indicators/M_Indicator_*` 六份材质。
- **8B**　MobaCuePalette、MobaSkillImpact、MobaGCN_GroundImpact、MobaGameplayTags、MobaHeroSkill、MobaHainuo、MobaProjectileBase 接入 28 种 Cue 样式、45 个 Paragon Cascade 粒子模板和 SM_Gideon_Ring_Outer。删除 Shell、AddRibbon 与三份旧 Ribbon 材质。持续效果在移除、回收及结束时销毁粒子和星环。实测猴子 Q 的即时表现因输入预测键被主控端跳过，修正后两个客户端均看到劈击三层粒子。
- **资产与工具**　`Presentation/CombatFX/` 下的 DA_CombatEffects、14 个三色贴花材质、M_StarCurrent 和 13 个 BP_FX，`Combat/` 下 5 个英雄弹道及原小兵、塔弹道，`AbilitySystem/GameplayCues/` 下的 GCN 和五个仅增补通知的 GE。装配入口为 Scripts/Assemble8Indicators.py、AssembleCombatFX.py，配套 Moba8Assets.py、Moba8Patterns.py、MobaFXMaterial.py。重启读回 20 份贴花，外圈内填 0.065，其余 0.10–0.20，自发光系数 1.40。
- **8C**　UE 5.9 Win64 Development Editor 编译成功，0 编译错误、0 弃用警告。Scripts/AuditPhase.py 统计 0 违规。Scripts/Test8VFX.py 和 Test8Scenes.py 在 L_Mojia1v1 双客户端专服 PIE 实拍 6 张指示器和 10 张三英雄技能图。画廊 5 组 103 项全部通过，另存 8 张补帧，覆盖心能放大前后、法师 W 形态切换、空目标射程及分时发生的技能动作。原版 Scripts/PIE7.py 同一次运行 16 组 343 项通过，含视野 42、经济 42 和再战 50。证据在 `Saved/Phase8_VFX_Verification/` 下的 EditorBuild.log、Audit.txt、Gallery.log、VisualChecks.txt、PIE.log、FinalChecks.txt、Gallery.html 与 PNG。详见[装配、复现与测试范围](Phase8/Phase8_Verification.md)。
- **边界**　启动仍有基线已记录的 13 条 AutomationTest Condition failed、旧 Rig 和 KiteDemo 碰撞警告。受控 PIE 截图与自动断言未覆盖打包、弱网、长局性能及人工美术验收。

### Phase 8 输入修复（2026-12-13）

- UE 5.9 读回 `/Game/Blueprints/Player/IMC_MobaDefault` 确认 9 条键名被解析成无效的左括号。修正 `Scripts/MobaEditor.py` 的 FKey 导入和有效性检查，并通过 UE 保存输入映射。保留右键、S 和滚轮，补齐 A、Q/W/E、B、T、Y、空格及四个方向键，重启读回 15 个有效键。
- 原画廊与 PIE7 通过 InputAction 注入，跳过了键名解析。新增 `Scripts/TestKeyboard.py` 和 `Scripts/RunPhase.ps1` 成功标志检查。在 L_Mojia1v1 双客户端专服 PIE 下，首轮普攻与回城未通过。改在兵线到达前测试近距离普攻、回城和取消后，48/48 通过，包含两端映射、选人、商店、镜头及猴子 Q/W/E 按住和松开。静态审计 0 违规。未修改 C++ 或玩法配置。
- 证据位于 `Saved/Phase8_Input_Verification/` 的 Inspect.log、RepairFinal.log 和 Keyboard2.log。按键经 UE PlayerController 模拟，未实测 Windows 物理键盘焦点。详见[操作与复现说明](Phase8/Phase8_Verification.md#键盘与鼠标)。


### Phase 9 动作、HUD、单人对战与反馈（2026-12-13）

基线为 Phase 8 键盘修复 `71496c8`。对应[实施规范](Phase9/Phase9_Reference_Fidelity_And_Polish_Master_Spec.md)。动作依据规范第 2 节和本机 Paragon 原始资源，未逐帧解码外部视频。

- **9A　`69e6137`**　`Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp` 的 StartKineticDash 与 StartKineticArcLeap 使用服务端逐帧胶囊扫掠、移动复制和中断回调。`Hero/MobaHeroSkill.cpp`、`Hero/MobaHainuo.cpp` 保留 SafeDash 的导航预检。猴子 Q 在 0.15 秒命中，强化普攻第四段、W、E 和法师 W 的移动分别持续 0.14、0.24、0.18、0.18 秒。W 高度叠加 190 cm 正弦偏移。`AbilitySystem/Abilities/MobaTargetedMontageAbility.cpp` 和 `Presentation/MobaActionFX.cpp` 处理轮播、分段动作与本地残影、弯刃、扫描束。装配入口 `Scripts/Assemble9A.py`，资产在 `/Game/Blueprints/Character/<英雄>/AM9_*`、`Combat/BP_HainuoSpear`、`Combat/BP_HainuoEcho` 和 `Presentation/CombatFX`。
- **9B　`b4e767c`**　`Scripts/Assemble9B.py` 调用 `Scripts/Import9Icons.py` 绑定图标并保存 `UI/WBP_BattleHUD`、`Player/IA_QuickBuy` 与 `Player/IMC_MobaDefault`。`UI/MobaHeroSelect.cpp`、`MobaBattleDock.cpp`、`MobaHUDWidget.cpp`、`MobaShopSlot.cpp` 处理三张选人卡、英雄机制条、Q/W/E/T、头像血蓝经验、比分与计时、击杀横幅、野区刷新、六格背包和右下角小地图。1v1 每队只有一个英雄，助攻显示 0。鼠标与 G 共用 Server_PurchaseItem，购买校验和 AI 共用的推荐路线在 `Economy/MobaInventoryComponent.cpp`。
- **9C　`7ee8276`**　`Framework/MobaGameMode.cpp` 在只有一位真人时响应选人按钮、`?Bot=1` 或 `-SoloBot`。`AI/MobaHeroAIController.cpp` 每 0.25 秒决策，复用 PlayerState、ASC、背包、召唤管理和英雄技能。遍历候选与释放前均经 CanSee，寻路只传位置，失去视野即清除目标。覆盖补刀、推线、防越塔、血量阈值、回城和各英雄组合技。
- **9D　`edcabee`**　`Scripts/Assemble9D.py` 核验音效并保存软引用。Gadget 音频目录扫描结果为 0，机械师采用 Sparrow、Gideon 和引擎 Laser_Push，公共反馈使用 Greystone 等音效。`Presentation/MobaGCN_CombatHit.cpp`、`MobaDamageNumber.cpp`、`Camera/MobaCameraRig.cpp` 处理暴击、治疗、金币、升级与局部震屏。`Structure/MobaTurretActor.cpp` 使用 M_Turret_RangeRing，内填 0.036，敌塔危险时高亮。关闭 L_Mojia1v1 的 96 个草丛组件接收贴花，近身锚点平放和降透明度，机械师预览在箭身中段按 ±18° 分叉，飞行器放大到 1.45 倍，猴子云粒子缩放至 0.48。
- **实拍修正　`c450769`、`a3e99ab`**　一次性动作到时清除，扫描束增加脉冲序号，修正同一点重复命中时不再通知客户端的问题。补齐衣料材质与选人简述。机械师 W/E 首段的局部叠加姿势与后段 Cast 的完整姿势混合时会导致骨骼异常放大。用编辑器在 `Character/Milady/` 生成 AS9_Throw_Ready、AS9_Ability_Q_Target 完整姿势副本，原始 Paragon 序列保持不变。

#### 图标导入与绑定

源目录为 `Resources/UI_Icons/`，目标为 `/Game/Blueprints/UI/Icons/`。22 张纹理统一采用 UI 分组、TC_EditorIcon、无 Mip 和 sRGB。装备行对应 `Items/DA_Economy.Catalog` 所引用的装备定义。

| PNG | Texture2D | 数据绑定 |
| --- | --- | --- |
| `Item_ArcaneStaff.png` | `T_Item_ArcaneStaff` | `Item_ArcaneStaff.Icon` |
| `Item_ClothArmor.png` | `T_Item_ClothArmor` | `Item_ClothArmor.Icon` |
| `Item_IronSword.png` | `T_Item_IronSword` | `Item_IronSword.Icon` |
| `Item_ManaPendant.png` | `T_Item_ManaPendant` | `Item_ManaPendant.Icon` |
| `Item_ShadowBlade.png` | `T_Item_ShadowBlade` | `Item_ShadowBlade.Icon` |
| `Item_SpellBook.png` | `T_Item_SpellBook` | `Item_SpellBook.Icon` |
| `Item_SwiftBoots.png` | `T_Item_SwiftBoots` | `Item_SwiftBoots.Icon` |
| `Item_TitanPlate.png` | `T_Item_TitanPlate` | `Item_TitanPlate.Icon` |
| `Item_VitalCrystal.png` | `T_Item_VitalCrystal` | `Item_VitalCrystal.Icon` |
| `Portrait_Hainuo.png` | `T_Portrait_Hainuo` | `DA_Hero_Hainuo.HeroPortrait` |
| `Portrait_LiuEr.png` | `T_Portrait_LiuEr` | `DA_Hero_LiuEr.HeroPortrait` |
| `Portrait_Milady.png` | `T_Portrait_Milady` | `DA_Hero_Milady.HeroPortrait` |
| `Skill_Hainuo_E.png` | `T_Skill_Hainuo_E` | `DA_Hero_Hainuo.AbilityDisplayMap[Ability.Skill.E].Icon` |
| `Skill_Hainuo_Q.png` | `T_Skill_Hainuo_Q` | `DA_Hero_Hainuo.AbilityDisplayMap[Ability.Skill.Q].Icon` |
| `Skill_Hainuo_W.png` | `T_Skill_Hainuo_W` | `DA_Hero_Hainuo.AbilityDisplayMap[Ability.Skill.W].Icon` |
| `Skill_LiuEr_E.png` | `T_Skill_LiuEr_E` | `DA_Hero_LiuEr.AbilityDisplayMap[Ability.Skill.E].Icon` |
| `Skill_LiuEr_Q.png` | `T_Skill_LiuEr_Q` | `DA_Hero_LiuEr.AbilityDisplayMap[Ability.Skill.Q].Icon` |
| `Skill_LiuEr_W.png` | `T_Skill_LiuEr_W` | `DA_Hero_LiuEr.AbilityDisplayMap[Ability.Skill.W].Icon` |
| `Skill_Milady_E.png` | `T_Skill_Milady_E` | `DA_Hero_Milady.AbilityDisplayMap[Ability.Skill.E].Icon` |
| `Skill_Milady_Q.png` | `T_Skill_Milady_Q` | `DA_Hero_Milady.AbilityDisplayMap[Ability.Skill.Q].Icon` |
| `Skill_Milady_W.png` | `T_Skill_Milady_W` | `DA_Hero_Milady.AbilityDisplayMap[Ability.Skill.W].Icon` |
| `Skill_Recall.png` | `T_Skill_Recall` | `三名英雄 AbilityDisplayMap[Ability.Utility.Recall].Icon` |

#### 9E 实测结果　`bfc83f1`

[启动命令和验证范围](Phase9/Phase9_Verification.md) · 本机证据根目录 `Saved/Phase9_Verification/`，大图和日志未提交到 Git。运行 `python Scripts/Report9.py` 读取以下各次独立完整运行的日志，生成 `FinalChecks.txt` 和 `Gallery.html`。

| 项目 | 结果 | 证据 |
| --- | --- | --- |
| UE 5.9 MobaDemoEditor Win64 Development | 成功，0 编译错误，0 弃用警告 | RuntimeCompile.log、EditorBuild.log |
| Scripts/AuditPhase.py 9 | Violations = 0，覆盖反射、复制、Tick 到 Reliable 路径、AI 视野入口与音效软引用 | Audit.txt |
| Scripts/Test9.py | 6 组 67/67。人机 30，猴子 16，法师 11，机械师 10。另读回 22 张纹理、12 个技能蓝图、2 个法杖、96 个草丛组件、192 个 HUD 控件 | Test9.log、12 张主图、Sequence 下 4 张补帧，全部 1920×1080 |
| Scripts/PIE7.py | 单轮双客户端专服 16 组 343/343，含视野 42、经济 42、再战 50 | PIE7.log |
| Scripts/Test8VFX.py | 双客户端专服 5 组 103/103，28 种样式、20 份贴花、45 个粒子系统，16 张主图 | Gallery.log、Phase8/ |
| Scripts/TestKeyboard.py | 50/50，16 条有效输入映射，两端均解析 G | Keyboard.log |
| Standalone 离屏启动 | 使用启动脚本的法师对机械师直开参数，附加离屏、静音和 24 秒基准测试。AI 自动施放 Q、W 和普攻，进程退出码 0 | Standalone.log |

猴子 Q 起手到命中增加 0.15 秒，W 和 E 的位移改为分帧。旧采样过早时读不到 Q 或 E 的最后一次伤害，法师领域也会漏读敌方 Q。更新 `Scripts/Test7.py` 的读取时刻，保留原有 343 项判定和数值，最终整轮无重试。专项测试还验证了机械师 W/E 施放时头部未异常偏离角色。程序化场景使用定位、属性、冷却及时间倍率控制，未验证完整自然对局、打包、弱网和整局性能。

**日志边界**　编辑器仍有 Phase 8 记录的 13 条 AutomationTest Condition failed 及旧 Rig、KiteDemo 警告。最终 Gallery.log 中 1 次、PIE7.log 红塔密集受击时 5 次 `GameplayCue.Combat.Hit` 触发 UE 单次网络更新的 RPC 限流警告。可能漏播个别瞬时飘字或音效，未提高引擎 RPC 上限。服务端伤害、视野、持续特效和终爆断言通过。离屏验收使用 `-nosound`，不代表已完成听感、物理全屏焦点或人工美术验收。

### Phase 10 头顶状态、印记与战场提示（2026-12-13）

**已有修复**　用本地提交 `54867f4` 留档法师远程 W 起跳点锚点、形态切换和机械师二段 Q 等改动及原测试。开局无锚点，锚点不跟随移动。机械师每次仅维持一个磁场目标，分别对英雄和建筑取证。

**10A**　英雄 ASC 仍在 PlayerState，非玩家单位 ASC 仍在自身。角色和建筑的 `UMobaStatusTimeline` 在权威端监听标签、GE 增删，合并同一帧的刷新事件。用 `GetActiveEffectsTimeRemainingAndDuration` 计算公开状态的结束时间和总时长，随单位复制，补足 Mixed 旁观端与 Minimal 客户端缺少的效果时长。回城、筋斗云和猴子分身使用无限 GE，由技能解除，进度按对应计时或路径长度估算。仆从寿命取自服务端实际 8 秒生命周期，包含 1 秒激活。专服在组件 BeginPlay 前移除旧屏幕血条，客户端保留原三条槽位和中心点，绑定标签与心能，读条每 0.05 秒刷新，空闲停表。法师领域的自身移动锁不遮盖霸体。

**10B**　`DA_CombatEffects` 增加朝向镜头的世界材质和地面引导贴花。命运棱镜、磁场、眩晕三星、领域护环按客户端可见时钟创建和销毁。远程 Q 沿用本机预览的射程与前向判断。只有本地主控法师且持有同一个 OwnerOnly 锚点、相距超过 220 cm 时显示指引。敌方角色离开视野时关闭相关性通道，常驻建筑在血条切换显隐时同步更新徽章、材质和持续 Cue。法师半透明飞矛与回响使用原法杖的非 Nanite 回退网格。飘字横移，避开头顶读条。

**复现**　UE 5.9 编辑器关闭时运行 `powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 10 Build`。已提交蓝图和材质，如需重建，可通过同一入口顺序运行 `10 AssembleUI Scripts/Assemble10UI.py`、`10 AssembleFX Scripts/Assemble10FX.py`。验收日志和实机截图在 `Saved/Phase10_Verification/`，Phase 9 原始回归日志在 `Saved/Phase9_Verification/Test9.log`。

| 验收 | 结果 | 证据 |
| --- | --- | --- |
| UE 5.9 MobaDemoEditor Win64 Development | 编译成功，0 错误，0 弃用警告，PIE 使用 D3D12 SM6 | EditorBuild.log、Test10.log |
| `python Scripts/AuditPhase.py 9` | Violations = 0 | Audit.txt |
| `10 Test10 Scripts/Test10Marks.py` | 双客户端专服 62/62。法师 29、机械师 19、猴子 14。PHASE10 MARKS PASS 5/5 | Test10.log，5 张 P10 主图、4 张 Detail 补图，全部 1920×1080 |
| `9 Test9 Scripts/Test9.py` | 6 组 67/67，PHASE9 SHOWCASE PASS 12/12。读回 22 张图标、12 个技能蓝图、2 把法杖、96 个草丛组件和 192 个 HUD 控件 | Test9.log |
| `10 Core Scripts/Test10Core.py` | 原 Test7 七组 124/124。forms 26、tower7 12、planes 17、rush 33、vault 12、fate 14、caps 10 | Core.log |

**验收观察**　双客户端专服检查了远程 Q 命中英雄与小兵、回响高亮、续时、远离视野和 430 cm 近距离入草。专服抽查无头顶 WidgetComponent、材质面片或指引，敌方客户端无锚点方向组件。首轮检查发现同进程 PIE 会初始化旧血条，塔楼模型会挡住信标，第二轮发现血条离开 Slate 后仍保留子控件可见标记。修正后，塔上磁场未到期时移出视野，血条、徽章、悬浮信标和持续 Cue 均隐藏，返回后剩余进度为 49.6%。还验证了仆从激活与狂暴、眩晕切换至陷地或减速、心能 20→35→60、回城切换至筋斗云及受击中断。归档的 9 张 PNG 与引擎输出逐字节一致，本机 `index.html` 可查看大图，塔上信标见 `Detail_TowerBeacon.png`。

**范围与日志**　本轮三套脚本均退出 0，合计 253 项通过。三份日志各有启动阶段既存的 13 条 `LogAutomationTest: Error: Condition failed`，和改动前 Test9 日志一致，无其他 Error 行。PIE 离屏且静音，使用定位、属性、冷却和时间倍率控制，未进行独立服务端打包、弱网、自然整局或性能验收。没有新增 GameplayTag、GE 或需手工填写的蓝图默认值。

本地提交为 `0d8b57e`（10A）、`9cd7873`（10B 与可见性修正）、`6bd6589`（回归与截图脚本）。

### UE 5.9 中文编辑器启动测试修复（2026-12-13）

**定位**　提高 `LogAutomationTest` 日志详细度，核对启动期的 434 个测试。UE 的 `LowLevelTestAdapter.h` 将失败的 `CHECK` 统一记录为 `Condition failed`。3 个 Core 测试将本地化文本与固定的英文字符串进行比较，合计产生 13 条错误。保持区域为 `zh-CN`，只将测试进程的语言改为英文时，原 434 项全部通过。日志保存在 `Saved/Startup_Verification/`。

| 引擎测试 | 中文环境修复前 | 来源 |
| --- | ---: | --- |
| FUnifiedErrorTest_CreateErrorMessage | 7 | Core/Tests/Experimental/UnifiedError/UnifiedErrorTests.cpp 第 480 行起 |
| FUnifiedErrorTest_CreateErrorMessageWithContext | 4 | 同文件第 513 行起 |
| FStructuredLogFormatTest | 2 | Core/Tests/Logging/StructuredLogFormatTest.cpp 第 267、309 行，EmitterSubheaderText、ObjectX |

**项目处理**　仅在 UE 5.9 的 MobaTools 编辑器模块里监听自动化测试开始和结束事件。针对上面三个同步测试读取引擎原生英文资源，按命名空间和源文本哈希匹配，临时使用对应的测试文本，运行结束恢复译文。未改引擎文件、语言设置、断言、测试注册或错误级别。升级引擎后需复查上游测试，兼容逻辑仅对 5.9 启用。

**复测**　`powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 10 Startup Scripts/TestEditorStartup.py` 指定中文启动，核对测试名及运行后的语言、区域和测试文本。RunPhase 的编辑器任务如遇 `LogAutomationTest: Error:` 会直接报失败，补足进程正常退出但启动测试失败的情况。

**最终结果**　Win64 Development Editor 编译成功，静态审计 0 违规。中文启动 434/434，名单与基线及英文对照一致。启动后读回简体中文语言 zh-Hans 和区域 zh-CN，以及已恢复的“空错误”、中文复数消息和坐标模板。原坐标模板的译文去掉了逗号后的空格，也会导致精确比较失败。Phase 10 的 62 项、Phase 9 的 67 项和 Test7 核心七组 124 项全部通过，截图门禁分别为 5/5 与 12/12。最终 Startup、Test10、Test9、Core 四份日志均没有 Error 级别记录。证据汇总在 `Saved/Startup_Verification/Results.txt`，同目录保留对照与最终日志。

## Phase 10B 收尾打磨（2026-12-13）

基线 `73aa7a9`。实测证据在 `Saved/Phase10_Verification/`，`Before_73aa7a9/` 保留旧图，`Comparison.png` 为新旧实机截图同区域裁切。机械师仆从投放位置略向左移，便于看清信标和底板。

- 印记随根组件平移，锚点指引根据法师根组件变换校正朝向。最终双客户端 W 采到 82 个可见样本，距预期 141 cm 偏移的平面误差均小于 0.2 cm。敌方无指引，草丛、迷雾、专服组件检查通过。处理了场景旧塔带入的警戒贴花，客户端红圈与锁定回归通过。未做固定 60/120 fps 性能基准。
- 远、近、强化普攻与狂暴已加暗底细边，形态边框随青蓝、金色切换。“无锚点”和“分裂”均为 12 号，实机 E 79.4、Q 7.0 恢复 23 号。眩晕三星改用暖白核心和琥珀边，半尺寸 70×34，叠印记时位于 Top + 20。旋转时部分星芒会经过信标后方。
- 领域粒子 0.45 → 0.36，其他 27 种风格逐项比对一致。单独缩放粒子仍有遮挡，分层截图 `Probe10B/ProbeNoFX.png` 与 `ProbeNoMesh.png` 定位到 Gideon 的 outer_ring_base。仅在项目两段动作副本中收敛环的位移和缩放，实机环骨骼 3.3 → 1.716，敌方印记露出。原始 Paragon 资产未改。通过 `RunPhase.ps1 10 Combat10B Scripts/AssembleCombatFX.py` 定向重建。
- 三次资产装配保存通过。UE 5.9 Win64 Development Editor 编译 0 错误、0 弃用警告，AuditPhase 9 违规 0。中文启动 434/434。Test10 78 项、主图 5/5 和细节 5 张均为 1920×1080，Core 7/7 共 124 项，Test9 12/12 共 67 项。追加 Test8VFX 16/16 共 103 项，28 种风格、20 张贴花、45 套粒子通过。
- 原脚本在本机实际跟随桌面输出 2048×1152。改用 `-Res=1920x1080f -ForceRes` 后，`SoloDraft.log` 和 `SoloDirect.log` 均确认 1920×1080、Fullscreen=1。选人页猴子对机械师和直进法师对猴子均通过。录制使用 `powershell -ExecutionPolicy Bypass -File Scripts/PlayMobaSolo.ps1`，可追加 `-Hero Hainuo -Enemy LiuEr`。仅自动验收时加 `-Verify`，会截图后退出。

## Phase 10B 至 10F 实战表现与回归（2026-12-13 至 2026-12-14）

保留 10B 基线 `6000de7`。本轮证据在 `Saved/Phase10_Verification/`，入口为 `index.html`，`Before_6000de7/` 保存上版截图，`Compare10B_10F.png` 展示同区域裁切。按开发者追加要求，10E 只接入纯音效。

### 实机验收

| 范围 | 观察与运行时证据 |
| --- | --- |
| 10B 复查 | 法师 W 采到 49 个指引样本，相对预期方向的平面位置误差均小于 0.2 cm。保留暗底徽章、叠标三星 Top + 20、领域粒子 0.36，另外 27 个风格保持一致。“无锚点”和“分裂”均为 12 号，E 79.4、Q 7.0 冷却数字均恢复 23 号。 |
| 10C 印记 | `M_OverheadMarkEmblem` 替代命运菱镜和磁场信标广告牌。46 像素图形位于血条上方，带控场时下沿 53，状态条 55–83，血条从 89 起。无控场时印记下移 30 像素，法师 Q 预览放大后仍留 6 像素间距。塔上信标显示 2.8s，进入迷雾后隐藏，重新显形时沿用原到期时间。见 `Detail_EchoPreview.png`、`Detail_TowerBeacon.png`、`Detail_PreDetonation.png`。 |
| 10C 等级与血条 | 双客户端观察到英雄由 1 级升至 6 级，等级位于左侧，形态位于右侧。`M_HealthSegments` 每 200 HP 一格，每五格加粗。法师远程 600 HP 三格，近战 800 HP 四格。塔只有分格，小兵和仆从无等级或分格。 |
| 10D 动作 | `AM10_Hainuo_Recall`、`AM10_Milady_Recall` 和 `AM9_LiuEr_Return` 均接入四秒回城。验证双端同步、受击打断、正常落点与筋斗云切换。两台仆从从 `Robot_Sitting` 切换到 `Robot_Running`，俯视静帧姿势差异较小，另以当前动画序列核验。无人机机身局部 Z 采样含 +4.37 和 −5.85 cm，专服模型高度偏移为零。见 `Detail_Recall_*.png`、`Detail_MechActivation.png`、`Detail_Split.png`。 |
| 10D 飘字 | 命中 Cue 传递法术标签。法师法术命中显示紫色 144，机械师的紫色 82 与橙色 147 同屏可辨。另验普通伤害 33、金橙暴击 30、绿色 +200 和金色 +45 G。普通字号 18，暴击 24，描边 2 像素。见 `Detail_Minimap_And_MagicDmg.png`、`Detail_MiladyMagic.png` 和 `Detail_Physical.png`、`Detail_Critical.png`、`Detail_Gold.png`。 |
| 10E 纯音效 | 注册表确认旧 Paragon 施法、暴击、买装等提示依赖 DialogueWaves。改用 `Assemble10E.py` 合成 29 个单声道 48 kHz SoundWave，合计 79 处绑定。项目蓝图直接依赖中无 Paragon 角色音频。保留选人至结算的 11 类本地反馈，技能不可用提示间隔 1.6 秒。未删除原音频库。试听 `EffectsPreview.wav` 是源素材串联，时间索引见 `EffectsPreview.txt`。 |
| 10F 视野与 HUD | 头像带阵营圈，入草、入雾时敌方头像消失，固定锚点菱形仅在法师方显示。三英雄选人详情展示被动与 Q/W/E，局内 Q/W/E/T 带提示。购买法书并升至 6 级后，攻击 55 → 85、法强 35 → 110、护甲 15 → 30。战绩板展示法师法书与机械师铁剑，双方各六格装备。总经济按余额加持有装备目录价，1v1 无队友助攻，A 显示 0。见 `Detail_Draft_*.png` 和 `Detail_Scoreboard_And_Stats.png`。 |

### 资产与验证记录

- `RunPhase.ps1 10 Assembly Scripts/Assemble10Final.py` 顺序执行头顶 UI、特效、领域定向重建、动画、纯音效、HUD 和旧资产检查。修复 SM6 着色器保留字后装配通过。旧引用通过注册表与脚本、源码、配置交叉检查，28 个候选包与 9 个旧标签均保留。详见 `LegacyReferences.txt`。主动加载依赖曾触发未使用的 Greystone 示例蓝图缺少旧 VR 节点，最终仅查询注册表元数据，未修改示例。
- UE 5.9 Win64 Development Editor 编译 0 错误、0 弃用警告。扩大音频硬引用检查并修正旧 `PurchaseSound` 后，`AuditPhase.py 9` 违规 0。中文启动 zh-Hans / zh-CN 434/434，三组自动化测试文本已恢复中文。Test10 四组 51、32、20、24 项，合计 127/127，主图 5 张、细节 16 张全部 1920×1080。
- `Test10Core.py` 原速双客户端 PIE 7/7，125 项通过。法师远程 W 在起跳点固定锚点，重复近战 W 保持 800 上限。机械师普通与快速 Q-Q 均生成两架子机。猴子 30 心能击退及三档控制验证通过。修正历史测试的时序假设，Q 在服务端提交后、命中前取冷却基准，六目标减免实测 0.9999999 秒。猴子 E 引导开始时直接注入按键，两类打断均返还 13.5 秒，满蓄 W 等待服务端落地命中。保留原伤害、控制、减免断言和数值容差。
- `Test9.py` 全部 12 张主图与 67 项断言通过，另存 4 张动作过程图。检查 22 个图标、12 个技能、2 种飞矛、96 个植被组件与 243 个 HUD 控件。`TestKeyboard.py` 56 项通过，双端验证 Tab 映射、按住显示、释放隐藏。四套 PIE 总计 375 项断言通过，最终装配、启动、PIE 与单人验收日志均未发现 Error 或 Ensure。
- `PlayMobaSolo.ps1` 的选人分支猴子对机械师、直进分支法师对猴子均通过 1920×1080 全屏检查，已复核 `SoloSelection.png`、`SoloDraft.png`、`SoloDirect.png`。选人分支使用实时音频设备，日志确认触发 `S10_Select` 和 `S10_Lock`。两条独立启动流程验证到进入对局，未逐事件录制声卡回放、未测固定 60/120 fps、完整自然对局或打包。原素材存在历史网格警告。
- 实施提交依次为 `245a303`（头顶表现）、`c3e07a8`（动作与飘字）、`2130946`（纯音效）、`2ad693e`（HUD 与本地事件）、`a36d36d`（装配与回归）。归档目录中的 `Results10.txt` 汇总门禁结果。

### 演示与项目复盘

使用 `powershell -ExecutionPolicy Bypass -File Scripts/PlayMobaSolo.ps1 -Enemy Milady` 从选人页开始录制。直进使用 `powershell -ExecutionPolicy Bypass -File Scripts/PlayMobaSolo.ps1 -Hero Hainuo -Enemy LiuEr`。录屏时省略自动截图退出用的 `-Verify`。建议依次展示选人详情、Q 命中及高亮、远程 W 固定锚点、E 回溯、购买装备与 Tab 战绩，再换机械师展示双机和信标。

可复盘的工程成果包括基于现有 GAS 和 PlayerState 数据驱动头顶状态与战绩、按真实视野过滤敌方信息、客户端独立动画与音效反馈、双客户端自动断言和全屏回归。实现由 Codex 辅助完成，个人职责与具体掌握范围应按实际参与情况表述。

---

## Phase 11 · 三英雄重构与云桥竞技场（2026-12-15）

### 变更与新契约

- **11A `8c6bacd`** 将共享技能、英雄基类、Attack/Q/W/E 拆到 `Hero/Common` 及各英雄目录。控制器通过当前技能对象处理按下、预览、松开和二段输入。玩家 ASC 的 Owner 仍为 PlayerState，Avatar 为英雄，非玩家单位保留自身 ASC。服务器通过 `IncomingDamage` 结算伤害。技能蓝图用 `Assemble11Arch.py` 重设父类，原有 352 个字段在首次迁移和重启后逐项比对，含机械师普攻的投射物字段。后续 11C 调整的平衡参数以 `Assemble11FX.py` 为准。
- **11B `03235b3`** 在已有压缩版地图上更新双方出生点、水晶、恢复包、外塔到 X 轴正负 5500、3400、2350、1720 cm。战斗胶囊与地面查询分离，Deck 优先，未命中时使用脚底平面交点。建筑附近按占地范围向外投影。河蟹从北侧进入巡逻，受击切换仇恨，脱战后复位。小地图以本地可见性筛选头像和野怪，建筑保留实心图标，己方锚点单独绘制。
- **11C `9cff019`** 法师远程 Q 按命中单位去重，E 半径 680 cm。锚点不提供视野。为支持倒计时，锚点有效期采用可配的 60 秒默认值。机械师 Q 两子机横向展开、合拢，末段 170 cm 淡出。E 用服务器累计伤害结算，客户端 Cue 驱动悬浮信标。猴子 Q/W 用与指示器共用参数的定向矩形，强化普攻换为弧线追击与单次重砸，E 以 0/30/60 心能对应 420/500/580 cm，击飞 0.85 秒。顿帧只调整本地动画速率，镜头震动和闪白在客户端运行，收招窗口接受移动取消。
- **11D `a80188e`** 将战斗 HUD 改成左上小地图与快购、顶部对阵栏、底部居中中控台。技能使用 UI 域动态径向材质，英雄资源以图形显示。英雄和小单位分层显示名称与印记。猴子头顶心能条 51.2 / 128，主血条与头顶血条均有 0.15 秒缓冲。同一份 PlayerState 和背包数据驱动商店和 Tab 面板。

- **11E** 新增 `Test11Overhaul.py`、`Test11Scenes.py` 与 `Report11.py`。寻路在建筑边缘遇到不可达的导航孤岛时改试有限个备选落点。小地图图标与英雄头像靠近时分开放置河蟹和锚点，用引线保留真实位置。根据首轮截图调整客户端飘字选位，让小单位整组血条和印记避开可见英雄的名称与徽标。

### 11E 复现顺序与证据

在仓库根目录逐行运行。脚本重建和保存资产会更新本地包，查看已有证据可直接打开 [本机截图索引与日志](../Saved/Phase11_Verification/index.html)。`Saved` 目录按仓库规则不入 Git。

```powershell
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Map Scripts/build_mojia_1v1_map.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Architecture Scripts/Assemble11Arch.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 SchemeB Scripts/Assemble11UI.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Effects Scripts/Assemble11FX.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Build
python Scripts/AuditPhase.py 9 | Tee-Object Saved/Phase11_Verification/Audit.log
if (Select-String -Path Source/MobaDemo/Private/Framework/MobaPlayerController.cpp -Pattern 'Hainuo|Milady|LiuEr' -Quiet) { throw 'Controller still references a specific hero' }
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Startup Scripts/TestEditorStartup.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Overhaul Scripts/Test11Overhaul.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Core Scripts/Test10Core.py
powershell -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 11 Keyboard Scripts/TestKeyboard.py
python Scripts/Report11.py
```

- 地图导航 6/6，独立 GA 父类 12/12，方案 B 和战斗特效均由 UE Python 装配并保存。初次迁移后的独立重启校验见 `Reload.log` 的 `RELOAD 352 PASS`。重建后生成的 GA 快照中已包含 11C 平衡调整。
- 测试沿用本机 PIE 专用服务器加两个客户端。部分专项镜头沿用 `show9` 的 0.32 倍测试时间采样以记录短暂的弹体阶段。游戏内顿帧只减慢本地骨骼动画。核心回归使用正常速度。
- 三处右键均在视口鼠标与目标投影误差小于 4 px 且能反投影后只注入一次按下和松开。分别检查非追击、落点高度与距离、服务器实际位移及向目标接近。测试不重试点击。键位回归使用引擎输入注入。
- 回归同步 `Test5A` 出生点和 `TestKeyboard` 站位，`Test7` 的单目标治疗场景隔离兵线。新猴子 E 覆盖各档半径内外 16 cm，验证服务端与主控预览、蓝耗、冷却、能量消耗、零甲单次伤害 336/420/504、抛空高度、0.85 秒控制、受控输入拒绝和双端恢复。
- 回归中的无人机扫射按完整航程统计单侧和双侧命中。法师领域从服务器开始冷却后取样，单次输入最多等待 0.55 秒，保留减伤、治疗、控制标签、受击、引爆和回溯校验。猴子重砸测试将非目标兵线暂时移开，校验伤害事件的数量与数值。
- 针对早期截图中的飘字重叠和金箍棒透面问题，按屏幕位置为同时出现的飘字分配空位，并更新棒身与金箍的深度遮挡和顶盖。重新执行特效装配、编译和专项采样。

### 11E 最终实机复核

逐张查看 `Saved/Phase11_Verification/` 下 22 张 1920×1080 原图。下表合并截图观察结果和 `Overhaul.log` 的运行时采样，位置与距离使用 UE 世界厘米。帧序列记录离散时刻，无法单靠静帧判断时序和手感。

| 原图（文件名前缀 P11_） | 观察与采样 |
| --- | --- |
| [01_ArchitectureAndMap](../Saved/Phase11_Verification/P11_01_ArchitectureAndMap.png) | 紧凑中路和己方外塔，脚本另核对两队四类坐标、模型缩放与独立 GA 父类。 |
| [02_ClickNearStructures](../Saved/Phase11_Verification/P11_02_ClickNearStructures.png) | 塔脚向外推出至 X ≈ −1530，角色朝目标移动。 |
| [02_Behind](../Saved/Phase11_Verification/P11_02_Behind.png) | 塔后地面投影 X ≈ −2078，指令未转成攻击。 |
| [02_Protected](../Saved/Phase11_Verification/P11_02_Protected.png) | 红方水晶仍受保护，投影 X ≈ 3165，两端路径完整。 |
| [03_RiverCrabPatrolAndMinimap](../Saved/Phase11_Verification/P11_03_RiverCrabPatrolAndMinimap.png) | 建筑、己方锚点和河蟹图标同时可见。河蟹从 (0,680) 移到约 (42,568)，小地图 UV 随后继续变化。 |
| [04_Pierce](../Saved/Phase11_Verification/P11_04_Pierce.png) | 远程穿透时前后排血量均下降，两个印记分别在小兵血条和英雄名称上方。小额飘字接近小兵条边缘。 |
| [04_Melee](../Saved/Phase11_Verification/P11_04_Melee.png) | 头像和头顶换为双刃徽记。 |
| [04_Hainuo_Pierce_Logo_Domain](../Saved/Phase11_Verification/P11_04_Hainuo_Pierce_Logo_Domain.png) | 时钟外圈展开，检测半径 680 cm，锚点视野为零。 |
| [05_Single](../Saved/Phase11_Verification/P11_05_Single.png) | 起飞时机体与施法者局部重叠。 |
| [05_Split](../Saved/Phase11_Verification/P11_05_Split.png) | 紫色双机和两路光束分开，实测最大横向间距约 192 cm。 |
| [05_Merge](../Saved/Phase11_Verification/P11_05_Merge.png) | 航迹向中央收拢。 |
| [05_Fade](../Saved/Phase11_Verification/P11_05_Fade.png) | 机体、尾迹变淡，采样间距收至 0，末段透明度系数降至约 0.336。 |
| [05_Activation](../Saved/Phase11_Verification/P11_05_Activation.png) | 两名仆从的激活细条可见，无名称或状态描述。 |
| [05_Milady_QMergeFade_UltDrone](../Saved/Phase11_Verification/P11_05_Milady_QMergeFade_UltDrone.png) | 目标上方出现磁场和盘旋信标，眩晕条在名称上方。 |
| [05_Heat](../Saved/Phase11_Verification/P11_05_Heat.png) | 悬浮信标偏小，目标闪白，多段飘字错开。旋转、升温、结算与清理见专项日志。 |
| [06_Rectangle](../Saved/Phase11_Verification/P11_06_Rectangle.png) | 青色矩形与方向可见。服务端内外对照为 Q 161 / 未命中、W 260 / 未命中。 |
| [06_Enhanced](../Saved/Phase11_Verification/P11_06_Enhanced.png) | 脚下索敌圈、目标指示与两处三段心能可见。 |
| [06_Leap](../Saved/Phase11_Verification/P11_06_Leap.png) | 客户端画面为举棒起手，棒尖延伸至画面上沿。服务端最高采样 Z ≈ 223 cm，单次伤害 135。 |
| [06_LiuEr_Rect_WukongAA_GoldenStaffUlt](../Saved/Phase11_Verification/P11_06_LiuEr_Rect_WukongAA_GoldenStaffUlt.png) | 金箍、顶盖与棒身金纹可见。目标世界坐标 Z ≈ 190 cm，单次伤害 504，立棒随后清除。 |
| [07_UISchemeB_RadialAndLagBar](../Saved/Phase11_Verification/P11_07_UISchemeB_RadialAndLagBar.png) | Q、E 扇面可辨。受击时主条约 66%，差分条仍为 100%，随后追平。 |
| [07_Board](../Saved/Phase11_Verification/P11_07_Board.png) | 两方头像、经济与各六格出装可见。 |
| [07_Shop](../Saved/Phase11_Verification/P11_07_Shop.png) | 左侧商店能分辨可购和金币不足的商品。 |

### 最终门禁结果与范围

| 检查 | 最终结果 | 本机证据（Saved/Phase11_Verification/） |
| --- | --- | --- |
| 重建与装配 | 导航 6/6，父类 12/12，UI 和特效通过 | Map.log、Architecture.log、SchemeB.log、Effects.log |
| UE 5.9 MobaDemoEditor Win64 Development | 编译成功，0 错误、0 弃用警告 | EditorBuild.log |
| 架构审计与控制器检查 | Violations = 0，控制器无三英雄类型名 | Audit.log |
| 中文编辑器启动 | zh-CN，434 项成功 | Startup.log |
| 专项 | 7 个场景，70/70，22 张原图 | Overhaul.log |
| 核心玩法 | 7 组，148/148 | Core.log |
| 键位 | 56/56 | Keyboard.log |

共 274 项 PIE 检查通过。程序运行使用本机专用服务器与双客户端，右键结果限于上述 3 个实测点。未评估独立打包、异机网络、帧率、物理键鼠焦点与声音听感。脚本使用 `-nosound`。河蟹沿用工程已有野怪外观。编辑器加载旧资产时仍提示法师原型法杖 `SWSMat` 缺少 Nanite 使用标记，可能回退到默认材质，部分 KiteDemo 网格提示需重新保存以保证烘焙一致性。这些资源未重存。

## Phase 12 · 动作、镜头、瞄准和界面打磨

### 12A · 三英雄动作系统（430764c）

- `Scripts/Assemble12Anim.py` 调用编辑器模块 `MobaHeroGraph.cpp` 重建三份 ABP。水平速度插值结合启动、停止阈值驱动 Idle、JogStart、Run、JogStop，控制和死亡分别进入 StunStart、StunLoop、Airborne、Death。死亡片段保持末帧。状态转换和蒙太奇退出使用惯性混合，UpperBody 自 spine_01 分层，DefaultSlot 承接全身动作。动作按实际原始长度裁剪，常规淡入 0.09 秒，退出 0.21 秒。
- 24 份 AM12 蒙太奇采用工程原库动作。带判定的片段由 `AnimNotify_SendGameplayEvent` 发送对应 Event.Combat 标签。服务端核对来源蒙太奇并执行一次，通知缺失时额外等 65 毫秒再走兜底。涉及突进落地时还要等位移完成。伤害沿用 GAS 与 IncomingDamage，持续反馈沿用 GameplayCue。
- Gideon、Wukong 使用各自已有的布料资产。位移状态变化和位置跳变时重置布料。三名角色的现用骨骼网格均未配置原生后处理动画蓝图，机械臂、尾部和肩甲用图内骨骼控制补充运动。校准法师法杖挂点并在编辑器里关闭该小型原型件的 Nanite。草丛隐藏和闪白走覆盖材质，保留角色原有材质槽。

| 英雄 | 动作 | 原库片段 | 时长与判定时间（秒） |
| --- | --- | --- | --- |
| 猴子 | 普攻三段 | Primary_Melee_A/B/C_Slow 和对应 Recovery | 各 0.815，0.24 判定 |
| 猴子 | 强化普攻 | Jump_Start → Primary_Melee_D_Slow | 0.78，0.26 发出接触通知 |
| 猴子 | Q | Primary_Melee_E_Slow | 0.72，0.24 判定 |
| 猴子 | W | RMB_Targeting_Start/Loop → Q_Flip_Fwd → Primary_Melee_C_Slow | 蓄力后突进 0.65，0.38 通知 |
| 猴子 | E | Cast | 0.95，0.34 判定 |
| 法师 | 移动 | TravelMode_Hover_Idle/Fwd 或 Idle 和 Jog_Fwd 起跑、跑步、停止 | 由远程态标签切换 |
| 法师 | 普攻 | Primary_Attack_A/B_Medium、Primary_Attack_C_Medium 和 RMB_Cast | 远程 0.78、近战 0.76，0.24 判定 |
| 法师 | Q | PortalBlast_Start/Loop、CosmicRift_Execute | 远程 0.82、近战 0.85，0.26 判定 |
| 法师 | W | Torn_Space | 0.58，0.15 起跳，位移 0.28 |
| 法师 | E | Blackhole_Start/Loop → UnderTow_Recall | 起手 0.55，领域 1.50 通知，回溯 0.60 |
| 机械师 | 普攻 | LMB_Fire_A/B/C_Slow_V1 | 各 0.78，0.24 判定 |
| 机械师 | Q | Ability_Q，二段上身指挥用 LMB_Fire_B_Slow_V1 | 0.78，0.22 发射，二段 0.44 |
| 机械师 | W、E | 两段独立剪辑各用单一 Cast | W 0.65，0.22 投放。E 0.82，0.26 标记 |

### 12B 至 12D

- `25ffc44` 将进局和最远臂长设为 2100 cm。命中时在相机平面衰减振动，重击叠加 FOV 脉冲。拖小地图期间右键走地面投影，松手或丢失捕获后按 Y 键锁定状态决定是否回弹。主控端每 0.21 秒检查待机索敌，排除草丛、硬控、回城、寻路和其他施法，沿用正常普攻和服务器校验。
- `73f8062` 将瞄准层、强化索敌和锚点导向改用本地 Plane。每对材质共享同一位置、尺寸、朝向，主层正常深度测试，透视层只画极淡边缘。桥面 Deck 及其可见铺装保留地面贴花，建筑、角色和装饰关闭接收。既有命中和预警地效独立于瞄准预览。
- `913b569` 保存 15 张 GPT Image 源图及提示词（`Art/Phase12`），由 UE Python 导入 `/Game/Assets/UI/Art`，装配选人页、小地图和方案 B 战斗 HUD。手绘底图通过 11 处地标校准采样，红方旋转 180°。左中快购沿用服务端推荐购买。死亡时隐藏头顶组件，屏幕中上横幅和头像统一读取服务器复活时刻。

### 12E · 实机复核和回归（2026-12-15）

- 重建顺序为 `Assemble12Anim.py`、`Assemble12Indicators.py`、`Assemble12UI.py`、`build_mojia_1v1_map.py`。3 份 ABP、24 份蒙太奇、7 对指示器材质、15 张贴图和 6 条地图导航路径通过。UE 5.9 Win64 Development Editor 编译 0 Error、0 弃用警告。`python Scripts/AuditPhase.py 9` 输出 `Violations = 0`，另查控制器没有具体英雄引用。中文环境编辑器冒烟 434 项通过。
- 再次进局复核后，猴子 W 用前翻接横斩，去掉会把棍子伸出屏幕的 RMB_Push。红方两层门楼绕同一基点压低，避免挡住出生点。两名英雄近身时让上方血条避让，下方若有印记则留出额外空间。小兵血条等比缩至 57%。快购改用竖向卡框取样。
- `Test12Polish.py` 以一台 PIE Dedicated Server 和两个客户端执行五组检查。选人和地图 38 项、猴子 28 项、法师 21 项、机械师 21 项、草丛自动攻击与复活 13 项，共 121 项通过。猴子 Q、W、跃击分别采到 127、110、70 帧，四个棍身骨骼点距角色原点最远约 182、260、333 cm。重击采样含 31.08 cm 水平位移、FOV 收缩 1.90° 及回零记录。十种蒙太奇的服务端通知均有对应日志。
- `Saved/Phase12_Verification/` 下 P12_01 到 P12_05 的 26 张 1920×1080 截图已逐张查看。选人正文、左中竖排快购、双方地图旋转、河蟹、六组建筑遮挡、三英雄动作、双端击飞、草丛与复活切换均有实机图。指示器主体在建筑下，浅色底座上的辅助描边很淡。复活横幅与底部头像同期读数为 5，头顶组件已隐藏。
- 单次伤害、冷却和按键探针在测试实例关闭待机普攻。草丛专项单独检验两端的默认开启状态。法师 W 加速从服务端落地获得标签起算，检查 2 秒持续期和移速 534 → 445，实测 2.019 秒。猴子 W、Q 改为等待实际接触事件，仍校验次数、数值与时限。
- Phase 11 回归重新验证 12 份 GA 的原生父类、地图坐标与塔体尺寸，4 组 PIE 共 70 项通过。逐张查看了 `Saved/Phase12_Regression11/` 的 22 张图，保留 Phase 11 原有截图。猴子旧回归的 Leap 画面落在起手阶段，空中姿态见本次专项 P12_04_LiuEr_Leap。
- `Test10Core.py` 七组共 149 项通过，`TestKeyboard.py` 双端键位与操作 56 项通过。四套实机测试合计 396 项。`python Scripts/Report12.py` 逐项检查本地构建、审计与 PIE 日志、截图名单和 PNG 尺寸，生成 `Saved/Phase12_Verification/index.html`，可点击查看原始截图和日志。`Saved` 中的运行证据保留在本机。
- 验证范围为同一编辑器进程的离屏 PIE。按键通过引擎输入注入，未测试实体键盘焦点、音频回放、独立打包进程或公网延迟。较早的测试在河蟹和机械仆从刚出现时捕捉到短暂灰色材质，机械师 W 初帧地效曾呈方块，巡逻和投放后续帧正常。仍有 Paragon 旧 Rig 重定向引用及 KiteDemo 静态网格建议重存的加载警告。截图和骨骼采样只能证明所测时刻。

## Phase 13 · 走 A、立棍和三英雄立体特效（2026-12-16）

- 动工前分段查看了[猴子实机](https://www.bilibili.com/video/BV1ZZJG6SEJR/)和[法师实机](https://www.bilibili.com/video/BV15N41177C5/)，重点逐帧对照立棍、跃砸、投矛、锚点与展开结界。动作使用本工程的 Paragon 资源，保留猴子强化跃击一棒和原地击飞。
- 13A（`1ce1db8`）将本地寻敌轮询调整为 0.08 秒。A 保存终点，按视野、草丛、攻击距离和单位优先级选敌，失去目标后继续走。普攻前摇期间允许瞄准。确认其他技能或地面移动时处理交接。主矛和回响共用水平飞行校准。实测原型网格的长轴与矛头在局部 +Z，故用 `make_rot_from_z(+X)` 对齐，验证世界方向和连续帧位移。
- 13B（`501c196`）把 24 个动作改为单序列。猴子蓄力用 `RMB_Evade_Pose_C`，双脚骨骼点驱动支撑棍高度。W 松手时固定起点、方向与心能倍率，基础区间为前方 160 到 540 厘米，Q 保留 0 到 410 厘米。法师 E 使用 `PortalBlast_Start`，起手后轻微浮动。动画衔接保留惯性混合。
- 13C（`293c583`）更新 7 对贴地指示器材质，保留主层深度测试和极淡的遮挡轮廓。机械师 Q 显示单箭头，猴子强化攻击显示细金色虚线圈和目标准星。
- 13D（`79d4912`）由客户端表现和 GameplayCue 驱动实例化网格。猴子用岩阵、抛射碎石、尘浪和直线石脊，法师用穿透碎晶、双星环锚点和半径 680 厘米的穹顶，机械师用双喷口、合流脉冲、空投光柱、三环磁场核心与电弧内爆。视觉实例无碰撞，不参与服务端命中。
- 13E 导入 GPT Image 生成的五枚透明微标并绑定到战斗 HUD。原图和生成提示保存在 `Art/Phase13/`。选人卡片及详情改为“腾跃重击 · 立棍跃砸”和“震地棍 · 震地击飞”。根据首轮实机图调整了浮空时的血条、指示器对比度、岩阵与烟尘层次、磁场核心位置。通过编辑器复制并配置了岩石专用实例化材质。法杖聚能用跟随杖端的晶体和光环显示。
- 重建时依次运行 `Assemble13Spear.py`、`Assemble12Anim.py`、`Assemble12Indicators.py`、`Assemble13FX.py` 和 `Assemble13UI.py`。后两项分别写入最终飞矛材质和 HUD 资源。历史单次攻击测试在首击动作开始后用 S 结束攻击移动，避免重复攻击污染后续伤害或回城检查。Phase 11、12 回归图单独保存，避免覆盖原验收目录。
- UE 5.9 Win64 Development Editor 重新编译通过，0 Error、0 弃用警告。架构审计 `python Scripts/AuditPhase.py 9` 为 `Violations = 0`，控制器无具体英雄引用。中文编辑器启动检查通过 434 项。
- `Test13FeelAndVFX.py` 四组分别通过 15、12、28、12 项。实测走停后约 65 ms 起手，草丛不出手，按住 Q 时普攻两段为 55 和 25.8，松开后 Q 结算 143.75。A 遇敌停下、脱离后向原终点继续行进。主矛 23 组、回响矛 14 组有效位移，长轴与飞行方向点积最低约 1.000。锚点视野为 0，领域半径 680 cm，杖端晶体随浮动缩放。
- 猴子 W 测试采样时因心能放大，预览偏移约 166.67 cm、长度约 395.83 cm。距起点 97 cm 的目标零伤害，335 cm 的目标受 260 点伤害并眩晕、陷地。Q 从 0 开始并命中 120 cm 处目标。双脚骨骼点距棍顶垂直误差约 2.19、5.81 cm。Q、W 各有 8 块石脊。大招记录 14 块巨岩、24 块飞石和 26 个尘团。机械师的双喷口、合流、光柱、三环电弧、内爆及清理均有检查。
- 逐张查看了 `Saved/Phase13_Verification/` 中 14 张 1920×1080 原图。血条已让开立棍，岩石可见表面纹理，核心在目标右上方，选人卡及详情清楚可读。俯视角下披风部分遮脚，近身时模型遮住部分碎晶和石脊。穹顶下缘部分被 HUD 挡住，空投截图记录了光束下降阶段。图注写在 `Scripts/Report13.py`。
- Phase 12 共 121 项通过。猴子 Q、W、跃击各采样 172、173、122 帧，最远棍身骨骼点约为 182、320、243 cm。跃击只结算一次 135。完整保留单击时间窗口，持续攻击移动另由 Phase 13 验证。Phase 10 核心玩法共 149 项，双端按键和输入操作 56 项通过。
- Phase 11 通过 7 组门禁，4 组 PIE 共 70 项。机械师磁场核心用连续帧验证位移、朝向和蓄能变化，避免旋转后首尾位置重合导致误判。176 个样本中最大位移约 22.60 cm，缩放 2.25 → 2.81。五套 PIE 共通过 463 项。运行 `python Scripts/Report13.py` 生成 `Saved/Phase13_Verification/index.html`，已检查本地 13 份日志和 62 张图片链接，含 Phase 12 回归图 26 张、Phase 11 回归图 22 张。
- 证据来自同一编辑器进程内的离屏 PIE 专用服务器与双客户端，部分动作以 0.32 倍速采样。按键由引擎注入。尚未验证实体键盘焦点、独立打包、公网延迟和高密度战斗性能。旧 Paragon 重定向 Rig 引用及部分 KiteDemo 网格建议重存的加载警告仍在。截图和骨骼采样只能说明测得的画面和轨迹。

## Phase 14 · 猴子连招、落脚前劈、水晶反击与兵线避让（2026-12-16）

- 14A（`bc19e4f`）新增 Enhanced Input 动作 `IA_ManualStrike`，F 在射程内优先锁英雄，A 继续执行攻击移动。主控端保存最新输入 0.22 秒。普通攻击仅在早期允许主动走位撤回，强化跃击保护到落地。W 与强化跃击的移动时间分别为 0.38 和 0.32 秒。命中后允许衔接，技能交接时保留 0.45 秒自动普攻保护。
- 14B（`fbbcf65`、`cfd23a6`）9 对贴地材质覆盖钴蓝常规指示、琥珀蓄力、虚线引导和落脚十字。W 落脚在矩形靠近角色的短边中点。鼠标调距时整块前移，碰撞扫掠考虑跃起高度。服务端从实际落脚点向前劈，碎石脊与伤害使用相同方向和长度。Q 仍从脚下起算。地图重建沿用原有石板材质参数和光照。
- 14C（`873678e`）外塔和水晶共用防御基类，水晶保留 `Unit.Structure.Nexus`。只有外塔采样生命并提供回溯。水晶射程 820 厘米、发射高度 315 厘米、间隔 0.95 秒。蓝红双方在外塔存活时各对零护甲测试英雄打出三次 155，能反击小兵。法师开大后受伤水晶生命保持 3416.67。
- 14D（`934c72e`）建筑目标改为扇形边缘投影，启用 RVO，部署前检查出生位置空闲且与中路连通。重建 `L_Mojia1v1`，两侧塔、水晶和走廊等 46 个探针到中路的路径全部完整。追加处理越过的路点和绕行方向上的友军。自上次实际位移 20 厘米起计，持续约 0.8 至 1 秒无进展时触发绕行。
- 14E 专项用独立服务端和两个 PIE 客户端执行 `Scripts/Test14ComboAINexus.py`，共 47 项通过。W → F → Q → F → E → F 的服务端伤害依次为 260、135、161、135、420、135，五段间隔 0.326、0.264、0.333、0.360、0.333 秒。W 初次着陆误差约 0.43 厘米，两个贴塔方向均不足 0.3 厘米，越过的身后目标没有受到伤害。
- 交通场景提高了测试单位生命上限，避免被动召唤替换原本的五只 W 仆从。每 0.1 秒记录水平位移和服务端攻击次数，排除出生激活期和已实际出手的攻击间隔。外塔旁跟踪两波 6 兵与 5 仆从 3.45 秒，水晶前跟踪 6 兵 3.5 秒。两段均未发现超过 1.6 秒无位移进展且未攻击的单位。
- 肉眼检查 `Saved/Phase14_Verification/` 下全部 9 张 1920×1080 实机图。落脚十字和前劈区域清晰，披风遮住部分脚部。连招图为第 5 击，蓝水晶光弹覆盖部分激光线，兵线中靠草丛的单位有局部遮挡。逐图说明见 `Scripts/Report14.py`。
- UE 5.9 Editor 编译通过，0 Error、0 弃用警告。`python Scripts/AuditPhase.py 9` 为 0 违规，中文编辑器启动测试通过。五套历史回归依次为 Phase 13 共 71 项、Phase 12 共 121 项、Phase 11 共 70 项、Phase 10 共 149 项、键盘映射与操作共 58 项。加上专项共 516 项。历史 W 测试按前劈规则分别测量落脚点前后及矩形侧边，保留原伤害与越界断言。蓝红双方的 F 都映射到主动锁敌。
- 在工程根目录运行 `python Scripts/Report14.py` 生成 `Saved/Phase14_Verification/index.html`，已复核 13 份日志和 71 张图片链接。除专项 9 张原图外，历史回归图 62 张进行了文件完整性及分辨率检查。测试范围为单进程双客户端 PIE，未执行独立服务器打包或公网延迟测试。

## Phase 15 纯战斗音效与立棍披风 · 2026-12-16

- 15A 通过 UE 5.9 编辑器工具创建 5 个 SoundClass、3 个衰减、2 个并发组和 1 个混音。英雄重击时兵线总线降低约 4 dB。GameState 仅在可播放声音的客户端预载音效，游戏运行时 24 个音效字段均为软引用。战斗命中按发射物、技能、攻击方和建筑材质选择声音。
- 15B 从 7 个 CC0 包选取竹棍、干叶、金属、岩石、玻璃、硬币和电子效果。原包链接、摘要及分轨见 [音频许可台账](Audio_Licenses.md)。未使用音乐、播报、英雄人声或气声。运行 `python Scripts/Build15Audio.py` 可重建源 WAV，运行 `python Scripts/Test15Waves.py` 可重建波形报告。177 条 48 kHz 单声道 16-bit PCM 的最高峰值为 −1.41 dBFS，整段 RMS 为 −20.35 至 −17.99 dBFS。标枪命中前 100 ms 的 3–6 kHz 能量占比约 66%–91%，巨棍大招的 40–60 Hz 能量占比约 21%–40%。
- 15C 运行 `Scripts/Assemble15Audio.py` 装配 70 个 SoundCue，每组含 2–4 个变体。重新打开编辑器验证音轨、调制、随机节点、衰减、并发及蓝图默认值。旧 S10 素材保留，蓝图对旧音效的引用为零。持续音由 GameplayCue 管理，在不可见、移除、回收和结束时释放。
- 15D 同机位对照发现单次布料重置后仍会出现肩部折角。立棍时使用披风骨骼蒙皮，抬升和结束时重置布料，落地、被打断或回收后恢复此前的模拟权重。已肉眼复核 `Saved/Phase15_Verification/P15_01_LiuEr_PoleStand_CleanCloth.png` 1920×1080 截图，肩后没有悬空三角尖刺，披风下摆仍遮住部分脚面。Phase 13 的两次脚掌与棍顶位置检查均通过。
- 15E 编译通过，0 Error、0 弃用警告，`python Scripts/AuditPhase.py 9` 为 0 违规，编辑器启动检查通过。带音频的双客户端 PIE 专项共 45 项，客户端记录 50 种声音的 303 次组件创建，服务端 10 次采样均为零。五只 W 召唤的仆从通过编辑器探针同帧提交 5 次命中请求，音频线程接纳 1 个声部，随后归零。组件创建计数包括被限流的请求。领域与磁场循环音都验证了实际启动和释放。
- 历史回归全部通过。Phase 14 为 47 项、Phase 13 为 71 项、Phase 12 为 121 项、Phase 11 为 70 项、Phase 10 为 149 项、键盘操作为 58 项，共 516 项。加上专项合计 561 项。历史场景沿用静音参数，声音触发与并发由专项测量。通过 `python Scripts/Report15.py` 可生成 `Saved/Phase15_Verification/index.html` 并复查日志、波形指纹和 71 张历史截图的完整性及分辨率。报告支持中文关键词和原 WAV 试听。测试范围为单进程双客户端 PIE，未做独立打包或公网延迟测试。

## Phase 16 猴子动作重塑 · 2026-12-16

- 基线为 Phase 15 的 `8dee2d1`。16A（`f55a3d7`）通过 UE 5.9 动画数据模型只读采样悟空原库 170 条序列，30 Hz 组件空间轨迹、峰值、随动、朝向及原片路径在 `Saved/Phase16_Verification/WukongAnimProfile.json`。支撑脚推算 Jog_Fwd 偏角 −2.79°，左右战斗跑分别约 42° 和 −48°，保留前跑。
- 16B（`85f2df0`）在猴子目录生成七条 `AS16_*` 副本。普攻 A/B/C 使用原库前三段慢速动作，Q 取 LevelStart 第 78 至 98 帧的转身挥落。跃击、W、E 取 Q_Slam 的双手下砸，分别做高举、离棍后展和竖直顿地。通过带连续一阶导数的单调三次插值将时间锚点烘焙至 150 Hz。七个单片段 Montage 的淡入为 36–44 ms，淡出为 140–180 ms，保留原命中事件与时刻。W 蓄力使用原有 0.74 秒 AS13 循环。三英雄图及绑定按脚本重装，法师和机械师沿用原片与混合参数。
- 16C（`10b48d3`）主控端预测非蓄力分段动作，复制确认时跳过已在播放的同一动作。取消或拒绝时清理预测，模拟代理按复制播放。位移与命中仍由服务端执行。正常抵达或距可走地面不超过 18 cm 时恢复行走，悬空中断保留下落。
- 16D 实战检查发现骨骼空间距离不足以约束 1.33 倍模型和离棍高度。缩短前劈伸长段，离棍初段调整举棍角度，以双骨 IK 烘焙握点，收势棍尾从身侧经过。猴子播放 Montage 时使用蒙皮披风，结束恢复模拟并重置，立棍 GameplayCue 仍独立恢复混合权重。E 巨棒近缘对齐握点，特效轴心沿出招方向前移 146 cm，地形不适合时回落原点。击飞、岩阵和施法者中心保持原位。
- `RunPhase.ps1 16 Build` 通过，0 Error、0 弃用警告。静态审计 `python Scripts/AuditPhase.py 9` 为 0 违规，中文启动与新进程资产回读通过。单进程双客户端 Dedicated Server PIE 的猴子专项通过 43 项。以 0.32 倍速的游戏时钟计，强化普攻首次观察播放为 9.07 ms，复制确认后无回跳。跃击与 W 在命中后各连续采样 10 帧，服务端、主控端和模拟代理均未出现 Airborne 闪切。七招实测峰值最大偏差 4.82 ms，棍端距网格原点最大 324.58 cm，距角色中心最大 360.03 cm。
- Phase 15 的持续 A 订单曾抢到 E 的测试时机。改为观察到第三次出伤后停止追击，断言四次伤害分别匹配跃砸、强化、普通、顿地。复测得到 260、135、60、336。音频 45 项通过，两个客户端记录 50 种声音、288 次组件创建请求，服务端 10 次抽查均为零。Phase 14 连招间隔为 0.327、0.243、0.344、0.341、0.334 秒。Phase 14 至 10 和键盘分别通过 47、71、121、70、149、58 项。历史合计 561 项，加专项共 604 项。
- `python Scripts/Report16.py` 生成 `Saved/Phase16_Verification/index.html`。逐张复核 7 组三连帧、1 张立棍和 1 张首次命中对照，共 23 张 1920×1080 原图。未见明显自身穿模或肩后布料拉丝，近身跃击时双方轮廓局部重合，立棍下摆遮住部分脚面。早期普攻 A 和末轮 Q 命中图中目标脚下短暂出现浅绿色方片，随动时消失，原因未定。截图仅代表采样时刻，未做独立进程打包或公网延迟测试。
- 猴子立棍外观复修（基于 `ad6d70b`）。W 支撑和 E 巨棒共用 `SM_CinnabarStaff` 与 `M_CinnabarStaff`，由 UE 编辑器运行 `Scripts/BuildGoldenStaff.py` 生成并绑定。单个静态网格带倒角金箍和凹面端盖，受光材质区分漆面、金属与暗纹。原版手持棍仍随角色骨骼显示，E 近景左侧能看到它。未修改原库。用 `RunPhase.ps1 16Staff` 分别执行 Build、Bind Scripts/BuildGoldenStaff.py、Action Scripts/Test16LiuErAnim.py。编译通过，审计 0 违规，双客户端 PIE 七招 43 项通过，另检查客户端网格、材质、碰撞、W 脚部落点及服务端无表现模型。实机对照见 `Saved/Phase16Staff_Verification/index.html`。

## Phase 17 兵线与野怪行为树、耐心和碰撞 · 2026-12-17

- 基线 `d8133cc`。17A（`d9b1a44`）注册 `ECC_MobaCreep`。英雄与活体单位重叠，小兵、仆从和野怪互阻，地形与建筑阻挡位移。战斗、弹道、草丛等查询覆盖两种活体通道，技能预测和实际飞行只扫地形和建筑，排除玩法触发体。
- 17B（`5dff37f`）在 `/Game/Blueprints/AI/` 装配 `BB_MobaMinion` 和 `BT_MobaLaneMinion`。近战兵、远程兵、机械师机械仆从和猴子分身使用同一棵树。服务端定期刷新目标，路点只向前推进，攻建筑时向边缘扇形投影。失去控制权时停止树并解绑受击委托。
- 17C（`7d43e40`）河蟹与精英怪绑定 `BB_MobaNeutral` 和 `BT_MobaNeutralCreep`。首次出生锚点固定，领地半径 520 cm。服务端复制耐心、可见性及返航状态。耐心归零后清除控制、拒绝追击和追加伤害，返航途中回血，到点恢复满血满蓝。`WBP_OverheadHealthBar` 在血条下方显示 128×4 的耐心条，低耐心变色，归位折叠。
- 17D 使用 `RunPhase.ps1 17 Bind17 Scripts/Assemble17AIAndUI.py` 通过 UE Python 与 MobaTools 保存资产，再用 `Readback17` 启动独立编辑器校验图节点、观察器、六个蓝图默认值与控件。解决了旧地图触发盒阻兵、RVO 反向速度、塔边拥堵和贴塔 W 落地后被推离预览点的问题。塔基预留落脚空间后，两方向误差 0.016 / 0.047 cm，原要求小于 5 cm。两波兵与五只仆从推塔检查为 11/11，水晶前 6/6。2A1A3A 最大间隔 0.357 秒。
- 回归复测记录。Phase 12 首轮镜头收缩采样只有 0.64°，未改镜头代码或断言，重跑首次采到 1.95° 并归零。此项对帧时敏感。Phase 11 旧取样跨越河蟹折返点，净位移过小。在 `Test11Scenes.py` 增加真实回程速度和方向检查，再用相同 0.67 秒窗口和 0.003 下限测得小地图 UV 位移约 0.013。
- 最后一轮双客户端专服 PIE，`Test17AIBTPatienceCollision.py` 三场共 47 项通过。两波兵正常交锋，机械师 W 召出两只仆从，脚本清红兵并在外塔首次真实掉血后补刀。清兵后未传送任何单位。3 名蓝兵各采样 81 次，2 只仆从在存活期各采样 59 次，X 坐标按厘米记录未倒退。外塔掉血 113.15、水晶掉血 35。专服检查时音频组件与 WidgetComponent 均为零。
- 首次复测河蟹在远岸拉怪时丢失客户端副本，改为等待近岸折返后再触发，保留视野规则。最终巡逻最远 443 cm，在离出生点 227 cm 处开始接敌。客户端耐心连续降到零，从拉怪开始计时 2.639 秒。返航中补击未扣血，血量从 384.55 恢复到 680，距初始出生点 18.98 cm 时确认满血满蓝、耐心条折叠。实测英雄穿过两方小兵和敌方英雄，塔和桥边仍阻挡。6 只小兵密集布置下猴子强化普攻、W 对法师各单次完整结算 135 / 260。
- 最终运行 `RunPhase.ps1 17 Build` 通过，0 Error / 0 弃用警告。`python Scripts/AuditPhase.py 9` 为 0 违规。`TestEditorStartup.py` 通过。历史回归 604 项全过，分别为 Phase 16 动作 43、Phase 15 音效披风 45、Phase 14 连招与 AI 47、Phase 13 手感 71、Phase 12 表现 121、Phase 11 改造 70、Phase 10 核心 149、键盘 58。`Verify15Voices.py` 覆盖 50 种音效、332 次客户端创建请求，10 次专服音频组件检查均为零。
- `python Scripts/Report17.py` 生成 [验收画廊](../Saved/Phase17_Verification/index.html)。逐张查看 6 张专项原图及 95 张历史回归图，均为 1920×1080。推塔、攻水晶、琥珀耐心条与归位隐藏、两次穿兵出伤均可辨。首张外塔血条左端被比分栏局部遮挡，密集落点处英雄和兵模局部重叠。历史回归 P16 首次接触、Q 命中时仍可见先前记录的浅绿色方片。此次为编辑器双客户端专服 PIE，未做打包或公网延迟验收。

### 猴子首次命中贴花复修 · 2026-12-17

- 问题已定位。PIE 首次绘制普攻 `GameplayCue.LiuEr.Strike` 的 `M_SunImpact` 以及 Q 命中后 `GameplayCue.LiuEr.Sunk` 的 `M_SunSigil` 时，着色器尚未就绪，UE 短暂投影 `DefaultDeferredDecalMaterial` 的浅绿网格。关闭贴花后网格消失，在同一冲击圈上临时指定引擎默认贴花材质可复现。原版抓帧与对照见 [实机对照页](../Saved/PhaseHit_Verification/index.html)。
- 在可渲染的编辑器客户端进入游戏时，通过战斗表现配置找到这两张贴花，按需调用 `EnsureIsComplete()`。实测专项启动两项合计约 183 ms，冷缓存耗时可能更长。命中路径、持续状态、原材质和粒子均未修改。专服跳过，已烘焙版本不编入该预热逻辑。
- 复测用 `RunPhase.ps1 Hit Build`、`python Scripts/AuditPhase.py 9`、`RunPhase.ps1 Hit Contact Scripts/TestLiuErHitDecals.py` 和 `RunPhase.ps1 Hit Action Scripts/Test16LiuErAnim.py`。专项在新进程中验证攻击方和受击方原贴花与粒子、Q 岩脊及单次结算。22 项通过，24 张实机抓帧逐张检查未见网格。固定视角目标区域的浅绿色近色像素，首击由 14641 降至 12，Q 由 20387 降至 3。图像检查由 `VerifyHitDecals.py` 自动执行，依赖 Pillow 和 NumPy。
- 编译 0 Error、0 弃用警告，审计 0 违规。七招动作另开进程复测 43/43，23 张动作图未见浅绿色方片。金色冲击圈、火花拖尾、受击闪白、Q/W 岩脊、立棍与大招岩阵仍可见。验证范围为编辑器双客户端专服 PIE，未做打包测试。

## Phase 18 装备合成、D 键恢复与英雄行为树 · 2026-12-18

- 基线 `9e25114`。18A（`27c68cb`）把商店收至 4 件基础装、3 双高级鞋。保留旧 ID 和非在售资产。客户端展示与专服扣款共用配方报价，单个材料实例最多抵一次。仅专服改钱和 GE，先检查旧句柄，成装效果应用成功再批量移除材料，按首个材料槽插回。锋刃战靴实付 150 金、卖出 525 金，攻击和移速只保留 +35 / +70。满 6 格用疾行靴补 430 金换磐石战靴，仍为 6 格。同时抵扣布甲则补 150 金，背包只占 5 格。法系快购与机器人也验证了星纹法靴。三双鞋和恢复的图标源及提示词在 [Art/Phase18](../Art/Phase18/)。
- 18B（`0c37dba`）为三名英雄装配 D 键、45 秒冷却与绿色持续 Cue。专服每秒恢复 7% 生命和 5% 法力，共 4 跳。头顶与底栏均按真实生命和剩余恢复量绘制。法师实测 300 + 168 → 342 + 126，右端保持在 468 / 600。敌方普攻扣 56.52 时同步清除服务端状态和预览，两端隐藏且没有后续跳血。另测满血回蓝、移动、小兵、野怪、建筑、敌方仆从、死亡和结算。HUD 由 `OnPossessedPawnChanged` 接管客户端复制时的重新绑定，销毁时对称解绑。加深条底、避免生命上限变化产生假伤害拖尾，治疗飘字在生成时避开附近可见血条与标记。首轮在推塔图发现伤害数字上浮后钻进比分框，改为预留上浮空间，镜头移动时修正边界，在拥挤场景核对实际绘制坐标。
- 18C（`2e14f2f`）在 `BP_MobaGamemode` 配置 `BB_MobaHeroBot` / `BT_MobaHeroBot`，服务端每 0.18 秒评估，10 个键、4 个分支，树停止后清理延迟释放计时器。修复编辑器自动选错黑板、贴脸时连续攻击挤占走位时机、猴子 W 落点过远。三场 SoloBot 覆盖避塔和水晶、血包与 D、两者均不可用时回城、补刀、合成、远程后撤和三套技能。仆从在水晶背后按最近建筑兜底。实测装饰骨骼碰撞曾让它们停在射程外约 9 cm，已通过编辑器关掉两侧装饰碰撞，保留 125 cm 战斗胶囊和静态阻挡。首次攻击水晶由 4000 降至 3861.5。建筑血条夹紧后与比分框留有 9 px 间距。
- 18D 先用 `Assemble18WrapUp.py` 保存，再在独立编辑器用 `Readback18` 校验，含两个 UMG 层级、输入、三套启动 GA、7 个配方与 GE、行为树和地图。测试中通过编辑器专用工具在临时经济配置下隔离被动金币，以真实按键、商店、AI、伤害和复制做断言。构建 0 Error / 0 弃用，`AuditPhase.py 9` 为 0 违规，中文启动通过。6 场专项 105 项通过，Phase 17 至 10 和键盘依次为 47、43、45、47、71、121、70、149、60，历史合计 653，加专项共 758，另有布局 64 项。2A1A3A 最大间隔 0.352 秒。音效 50 种、313 次客户端请求，10 次专服音频组件抽查均为零。
- `python Scripts/Report18.py` 生成[验收页](../Saved/Phase18_Verification/index.html)、统计和原图散列。复看专项 13、布局 10 和历史 101 张 1920×1080 画面，另核对 3 个视角的虚血像素。底栏 55% 处由 RGB (139, 211, 187) 变回 (24, 38, 43)。水晶会挡住攻击方镜头中的仆从，补拍了防守方小地图视角。专项补拍时把猴子跃起的棍尖收入镜头。首轮历史推进曾在仆从到期自爆同帧观察到 178.67 点水晶伤害，测试无法证明有活着的攻击者。现将这一笔另记，要求存活单位在 730 cm 内、黑板锁定建筑、攻击次数增加且建筑再扣血，保持 23 秒时限和轨迹检查。复测命中同一竞态，水晶先掉至 3821.33，近战与远程兵在 281 和 621 cm 锁定它，随后掉至 3798。密集推塔取样中 12 组飘字均避开比分框，密集落点仍有模型局部重叠。猴子现场动作峰值最大误差 8.99 ms，未复现首次命中浅绿方片。 该轮为本机编辑器专服 PIE，未注入丢包、不代表打包性能。

## Phase 19 · 2026-12-18 · 同一柄神杖、连续曲面和接触帧

- 19.0 以 `c7595f8` 为基线，先检索公开的棍击、变形态、机械召唤实机参考，再拍 24 个 1080p 机位。逐图所见、来源、测量口径、逐项扣分和返工前后的区别见[视觉参考和评分](Phase19/Visual_Reference_And_Scorecard.md)。不导入外部游戏资产，不改 Paragon 原始动画。
- 19A（`fa52e60`）扫描两套骨架 304 个序列，在本地 18 条移动、状态和 16 条出手副本上调整右臂、腕和 15 个指节。客户端武器 Cue 与动画工具共用掌心坐标。两种形态的法师在同一持物组件上切换星晶与光锋，机械师拥有独立紫金权杖，猴子根据 30、60 心能和强化状态切换两端焰芒。
- 19B（`d920870`）移除旧 `MobaActionFX` 和调色板里的短棒、旧分身字段。编辑器生成 160°、318°、180° 曲面和交叉面连续激光，动态材质随弧长扫开、侵蚀。12 个蒙太奇接触项驱动本地挥击或发射阵，保留权威命中通知。仆从狂暴跟随头部骨骼，三环磁场按累计伤害变化，目标仍可见时才显示关联效果。
- 19C（`2b5aafe`）用单调三次插值重采样至 150 Hz，16 条动作淡入 36 至 43 ms。14 条对实际命中通知，分裂指挥和回溯以手势时刻对拍。纠正肩部运动和混合过渡造成的迟峰。猴子 LOD1 出现面部、脚部拉丝，LOD0 的 1,771 个有效布料模拟顶点均在容差内，猴子固定该级并移除三条本地动画副本中与伸缩叠加的四条旧棒形变。暴击和强化均使爆点放大 1.45 倍，每次位移产生 3 个短暂姿态。
- 19D 对照改造前、首轮和精修轮，分别自评 **37、79.5、89.5**。精修处理弹体从腰侧启程、杖冠相似、双弧叠色、地环抢亮、狂暴眼部与磁场遮字等问题。最低项为竞技可读性 8.5 / 10，密集伤害数字仍会经过磁场边缘。腕骨至握点、五指至杖轴在两端可见时采样，主控客户端另测峰值。平台压缩轨最大偏差 6.667 ms。布料与握持结论限于所测镜头、动作、模型和 LOD。
- 额外自查发现同时受击会达到默认通知上限。固定同一帧 12 次 GE，专服均扣 318 点，默认每端只收到 2 次反馈。项目级 `net.MaxRPCPerNetUpdate=12` 后，双端各显示 12 个爆点与 12 个独立飘字。仍属非可靠反馈，超过 12 或发生丢包仍可缺失。改造前的原始对照单独留存。另修复英雄名字被比分遮住的问题。三张近景保持居中，普通镜头在头顶空间不足时向侧面移，四处实测净空 17 至 18 px。未改变世界锚点、镜头或建筑规则。
- 终测法师主控 / 观察 2,797 / 2,453 帧，机械师各 1,549 帧。腕骨与握点最大距离分别 12.39 和 11.81 cm。16 条动作的实机峰值误差分别不超过 7.18 和 5.17 ms。0.32 倍游戏时钟并按游戏时间统计，不含传输延迟。44 次视觉组与 7 次生命周期组专服检查均没有新增视觉、音频或界面。三轮视野开关、死亡、复活、回到选人均验证武器回收。受击贴花另测首击、复击和 Q，各 8 帧，没有浅绿异常方块。
- 最后一次 C++ 构建 0 Error / 0 弃用，`AuditPhase.py 9` 为 0 违规。三个独立回读进程、中文编辑器启动通过。新视觉 129、生命周期和集火 52、首次受击 22、Phase 18 至键盘 758、布局 64，共 **1,025 项**。猴子七招偏差最高 6.68 ms，普通网络 2A1A3A 六次命中最大间隔 0.359 秒。50 种声音、311 次客户端请求，10 次专服采样为零。再开局在旧连接关闭至载入新地图期间仍会报告移动缓存满 96 条，记入下一阶段复查。此轮使用编辑器专服 PIE，没有做弱网或部署性能承诺。
- `python Scripts/Report19.py` 生成[同机位对比页](../Saved/Phase19_Verification/index.html)，含 24 组双栏对比、首轮和两轮补图、首击 24 帧及回归图，共 250 张 1920 × 1080 原图。逐张复看并另核对 22 份日志、哈希、286 个链接、桌面与窄屏、原图切换。实测清单在 [Checks.json](../Saved/Phase19_Verification/Checks.json)，[本地自查记录](../Saved/ReleaseWork/19-review.md)含返工经过。

## Phase 20 · 联机、性能与 1.0 编辑器试玩版

以 `0806026` 为起点。下列记录按实施顺序排列，阶段内排错重跑和最后一次验收分开计数。

### 20A · 联机实测（`1c068f7`）

- [弱网报告](Phase20/Weak_Network.md)记录接入点、失败日志和复现方式。Dedicated Server + 双客户端 PIE 以 1 倍速度，在分队后、锁定英雄前为四个实际出站连接设置 90 ms、±15 ms 和 2% 随机丢包。初始握手未覆盖。自动化关闭自动攻击，分别核对每次输入、动画、服务端伤害和双方生命。
- 早期 W 后的 F 在服务端返还强化状态前过期，随后 E 未接上。保留 220 ms 单槽，基于前一技能的预测接触点决定能否等待确认，结束回包与后继强化条件都到了再尝试。主动停止、硬控、取消、超时和换身有清理路径。后续延迟阶跃和连续测试见 20D 与 20E。
- 恢复冷却首帧曾出现 46，改为按实际持续时间限制预览。满级仆从充能精度由专服 12 秒、主控误用 16 秒，修正为专服与主控均为 12 秒，对手仍为默认值且拿不到拥有者的充能余量。非无缝重赛时停止旧 Pawn 的移动预测，保留常规对局的移动和校正。

### 20B · Cook、打包与真实进程（`fee3ba2`）

- [打包记录](Phase20/Packaging.md)包含失败对照。新增 Server Target，Game 与 Server 仅列运行模块。通过 Windows 配置指向 `L_Mojia1v1`。对白名单以外的项目资产连同软依赖沿注册表查找，避免未用的旧 VR 角色样本进入 Cook。六条精确重定向处理旧预览路径。
- 首轮归档成功但看不见两名角色。实际日志中有跳过场景代理创建和复用粒子的 PSO 断言。分别对照未池化和首绘等待，在 Windows 允许创建代理，开启组件预缓存时一次性粒子自动销毁。保留其余池化与原特效。冷驱动首帧可能等待管线。
- Launcher 引擎拒绝 `TargetType.Server`，UBT 退出码 6。Game 目标带 `-server` 的实测模式仍为单机。正式双客户端专服验证用独立的 `UnrealEditor.exe -server -nullrhi -nosound`，另跑打包版监听主机对一个打包客户端。未生成或验证独立 Server.exe。

### 20C · 视野与同屏计量（`a660458`）

- [测量设计](Phase20/Measurement.md)说明八个视野窗口和两组长战斗。按连接与 NetGUID 核实相关性、打开或关闭中的通道和客户端副本。保留建筑、公开 PlayerState、GAS 信息及网络协议流量，结论限于六个跟踪目标。
- 首轮发现专服仍有四个建筑外观及飞行物、无人机附属模型。专服在组件 BeginPlay 分派前销毁这些纯表现子组件，保留阻挡、飞行根、ASC 和权威通知用的主骨架。较早的交战夹具还使法师在末轮进入补给，现把测试血量提高至 35 万，逐轮核查黑板、距离与实伤。未关闭 AI 补给逻辑。
- `MobaTools` 在 PIE 中按世界记录帧号及起止时间。满编样本要求双英雄、六兵、五仆从和两只野怪都在场，三类行为树运行，最近 200 ms 内 15 个网格都在客户端绘制。每轮九秒，共十二轮，补充资源并控制冷却。停用后另计回收区间。

### 20D · 架构复审和解耦（`4a1082a`）

- [逐文件索引](Phase20/Architecture_Sources.md)覆盖两模块的 249 个 C++ 文件、24,887 行和 5 个构建文件。[架构报告](Phase20/Architecture_Audit_Report.md)列出依赖、反射、委托、所有权与网络字段。核对 68 个订阅点、52 项复制注册、39 项通知、12 个项目 RPC。关闭 PCH 与 Unity 的独立构建 137/137，随后常规构建 105/105。读回 231 份蓝图、六个技能输入和 17 组限制标签。
- 输入缓冲、光标和选目标拆出后，控制器实现从 965 行降至 455 行。英雄自定技能优先级，通用 AI 处理战斗条件。集中技能输入标签和默认阻断集合。HUD 使用技能槽快照，血条布局、锚点指引、体积特效批次、奖励、营地控制独立。规范输入生命周期和委托解绑。Runtime 实现文件的跨目录包含从 503 次降至 439 次，头文件从 25 次增到 26 次。
- 预测键、片段和实例号关联迟到的阶段确认，处理主控三击四播。仆从激活标签消失即重新评估黑板，忽略未交战且无标记的营地。另一次 Q 后 F 曾漏掉 135 点，保持提前输入门槛不变，原动作的确认等待按 RTT 动态计算，最多 900 ms。增加 485、1,200 和 2,400 ms 上行对照。详见[重构后的复核](Phase20/Architecture_Audit_Report.md)。20D 的 1,013 项以及 30 个源码、46 个证据反例独立归档。


### 20E · MobaDemo 1.0 编辑器试玩版

[运行与复测](../README.md) · [版本数据与摘要哈希](Phase20/Release_Baseline.json) · [本机验收页](../Saved/Phase20_Verification/index.html) · [本机复盘](../Saved/ReleaseWork/20E-review.md)

- **范围**　交付以 UE 5.9 内直接试玩为准。编辑器构建、启动、资产注册表与 231 份蓝图回读通过。构建 0 错误、0 弃用，Audit 9 零违规。当前工程共 24,889 行 C++，拒绝 32 个源码反例。
- **返工**　首次额外连招压力中有两次脚本过早发出下一键，另两套命中齐全但间隔超过 0.95 秒。改为观察缓冲真实入队和出队，保留单槽、220 ms、原始延迟与丢包。压力、故障注入和早期失败单列。
- **法师**　首次视觉回归发现领域与回溯峰值不合格。弱网下两次 W 和 E 曾在主控各播四次。为两段起手接入阶段预测确认，主控与专服均恢复为各两次。回溯首帧仍高于该段原有手势峰值。用编辑器重制本地 AS19_Rewind 的右手轨迹，保留混合首帧。实机最大误差为法师 4.518 ms、机械师 6.484 ms，最大握距为 12.3868 / 11.8079 cm。
- **联机**　标准弱网 226 项，实测出站报告丢包 1.90%，RTT 中位数 / P95 为 245.8 / 287.2 ms。六套 36 次命中，最大相邻间隔 0.6607 秒。双方恢复预览在命中后 123 ms 观测到归零。
- **计量**　6,307 个同屏配对帧，平均 / P95 分别为专服 3.06 / 6.18 ms、主控 6.78 / 14.01 ms。六个目标从相关到不可见后，通道与副本均降到零，观察者连接下行从 3821.07 降至 2269.95 B/s。仅覆盖本机 PIE 的窗口与交战条件。
- **计数**　22 次 PIE，共 598 项通过、0 失败。三英雄 129、弱网 226、合成恢复与人机 105、键盘 60、性能 78。归档 68 张 1920 × 1080 实机图。未重复执行全部历史和附加压力测试。Phase 18、19 和 20D 对应的结果仅代表各自版本。
- **独立进程记录**　此前完成的开发包和七进程联机对照详见[打包记录](Phase20/Packaging.md)，不纳入编辑器试玩门槛。Saved/ 不进 Git，保留用户原有配置差异和规范文档，未推送。
