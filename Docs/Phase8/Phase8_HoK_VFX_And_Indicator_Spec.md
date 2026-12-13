# Phase 8 全自动实施规范：对标《王者荣耀》的三英雄战斗特效与技能指示器重做

> **文档性质**：美术与战斗表现专项重做规范（Phase 8）。当前工程已完成 Phase 7 官网技能玩法对齐（`b23524d`），玩法数值与机制全部保留零回退。本阶段唯一目标：**彻底替换 `8f53d8e` 产出的高饱和摊蛋饼贴花、引擎裸圆柱与简陋单贴花指示器**，使用仓库内已存在的 Epic Paragon 高精度粒子系统（`UParticleSystem`）配合三层色阶高对比度 Shader 与《王者荣耀》分级技能指示器体系，达到可直观展示的 MOBA 战斗表现水准。

---

## 1. 问题诊断（视觉缺陷 Post-Mortem）与全自动授权

### 1.1 常驻全自动执行授权（Zero-Confirmation）
- 本文档授予执行 Agent **全程全自动执行权**：按 **`8A（技能指示器系统重做） → 8B（三英雄全技能粒子/材质/弹道/受击重构） → 8C（全场景截图画廊 + Phase 7 玩法零回归 + 台账更新 + 本地 Git 提交）`** 顺序一次跑通，**无需向用户请求中途确认**。
- 严格约束：
  1. 不得推翻或削弱任何 Phase 7 已验收的英雄技能数值、伤害公式、冷却机制与 Dedicated Server 权威逻辑；
  2. 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件，所有材质/数据资产/蓝图配置必须通过 C++ 与 Unreal Editor Python 装配保存；
  3. 严禁修改 `L_Mojia1v1.umap` 既有地形与美术灯光润色（`843630f`）；
  4. **严禁执行 `git push`**，所有 Git 提交仅保留在本地 `main`。

### 1.2 现有特效难看的 5 个根因（实测 `Saved/PhaseVFX_Verification/*.png` 与 `Scripts/AssembleCombatFX.py`）
1. **单色过曝导致 ACES 色调映射偏黄 / 荧光芭比粉**（见 [AssembleCombatFX.py](../../Scripts/AssembleCombatFX.py) 与 `FX_rush_SunRush.png`、`Moba7Army.png`）：
   - 原材质把高饱和度单一 `Tint` 同时连给 `BASE_COLOR` 和 `Tint * (2.85 ~ 3.6)` 的 `EMISSIVE_COLOR`，且中心填充不透明度接近 `1.0`；在 UE 5 ACES Filmic Tonemapper 下，高自发光橙色溢出为刺眼明黄色摊蛋饼，紫红色溢出为荧光芭比粉，完全丢失层次与边缘锐度。
2. **用 `/Engine/BasicShapes/Cylinder` 套壳当 3D 特效**（见 [MobaCuePalette.cpp](../../Source/MobaDemo/Private/Presentation/MobaCuePalette.cpp) 与 `Moba7Cloud.png`、`FX_tower7_TideSigil.png`）：
   - `DA_CombatEffects` 将 `Shell` 设为 `/Engine/BasicShapes/Cylinder` 并附着半透明贴图，从斜俯视角看就是一个明显的空心塑料圆筒套在角色身上，塑料感极强。
3. **在浅色大理石地面缺乏深色衬底压暗**（见 `FX_tower7_TideSigil.png`）：
   - `L_Mojia1v1` 中路石板地面偏亮浅灰，浅青/纯白发光贴花直接叠在上面对比度极低，时钟刻度和领域边界几乎糊成一片看不清。
4. **放着几十套现成 Epic Paragon 粒子系统完全没接**：
   - `AssembleCombatFX.py` 全场 18 个样式中只挂了 1 个粒子（`P_PrimaryZap_Projectile_Explode`），`Content/Assets/Heroes/ParagonSunWukong/FX/`、`ParagonGideon/FX/`、`ParagonGadget/FX/` 与 `ParagonGreystone/FX/` 里的火焰棒影、筋斗云雾、时空漩涡、黑洞光环、导弹尾迹、电弧爆炸等真实粒子资产几乎全数闲置。
