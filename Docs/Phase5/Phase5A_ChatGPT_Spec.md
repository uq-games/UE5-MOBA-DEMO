# MobaDemo Phase 5A — ChatGPT 全量开发任务书（多英雄数据底座、1v1 选人流程、通用召唤物基类与「心魔六耳」）

> **用途**：交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 5A** 全量实现与验收。
> **前置必读**：[AGENTS.md](../../AGENTS.md)、[总路线图](../Master_Roadmap_Phase3B_to_6.md)、[Progress_Ledger.md](../Progress_Ledger.md)（务必读取 Phase 3B 护盾吸收钩子与 Phase 4 视野子系统实际签名）。
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. Phase 5A 目标与跨阶段定位

本阶段把项目从“单英雄 Demo”升级为**多英雄可选框架**，并为后续 **5B（海诺）** 与 **5C（米莱狄）** 铺齐公共组件：
1. **多英雄数据底座（`UMobaHeroDefinition`）与 1v1 选人流程（`HeroSelect`）**。
2. **通用技能预览与多槽位 HUD 扩展**（支持 `Circle` / `Line` / `TargetLocationCircle` / `SingleTarget` 与 `Q/W/E` 三技能槽）。
3. **通用召唤物基类（`AMobaSummonCharacter` + `UMobaSummonManagerComponent`）**：本阶段给「心魔六耳」的分身使用，Phase 5C 将直接复用为「米莱狄」机械仆从军团。
4. **实装英雄 1：心魔六耳**（基于工程已导入的 `ParagonSunWukong` / `Wukong_Infernal` 模型与动作）：强化普攻被动 + Q 妖气护盾与反击加速 + W 指向位移留分身 + E 范围击飞眩晕与印记引爆。

---

## 2. 模块 1：多英雄 DataAsset、预览指示器扩展与 1v1 选人流程

### 2.1 多英雄定义资产 `UMobaHeroDefinition : public UPrimaryDataAsset`
- **位置**：`Public/Hero/MobaHeroDefinition.h`
- **暴露字段**：
  - `FName HeroId`（如 `"LiuEr"`、预留 `"Hainuo"`、`"Milady"`）
  - `FText DisplayName`、`FText RoleTitle`
  - `TSubclassOf<AMobaHeroCharacter> HeroPawnClass`
  - `TSubclassOf<UGameplayEffect> DefaultAttributesEffect`（Instant 初始属性）
  - `TObjectPtr<UMobaHeroLevelConfig> LevelGrowthConfig`（可选覆盖成长曲线）
  - `TArray<TSubclassOf<UGameplayAbility>> StartupAbilities`（4 个：`BasicAttack`, `Q`, `W`, `E`，外加可选常驻被动 `Passive` GA）
  - `TObjectPtr<UTexture2D> HeroPortrait`
  - `TMap<FGameplayTag, FMobaAbilityDisplayInfo> AbilityDisplayMap`（为 `HUD` 提供 `Q/W/E` 图标、名称、说明）

### 2.2 技能指示器与 HUD 槽位扩展（为三位英雄铺路）
1. **扩充 `EMobaAbilityPreviewType`**（[MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h)）：
   - 支持：`None`、`Circle`（自身/前方圆）、`Line`（直线弹道/位移长度与宽度）、`TargetLocationCircle`（以鼠标落点为圆心的范围圈，受 `CastRange` 限制，供 5C 米莱狄 W 使用）、`SingleTarget`（单体目标指示圈，供 5C 米莱狄 E 使用）。
   - `FMobaAbilityPreviewInfo` 增加 `float Width = 0.0f;`、`float CastRange = 0.0f;`（以及客户端 `AMobaSkillIndicator` 对应表现，具体贴图/颜色由蓝图控制）。
2. **扩充 `UMobaInputConfig` 与 `WBP_BattleHUD`**：
   - `UMobaInputConfig` 与 `IMC_MobaDefault` 新增 `IA_SkillW`（`W` 键 -> `Ability.Skill.W`）与 `IA_SkillE`（`E` 键 -> `Ability.Skill.E`）；
   - `UMobaHUDWidget` 的 `TrackedSkillInputTags` 配为 `[Ability.Skill.Q, Ability.Skill.W, Ability.Skill.E]`，并暴露可选自身被动/形态/层数状态刷新事件 `OnHeroPassiveOrFormUpdated(...)`。

