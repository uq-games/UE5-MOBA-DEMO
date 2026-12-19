# Phase 12 商业级动画蓝图与蒙太奇重做、防遮挡指示器重构、操控手感打磨与 GPT Image 美术级 UI 升级规范

> **文档定位**：本规范面向 `MobaDemo`（UE 5.9 + GAS + Dedicated Server + 墨家机关道 1v1）在 Phase 11 架构统一与方案 B UI 落地之后的**高品质打磨阶段**。核心聚焦四大试玩体验短板：
> 1. **动作僵硬、抽搐与物理贴图问题**（将 5 节点玩具版动画蓝图升级为完整多状态商业级 `AnimGraph` + 惯性混合 + 上下半身双 Slot + 恢复骨骼/布料物理 + 合理前摇/后摇 + `AnimNotify_SendGameplayEvent` 精准打点）；
> 2. **操控手感偏轻飘与 PC/手机切换操作摩擦**（强化 XY+FOV 俯视角震屏重量感、初始镜头默认最远、小地图拖动时支持走位且松手自动回角色、加入安全防露草的待机自动普攻）；
> 3. **技能指示器误投影在防御塔底座上**（彻底废弃 `UDecalComponent` 绘制技能指示器，改为贴地水平平面网格 + 王者方案 2“防御塔稳稳压住主体 + 塔身位置隐约透出极淡方向轮廓线”，并全非地面关闭 `bReceivesDecals`）；
> 4. **UI 美术质感与元素错位纠偏**（**明确调用 GPT Image 生成高清国风美术贴图导入 `UTexture2D`**，告别代码 `DrawLine`/纯色块拼装；快购装备移至屏幕左侧中部边缘；复活倒计时彻底移出人物血条上方，改为屏幕中上方复活横幅 + 底部头像压暗倒计时）。
>
> **增量保留声明**：严格保留 Phase 11 已建立的对称英雄目录（`Hero/Common/`、`Hero/Hainuo/`、`Hero/Milady/`、`Hero/LiuEr/`）、一技能一 GA 子类架构与 `MobaPlayerController` 零英雄硬编码解耦，**严禁**执行 `git reset --hard` 或 `git clean`。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **支柱一（12A 商业级动画蓝图、蒙太奇节奏与物理材质修复） → 支柱二（12B 重量级打击震屏、最远镜头、小地图拖拽与自动普攻） → 支柱三（12C 贴地 Mesh 方案 2 防遮挡指示器） → 支柱四（12D GPT Image 美术资源生成导入与 UI 布局纠偏） → 支柱五（12E 全量自动化验收与里程碑 Git 留档）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（全部修改后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件（所有动画蓝图、蒙太奇、纹理导入、材质、Widget、关卡修改必须通过 UE5 编辑器 Python API 与 C++ 工具完成并保存）；
   - 所有新增/修改音效引用统一使用 `TSoftObjectPtr<USoundBase>`；
   - Dedicated Server 严禁生成任何 UMG、Decal、地面指示器 Mesh、音频或粒子组件；
   - `MobaPlayerController.cpp` 严禁回退任何 `#include "Hero/..."` 具体英雄头文件或 `Cast<AMoba...>` / `IsA<AMoba...>()` 硬编码特判。

---

## 1. 支柱一 · 商业级动画蓝图（ABP）、蒙太奇节奏、骨骼物理与贴图修复（Phase 12A）

### 1.1 彻底升级三英雄动画蓝图（告别 5 节点 `BlendListByBool` 玩具版）
当前 [MobaAnimTools.cpp](../../Source/MobaTools/MobaAnimTools.cpp) 为 `ABP_MobaHainuo`、`ABP_MobaMilady`、`ABP_MobaLiuEr` 生成的 `AnimGraph` 仅有 `Idle` / `Jog` 两个序列加一个 `BlendListByBool` 和一个 `DefaultSlot`，导致起步/急停滑步、击飞时直立升空、边走边轻施法硬卡脚、切回待机时硬跳帧。

