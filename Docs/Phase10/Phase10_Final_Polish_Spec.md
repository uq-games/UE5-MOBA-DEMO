# Phase 10B ~ 10F 全量收尾与王者荣耀级资产整合规范

> **文档定位**：本规范在对整个工程 351 份 Blueprint/UI/特效资产、Paragon 原生动画/语音库以及《王者荣耀》核心战斗界面结构做完全面盘点后编写。目标是**把仓库里已经制作/导入却未接入实战的现成资产全部盘活，并严格按照《王者荣耀》的信息层级一次性完成封版打磨**。
>
> **增量保留声明**：当前工作区已存在部分 Phase 10B（Items 1~5）未提交改动。**严禁**执行 `git reset --hard`、`git clean` 或回退任何工作区既有修改；若某项已在工作区完成，请核对后直接保留并在其基础上继续推进 Items 6~16。

---

## 1. 常驻全自动执行授权与工程红线

1. **Zero-Confirmation 全自动执行**：按 **Section 2（10B 核对） → 支柱一（10C 头顶信息重构） → 支柱二（10D 动画与飘字补齐） → 支柱三（10E 语音音效闭环） → 支柱四（10F 王者 HUD/小地图/战绩） → Section 7 全量门禁与本地 Git 留档** 顺序全自动执行，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **核心机制防回退红线**：
   - **海诺**：开局无锚点；仅在远程形态（`State.Form.Ranged`）释放 W 时于起跳点原地生成/刷新固定锚点；近战→近战 W 保留完整 `MaxHealth`（`800`）仅回 50% 血量；E 不减 Q 冷却；
   - **米莱狄**：Q 二段按下即瞬发分裂（跳过拖拽预览）；支持 `0.14s` 前摇内秒按 `Q-Q` 预输入（`bPendingSplit`）；分裂子机先展开至 `±92cm` 后平行推进；子机射出紫色激光；
   - **心魔六耳**：30 心能大招通过 `LaunchCharacter` 平滑击退且无硬控标签。