5. **拖拽前/蓄力中技能指示器极简且存在功能性盲区**（见 [MobaSkillIndicator.h](../../Source/MobaDemo/Public/Presentation/MobaSkillIndicator.h) / [MobaSkillIndicator.cpp](../../Source/MobaDemo/Private/Presentation/MobaSkillIndicator.cpp) / [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)）：
   - `AMobaSkillIndicator` 仅有 1 个 `RangeDecal`：`Line` 型技能强行拿圆形材质缩放成畸形椭圆（无箭头尖端、无平行轨道、无外圈最大射程）；
   - `TargetLocationCircle`（六耳 W、米莱狄 W）没有英雄脚下的最大施法范围外圈，也没有落点十字准星与 HERO→落点 引导线；
   - `SingleTarget`（米莱狄 E）只要光标没精确指中敌人就直接调用 `HidePreview()` 把整个指示器藏掉，玩家按住 E 拖动时根本不知道射程有多远；
   - 六耳 W 按住蓄力期间，由于正在激活状态导致 `CanActivateAbilityByInputTag` 返回 `false`，指示器直接熄灭或变灰/变冷却橙色，完全没有王者荣耀式的蓄力进度动态视觉反馈。

---

## 2. 硬性技术美术红线（Technical Art Guardrails）

1. **红线 1 — 废除 `/Engine/BasicShapes/Cylinder` 塑料圆柱体**：
   - 从 `DA_CombatEffects`、`UMobaCuePalette::AddRibbon` 与所有 `M_*Ribbon` 中彻底移除 `/Engine/BasicShapes/Cylinder`；`UMobaCuePalette::Shell` 严禁指向 `/Engine/BasicShapes/Cylinder`。
   - 3D 体积与动态质感改由 **Paragon 真实 `UParticleSystem` 粒子层 + 专用 3D 特效网格（如 `/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Meshes/SM_Gideon_Ring_Outer` 配专用流光材质）+ 三层低透对比地面贴花** 协同表现。
2. **红线 2 — 三色阶低内填高对比贴花准则（严禁煎蛋饼与芭比粉）**：
   - 所有地面贴花与技能指示器材质统一采用三色通道参数分离设计：
     - `DarkRimColor`：暗色高对比描边/衬底光晕（`BLEND_Translucent`，压住 `L_Mojia1v1` 浅色地面，让轮廓一清二楚）；
     - `PrimaryColor`：主英雄主题色（内填充总不透明度严格压在 **`0.10 ~ 0.22`** 之间，仅边缘、纹路、箭头、刻度与脉冲波达到 `0.70 ~ 0.92`）；
     - `CoreColor`：高光锋刃/白金/炽白核心色（仅占 `<= 8%` 极细锋刃高光线或冲击前沿）。
   - `EMISSIVE_COLOR` 乘法系数严格限制在 **`1.15 ~ 2.0`** 之间（不再允许 `2.85 ~ 3.6` 整体过曝），避免触发 ACES 颜色漂移成明黄或荧光粉。
3. **红线 3 — 三英雄专属王者荣耀配色方案**：
   - **心魔六耳（墨红炽金 · 齐天心魔）**：`DarkRimColor = (0.10, 0.015, 0.01)`、`PrimaryColor = (0.90, 0.19, 0.04)` 朱砂赤焰、`CoreColor = (1.0, 0.84, 0.42)` 炽金锋刃；筋斗云采用仙雾金白青 `Primary = (0.55, 0.88, 1.0)` + `Core = (1.0, 0.92, 0.65)`（真实云雾粒子为主）。
   - **海诺（深海星盘 · 宿命流金）**：`DarkRimColor = (0.02, 0.07, 0.16)`、`PrimaryColor = (0.06, 0.62, 0.94)` 命运青蓝、`CoreColor = (1.0, 0.82, 0.38)` 宿命古铜金指针与刻度（**彻底禁止刺眼紫粉**）。
   - **米莱狄（海都皇室蓝紫 · 精密电弧）**：常规技能 `DarkRimColor = (0.03, 0.04, 0.14)`、`PrimaryColor = (0.24, 0.44, 1.0)` / `(0.48, 0.24, 0.96)` 皇室蓝紫、`CoreColor = (0.76, 0.94, 1.0)` 电弧亮青；大招浩劫磁场危险预警改用 `DarkRimColor = (0.14, 0.01, 0.03)` + `PrimaryColor = (0.86, 0.14, 0.22)` 深绯红 + `CoreColor = (1.0, 0.62, 0.30)` 脉冲刻度（禁止芭比粉）。