本阶段需升级 `UMobaHeroAnimInstance` 及 `UMobaAnimTools`（通过 UE Python / C++ 编辑器工具重编译保存 `ABP_MobaHainuo`、`ABP_MobaMilady`、`ABP_MobaLiuEr`）：
1. **完整 Locomotion 状态机 + 惯性混合（Inertialization）**：
   - 在 `UMobaHeroAnimInstance` 中暴露平滑计算的状态变量：`Speed`（插值后水平速度）、`bMoving`、`bStarting` / `bStopping`、`bStunned`（`State.CrowdControl.Stun`）、`bAirborne`（`State.CrowdControl.Airborne` 或 `MovementComponent->IsFalling()`）、`bDead`（`State.Dead`）、`bRangedForm`（海诺远程态标识）；
   - 在 `AnimGraph` 构建完整 `Locomotion` 状态机：**`Idle` ↔ `JogStart` → `Run`（使用基于速度的 1D BlendSpace 或平滑混合，消除急起急停滑步）→ `JogStop`**；
   - 在最终输出前接入 **`Inertialization`（惯性混合）** 节点（配合蒙太奇与状态切换），保证任意受击/技能打断/停步均丝滑过渡无抽搐跳帧。
2. **海诺双形态移动姿态区分**：
   - 海诺在 `bRangedForm == true` 时使用 Paragon Gideon 原库 **`TravelMode_Hover_Idle` / `TravelMode_Hover_Fwd`**（御风悬浮飘逸移动，一眼看清为远程形态）；
   - 切换为近战双刃形态（`bRangedForm == false`）后使用沉稳踏地的 **`Idle` / `Jog_Fwd_Start` / `Jog_Fwd` / `Jog_Fwd_Stop`**，形成鲜明的远近战动态辨识度。
3. **完整受控 / 浮空 / 死亡状态分支**：
   - 状态机显式接入三英雄 Paragon 原库动画：
     - **眩晕（`bStunned`）**：进入 `Stun_Start` → `Stun_Loop`；
     - **浮空/击飞（`bAirborne`）**：进入浮空姿态（如 Wukong `Jump_Apex` / `Q_Fall_Loop`，Gideon `Jump_Idle_Loop`，Gadget `Jump_Loop`）并在落地瞬间平滑过渡回地面；彻底解决被六耳大招击飞时保持站姿垂直升空的尴尬画面；
     - **死亡（`bDead`）**：播放原库 `Death` / `Gadget_Death_A` 倒地并保持最终帧（不循环弹起）。
4. **上下半身双 Slot 分层融合（`DefaultSlot` + `UpperBody`）**：
   - 在 `AnimGraph` 中加入 **`LayeredBlendPerBone`**（以 `spine_01` 为骨骼分界），新增 **`UpperBody` Slot**；
   - **分工原则**：重型全身发力技（六耳强化砸击、W 冲锋、E 立巨型金箍棒；海诺 W 跃迁、E 展开领域；米莱狄大招投掷）走全身 `DefaultSlot`；轻量化移动可兼顾施法/辅助动作（如米莱狄 Q 二段分裂指挥、部分技能收招残余动作、普攻衔接过渡）走 `UpperBody`，实现“腿照常流畅走位、上身抬手释放”。

### 1.2 骨骼物理、布料模拟与贴图材质问题排查与修复
1. **布料与附属骨骼物理修复**：
   - **海诺（Gideon）**：排查 `BP_Hero_Hainuo` SkeletalMesh 的布料（Chaos Cloth）与原生 `PostProcessAnimBlueprint` 启用状态及阻尼配置；在 W 位移起落及 E 时空回溯瞬移时，对 `GetMesh()` 显式触发布料瞬移重置（`ETeleportType::TeleportPhysics` / `ForceClothNextUpdateTeleportAndReset()`），彻底避免披风在瞬移瞬间炸裂穿模；同时微调外挂静态网格 `Staff`（`Hainuo_PrototypeStaff`）的左手挂点局部旋转与偏移，避免施法时法杖刺穿胸膛或手臂。
   - **米莱狄（Gadget）**：启用并验证背部标志性机械臂的骨骼随动（接入原库 `PostProcessAnimBlueprint` / 骨骼控制微动），让机械臂在待机、奔跑和施法时保持机械感呼吸起伏与瞄准展开，不再像死物一样焊死在背上。
   - **心魔六耳（Wukong Infernal）**：核查头饰飘带、肩甲与尾巴骨骼物理随动正常，且彻底淘汰会导致武器骨骼剧烈异形拉伸捅出屏幕的畸变段。