### 2.3 1v1 选人阶段（`EMobaMatchPhase::HeroSelect`）
1. **对局阶段扩展**（[MobaGameState.h](../../Source/MobaDemo/Public/Framework/MobaGameState.h)）：
   - `EMobaMatchPhase` 扩展为：`HeroSelect`、`InProgress`、`Ended`；
   - 新增同步属性：`HeroSelectEndTime`（`double`）、`HeroCatalog`（`TArray<TObjectPtr<UMobaHeroDefinition>>` 或通过 GameState/DataAsset 配置）。
2. **`AMobaPlayerState` 选人状态**：
   - `UPROPERTY(ReplicatedUsing = OnRep_HeroSelection) FName SelectedHeroId;`
   - `UPROPERTY(ReplicatedUsing = OnRep_HeroSelection) bool bHeroLockedIn = false;`
   - 服务端修改后显式调用 `OnRep_HeroSelection()` 并广播 `OnHeroSelectionChanged`。
3. **`AMobaPlayerController` 选人 RPC**：
   - `UFUNCTION(Server, Reliable) void Server_SelectHero(FName HeroId);`
   - `UFUNCTION(Server, Reliable) void Server_LockInHero();`
   - 仅在 `MatchPhase == HeroSelect` 且 `!bHeroLockedIn` 时有效，服务端核查 `HeroId` 存在于权威 `HeroCatalog`。
4. **`AMobaGameMode` 开局时序改造（注意与前序代码衔接与容错）**：
   - `HeroSelect` 期间：允许玩家登录并分配蓝/红阵营（`TeamTag`），**暂不触发刷兵定时器与野怪倒计时**；若引擎 `PostLogin` 默认生成了 Pawn，可延后生成（覆盖 `PlayerCanRestart` 或 `DefaultPawnClass = nullptr` 直到 `StartMatchPlay()`）或进入正式开局时统一生成所选 `HeroPawnClass`。
   - **进入 `InProgress` 条件**：双方均 `bHeroLockedIn == true`，或 `HeroSelectEndTime` 倒计时结束（未选者默认分配首个可用英雄如 `LiuEr`）。
   - **自动化测试与开发容错开关**：在 `AMobaGameMode` 暴露 `UPROPERTY(EditDefaultsOnly) bool bAutoStartInPIE = false;` 或支持 URL Options（如 `?SkipHeroSelect=1&BlueHero=LiuEr&RedHero=LiuEr`），保证既能测试完整选人界面，也能一键秒进对战！
   - 进入 `InProgress` 后：`GetDefaultPawnClassForController_Implementation` 返回该玩家选中的 `HeroDef->HeroPawnClass`，调用 `RestartPlayer` 生成英雄，并正式启动 `AMobaLaneSpawner`、`AMobaNeutralCampSpawner` 与自然跳钱定时器。

---

## 3. 模块 2：通用召唤物基类 `AMobaSummonCharacter`（5A & 5C 共用）

- **位置**：`Public/Character/MobaSummonCharacter.h` + `Public/AbilitySystem/MobaSummonManagerComponent.h`
- **继承**：`AMobaSummonCharacter : public AMobaMinionCharacter`（自带 `Minimal` ASC 与 `AttributeSet`、`IMobaCombatUnitInterface`、`IMobaTeamAgentInterface`）。
- **核心设计**：
  1. 持有 `UPROPERTY(Replicated) TWeakObjectPtr<AActor> SummonerActor;` 与 `FGameplayTag SummonTypeTag;`；
  2. 继承召唤者阵营（`TeamTag`），覆写 `GetUnitTypeTag()` 返回 `Unit.Summon`（新增标签 `Unit.Summon`、`Unit.Summon.Clone`、`Unit.Summon.Mech`）；
  3. 对接 Phase 4 `UMobaVisionSubsystem`：提供轻量视野（如 `500 cm`），支持草丛隐身与 `IsNetRelevantFor` 断流；
  4. **生命周期自动销毁**：`MaxLifeSpan` 到期在服务端触发平滑消散（`HandleUnitDeath` 或直接销毁，**注意召唤物自然到期消散不给敌方发击杀金币，只有被敌方打死才发少量金币**）；
  5. **`UMobaSummonManagerComponent`（挂在 `AMobaPlayerState` 上）**：
     - 服务端管理当前玩家按 `SummonTypeTag` 分类的活跃召唤物列表（`TWeakObjectPtr<AMobaSummonCharacter>`）；
     - 提供 `SpawnTrackedSummon(SummonClass, SpawnTransform, Summoner, SummonTypeTag, MaxActiveCount, LifeSpan)`：若同类数量达到 `MaxActiveCount`，先销毁最早一只，再生成新一只；对局结束或所有者离开时统一清理。