4. **红线 4 — 客户端纯表现隔离**：
   - 所有指示器组件、粒子组件、动态材质只在 `GetNetMode() != NM_DedicatedServer` 创建和驱动；服务端不生成纯表现材质或粒子组件。
   - 保持 Phase 4 `IsNetRelevantFor` 视野隔离：敌方角色不可见或入草隐身时，其周身粒子、标记与脚下贴花必须随载体隐藏/停止更新，绝不泄密。

---

## 3. 子阶段 8A：王者荣耀级技能指示器系统重做（`AMobaSkillIndicator` + `AMobaPlayerController`）

### 3.1 扩展预览数据结构与组件分层
文件：[MobaGameplayAbility.h](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaGameplayAbility.h)、[MobaSkillIndicator.h](../../Source/MobaDemo/Public/Presentation/MobaSkillIndicator.h) / [MobaSkillIndicator.cpp](../../Source/MobaDemo/Private/Presentation/MobaSkillIndicator.cpp)

1. **新增指示器状态结构体 `FMobaIndicatorState`**（在 `AMobaSkillIndicator` 中升级 `ShowPreviewState(const FMobaIndicatorState& State)`，保留旧 `ShowPreview` 转发兼容既有蓝图/测试调用）：
   - `FVector HeroLocation`（英雄脚下原点，用于绘制最外层最大施法范围圈）；
   - `FVector AimCenter`（目标落点或线性技能几何中心）；
   - `FVector AimDirection`（水平瞄准方向）；
   - `FMobaAbilityPreviewInfo Preview`（`Shape`、`Radius`、`ForwardOffset`、`Width`、`CastRange`，并新增 `float SecondaryAngleDeg = 0.0f` 专供米莱狄 Q 显示 `±18°` 分裂预览虚线）；
   - 状态标记：`bool bReady`、`bool bOnCooldown`、`bool bCanAffordCost`、`bool bIsCharging`、`bool bTargetLocked`、`float ChargeProgress`（`0.0f ~ 1.0f`）；
   - 英雄自定义强调色：`bool bUseCustomAccentColor = false`、`FLinearColor CustomAccentColor`；
   - 次级高亮目标点列表：`TArray<FVector> SecondaryTargetLocations`（供海诺远程 Q 高亮前方所有可见已印记敌人位置）。

2. **多贴花分层架构（取代单个畸形 `RangeDecal`）**：
   在 `AMobaSkillIndicator` 下装配以下专用 Decal 层（并由 `RootComponent = CreateDefaultSubobject<USceneComponent>(TEXT("IndicatorRoot"))` 统一管理）：
   - **`OuterRangeDecal`（外圈最大射程边界）**：
     - 永远以 `HeroLocation` 为圆心、半径等于 `Preview.CastRange`（`Circle` 自身圈以 `Radius` 为准）；
     - 专用材质 `M_Indicator_OuterRange`：极细外框高光环 + 柔和暗底衬边 + 极低透明内梯度晕（`<= 0.08`）+ 4 方位精简微刻度，保证看清全场地形细节。
   - **`AimShapeDecal`（核心指向/落点/范围体，按 `Preview.Shape` 自动匹配独立材质）**：
     - `EMobaAbilityPreviewType::Line` → 专用材质 **`M_Indicator_LineArrow`**：标准王者荣耀指向型矩形箭头，包含：**深底外框 + 锐利亮边平行双轨 + 内部极淡渐变填充（`0.14`）+ 沿前进方向缓慢流动的 3 条轻量脉冲光带 + 前端醒目三角箭头尖端**；当 `Preview.SecondaryAngleDeg > 0`（米莱狄 Q）时，Shader 同步在前段引出两条细虚线预告 `±18°` 分裂飞行器路径！
     - `EMobaAbilityPreviewType::TargetLocationCircle` → 专用材质 **`M_Indicator_TargetAoE`**：随鼠标在 `OuterRange` 内移动的圆形落点区域，包含：**锐利双层边框 + 中心精致十字菱形准星 + 随 `ChargeProgress` 由内向外平滑扩张并提亮的径向充能进度环**（六耳 W 蓄力时进度环与金色发光丝滑涨满）。
     - `EMobaAbilityPreviewType::Circle` → 专用材质 **`M_Indicator_SelfAoE`**：以英雄脚下为圆心的近身范围圈（六耳 E 范围、海诺近战 Q 旋击、海诺 E 命运领域），包含高对比边界线、精简刻度与低透明内晕。
   - **`TetherDecal`（连接虚线）**：
     - 专用材质 **`M_Indicator_Tether`**：仅在 `TargetLocationCircle` 与 `SingleTarget`（已锁定目标）时激活，从 `HeroLocation` 指向 `AimCenter` 拉出一条精致细虚线引导条，清晰建立“起跳点→落点”或“英雄→锁定目标”空间关联。
   - **`TargetLockDecal`（主锁定准星）+ `SecondaryLockDecals` 复用池（最多 6 个）**：
     - 专用材质 **`M_Indicator_LockReticle`**：旋转四角瞄准锁定框（`SingleTarget` 锁中敌方英雄/防御塔时围绕目标脚下旋转，颜色转为高亮锁定红金）；
     - 海诺远程 Q 拖拽瞄准时，自动用 `SecondaryLockDecals` 在前方所有可见的 `State.Mark.Hainuo` 目标脚下同步亮起小型星标环，松手瞬间“哪些敌人会吃到额外神杖”一目了然。