2. **贴图与材质冲突修复**：
   - 核查 [MobaCharacterBase.cpp](../../Source/MobaDemo/Private/Character/MobaCharacterBase.cpp) 中的 `RefreshBush`（入草半透明）与受击闪白（Hit-Flash）：避免在多材质槽（含皮肤、金属护甲、眼睛、半透明布料）角色上粗暴全槽替换单一材质或破坏 PBR 金属/法线参数（优先使用 `SetOverlayMaterial` 叠加半透明/受击闪白材质并在退出时置空 `nullptr`，或精确安全恢复原材质槽），确保 Paragon 原版高精度皮肤贴图与材质光影层次零损失。

### 1.3 三英雄全动作重配 + 真实前摇/后摇 + `AnimNotify_SendGameplayEvent` 精准对齐
> **核心节奏原则**：彻底废除此前将 1.5~1.8s 原版舒展动作暴力压缩成 `0.32s~0.44s` 的“3~4 倍速抽搐”做法。每个战斗技能统一建立三段式节奏：
> **① 清晰前摇蓄势（Windup，约 `0.22s ~ 0.34s`） → ② 在真实发力挥击/出手帧挂接 [AnimNotify_SendGameplayEvent](../../Source/MobaDemo/Public/Animation/AnimNotify_SendGameplayEvent.h) 触发 `HitEventTag`（[UMobaTargetedMontageAbility](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaTargetedMontageAbility.h) 优先监听动画事件精确判定伤害/投射物生成/顿帧/震屏，保留定时器超时兜底防丢包与 Dedicated Server 无渲染同步校验） → ③ 舒展后摇（Recovery，配合 `0.18s ~ 0.25s` 柔和 `BlendOut` 与可移动取消窗口）**。
>
> **自主调优授权**：明确授权 GPT 在 UE5 编辑器中实际检视 Paragon 原库各动作曲线与骨骼状态，允许自主微调裁剪起止帧、播放速率、混合时间（`BlendIn` / `BlendOut`）以及通知事件帧，确保肉眼观感自然舒展、无抽搐无跳帧。

三英雄动作重配参考基准如下：