3. **架构与静态审计红线**（必须继续保证 `python Scripts/AuditPhase.py 9` 输出 **`Violations = 0`**）：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、`AbilityTags`、`DynamicAbilityTags`、裸 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`、直接读写磁盘二进制 `.uasset`/`.umap`；
   - 所有新增音效字段统一使用 `TSoftObjectPtr<USoundBase>`（禁止硬引用 `TObjectPtr<USoundBase>`）；
   - Dedicated Server 严禁生成任何 UMG、Decal、Billboard、音频或粒子组件；所有敌方状态/小地图头像/头顶印记严禁穿透草丛隐身或战争迷雾。

---

## 2. Phase 10B：已有收尾微调核对（Items 1 ~ 5）

若当前工作区已完成下列 5 项，请保留并用最终验证门禁确认；若有缺失则按如下要求补齐：
- **Item 1（原生 60/120fps 相对附着）**：`UMobaStatusTimeline::UpdateGlyphs()` 使用 `SetRelativeLocation` 替代每帧 `SetWorldLocation`；`AMobaGCN_Sigil::UpdateAnchor()` 将 `AnchorGuide` 附着在 `Hero->GetRootComponent()`（`SetAbsolute(false, true, true)`），保持仅本地主控海诺可见。
- **Item 2（徽章统一暗底框）**：`FormBadgeContainer`、`EnhancedBadgeContainer`、`FrenzyBadgeContainer` 包裹深色金/紫细边底框并保留原 `TextBlock` 命名。
- **Item 3（技能栏中文提示字号适配）**：[MobaBattleDock.cpp](../../Source/MobaDemo/Private/UI/MobaBattleDock.cpp) 中 `分裂` / `无锚点` 动态使用较小字号（如 `12`）居中显示，不遮挡按键角标与蓝耗；冷却数字恢复 `23` 号字体。
- **Item 4（3D 眩晕三星质感与高度）**：[Scripts/Assemble10FX.py](../../Scripts/Assemble10FX.py) 精修 `StunStars`（`GlyphKind == 2`）暖白核心与金属琥珀金外沿，`HalfSize` 收敛至 `{70, 34}` 附近，叠标高度抬升避开肩甲。
- **Item 5（海诺领域特效缩放与一键试玩脚本）**：调整 `Hainuo.Domain` 粒子缩放使霸体金环与敌方人物层次清晰；保证 [Scripts/PlayMobaSolo.ps1](../../Scripts/PlayMobaSolo.ps1)（`-Hero` / `-Enemy`）正常可用。

---

## 3. 支柱一 · 头顶信息层级重构（Phase 10C：Items 6 ~ 8）

> **目标布局（完全对齐《王者荣耀》四层信息结构）**：
> ```text
>             [ 图形印记徽标 MarkEmblem (海诺命运菱镜 / 米莱狄磁场信标) ]
>                       [ 控场/状态读条 StatusContainer (无状态时自动折叠) ]
>   [Lv.X]  [ ═════════════ 分格血条 + 护盾 + 蓝条 ═════════════ ]  [远/近 / ◆ / 狂暴]
>                       [ 心能刻度条 / 机械仆从寿命条 ]
> ```

### Item 6：将敌人头顶印记移至血条正上方，改为 UI 图形徽标（彻底不压脸）
- **问题**：此前 3D 广告牌 `FatePrism` / `MagneticBeacon` 站在英雄胸口/脸前，且为了躲开防御塔模型硬编码了 `-112` / `-76` 上移偏移。
- **实现要求**：
  1. 在 [Scripts/Assemble10FX.py](../../Scripts/Assemble10FX.py) / [Scripts/Assemble10UI.py](../../Scripts/Assemble10UI.py) 创建 UI 域材质 `/Game/Blueprints/UI/M_OverheadMarkEmblem`（`MaterialDomain.MD_UI`, `BLEND_TRANSLUCENT`），输入 `EmblemKind`（`0` 海诺命运菱镜，`1` 米莱狄磁场信标）、`RadialProgress`、`Echo`：
     - 海诺：`42~46px` 纯图形青蓝金边菱镜 + 7 秒外圈消耗进度弧；仅展示图形（隐藏占位文字框），刷新印记触发缩放弹性脉冲，本机海诺按 Q 瞄准时高亮放大（通过 `UMobaStatusTimeline::IsEchoHighlighted()` 驱动）；
     - 米莱狄：紫色机械信标 + 3 秒倒计时弧 + 紧凑数字倒计时（`2.8s`），最后 `0.8s` 紫红白高频闪烁，英雄与防御塔一致可用。
  2. 在 `MobaStatusTimeline` 中停止在头顶生成 3D `FatePrism` 和 `MagneticBeacon` 广告牌（3D 世界空间仅保留角色身体/头冠侧的 `StunStars` 与海诺 `DomainGuard`）。
  3. 在 [MobaOverhead.cpp](../../Source/MobaDemo/Private/UI/MobaOverhead.cpp) 移除此前为躲 3D 牌子加的 `-112` / `-76` `Raised` 上移补丁；`MarkBadgeContainer` 始终处于 `HealthProgressBar` 与 `StatusContainer` 正上方，当没有控场/状态条时自动下移贴紧血条正上方。

### Item 7：王者荣耀同款「英雄血条左侧金属等级徽章（1 ~ 15 级）」
- **数据源**：`AMobaPlayerState::Inventory->Wallet.Level`（已通过 [MobaInventoryComponent.h](../../Source/MobaDemo/Public/Economy/MobaInventoryComponent.h) 全客户端同步，**无需新增复制字段**）。
- **实现要求**：
  1. 在 `WBP_OverheadHealthBar` 血条最左侧新增 `LevelBadgeContainer`（约 `24×24px`：`LevelBadgeEdge` 金银描边、`LevelBadgeInk` 阵营蓝/红暗底、`LevelBadgeText` 粗体数字 `1`~`15`）。
  2. 将海诺的 `FormBadgeContainer`（`远` / `近`）从血条左侧**统一迁移到血条右侧微标位**（与六耳 `EnhancedBadgeContainer` 共用右侧位，互不碰撞），让血条左侧专属于 `LevelBadgeContainer`。
  3. [MobaHealthBarWidget.h](../../Source/MobaDemo/Public/UI/MobaHealthBarWidget.h) / `.cpp` / [MobaOverhead.cpp](../../Source/MobaDemo/Private/UI/MobaOverhead.cpp)：
     - 仅在 `Unit->IsA<AMobaHeroCharacter>()` 时显示 `LevelBadgeContainer`（小兵、野怪、仆从、防御塔、水晶保持折叠隐藏）；
     - 绑定对应 `AMobaPlayerState::Inventory->OnEconomyChanged`（并在 `UnbindFromAbilitySystem()` 完整解绑，若初绑时 `PlayerState` 尚未复制就绪则通过 `TeamColorRetry` 补绑刷新）；
     - `CollapseOverhead()` 同步折叠。

### Item 8：王者荣耀同款「动态血量分格刻度线」
- **实现要求**：
  1. 在 [Scripts/Assemble10UI.py](../../Scripts/Assemble10UI.py) 创建 UI 域透明材质 `/Game/Blueprints/UI/M_HealthSegments`（标量参数 `Segments` 默认 `3.0`、`MajorStep` 默认 `5.0`）：每隔 `200 HP` 画一道暗黑细分割线，每逢第 `5` 格（`1000 HP`）加粗竖线；
  2. 在 `WBP_OverheadHealthBar` 中叠加一层 `UImage` `HealthSegmentOverlay` 精确覆盖 `HealthProgressBar`（`HitTestInvisible`）；
  3. 仅对英雄（`AMobaHeroCharacter`）和建筑（`AMobaStructureBase`）开启分格线，小兵/野怪/仆从隐藏；在 `RefreshHealth()` 中根据 `MaxHealth / 200.f` 实时更新 `Segments`（海诺远程 600 = `3.0` 格，切近战 800 = `4.0` 格，升级或买血装实时变化）。

---

## 4. 支柱二 · 磁盘现成角色动画与战斗飘字补齐（Phase 10D：Items 9 ~ 11）

### Item 9：补齐三英雄专用「回城动作（Recall Montage）」
- **盘点结果（磁盘现成资产未用上）**：
  - 当前只有 `AM9_LiuEr_Return`（`GA_Recall` 硬编码 `if (Hero->IsA<AMobaLiuErCharacter>()) Hero->Stage(RecallClip);`），**海诺与米莱狄按下 `T` 回城时完全站在原地发呆，没有任何回城动画**；
  - 而磁盘上已有原生回城动作：
    - 海诺（Gideon）：`/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Animations/Recall`（或 `UnderTow_Recall`）
    - 米莱狄（Gadget）：`/Game/ParagonGadget/Characters/Heroes/Gadget/Animations/Recall`
- **实现要求**：
  1. 在 `AMobaHeroCharacter`（或 `UMobaHeroDefinition`）补充 `UPROPERTY(EditDefaultsOnly) TObjectPtr<UAnimMontage> RecallMontage;`（若 `UMobaGA_Recall` 已有 `RecallClip` 默认兜底，优先读取当前英雄的 `Hero->RecallMontage`）；
  2. 在 [MobaHeroSkill.cpp](../../Source/MobaDemo/Private/Hero/MobaHeroSkill.cpp) 的 `UMobaGA_Recall::ActivateAbility()` 中移除只限 `AMobaLiuErCharacter` 的限制，让海诺、米莱狄、六耳在 `T` 引导 4 秒回城时均能播放在客户端同步的专属回城动作（被打断/移动取消/完成时正确 `Hero->Stage(nullptr)` 收尾）；
  3. 在装配脚本为海诺生成 `AM10_Hainuo_Recall`（4s 循环/慢放匹配）、为米莱狄生成 `AM10_Milady_Recall`（先检查 `additive_anim_type`，如为 Additive 则按 `Assemble9A.py` 同款转 `AAT_NONE`），分别绑定到 `BP_Hero_Hainuo` 与 `BP_Hero_Milady`。

### Item 10：盘活米莱狄机械仆从「蹲伏待机激活」与飞行器悬停动效
- **盘点结果（磁盘现成资产未用上）**：
  - `Content/Assets/HeroPrototypes/Milady/GroundRobot/OriginalFBX/` 下有丰富的动画序列（`Robot_Sitting`、`Robot_Standing`、`Robot_Jump` 等），目前仆从只用了 `Idle / Running / Punch / Death`，W 落地那 `1 秒` 激活期全程站着发呆，全靠脚底光效支撑；
  - `BP_MiladyDrone`（`AMobaMiladyDroneActor`）飞行中机身呈刚性匀速平移，缺乏微型无人机悬停起伏感。
- **实现要求**：
  1. 在 `AMobaCharacterBase` 或 `AMobaMiladyMechCharacter` 支持可选的 `ActivatingAnimation`（`UAnimSequence*`），由脚本绑定 `Quaternius_GroundAttendant_Anim_RobotArmature_Robot_Sitting`；在 `State.Summon.Activating` 生效期间客户端显示蹲伏待命姿态，1 秒激活解除时自然切回 `Idle` / `Running` 冲锋；
  2. 在 `AMobaMiladyDroneActor` 客户端视觉更新中对 `Model` 组件加轻量局部上下浮动正弦波（`RelativeLocation.Z = 6.f * sin(Time * 11.f)`）与开火瞬间轻微俯仰脉冲，**绝不修改胶囊体或 Actor 服务端碰撞位置**，提升战斗视觉质感。

### Item 11：补齐王者荣耀 5 色战斗飘字（区分「物理 / 法术 / 暴击 / 回血 / 金币」）
- **盘点结果（标签已打全但表现层被漏读）**：
  - C++ 在 `MobaHainuo.cpp`、`MobaMilady.cpp`、`MobaHeroSkill.cpp` 等处早已规范地给法术伤害 Spec 打上了 `MobaTags::Data_Damage_Magic`，但 [MobaGCN_CombatHit.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_CombatHit.cpp) 第 30 行只判断了 `Data_Damage_Crit`，导致全游戏**所有法术伤害和物理伤害全都是同一颜色**！
- **实现要求**：
  1. 在 [MobaDamageNumber.h](../../Source/MobaDemo/Public/Presentation/MobaDamageNumber.h) 的 `EMobaNumberStyle` 枚举新增 `Magic`（并保持 `Damage`、`Critical`、`Healing`、`Gold`）；
  2. 在 [MobaDamageNumberWidget.cpp](../../Source/MobaDemo/Private/UI/MobaDamageNumberWidget.cpp) 为 `EMobaNumberStyle::Magic` 配置高对比王者荣耀法术紫红色（如 `FLinearColor(.78f, .34f, 1.f)` + 深色 2px 描边；`Critical` 保持大号金橙暴击；`Damage` 为清晰物理橙红/白橙；`Healing` 翠绿 `+X`；`Gold` 鎏金 `+X G`）；
  3. 在 [MobaGCN_CombatHit.cpp](../../Source/MobaDemo/Private/Presentation/MobaGCN_CombatHit.cpp) 按优先级解析：`Data_Damage_Crit` → `Critical`；否则若命中 `Data_Damage_Magic` → `Magic`；否则 → `Damage`。

---

## 5. 支柱三 · 磁盘现成 Paragon 语音与音效全链路接入（Phase 10E：Item 12）

### Item 12：接入选人、播报、回城、复活、胜负与缺蓝冷却语音反馈
- **盘点结果（大量现成音效未用上）**：
  - 目前仅接了技能挥击/命中/死亡/升级/买装，而磁盘 `Content/Assets/Heroes/{ParagonSunWukong, ParagonGideon, ParagonSparrow}/Audio/Cues/` 下已有完整的 MOBA 级提示音且**全部核对存在于磁盘**：
    - 选人选中/锁定：`{Wukong,Gideon,Sparrow}_DraftSelect`、`*_DraftLock`
    - 击杀/一血/推塔/魔眼：`{Wukong,Gideon,Sparrow}_Kill_FirstBlood`、`*_Kill_Enemy`、`*_Status_OrbPrimeActivated`
    - 回城与复活：`*_Status_Recall`、`*_Revive`
    - 胜负：`Wukong_Status_Victory` / `Wukong_Status_Defeat`、`Gideon_Status_Victory` / `Gideon_Status_Defeat_010`、`Sparrow_Status_Victory` / `Sparrow_Status_Defeat`
    - 缺蓝/冷却提示：`*_Ability_LowMana`、`*_Ability_OnCooldown`
- **实现要求（严格遵守 `TSoftObjectPtr<USoundBase>` 规范）**：
  1. 在 [MobaHeroDefinition.h](../../Source/MobaDemo/Public/Hero/MobaHeroDefinition.h) 为 `UMobaHeroDefinition` 新增软引用声音槽位：`SelectSound`、`LockSound`、`RecallSound`、`ReviveSound`、`FirstBloodSound`、`KillSound`、`ObjectiveSound`、`VictorySound`、`DefeatSound`、`LowManaSound`、`CooldownSound`（全部为 `TSoftObjectPtr<USoundBase>`，避免 `AuditPhase.py 9` 硬引用报错）；
  2. 在合适时机以本地 2D 音效播放（`GetNetMode() != NM_DedicatedServer && IsLocalController()`，`UGameplayStatics::PlaySound2D`）：
     - 选人点击 / 锁定英雄（[MobaHeroSelect.cpp](../../Source/MobaDemo/Private/UI/MobaHeroSelect.cpp)）；
     - 英雄开始回城 `T` / 重生复出（`AMobaPlayerController` / `Client_Announce` / `UMobaHUDWidget`）；
     - 一血 / 击杀 / 推塔 / 击杀魔眼战况播报（`Client_Announce`）；
     - 对局胜利/失败弹出结算面板时（`UMobaHUDWidget::RefreshMatchResult()`）；
     - 本地按下技能时若蓝量不足或冷却中，播放对应 `LowManaSound` / `CooldownSound`（**必须加客户端本地节流 cooldown >= `1.5s`，防止连按鬼畜**）；
  3. 仅在有真实声卡/非 `-nosound` 交互运行时播放，保证离线 PIE `-nosound` 下零报错、零空指针。

---

## 6. 支柱四 · 按《王者荣耀》信息架构补齐 HUD、小地图与战绩面板（Phase 10F：Items 13 ~ 16）

### Item 13：小地图升级 —— 英雄圆形头像 + 阵营圈 + 海诺个人锚点标记
- **现有不足**：[MobaMinimapWidget.cpp](../../Source/MobaDemo/Private/UI/MobaMinimapWidget.cpp) 目前全用矢量圆环代替英雄（只能看见蓝点/红点），无法在混乱局势下看出谁是谁，也没有海诺固定锚点位置。
- **实现要求**：
  1. 在 `UMobaMinimapWidget`（`UpdateMarkers` / `NativePaint` 或轻量头像叠加）读取场上可见英雄对应的 `UMobaHeroDefinition::HeroPortrait`（即已有 `T_Portrait_LiuEr/Hainuo/Milady`），绘制在**蓝/红阵营圆环边框内**；
  2. **严格遵守战争迷雾**：敌方英雄脱离己方视野或进入草丛隐身后，立即从小地图移除头像，绝不泄露位置；
  3. **海诺个人锚点小地图标识**：若本地操控英雄为 `AMobaHainuo` 且 `Anchor` 有效，仅在海诺所属本地客户端的小地图上，在 `Anchor->GetActorLocation()` 对应的 UV 处绘制一枚青蓝空心菱形标识（绝不画给敌方客户端！）。

### Item 14：盘活 `DA_Hero_*` 完整技能说明 —— 选人完整详情 + 局内悬停浮窗
- **现有瑕疵**：`DA_Hero_*` 的 `AbilityDisplayMap` 与 `WBP_BattleHUD` 里原有的 `HeroDetails`、`SlotQ/W/E` Tooltip 在 Phase 9B 里被整个 `hide()` 折叠掉了（`Assemble9B.py` 第 94 行），玩家在局内外都看不到技能的机制数值说明（例如六耳 30/60 心能档位、海诺远程30%衰减、米莱狄双机减速条件）。
- **实现要求**：
  1. **选人界面**：不要留空白，为当前选中的英雄在选人界面底部或按钮上方恢复一块精简高对比度的半透明详情区（展示选中英雄的**被动摘要 + Q / W / E 完整技能名称与机制描述**），同时不遮挡 3 张英雄立绘卡与 `锁定` / `单人 1v1 人机对战` 按钮；
  2. **局内底栏**：在 `SkillFrameQ/W/E/T` 上挂载简洁的悬停 Tooltip（读取 `DA_Hero_*` 的 `AbilityDisplayMap` 原生中文描述，`ToolTipText` 绑定在现有可视框架上，且确保默认鼠标经过不拦截左/右键寻路）。

### Item 15：王者荣耀同款「Hero 属性面板小条」与「Tab 战绩 / 出装面板」
- **现有瑕疵**：玩家在局内看不到自己的当前攻击力、法强、护甲、移速、暴击率（买了装备或海诺切近战加甲/六耳加暴击后没有直观数值反馈），也看不到双方 1v1 经济对比、出装格子与补刀数。
- **实现要求**：
  1. **左下角/头像旁紧凑属性条（`StatsBar`）**：紧贴血条或背包侧显示当前英雄核心实时属性：`攻 AD | 法 AP | 护 Armor | 速 MS | 暴 Crit%`，绑定 `UMobaAttributeSet` 属性变更刷新（随买装、升级、形态/Buff 实时变动）；
  2. **按住 `Tab` 弹出王者同款 1v1 战绩详情板（`ScoreboardPanel`）**：
     - 新增 `IA_Scoreboard` 在 `IMC_MobaDefault` 绑定 `Tab` 键（`AMobaPlayerController` 按住显示、松开隐藏；**零额外 RPC**，直接读取 `AMobaGameState::PlayerArray` 中已全客户端同步的 `AMobaPlayerState` 数据：`SelectedHeroId`、`Inventory->Wallet.Level/Gold`、`EquippedItems`、`Kills`、`Deaths`、`LastHits`）；
     - 展示蓝方 vs 红方对比行：**英雄头像 + 等级 + K/D/A + 补刀 + 总经济 + 6 格已购装备图标（`T_Item_*`）**，在最终演示录屏和 2P 联机中极具完成度！

### Item 16：安全梳理确认零引用的废弃历史占位资产
- 在执行任何删除前，**必须通过 `AssetRegistryHelpers.get_asset_registry().find_referencers`（或 `find_package_referencers_for_asset`）与全脚本检索确认引用数严格为 0，且不存在任何 `Test*.py` 依赖**；
- 当前已知 Phase 5/7 过渡期留下的未接入资产示例：`GE_Clone_DefaultAttributes`、`BP_CloneAI`、`BP_Summon_LiuErClone`、`GA_SkillQ`、`GE_Cooldown_SkillQ`、`GE_Cost_SkillQ`、`GE_HeroDefaultAttributes`、`AM_Moba*`、`AM_*` 旧蒙太奇、旧标签（`Hero.LiuEr/Hainuo/Milady`、`Unit.Summon.Clone`、`State.Buff.LiuErShieldReactive/Counter`、`State.Mark.LiuEr`、`GameplayCue.LiuEr.Shield/Clone`）。
- **处理原则**：只清理确认为 0 引用且不破坏任何 `Test*.py` 历史测试的冗余文件，或将其归档说明于台账；**凡不确定是否被旧测试或地图引用的资产，一律保留不动，宁可保守绝不误删！**

---

## 7. 完整验收与封版交付门禁

全部修改完成后，按顺序跑通以下全部命令并归档证据至 `Saved/Phase10_Verification/`：

1. **重建资产脚本**：
   - 运行 `Assemble10UI.py`、`Assemble10FX.py`、`AssembleCombatFX.py` 及本轮新增的装配脚本，保证零报错保存；
2. **UE 5.9 编译**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 10 Build` → **0 Error、0 弃用警告**；
3. **静态架构审计**：
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**（重点核查所有新增音效均为 `TSoftObjectPtr`、无 `Tick -> Reliable`、AI 视野守卫未退化）；
4. **中文编辑器启动冒烟测试**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 10 Startup Scripts/TestEditorStartup.py` → **`434/434` 通过**；
5. **Phase 10 视觉、布局与新增机制全量验收（更新 [Scripts/Test10Scenes.py](../../Scripts/Test10Scenes.py) 与 [Scripts/Test10Marks.py](../../Scripts/Test10Marks.py)）**：
   - 新增自动化断言覆盖：
     - **血条正上方图形印记**：无 3D `FatePrism`/`MagneticBeacon` 压脸；`MarkEmblem` 在血条正上方，`RadialProgress`、`Echo` 与迷雾隐藏正确；
     - **英雄等级徽章 + 分格血条**：双方英雄左侧 `LevelBadgeContainer` 显示 `1~15`（验证 `SetLevel 6` 同步刷新）、小兵/仆从/塔隐藏；`HealthSegmentOverlay` `Segments` 随海诺 600→800 动态变为 `3.0 → 4.0`；
     - **三英雄回城动作 + 仆从蹲伏激活 + 5 色法术飘字 + 头像小地图 + 属性条 + Tab 战绩板**：验证 Gideon/Gadget 回城蒙太奇绑定、仆从 `Activating` 蹲伏播放、海诺/米莱狄技能产出 `Magic` 紫色飘字、`Tab` 战绩板显示双方英雄头像/等级/出装图标、小地图头像在入草/入雾后正确隐藏；
     - **保留 Items 1~5 原生附着、`无锚点`/`分裂` 字号 12、新版 `StunStars` 质感与 `Hainuo.Domain` 缩放校验**；
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 10 Test10 Scripts/Test10Marks.py` → 全部断言 PASS，归档 1920×1080 截图（含 `P10_*.png`、`Detail_EchoPreview.png`、`Detail_TowerBeacon.png`、`Detail_PreDetonation.png`、`Detail_MechActivation.png`、`Detail_Scoreboard_And_Stats.png`、`Detail_Minimap_And_MagicDmg.png`），并执行肉眼视觉复核；
6. **核心三英雄、Phase 9 全量与键盘映射回归**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 10 Core Scripts/Test10Core.py` → **7/7 通过**；
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 10 Test9 Scripts/Test9.py` → **`PHASE9 SHOWCASE PASS 12/12`**；
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 10 Keyboard Scripts/TestKeyboard.py` → **`KEYBOARD PASS`**；
7. **一键试玩检查与封版留档**：
   - 验证 [Scripts/PlayMobaSolo.ps1](../../Scripts/PlayMobaSolo.ps1) 参数与启动链路无异常；
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md) 记录完整 Phase 10B~10F 实测证据；
   - 执行清晰分类的本地 Git 提交（**严禁 `git push`**），给出可直接录屏与写进简历的成果清单。