### 3.2 修复 `AMobaPlayerController::UpdateSkillPreview()` 既有缺陷
文件：[MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) & 英雄 `PreviewFor` 实现

1. **`SingleTarget` 未指中目标时不再整套隐藏**：
   - 在 `UpdateSkillPreview()` 中，当 `Preview.Shape == EMobaAbilityPreviewType::SingleTarget` 时，**永远先保留显示 `OuterRangeDecal`**；
   - 若鼠标正上方未指中敌方单位，支持在光标平面投影点周围 `140 cm` 内按优先英雄、再防御塔/小兵自动寻找最近可见敌方进行预览锁定框展示（只用于前端指示器锁定框提示与传参候选，不改变服务端权威射程与视野校验）。
2. **修复六耳 W 蓄力时指示器变灰/变冷却橙色 Bug**：
   - 当 `bHoldingVault == true` 且英雄持有 `State.Ability.LiuErWCharging` 时，强制向指示器传递 `bReady = true`、`bIsCharging = true`，并将实时蓄力进度（`Elapsed / 1.5f`，Clamp 到 `0~1`）写入 `ChargeProgress`；
   - 蓄力过程中调用 `Ability->PreviewFor(*ASC, Preview)` 实时读取随心能增加而动态扩大的 `CastRange` 与 `Radius`，让外圈、引导线与落点圈随蓄力涨能同步丝滑扩大并呈现炽金高亮！
3. **海诺 W 形态预判变色提示**：
   - 本地 `UMobaGA_Hainuo::PreviewFor` 或控制器预览阶段，实时检测最终落点 `AimCenter` 周围 `550 cm` 是否存在敌方英雄（`UMobaVisionSubsystem::CanSee`）：
     - 有敌方英雄 → `CustomAccentColor` 显示 **近战形态 · 宿命金青 `(0.95, 0.76, 0.25)`**（提示即将突进切近战并提升生命上限）；
     - 无敌方英雄 → 显示 **远程形态 · 命运澄蓝 `(0.12, 0.78, 1.0)`**（提示切远程或加速拉开）。
4. **状态语义配色表（全英雄统一，低饱和清晰可读）**：
   - `Charging`（蓄力中）：炽金 `(1.0, 0.74, 0.20)`；
   - `TargetLocked`（单点锁敌命中）：锐金红 `(1.0, 0.26, 0.16)`；
   - `Ready`（可释放）：王者荣耀标准清透天青蓝 `(0.14, 0.78, 1.0)`；
   - `OnCooldown`（冷却中）：沉稳暗琥珀 `(0.72, 0.40, 0.14)`；
   - `InsufficientCost`（缺蓝）：深靛紫 `(0.48, 0.34, 0.88)`；
   - `Blocked`（受控/不可用）：中性暗灰 `(0.42, 0.46, 0.50)`。

---

## 4. 子阶段 8B：对标王者荣耀的三英雄全技能特效、弹道与受击表现重构