| 英雄 | 技能/状态 | 旧版问题 | 新版重配与节奏目标 |
| :--- | :--- | :--- | :--- |
| **心魔六耳**<br>(`Wukong_Infernal`) | **待机/跑动** | `Idle`/`Jog_Fwd` 硬切 | `Idle ↔ Jog_Fwd_Start → Jog_Fwd → Jog_Fwd_Stop` + `Inertialization` |
| | **普攻 A/B/C** | `0.67s` 无收棍动作 | `Primary_Melee_A/B/C_Slow` 放缓至 **`0.78~0.85s`**（前摇 `~0.24s`），接 `_Recovery` 自然收棍 |
| | **强化普攻** | 共用 `0.44s Q_Slam`，棍子捅出屏幕顶部 | **禁用 `Q_Slam`！** 拆分为：跃起追击段 `Jump_Start` / `Primary_Melee_Air` → 落地重砸 **`Primary_Melee_D_Slow`**（总长 **`~0.78s`**，前摇 `~0.22s`，零穿屏拉伸长棍） |
| | **Q 技能（矩形劈砍）** | 共用 `0.44s Q_Slam`，`Strike 0.15s` 太急 | 改为 **`Primary_Melee_E_Slow`** 或 **`RMB_Hit`**，放缓至 **`~0.72s`**（前摇 **`~0.24s`** + `AnimNotify` 精确挥砍出伤） |
| | **W 技能（矩形冲锋）** | 衔接太快像瞬移抽搐 | 蓄力 `RMB_Targeting_Start/Loop` → 突进 `RMB_Push` / `Q_Flip_Fwd` → 横斩收尾 `Primary_Melee_C_Slow`（冲锋段约 `0.65s`） |
| | **E 大招（巨型金箍棒）** | 共用 `0.44s Q_Slam`，毫无大招仪式感 | 选用厚重施法/砸地 **`Cast`** 或高权重降速重砸剪辑（总长 **`~0.95s`**，前摇蓄势 **`~0.34s`** → 砸地帧同步擎起巨型金箍棒 + `0.07s` 顿帧 + 重震屏） |
| **海诺**<br>(`ParagonGideon`) | **待机/跑动** | 远程近战同款僵硬走姿 | 远程使用 **`TravelMode_Hover_Idle / Fwd`** 御风漂浮；近战使用 **`Idle / Jog_Fwd_Start / Jog_Fwd / Stop`** 沉稳踏地 |
| | **普攻（远/近）** | `0.69s` 法杖偶有穿胸 | 远程 `Primary_Attack_A/B_Medium`（`~0.78s`）；近战 `Primary_Attack_C_Medium` 与 `RMB_Cast` 交替（`~0.76s`）+ 法杖 Socket 角度校准 |
| | **Q 技能（穿透/环斩）** | 远程 `0.22s` 略急 | 远程改用前推投掷感强烈的 **`PortalBlast`**（总长 **`~0.82s`**，前摇 **`~0.26s`**）；近战保留 **`CosmicRift_Execute`**（`~0.85s`） |
| | **W 技能（位移切态）** | `Torn_Space` 压成 `0.32s` 抽搐且炸披风 | 放缓至 **`~0.58s`**（前摇 `~0.15s` + 跃迁 `0.28s` + 落势 `0.15s`）+ 布料 `TeleportPhysics` 稳定 |
| | **E 大招（领域回溯）** | `Blackhole_Start` `0.38s` 偏急 | `Blackhole_Start` 放宽至 **`~0.55s`** 浮空张臂起手 → `BlackHole_Loop` → 回溯 `UnderTow_Recall`（`~0.60s`） |
| **米莱狄**<br>(`ParagonGadget`) | **待机/跑动** | 背后机械臂死板无呼吸 | `Jog_Fwd_Start → Run_Fwd → Jog_Fwd_Stop` + 背部机械臂呼吸与施法动态驱动 |
| | **普攻** | `LMB_Fire` 抬手略急 | 改用原库 **`LMB_Fire_A/B/C_Slow_V1`**（总长 **`~0.78s`**，前摇 `~0.24s`） |
| | **Q 技能（空中力量）** | `0.14s` 出手太快 | **`Ability_Q`** 放缓至 **`~0.78s`**（前摇 **`~0.22s`** 抬臂发射）；二段分裂指令走 `UpperBody` 轻手势不打断走位 |
| | **W 技能（部署仆从）** | `Throw_Ready(Additive转)` + `Cast` 拼接跳帧 | **移除硬拼接！** 单一干净使用 **`Cast`** 或非跳帧舒展投放剪辑（总长 **`~0.65s`**，前摇 **`~0.22s`**） |
| | **E 大招（浩劫磁场）** | `Ability_Q_Target` + `Cast` 拼接跳帧 | **移除硬拼接！** 单一干净使用舒展 **`Cast`**（总长 **`~0.82s`**，前摇 **`~0.26s`**）+ 背部机械臂蓄光齐射 |

---

## 2. 支柱二 · 操控手感重量化与操作体验优化（Phase 12B）

### 2.1 俯视角震屏与打击重量感升级（`AMobaCameraRig`）
- **根因**：当前 [MobaCameraRig.cpp](../../Source/MobaDemo/Private/Camera/MobaCameraRig.cpp) 的 `ImpactKick` 仅在 Z 轴上下震动 `4 ~ 10 cm`，在 `1350~2100 cm` 俯视角下投影位移不足 2 像素，完全感觉不到震动。
- **改法**：升级 `AMobaCameraRig::ImpactKick` 与 `CalcCamera`：
  - 改为**俯视角清晰可感的 XY 平面阻尼多频震动**（沿着画面水平/垂直屏幕空间方向高响应衰减：轻击振幅约 `14 ~ 18 cm` 持续 `0.16s`；重击/六耳强化砸击/六耳立棍大招/米莱狄引爆振幅约 `28 ~ 40 cm` 持续 `0.24 ~ 0.30s`）；
  - 为重击档位叠加**轻微 FOV 冲击脉冲**（命中瞬间 FOV 短促收缩约 `1.8° ~ 2.5°` 后弹簧般回弹至基准 FOV），与 `0.05s ~ 0.07s` 本地顿帧、受击闪白、沉重低频打击音效精准同帧触发（严格绑定于 `AnimNotify` / 实际命中爆发帧，禁止脱离动作瞎震）。