---

## 4. 模块 3：英雄 1「心魔六耳」实装（`ParagonSunWukong` / `Wukong_Infernal`）

### 4.1 已验证素材与蓝图规范
- **主网格**：`/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/Skins/Infernal/Meshes/Wukong_Infernal`（若材质/布料在 PIE 有异常，安全回退同目录基础网格 `/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/Meshes/Wukong`）。
- **动画与蒙太奇（自建干净 `ABP_MobaLiuEr`）**：
  - 使用 `/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/Animations/` 下已验证序列：`Idle`、`Jog_Fwd`、`Primary_Melee_A_Slow_Montage`、`Primary_Melee_B_Slow_Montage`、`Primary_Melee_C_Slow_Montage`、`Cast`、`Emote_StaffSpin`、`Death`。
  - **严禁直接复用旧 UE4 `AnimBP_Wukong_Rigging`（含旧 Rig/输入节点报错）**，请在 `/Game/Blueprints/Character/` 自建干净的 `ABP_MobaLiuEr`。
- **新增 Tags**：
  - `Hero.LiuEr`、`Unit.Summon.Clone`
  - `State.Buff.LiuErEnhancedAttack`、`State.Buff.LiuErShieldReactive`、`State.Mark.LiuEr`
  - `GameplayCue.LiuEr.Shield`、`GameplayCue.LiuEr.Clone`、`GameplayCue.LiuEr.Slam`

### 4.2 技能组设计（全部基于 GAS + Dedicated Server 权威执行）

1. **被动：心魔棍势（`GA_LiuEr_Passive` 或技能基类共性逻辑）**
   - 每当六耳成功激活 `Q`、`W` 或 `E` 技能时，服务端（或 `LocalPredicted` 提交后由服务端授予）为自己施加持续 `4.0s` 的 `GE_LiuEr_EnhancedAttack`（授予 `State.Buff.LiuErEnhancedAttack`）。
   - 持有该标签时，下一次普攻（`UMobaGA_LiuErBasicAttack`）**攻击距离扩展（`+150 cm`）**、播放更重击挥棒动作并附加额外物理伤害（可带小幅击退/范围溅射），命中或挥空消耗该 Buff。

2. **Q 技能：妖气护身（`UMobaGA_LiuEr_SkillQ`）**
   - **激活方式**：`LocalPredicted`，消耗法力并进入冷却（如 `8s`）。
   - **效果**：
     1. 服务端给自己施加持续 `3.5s` 的护盾与短暂加速 GE（例如 `Shield = 140 + 0.8 * AttackDamage`、`+25% MoveSpeed`、带 `GameplayCue.LiuEr.Shield` 与 `State.Buff.LiuErShieldReactive`）；
     2. 触发被动心魔棍势（赋予 `State.Buff.LiuErEnhancedAttack`）；
     3. **护盾反击联动**（复用 Phase 3B 的护盾吸收钩子）：当带有 `State.Buff.LiuErShieldReactive` 且护盾吸收了来自敌方英雄的伤害时，立即缩短自身 `Q` / `W` 剩余冷却时间（如 `-2.0s`）或触发一次额外移速爆发（每次开 Q 最多触发一次，防止多段 Dot 连刷）。