### 4.1 升级公共表现引擎（`MobaCuePalette` / `MobaSkillImpact` / `MobaGCN_*`）
1. **升级 `FMobaCueStyle`**（[MobaCuePalette.h](../../Source/MobaDemo/Public/Presentation/MobaCuePalette.h) / `.cpp`）：
   - 为每个 Cue 样式正式支持三色阶（`DarkRimColor`、`PrimaryColor`、`CoreColor`）、地面贴花材质（`Ground`）、持续/爆发 Paragon 粒子（`TObjectPtr<UParticleSystem> LoopParticle`、`TObjectPtr<UParticleSystem> BurstParticle`、`float ParticleScale`、`FVector ParticleOffset`）、以及可选 3D 特效专用网格（`TObjectPtr<UStaticMesh> AccentMesh` + `AccentMeshMaterial`，如海诺锚点旋转星环，**严格禁止传入 `/Engine/BasicShapes/Cylinder`**）。
   - 废除原先的 `AddRibbon` 塑料圆柱体生成路径。
2. **完善 `AMobaGCN_Sigil`、`AMobaSkillImpact` 与受击/武器表现**：
   - `AMobaGCN_Sigil`（持续类状态/领域 Cue）激活时同步生成并挂载 `LoopParticle` 与可选 `AccentMesh`，在 `OnRemove` 与 `EndPlay` 严格关闭并销毁所有动态粒子与辅助组件，确保死亡/失视野/回城中断零残留。
   - `AMobaSkillImpact`（瞬发爆发类 Cue）按阵营区分敌我警戒色：敌方技能边缘自动注入深绯红对比底边 `DarkRimColor`，保留自身高光纹理而不把整个圈涂死为荧光粉。

### 4.2 三英雄已核验真实 Paragon 粒子与表现装配清单

> **严格约束**：以下列出的每一个 `/Game/...` 粒子和网格路径均已在本工程 `Content/` 目录实测核验存在，装配脚本必须直接加载并断言非空，禁止瞎猜路径。

#### Hero 1「心魔六耳」（墨红炽金 · 火焰棒影 · 腾云驾雾）
1. **普攻 & 被动四连击（第 1~3 击连扫 + 第 4 击突进重劈）**：
   - 挥棍/命中挂接真实粒子：`/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_Primary_Trail` + 命中火花 `.../P_Wukong_GreatSage_Primary_ImpactFirey`；
   - 强化四连击第 4 击突进重砸额外触发：`/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Abilities/Primary/FX/P_Wukong_Impact_Empowered` + 窄长墨红炽金突进地面拖痕贴花。
2. **心能高涨（强化普攻待命 / 满能状态）**：
   - 角色周身/棍端挂载 `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_Toggle_Offense_LoopStaff`（随心能或强化普攻状态点亮），不再使用纯色轮廓。
3. **Q · 前尘断灭（瞬发劈击 + 0.5s 晕眩 + 1s 陷地减速）**：
   - 重劈斩痕：高对比矩形裂地焦痕贴花（深焦墨红描边 + 极淡赤焰底 + 炽金裂纹锋刃）+ `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_Poke_StaffExtend_Offensive` + `.../P_Wukong_GreatSage_Poke_OffensiveGroundInteraction` + `.../P_Wukong_GreatSage_Poke_ImpactFirey`；
   - 被陷地减速目标脚下挂持续 1s 暗焦地裂减速环（清晰不刺眼）。
4. **W · 冲霄撼岳（蓄力立棍浮空 → 跃击重砸）**：
   - 蓄力阶段（`GameplayCue.LiuEr.PoleVault`）：挂载真实火环粒子 `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_Toggle_StaffSwirls` + `.../P_Wukong_GreatSage_Toggle_Offense_BurstStaff` + 脚下三层蓄能金焰法阵贴花（随 `Seconds=1.5` 向内收拢聚气，绝无塑料圆柱体！）；
   - 落地重劈（`GameplayCue.LiuEr.Slam`）：挂载 `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_DJO_StaffImpact` + `.../P_Wukong_GreatSage_DJO_Radius` + `.../P_Wukong_GreatSage_DJO_StaffResolve` + 高对比裂地扩散环贴花。
5. **E · 十方俱焚（身外化身四连击 → 蓄势冲刺终结）**：
   - 阶段 1 化身连击（`GameplayCue.LiuEr.UltClones`）：连续触发 `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_ULT_CloneSpawn` 与 `.../P_Wukong_GreatSage_ULT_CloneDespawn` + 环形幻影金焰，体现身外化身穿梭打击；
   - 阶段 2 终结冲刺（`GameplayCue.LiuEr.Rush`）：彻底重写 `M_SunRush` 贴花（深墨红边缘焦痕 + 中央炽金双锋锐利流光刀气，内填充透明化 `0.20`，**彻底杜绝明黄蛋饼**！）并叠加真实粒子 `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Abilities/Poke/FX/p_StaffExtend_Shockwave` + `.../P_Wukong_GreatSage_DJO_WeaponFire`（消耗 60 能量满击飞时粒子缩放 `1.35x` 并爆出冲击金焰）。