### 2.2 初始镜头默认最远视距
- 在 [MobaCameraRig.h](../../Source/MobaDemo/Public/Camera/MobaCameraRig.h) / `.cpp` 中将 `MaxZoomLength` 设为 `2100.f`（或 `2000~2200 cm` 舒适最远俯视角），并在构造时默认将 **`CameraBoom->TargetArmLength = MaxZoomLength`**，确保玩家进局第一秒即为最远开阔视野；滚轮缩放仍支持在 `[MinZoomLength, MaxZoomLength]` 区间平滑调节。

### 2.3 拖动小地图支持同时移动 + 松手自动回到角色身上
- 改造 [MobaCameraControlComponent.h/.cpp](../../Source/MobaDemo/Public/Camera/MobaCameraControlComponent.h) 与 [MobaMinimapWidget.cpp](../../Source/MobaDemo/Private/UI/MobaMinimapWidget.cpp)：
  1. **区分“小地图临时窥屏”与“主动 Y 键解锁自由镜头”**：
     - 新增临时窥屏状态（`bMinimapPeeking = true` 及 `BeginMinimapPeek(WorldPoint)` / `EndMinimapPeek()`）；
     - 玩家在小地图上左键按下或按住拖动时，相机平滑移动到鼠标所指地图世界位置；
     - **一旦松开小地图左键（或捕获中断/失焦）**，调用 `EndMinimapPeek()`：**只要玩家未主动通过 `Y` 键切换为永久自由镜头，相机立刻自动平滑回弹聚焦到自己英雄身上（无需再手动按 `Space`）**；
  2. **拖动小地图的同时支持右键控制英雄走位**：
     - 在 `UMobaMinimapWidget::NativeOnMouseButtonDown` 中，当左键按住拖曳小地图（`HasMouseCapture()`）期间若玩家按下**鼠标右键**，不要被鼠标捕获吞掉——通过 `AMobaPlayerController` 直接按屏幕视口射线触发常规地面右键走位（`OnMoveStarted` / `IssueMoveToCursor`），完美复刻“左手/左键拉小地图观察局势，右手/右键照样流畅走位”的手感。

### 2.4 待机自动普攻（Auto-Attack）
- 在本地玩家控制链路（[MobaClickMoveComponent](../../Source/MobaDemo/Public/Framework/MobaClickMoveComponent.h) / `AMobaPlayerController`）实现标准的 MOBA 自动普攻：
  - **触发条件（全部满足才自动出手）**：
    1. 英雄存活且已就绪、未处于自由移动寻路中（无活跃路径跟随点）、未正在激活其他技能或回城、未处于硬控阻断状态；
    2. **草丛安全守卫**：**若英雄处于草丛隐身（`ASC->HasMatchingGameplayTag(MobaTags::State_InBush)`），严禁自动普攻**，防止蹲草埋伏时自动 A 兵暴露自身视野；
    3. 当前主攻普攻技能未处于冷却/不可用，且在自身当前基础普攻射程（`GetBasicAttackRange()`）内存在**己方视野可见的敌方有效目标**（优先级：敌方英雄 > 残血/最近小兵 > 野怪 > 可攻击建筑）；
  - **执行链路**：通过既有本地输入激活普攻链路提交服务端校验（周期性检测如 `0.18s~0.25s`，**严禁**在 `Tick` 发 `Reliable` RPC），玩家一旦发出移动指令或点击释放任意技能立即优先执行玩家手操指令。

---

## 3. 支柱三 · 技能指示器彻底重做 — 方案 2（贴地 Mesh 防御塔压制 + 极淡透视轮廓）（Phase 12C）