3. **W 技能：真假心魔（`UMobaGA_LiuEr_SkillW`）**
   - **指示器**：`Line`（沿鼠标瞄准方向展示突进路径）。
   - **激活方式**：`LocalPredicted`，同步光标瞄准方向 `TargetData`。
   - **位移与穿墙防护**：
     - 服务端校验方向与最大位移距离（如 `480 cm`）；
     - 沿水平方向执行**带地形与碰撞检测的安全突进**（例如 `UAbilityTask_ApplyRootMotionConstantForce` 配合胶囊体碰撞扫掠，或服务端逐帧/分步 `Sweep` + NavMesh 落点校验），**绝不允许穿过阻挡墙体或飞出 `L_Mojia1v1` 悬空桥外**；
   - **心魔分身召唤**：
     - 位移起点原地生成一个由 `UMobaSummonManagerComponent` 管理的 **心魔分身（`BP_Summon_LiuErClone`，继承 `AMobaSummonCharacter`，上限 `1` 只，存活 `3.5s`）**；
     - 分身携带 `TeamTag`、同款外观（可加半透暗金特效 `GameplayCue.LiuEr.Clone`），主动用近战 AI 挥棒攻击周围 `500 cm` 内敌方单位（造成本体攻击力约 `45%` 伤害），到期或被击杀自动消散。

4. **E 技能（大招）：心魔降世（`UMobaGA_LiuEr_SkillE`）**
   - **指示器**：`Circle`（以目标点/前方偏移 `220 cm`、半径 `320 cm` 为范围）。
   - **效果（服务端权威判定）**：
     1. 播起跳/砸地蒙太奇并在命中帧触发 `GameplayCue.LiuEr.Slam`；
     2. 对范围内敌方单位（跳过 `Unit.Structure` 建筑控制，但可对建筑造成设定比例伤害或仅打单位，可配置 `bCanHitStructures`）造成高额物理伤害；
     3. **击飞 + 眩晕**：对敌方英雄与小兵施加 `1.0s` `GE_Status_Stun`，同时对其调用 `ACharacter::LaunchCharacter(FVector(0, 0, 460.0f), false, true)` 产生明显击飞效果（验证与 Phase 2B `UMobaCharacterMovementComponent` 高度兼容，不强锁 `MOVE_Walking`）；
     4. 对存活敌方目标叠加 `State.Mark.LiuEr`（持续 `5.0s`），六耳下一次普攻命中带此印记的目标时，消耗印记造成额外爆发伤害。

---

## 5. 明确排除范围（留到 Phase 5B / 5C / 6）

- 海诺双形态与时空回溯（Phase 5B）
- 米莱狄机械仆从军团与分裂飞行器（Phase 5C）
- 小地图 UI 与结算后“再来一局”切图重置（Phase 6）

---

## 6. 编译与 2P Dedicated Server PIE 验收清单（必过门禁）

| 验收项 | 操作与预期结果 | 实测状态 |
| :--- | :--- | :--- |
| **编译与红线审计** | `MobaDemoEditor Win64 Development` 0 Error、0 弃用警告；零 `ConstructorHelpers`、零 `SNew`、`ABP_MobaLiuEr` 编译无错误 | `[ ]` |
| **1v1 选人流程** | 双端进入 `HeroSelect` 后分别点击锁定 `LiuEr`，服务端在蓝红泉水生成 `BP_Hero_LiuEr`、挂载 4 个技能与被动；未选前不刷小兵与野怪，进入 `InProgress` 后正常启动刷兵 | `[ ]` |
| **被动与 Q 护盾联动** | 开 Q 后获得护盾、加速与 `State.Buff.LiuErEnhancedAttack`，下一击普攻距离更远且伤害更高；敌方攻击打破/消耗 Q 护盾时触发一次减冷却/爆发回调，且不重复刷触发 | `[ ]` |
| **W 安全突进与分身** | 朝桥边空气墙或防御塔柱放 W，英雄停在可行走边界内不掉下桥；原地留下 1 只心魔分身主动打敌人并在 3.5s 后消失；连续放 2 次 W 时场上分身数量不超过 1 | `[ ]` |
| **E 击飞眩晕与印记** | 放 E 命中敌方英雄使其被击飞离地（`Z > 地面`）并处于眩晕 1s，同时挂上 `State.Mark.LiuEr`；落地后普攻打中成功消耗印记并多出一次爆发伤害 | `[ ]` |
| **前序全回归** | Phase 3B 商店/野怪、Phase 4 草丛隐身（含心魔分身入草隐藏与出草显形）与战争迷雾均正常 | `[ ]` |

> 通过全部验收后，请将验证日志与截图保存至 `Saved/Phase5A_Verification/` 并更新 [Progress_Ledger.md](../Progress_Ledger.md)。