6. **被动 · 筋斗云回城（`GameplayCue.LiuEr.CloudRecall`）**：
   - **完全替代塑料青蓝圆筒**：在角色脚下挂载真实祥云组合粒子 `/Game/Assets/Heroes/ParagonSunWukong/FX/Particles/Wukong/Skins/GreatSage/FX/P_Wukong_GreatSage_DJE_CloudSpawn` + `.../P_Wukong_GreatSage_DJE_CloudStep` + `.../P_Wukong_GreatSage_DJE_CloudExtraFootFX` + 起飞/落地 `.../P_Wukong_GreatSage_DJE_CloudBurst`。

#### Hero 2「海诺」（深海星盘 · 宿命流金 · 时空回溯）
1. **远程普攻 & 远程 Q（命运神杖 + 印记额外神杖）**：
   - 升级弹道类 `BP_HainuoOrb`、`BP_HainuoSpear`、`BP_HainuoEcho` 的静态/粒子结构：
     - 远程普攻弹道挂载 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Abilities/Primary/FX/P_Gideon_Primary_Projectile`，命中挂载 `.../P_Gideon_Primary_HitCharacter`；
     - 命运神杖 `BP_HainuoSpear` 与追芒神杖 `BP_HainuoEcho` 挂载 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Skins/Undertow/P_Gideon_RMB_Proj_Undertow` / `.../P_Gideon_Meteor_Trail_Undertow` 强拖尾 + 高对比蓝金能量核心，命中播放 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Abilities/Burden/FX/P_Gideon_Burden_HitCharacter`。
2. **命运印记（7s，目标标记）**：
   - 使用深蓝金微透明星盘贴花 + `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Abilities/Burden/FX/P_Gideon_Burden_DoT`（移除过于明亮且略显粉红的旧色调，改用澄澈青金 `Primary=(0.12, 0.72, 1.0)` + `Core=(1.0, 0.82, 0.36)`）。
3. **近战普攻 & 近战 Q（360° 命刃旋击 + 2s 减速）**：
   - 近战旋击（`GameplayCue.Hainuo.Sweep`）升级为双层高对比青金弧光环形刀芒贴花 + `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Abilities/Portal/FX/P_Gideon_RingLight`，干净利落不遮视野。
4. **W · 命途行游（穿行切换形态）**：
   - 起落点空间穿行触发 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Abilities/Portal/FX/P_Portal_Cast` / `.../P_Portal_Entrance_Undertow`；切近战后周身挂载清晰青金法盾气质微光（与远程序列明确区分）。
5. **E · 命运锚点（上一次远程最终点记录）**：
   - **彻底移除圆柱体**：采用专用星环网格 `/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Meshes/SM_Gideon_Ring_Outer`（配合 `M_Gideon_Ring_Glow` 或定制青金流光材质，低速稳重旋转）+ 真实传送锚点粒子 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Skins/Undertow/P_Portal_Exit_Undertow` + 精致低透深海星盘贴花。
6. **E · 命运领域（1.5s 霸体定身回溯）与己方防御塔 5 秒回溯**：
   - **领域期间（`GameplayCue.Hainuo.Domain`）**：深海藏青压暗轮廓底边 + 24 精细金刻度 + 明确逆时针旋转星盘指针（随 `1.5s` 精确倒转一圈）+ 极淡青蓝内部雾晕（`0.12` 不透明度，确保石板清晰）+ 3D 漩涡粒子 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Skins/Undertow/P_Gideon_Ultimate_Undertow`（适度缩放贴合领域半径）；
   - **领域结算爆裂（`GameplayCue.Hainuo.Shock`）**：挂载 `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Skins/Undertow/P_Gideon_MeteorBigImpact_Undertow` + 时空收缩波；
   - **己方防御塔 5 秒回溯/复活（`GameplayCue.Hainuo.TurretRewind`）**：塔座爆发宏伟时光重生粒子 `/Game/Assets/Heroes/ParagonGreystone/FX/Particles/Greystone/Skins/Novaborn/P_Greystone_Novaborn_HToKill_Resurrect` + `/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Skins/Undertow/P_Gideon_Meteor_Portal_Undertow` + 青金逆转时空阵地面贴花，演出辨识度拉满。