### 3.1 彻底弃用 `UDecalComponent`（根治“指示器涂抹在防御塔底座上”）
- **问题本质**：`UDecalComponent` 是 3D 体积盒向下投影，凡落入盒体且开启 `bReceivesDecals` 的建筑底座、塔身、英雄，都会被强制把指示器贴图印到侧面和台阶上（导致扭曲重叠）。
- **重构架构（[MobaSkillIndicator.h/.cpp](../../Source/MobaDemo/Public/Presentation/MobaSkillIndicator.h)）**：
  1. **全部指示器图层改为贴地水平 `UStaticMeshComponent`（Plane Mesh）**：
     - 将 `OuterRange`、`AimShape`（箭矢、矩形、扇形、圆环、落点圈）、`Tether`（牵引线）、`TargetLock`、`SecondaryLock` 全部从 `UDecalComponent` 重构为贴于地面 `Z = GroundZ + 2.5 cm` 的水平 `UStaticMeshComponent`（使用平整单位方形静态网格并关闭碰撞 `NoCollision`、`CastShadow = false`、`bReceivesDecals = false`）；
  2. **实现王者荣耀同款“方案 2 双层遮挡”渲染**：
     - 在 `Scripts/Assemble12Indicators.py` 中为每类指示器材质建立**双 Pass（或双叠层 Mesh 组件）**：
       - **主视觉层（`bDisableDepthTest = false`，标准深度测试）**：高精度亮青/炽金 `BLEND_TRANSLUCENT`, `MSM_UNLIT` Shader。因为平面处于地面 `Z = +2.5cm` 而防御塔、水晶、英雄、小兵、草丛模型立于地面之上，硬件深度缓冲天然让**防御塔与底座 100% 稳稳压住主指示器，完全不会爬到塔身上或发生任何贴图拉伸**；
       - **透视辅助轮廓层（`bDisableDepthTest = true`，极淡边缘线框）**：紧贴主视觉层同坐标同步变换，材质设置仅渲染最外缘极细描边轮廓且不透明度严格压低至 **`0.15 ~ 0.18`**。当指示器被宽大防御塔或水晶挡住后半段时，玩家透过塔身可以隐约看见一条淡淡的指向轮廓线（不迷失瞄准方向），而主体依然干净被塔压在下方！
  3. **全非地面单位关闭 `bReceivesDecals` 双保险**：
     - 在 `AMobaStructureBase`、`AMobaCharacterBase` 及 [Scripts/build_mojia_1v1_map.py](../../Scripts/build_mojia_1v1_map.py) 中，显式将所有防御塔、底座、水晶、英雄、小兵、野怪、草丛与装饰柱组件的 `bReceivesDecals` 设为 `false`（仅地面可行走 Deck 为 `true`），保证防御塔预警圈、受击贴花等其余地面 Decal 同样绝不爬墙糊塔。

### 3.2 三英雄全技能指示器逐一精修与对齐
- **海诺**：Q（远程长箭头 + 宽度标尺；近战圆形环斩范围）、W（位移穿透箭头 + 外圈）、E（680cm 圆形领域圈）；
- **米莱狄**：Q（宽轨双机分裂航道预览指示器）、W（圆形落点圈 + 牵引线 + 外圈）、E（单体锁定圈 + 牵引线）；
- **心魔六耳**：Q / W（与服务端 OBB 1:1 严格等长等宽的定向长方形指示器 + 蓄力动态填色进度）、强化普攻（脚下索敌金环 + 锁定准星）、E（圆形巨型金箍棒冲击范围圈）。
- **要求**：所有指示器必须边缘锐利、材质无锯齿、在防御塔旁与英雄脚下遮挡关系 100% 正确。

---

## 4. 支柱四 · GPT Image 美术级 UI 贴图生成导入 & UI 布局纠偏（Phase 12D）

### 4.1 强制使用 GPT Image 绘制高清游戏美术贴图（彻底消灭代码 `DrawLine` 与纯色矩形感）
当前小地图底图、塔/水晶图标靠 `NativePaint` 的 `DrawLine` 硬画，选人界面与底栏也偏代码矩形拼装。**本阶段明确要求 GPT 调用自身的图像生成能力（GPT Image）绘制以下全套《王者荣耀》青金暗墨国风美术资产**，先生成干净高分辨率 PNG（如 `Content/Assets/UI/GeneratedSource/`，无需提交过大的无用中间冗余，保留可复用生成脚本/清晰源图），再通过 UE Python（`unreal.AssetImportTask` + `TextureGroup.TEXTUREGROUP_UI` + `CompressionSettings.TC_EditorIcon` 或 `TC_Default` 带 Alpha）批量导入工程 `/Game/Assets/UI/Art/` 并保存为 `UTexture2D`：