#### Hero 3「米莱狄」（海都皇室蓝紫 · 精密机械 · 电弧磁场）
1. **Q · 空中力量（扫射 + 第 3 击追踪导弹 + 分裂双机）**：
   - `BP_MiladyDrone` 主/子飞行器挂载机载核心电光 + 扫射枪口粒子 `/Game/ParagonGadget/FX/Abilities/Primary/FX/P_PrimaryZap_Muzzle`；
   - 第 3 击导弹 `BP_MiladyMissile` 挂载真实弹道拖尾 `/Game/ParagonGadget/FX/Abilities/Primary/FX/P_Gadget_Bullet_Trail_Smoke_Spline` + `.../P_PrimaryZap_Projectile_Trail`，命中爆裂 `.../P_PrimaryZap_Projectile_Explode_Player`；
   - 分裂后的 2 架子飞行器强化蓝紫双流光，双机同时命中触发 `50%` 减速时目标脚下出现清晰电弧减速环。
2. **W · 强制入侵（空投落地 + 1s 激活倒计时 + 2 仆从）**：
   - 空投落点（`GameplayCue.Milady.Drop`）使用深曜石蓝紫高对比六边形科技信标贴花 + 真实电磁落地爆发 `/Game/ParagonGadget/FX/Abilities/Ultimate/FX/P_Turret_Activation`；
   - 落地后前 `1.0s` 激活等待态（`State.Summon.Activating`）仆从脚下呈现蓝色充能闭合环，1 秒激活完毕闪光冲锋。
3. **被动 · 机械仆从自爆 & 大招狂暴加速**：
   - 自然到期/超 5 挤出自爆（`GameplayCue.Milady.MechExplode`）触发真实爆破粒子 `/Game/ParagonGadget/FX/Abilities/StickyBomb/FX/P_StickyBomb_Explosion_Unattached` + `.../P_PrimaryZap_Projectile_Explode` + 锐利六角电弧波纹；
   - 大招开启期间狂暴友方仆从（`+100%` 攻速/移速）脚下挂 `/Game/ParagonGadget/FX/Abilities/ElectroGate/FX/P_SpeedBuffActivate_Feet` 电光加速曳光。
4. **E · 浩劫磁场（信号装置弹道 + 0.75s 晕眩 + 6 跳磁场 + 延迟终爆）**：
   - 信号装置投射物 `BP_MiladySignalDevice` 挂载高辨识信标射线与拖尾 `/Game/ParagonGadget/FX/Abilities/VisionBot/FX/P_VisionBot_Lensflare` + `/Game/ParagonGadget/FX/Abilities/Primary/FX/P_PrimaryZap_Projectile_Trail`；
   - **标记持续 3s（`GameplayCue.Milady.UltMark`）**：彻底消除刺眼荧光芭比粉！改为 **深曜石暗红衬底 + 6 枚清晰独立扇形脉冲倒计时电弧格 + 内部低透明科技网格（`0.12`）+ 真实电弧环绕粒子 `/Game/ParagonGadget/FX/Abilities/Ultimate/FX/P_Turret_DamageFX` 与 `.../P_ElectroGate_Side`**；每 0.5 秒造成伤害时同步清晰脉动；
   - **3s 终结爆破（`GameplayCue.Milady.UltDetonate`）**：触发真实爆破粒子 `/Game/ParagonGadget/FX/Abilities/StickyBomb/FX/P_StickyBomb_Explosion_Unattached` + 扩散感电科技环。

---

## 5. 子阶段 8C：多维验收门禁、全套截图画廊与台账收尾

### 5.1 4 道硬性验收门禁
1. **门禁 1：UE 5.9 Win64 Development Editor 编译**
   - `0 Error`、零 UE 5.9 弃用 API 警告（归档至 `Saved/Phase8_VFX_Verification/EditorBuild.log`）。