1. **`T_Minimap_Mojia1v1`**：手绘俯视墨家机关道高清小地图地形贴图（精准对照当前紧凑地图几何坐标：中央圆形机关战场、南北斜向石砖兵线、四块青绿草丛、双方防御塔基座、红蓝水晶台地与泉水），**彻底替换 `MobaMinimapWidget::NativePaint` 里的 38px 灰色 `DrawLine`**；
2. **高精小地图图标套组（透明背景 PNG）**：
   - `T_MapIcon_Tower_Blue` / `T_MapIcon_Tower_Red`（带金属雕纹的防御塔矢量/手绘徽标）；
   - `T_MapIcon_Crystal_Blue` / `T_MapIcon_Crystal_Red`（精致发光水晶核心徽标）；
   - `T_MapIcon_Crab`（河道机关蟹小图标）；
   - `T_MapIcon_Anchor`（海诺青金时空锚点图标）；
   （*仍可在 UI 叠一层简洁动态圆形生命值圆弧与保护盾环，但图标本体必须使用美术贴图而非代码折线*）；
3. **选人界面全套国风美术贴图**：
   - `T_HeroSelect_BG`：墨家机关道高空国风机关峡谷选人大气背景图（暗调雅致，不抢英雄焦点）；
   - `T_HeroSelect_CardFrame`：精致金属暗金英雄展示卡框；
   - `T_UI_LockInBtn`：高质感国风金蓝主行动按钮贴图（锁定/开始对战）；
4. **底部战术中控台 & 顶栏美术框体**：
   - `T_HUD_ConsoleFrame`：方案 B 底部居中对称战术中控台国风雕花金属底框（9-Slice / 贴合底板，保留通透质感与精美边框装饰）；
   - `T_HUD_PortraitRing`：圆形英雄头像立体金边装饰环；
   - `T_HUD_SkillFrame`：技能槽金属国风切角边框；
   - `T_HUD_TopBar`：顶部对阵记分栏对称底框；
5. **阵亡复活横幅美术底图**：
   - `T_HUD_RespawnBanner`：屏幕中上方阵亡复活倒计时专用国风警示横幅底图。

> **尺寸对齐硬校验**：导入 `T_Minimap_Mojia1v1` 后，务必校验蓝方视角的左下—右上斜向布局与红方视角的 180° 翻转旋转（按 `LocalTeam` 自动旋转小地图底图渲染角度或严格对应 UV 投影矩阵），保证地图上小地图画的防御塔、草丛、泉水坐标与实际 3D 英雄/防御塔图标 100% 严丝合缝！

### 4.2 两项 UI 布局硬纠偏
1. **快购装备移至屏幕左侧中部边缘（王者荣耀竖排贴边快购槽）**：
   - 彻底从左上角小地图旁边移除 `QuickBuyButton`（小地图右侧恢复干净留白）；
   - 在**屏幕左侧中部边缘**建立精致的竖排贴边快购组件：自动展示 1~2 件当前最推荐可购/待攒钱装备（纯装备图标 + 金币数字 + `[G]` 角标，足够金币时触发微光脉冲提示；点击直接向服务端发起购买）。
2. **复活倒计时彻底移出人物血条上方**：
   - 检查并清除 [MobaOverhead.cpp](../../Source/MobaDemo/Private/UI/MobaOverhead.cpp) / `WBP_OverheadHealthBar` 中人物头顶血条上方的复活倒计时数字/文本，死亡状态直接隐藏头顶血条组件；
   - 在死亡复活等待期间改用双位置标准提示：
     - **位置一（屏幕中上方）**：优雅弹出带有 `T_HUD_RespawnBanner` 底图的「**阵亡复活倒计时横幅**」（显示大号清晰复活秒数 + 轻量低饱和/暗角屏幕提示）；
     - **位置二（底部中控台头像）**：英雄圆形头像压暗，正中央叠加醒目大号数字倒计时；复活瞬间自动平滑消失并恢复鲜亮屏幕与头像。

---

## 5. 支柱五 · 全量自动化验收、1920×1080 视觉矩阵与里程碑 Git 留档（Phase 12E）

全部改动完成后，按顺序执行以下完整门禁并将 1920×1080 实机截图归档至 `Saved/Phase12_Verification/`（**必须逐张肉眼审视所有截图，确认无遮挡错位、无穿屏、无代码感粗劣拼图**）：

1. **资源生成、导入与资产重编**：
   - 确认 GPT Image 生成的所有 UI 美术贴图成功导入 `/Game/Assets/UI/Art/`；
   - 依次无错运行 `Assemble12Anim.py`（重建升级版 `ABP_Moba*` 与合理倍速+`AnimNotify` 蒙太奇）、`Assemble12Indicators.py`（双层贴地平面 Mesh 材质）、`Assemble12UI.py`（接入方案 B + 美术贴图 + 左中快购 + 复活横幅）、`build_mojia_1v1_map.py`（若更新了非地面 `bReceivesDecals` 则同步重烘焙并保存关卡）；
2. **UE 5.9 C++ 编译门禁**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 12 Build` → **0 Error、0 弃用警告**；
3. **静态架构审计门禁**：
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**；
   - 核查 `MobaPlayerController.cpp` 仍保持零英雄头文件与零英雄特判硬编码；
4. **编辑器冒烟测试**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 12 Startup Scripts/TestEditorStartup.py` → 全通过；
5. **Phase 12 专项自动化验收与视觉核查（`Scripts/Test12Polish.py`）**：
   必须在真实 PIE + Dedicated Server/双客户端模式下跑通断言并截取清晰 1920×1080 实机图：
   - **`P12_01_HeroSelect_ArtUI.png`**：选人界面加载成功，呈现 GPT Image 绘制的高清国风背景、英雄卡片框与按钮质感；
   - **`P12_02_MinimapArt_LeftQuickBuy_MaxZoom.png`**：进局初始 `TargetArmLength` 处于最远档位（`>= 2000 cm`）；左上角展示高清手绘墨家机关道小地图底图与美术级塔/水晶/河蟹图标且小地图旁无孤立快购球；左侧中部边缘显示竖排快购槽；验证**按住拖动小地图时右键依然成功触发英雄移动指令，松开小地图左键后相机自动平滑回到英雄身上**；
   - **`P12_03_IndicatorUnderTower_Hainuo.png` / `_LiuEr.png` / `_Milady.png`**：让三英雄分别对着防御塔与水晶方向瞄准指示器，**实机断言+肉眼确认：指示器使用水平地面 Mesh 而非 Decal；防御塔、底座与水晶模型 100% 稳稳压在地面指示器上方、底座表面零涂抹变形，且塔身位置隐约可见极淡的方向参考轮廓线**；
   - **`P12_04_Animations_LiuEr_Hainuo_Milady.png`（及多帧状态图）**：验证三英雄新 `ABP_Moba*` 包含完整状态机/`Inertialization`/双 Slot；六耳强化普攻无穿屏拉伸长棍且 4 技能动画各自独立不抽搐；海诺远程御风漂浮移动 vs 近战踏地且位移后披风正常；米莱狄无拼接跳帧；受击飞呈真实浮空姿态；`AnimNotify_SendGameplayEvent` 正确触发技能判定与 XY+FOV 俯视角震屏；
   - **`P12_05_AutoAttack_And_RespawnBanner.png`**：验证待机时自动索敌普攻敌方目标（且入草 `State.InBush` 后停止自动普攻防露视野）；验证英雄死亡后头顶血条上无倒计时，屏幕中上方弹出国风复活倒计时横幅 + 底部头像压暗显示倒计时；
6. **既有核心回归**：
   - 更新并全量通过 `Test11Overhaul.py`、`Test10Core.py`、`TestKeyboard.py`；
7. **进度台账与里程碑本地 Git 留档**：
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md) 记录 Phase 12 全部变更、动画配置表与截图路径；
   - 按里程碑提交本地 Git Commit（`12A` 商业级动画系统与物理贴图修复 → `12B` 手感震屏/最远镜头/小地图拖拽与自动普攻 → `12C` 贴地方案 2 防遮挡指示器 → `12D` GPT Image 美术 UI 与布局纠偏 → `12E` 全量验收封版，**严禁 `git push`**）。