2. **门禁 2：静态审计与反廉价特效自动化硬校验**
   - `Scripts/AuditPhase.py`：`0 violations`（归档至 `Saved/Phase8_VFX_Verification/Audit.txt`）。
   - 自动化断言检查（写入 `Scripts/Test8VFX.py`）：
     1. `DA_CombatEffects.Shell` 不允许引用 `/Engine/BasicShapes/Cylinder`；
     2. `AMobaSkillIndicator` 必须实例化并持有 `OuterRangeDecal`、`AimShapeDecal`、`TetherDecal`、`TargetLockDecal` 及对应 4 套非空指示器材质；
     3. 三英雄全部核心技能 Cue（至少 16 个关键样式/Impact 蓝图）均挂载并成功加载了非空、存在的 Paragon `UParticleSystem`（或对应合法专有 3D 特效网格）；
     4. 各核心地面材质内部不透明度与自发光参数符合第 2 节规范上限，无盲目全满过曝。
3. **门禁 3：双客户端 Dedicated Server PIE 视觉截图画廊（归档于 `Saved/Phase8_VFX_Verification/`）**
   必须真实在 `L_Mojia1v1` 双端 DS PIE 下摆拍以下 **16 张必查特写截图**（支持自动与人工逐张核验，确保无蛋饼、无塑料圆柱、无芭比粉、指示器完整清晰）：
   - **技能指示器专项（6 张）**：
     1. `IND_Line_LiuErQ.png`（前尘断灭：英雄外圈最大射程 + 平行指向箭头 + 心能放大对比清晰）；
     2. `IND_TargetAoE_LiuErW_Charging.png`（冲霄撼岳蓄力中：外圈射程 + 引导虚线 + 落点准星 + **炽金蓄力进度环，绝不变灰/不变冷**）；
     3. `IND_Line_HainuoQ_MarkedEcho.png`（海诺远程 Q：指向箭头 + 前方已标记目标高亮星标）；
     4. `IND_Line_HainuoW_MeleeVsRanged.png`（海诺 W：落点存在敌方英雄时实时切换近战金青预判指示）；
     5. `IND_Line_MiladyQ_SplitPreview.png`（米莱狄 Q：指向箭头 + 末端 `±18°` 分裂轨迹虚线）；
     6. `IND_SingleTarget_MiladyE_Lock.png`（米莱狄 E：即使未指中目标也有外圈射程，锁定敌方英雄/防御塔时出现旋转四角准星 + 连线）。
   - **三英雄实战特效专项（10 张）**：
     7. `VFX_LiuEr_Q_Cleave.png`（墨红炽金裂地斩痕 + 棒影火星粒子）；
     8. `VFX_LiuEr_W_Slam.png`（蓄力火环收拢 + 砸地裂纹冲击粒子）；
     9. `VFX_LiuEr_E_ClonesAndRush.png`（化身幻影粒子 + 重做后低内透墨红炽金冲刺拖尾，彻底告别黄色蛋饼）；
     10. `VFX_LiuEr_CloudRecall.png`（真实祥云粒子筋斗云回城，彻底告别青色塑料圆筒）；
     11. `VFX_Hainuo_Q_VolleyAndMark.png`（神杖蓝金拖拽弹道 + 高对比命运星盘印记）；
     12. `VFX_Hainuo_E_DomainAndAnchor.png`（深海藏青金刻度时钟领域 + `SM_Gideon_Ring_Outer` 星环锚点）；
     13. `VFX_Hainuo_TurretRewind.png`（防御塔金色时空重生光柱复活演出）；
     14. `VFX_Milady_Q_MissileAndSplit.png`（导弹真实烟雾电弧拖尾 + 分裂双机光效）；
     15. `VFX_Milady_W_DropAndMechExplode.png`（蓝紫六角空投电弧 + 机械仆从自爆火花）；
     16. `VFX_Milady_E_MagneticFieldAndDetonate.png`（深绯红/皇家紫 6 格倒计时电弧磁环 + 终爆脉冲，彻底告别芭比粉）。
4. **门禁 4：Phase 7 全套玩法零回归**
   - 重新运行 `Scripts/PIE7.py`，确保 Phase 7（含 Phase 3B / 4 / 6 回归）所有服务端+双端客户端功能断言 `100% PASS`。

### 5.2 进度台账更新与本地 Git 检查点
- 4 道门禁全部通过后，在 [Progress_Ledger.md](../Progress_Ledger.md) 末尾追加 **Phase 8：王者荣耀对标技能指示器与三英雄战斗特效重做** 真实修改文件、资产清单与截图验证总结；
- 按阶段执行本地 Git 提交（`feat(phase8a): ...`、`feat(phase8b): ...`、`docs(phase8): ...`），**严禁 `git push`**。
