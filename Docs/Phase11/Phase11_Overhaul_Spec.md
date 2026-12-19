# Phase 11 架构统一重构、战斗打击感升级、地图重构与王者级图形化 HUD 规范

> **文档定位**：本规范面向 UE 5.9 + GAS + Dedicated Server 1v1 MOBA Demo 的一次**全链路架构统一与表现升级大迭代**。旨在彻底清理前序阶段遗留的三英雄架构割裂、控制器硬编码耦合、地图空旷与防御塔/水晶双 Bug、英雄技能机制偏差、动作打击感不足及 UI 文本堆砌问题，一次性交付具备高完成度与商业展示质感（对标《王者荣耀》表现级）的 1v1 墨家机关道版本。
>
> **增量保留声明**：严禁执行 `git reset --hard` 或 `git clean` 破坏既有工程有效资产与测试基础设施；若需重构类继承或目录拆分，必须同步提供 `Assemble11Arch.py` 蓝图 Reparent 与必要的 `Config/DefaultEngine.ini` `[CoreRedirects]` 兜底，保证全资产零报错、零丢失属性。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **支柱一（11A 三英雄与 GAS 架构统一重构） → 支柱二（11B 地图紧凑重塑、塔/水晶双 Bug 根治、河蟹巡逻与小地图） → 支柱三（11C 三英雄机制精准还原、六耳悟空化重做与全局打击感） → 支柱四（11D 王者国风 × PC 对称中控台纯图形化 UI 方案 B） → 支柱五（11E 全量自动化验收与里程碑 Git 留档）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（所有检查结束后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁在磁盘上直接读写或修改二进制 `.uasset` / `.umap` 文件（所有蓝图、材质、Widget、关卡修改必须通过 UE5 编辑器 Python API 脚本完成并保存）；
   - 所有音效资产引用统一使用 `TSoftObjectPtr<USoundBase>`（禁止硬引用 `TObjectPtr<USoundBase>`）；
   - **Hero ASC 归属**：玩家英雄 `UMobaAbilitySystemComponent` 与 `UMobaAttributeSet` 必须挂载在 `AMobaPlayerState` 上，服务端在 `PossessedBy`、客户端在 `OnRep_PlayerState` 调用 `InitAbilityActorInfo(PS, this)`；小兵、野怪、机械仆从、防御塔、水晶挂载在自身 `AActor` 上；
   - **Meta Attribute 规范**：伤害计算统一通过 `IncomingDamage`（仅 `PostGameplayEffectExecute` 执行扣血、护盾抵消、清零与死亡/击杀归属，`PreAttributeChange` 仅做 Clamp）；
   - **Dedicated Server 隔离**：Dedicated Server 严禁生成任何 UMG、Decal、Billboard、音频或粒子组件；所有敌方血条、状态标记、小地图头像与锚点表现均不得穿透草丛隐身或战争迷雾。

---

## 1. 支柱一 · 三英雄与 GAS 架构彻底统一重构（Phase 11A）

### 1.1 现状诊断（必须彻底消灭的四类架构债务）
1. **目录与文件严重混杂**：
   - 玩家没有看错：当前三个英雄采用了三种完全不同的文件组织方式——海诺代码集中在 `Hero/MobaHainuo.h`（却混入了表现层 `AMobaGCN_Sigil`），米莱狄代码集中在 `Hero/MobaMilady.h`，而心魔六耳（`AMobaLiuErCharacter` + `UMobaGA_LiuEr`）竟与通用抽象基类 `UMobaHeroSkill` 及通用回城 `UMobaGA_Recall` 混写在同一份 `Hero/MobaHeroSkill.h` 中。
2. **上帝技能类泛滥（一类包办四技能）**：
   - 12 份蓝图资产（`Content/Blueprints/AbilitySystem/{Hainuo,Milady,LiuEr}/GA_*`）分别只继承自 3 个单体上帝类 `UMobaGA_Hainuo`、`UMobaGA_Milady`、`UMobaGA_LiuEr`，内部靠大量 `InputTag == Q / W / E / Attack` 条件分支硬塞四个技能的状态机、指针、计时器与校验逻辑，极其脆弱且难以扩展。
3. **Hero Character 与 Ability 职责边界不清**：
   - 部分技能逻辑散落在 Hero 类中（如直接对外暴露内部状态定时器或让技能相互跨越读取内部字段），三英雄之间没有统一的状态查询与输入分发约定。
4. **`MobaPlayerController.cpp` 存在跨英雄硬编码耦合**：
   - `MobaPlayerController.cpp` 直接 `#include "Hero/MobaHainuo.h"` 和 `"Hero/MobaMilady.h"`，并在多处出现 `Cast<AMobaMilady>`、`IsA<AMobaLiuErCharacter>()`、`Cast<UMobaGA_LiuEr>`、`IsA<AMobaHainuo>()`、`State_Mark_Hainuo` 等分支特判，违背开闭原则。

### 1.2 目标统一架构与目录规范
将 `Source/MobaDemo/Public/Hero/`、`Private/Hero/` 与 `Presentation/` 重构为清晰对称的模块化结构：

```text
Source/MobaDemo/{Public,Private}/
├── Presentation/
│   └── MobaGCN_Sigil.{h,cpp}                  # 从 MobaHainuo 抽离，归位表现层
└── Hero/
    ├── Common/
    │   ├── MobaHeroSkill.{h,cpp}              # 纯抽象技能基类（不含六耳与回城实现）
    │   └── MobaGA_Recall.{h,cpp}              # 独立通用回城技能
    ├── Hainuo/
    │   ├── MobaHainuoCharacter.{h,cpp}        # AMobaHainuo（核心类与形态/锚点状态）
    │   ├── MobaHainuoAnchor.{h,cpp}           # AMobaHainuoAnchor
    │   ├── MobaHainuoBolt.{h,cpp}             # AMobaHainuoBolt
    │   └── Abilities/
    │       ├── MobaGA_HainuoBase.{h,cpp}      # 海诺技能公共辅助（如读取形态/锚点）
    │       ├── MobaGA_Hainuo_Attack.{h,cpp}   # UMobaGA_Hainuo_Attack（远程单体/近战顺劈）
    │       ├── MobaGA_Hainuo_Q.{h,cpp}        # UMobaGA_Hainuo_Q（穿透长矛 + 回响追击）
    │       ├── MobaGA_Hainuo_W.{h,cpp}        # UMobaGA_Hainuo_W（位移 + 远程原地固定锚点 + 切态）
    │       └── MobaGA_Hainuo_E.{h,cpp}        # UMobaGA_Hainuo_E（大范围扩散领域 + 回溯）
    ├── Milady/
    │   ├── MobaMiladyCharacter.{h,cpp}        # AMobaMilady（充能组件/活跃无人机/大招磁场追踪）
    │   ├── MobaMiladyDroneActor.{h,cpp}       # AMobaMiladyDroneActor
    │   ├── MobaMiladyMechCharacter.{h,cpp}    # AMobaMiladyMechCharacter + AMobaSummonAIController + UMobaMechStats
    │   ├── MobaSignalDevice.{h,cpp}           # AMobaSignalDevice
    │   └── Abilities/
    │       ├── MobaGA_MiladyBase.{h,cpp}
    │       ├── MobaGA_Milady_Attack.{h,cpp}   # UMobaGA_Milady_Attack
    │       ├── MobaGA_Milady_Q.{h,cpp}        # UMobaGA_Milady_Q（一二段发射/分裂控制）
    │       ├── MobaGA_Milady_W.{h,cpp}        # UMobaGA_Milady_W（消耗充能部署机械仆从）
    │       └── MobaGA_Milady_E.{h,cpp}        # UMobaGA_Milady_E（浩劫磁场发射）
    └── LiuEr/
        ├── MobaLiuErCharacter.{h,cpp}         # AMobaLiuErCharacter（心能读写与被动状态）
        ├── MobaGoldenStaffActor.{h,cpp}       # AMobaGoldenStaffActor（悟空式巨型金箍棒表现载体）
        └── Abilities/
            ├── MobaGA_LiuErBase.{h,cpp}       # 六耳技能公共辅助（矩形 OBB 判定、心能读取）
            ├── MobaGA_LiuEr_Attack.{h,cpp}    # UMobaGA_LiuEr_Attack（普攻 + 悟空式跃击重砸）
            ├── MobaGA_LiuEr_Q.{h,cpp}         # UMobaGA_LiuEr_Q（定向长方形劈砍与心能加成）
            ├── MobaGA_LiuEr_W.{h,cpp}         # UMobaGA_LiuEr_W（定向长方形蓄力冲锋）
            └── MobaGA_LiuEr_E.{h,cpp}         # UMobaGA_LiuEr_E（原地立起巨型金箍棒 + AoE 击飞伤害）
```

> **重要说明**：在 UE 模块 `Public/Hero/...` 分文件夹时，可保留各模块内部的 `#include "Hero/Hainuo/..."` 路径规范并清理无用的旧头文件（确认所有 `MobaDemo.Build.cs` Public/Private IncludePaths 能直接解析）；同时**保持英雄主类名 `AMobaHainuo`、`AMobaMilady`、`AMobaLiuErCharacter` 与原有 SubActor 类名不变**（或严格配置 `ClassRedirects`），使现有英雄蓝图 `BP_Hero_*`、`BP_Hainuo*`、`BP_Milady*` 与关卡引用无缝承接。

### 1.3 一技能一 GA 子类与蓝图零破坏迁移
1. 每个技能拆分为**独立的 `UGameplayAbility` 子类**：严禁再在单个 GA 类内部靠 `InputTag` 分支写多套完全不相干的技能状态机。
2. 编写并在编辑器无头脚本中执行 `Scripts/Assemble11Arch.py`：
   - 对 12 份技能蓝图分别执行 `unreal.BlueprintEditorLibrary.reparent_blueprint`：
     - `GA_Hainuo_Attack` → `UMobaGA_Hainuo_Attack`、`GA_Hainuo_Q` → `UMobaGA_Hainuo_Q`、`GA_Hainuo_W` → `UMobaGA_Hainuo_W`、`GA_Hainuo_E` → `UMobaGA_Hainuo_E`；
     - `GA_Milady_Attack` → `UMobaGA_Milady_Attack`、`GA_Milady_Q` → `UMobaGA_Milady_Q`、`GA_Milady_W` → `UMobaGA_Milady_W`、`GA_Milady_E` → `UMobaGA_Milady_E`；
     - `GA_LiuEr_Attack` → `UMobaGA_LiuEr_Attack`、`GA_LiuEr_Q` → `UMobaGA_LiuEr_Q`、`GA_LiuEr_W` → `UMobaGA_LiuEr_W`、`GA_LiuEr_E` → `UMobaGA_LiuEr_E`；
   - 重新编译并保存全部蓝图（必要时将原通用属性如 `Preview`、`Montage`、`Shot`/`Sweep`/`ActivationEffect` 等迁移并验证数值未丢失，同时可保留过渡期旧属性名或通过脚本显式回填默认资产引用，防止 Reparent 掉引用）。

### 1.4 职责边界与消除 `MobaPlayerController` 硬编码耦合
1. **职责边界铁律**：
   - **`AMobaHeroCharacter` 子类**：仅管理角色持久性资源、组件与可复写的多态 UI/状态查询接口（例如 `GetHeroFormEmblemKind()`、`GetSpecialResourceSummary()`、`CanHeroAutoTargetMark()` 等）。
   - **独立 GA 子类**：独占单技能 `CanActivateAbility`、前摇/释放、服务端命中逻辑、二段交互、冷却与资源消耗提交。
2. **消除 `MobaPlayerController.cpp` 的英雄类型特判**：
   - 在 `MobaPlayerController.cpp` 中彻底移除 `#include "Hero/MobaHainuo.h"`、`#include "Hero/MobaMilady.h"`，禁止任何 `Cast<AMobaMilady>`、`IsA<AMobaHainuo>()`、`IsA<AMobaLiuErCharacter>()`、`Cast<UMobaGA_LiuEr>`；
   - 统一通过 `UMobaHeroSkill` 与 `AMobaHeroCharacter` 的多态虚拟接口分发交互：
     - `virtual bool UMobaHeroSkill::TryHandlePressedRecast(UAbilitySystemComponent& ASC, const FGameplayTag& InputTag, const FVector& CursorPoint)`（由 `UMobaGA_Milady_Q` 重写处理二段分裂及秒 `11` 预输入）；
     - `virtual bool UMobaHeroSkill::ShouldBypassPreviewOnPress(const UAbilitySystemComponent& ASC) const`（按下即触发二段，跳过拖拽预览）；
     - `virtual bool UMobaHeroSkill::TryHandleActiveInputRelease(const FGameplayTag& InputTag, const FVector& CursorPoint)`（由 `UMobaGA_LiuEr_W` 重写蓄力松手释放）；
     - `virtual bool UMobaHeroSkill::TryHandleCursorRedirect(const FVector& CursorPoint)`（若存在二段转向技能，通过多态转发）；
     - 通用印记瞄准高亮与特殊范围提示通过 `UMobaHeroCharacter` 虚函数或统一 `GameplayTag` 查询，彻底实现“加第 4 个英雄时 `MobaPlayerController.cpp` 零改动”。

---

## 2. 支柱二 · 地图紧凑重塑、塔/水晶双 Bug 根治、河蟹巡逻与小地图（Phase 11B）

### 2.1 墨家机关道 1v1 紧凑比例重塑（`Scripts/build_mojia_1v1_map.py`）
- **现状问题**：当前中路长 `±7750 cm`、宽 `2600 cm`，对 1v1 节奏偏空旷，双方从泉水/塔下交锋走位耗时过长、画面显空；且塔与水晶比例庞大加剧了空间失调感。
- **重塑规格（精确对称）**：
  - 将地图尺寸按约 **25% ~ 30%** 收敛为更紧凑的 1v1 竞技尺度（以下为参考锚定标尺，脚本内所有 Deck、Chamfer、Pillar、Lights、NavMesh、CameraBounds、小地图 `WorldExtent` 须全部联锁对齐）：
    - **泉水中心**：`X = ±5500 cm`（原 `±7750`）；
    - **水晶核心**：`X = ±3400 cm`（原 `±4650`）；
    - **回血圣坛（HealPack）**：`X = ±2350 cm`；
    - **外防御塔**：`X = ±1720 cm`（原 `±2350`）；
    - **中路河道战斗区**：`X ∈ [-1150, +1150]`，兵线主通道半宽从 `1300 cm` 收紧至 **`950 cm`（全宽 19 米）**，中路河道略宽处半宽约 `1150 cm`；
    - **中路四块对称草丛**：按新河道边缘等比内移（确保处于新兵线视觉外侧边缘，不突兀遮路且不与通道脱节）；
    - **同步对齐**：更新 `AMobaPlayerController` / `AMobaCameraRig` / `AMobaMinimapWidget` / `AMobaFogOfWarActor` 所使用的地图世界坐标边界常量，确保小地图坐标映射、镜头限位与战争迷雾覆盖新版地图严丝合缝，重新运行脚本生成并保存 `/Game/Assets/Maps/L_Mojia1v1` 及重烘焙 NavMesh。

### 2.2 问题 A 单独根治：防御塔 & 水晶视觉与不可走底座过大
- **现状数值**：外塔骨骼模型 `scale = 0.90` + 隐形 `Turret_NavBlocker` 达 `400×400×550 cm`；水晶骨骼模型 `scale = 1.55` + `Crystal_Base` `1.20` + 隐形 `Crystal_NavBlocker` 达 `680×680×820 cm`，把水晶周边挖成近 7 米的庞然大物。
- **修改要求**：
  1. 在 [Scripts/build_mojia_1v1_map.py](../../Scripts/build_mojia_1v1_map.py) 中同步下调建筑视觉缩放：
     - 外防御塔：`SKEL_TURRET_LIGHT/DARK` 缩放由 `0.90` 降至 **`0.62`**，`Turret_Base` 降至 **`0.48`**，`Turret_Ring` 降至 **`0.60`**；
     - 水晶：`SKEL_INHIB_LIGHT/DARK` 缩放由 `1.55` 降至 **`0.95`**，`Crystal_Base` 降至 **`0.76`**；
  2. 收紧隐形 `NavBlocker` 尺寸，贴合实际底座边缘：
     - `Turret_NavBlocker`：`scale = (2.1, 2.1, 4.2)`（约 `210 × 210 cm`）；
     - `Crystal_NavBlocker`：`scale = (3.0, 3.0, 5.2)`（约 `300 × 300 cm`）；
  3. 在 [MobaStructureBase.cpp](../../Source/MobaDemo/Private/Structure/MobaStructureBase.cpp) 中收紧交互碰撞胶囊体：
     - 外塔默认 `Radius ≈ 95.f, HalfHeight ≈ 175.f`；
     - 水晶默认 `Radius ≈ 125.f, HalfHeight ≈ 195.f`。

### 2.3 问题 B 单独根治：点击防御塔 / 水晶附近地面无反应
- **根因链路（三点叠加，必须全部修净）**：
  1. `AMobaStructureBase` 的 `CapsuleComponent` 使用 `BlockAllDynamic`，且塔身骨骼/底座网格默认阻挡 `ECC_Visibility`；
  2. 右键点击**己方防御塔/水晶周围**或**受保护不可攻击的敌方水晶周围**时，`MobaClickMoveComponent` 进入 `IssueMoveToCursor()`，调用 `GetHitResultUnderCursorByChannel(ECC_Visibility)`，射线在半空中被巨大的塔身/胶囊拦截，拿到高达 `Z = 150~450 cm` 且位于 `NavBlocker` 死区内部的 `ImpactPoint`；
  3. 随后的 `NavSystem->ProjectPointToNavigation` 因超出合法投影容差返回失败，函数直接静默 `return;`，导致点击地面毫无反馈、角色完全不动。
- **根治方案**：
  1. **分离点击通道**：
     - 在 [MobaStructureBase.cpp](../../Source/MobaDemo/Private/Structure/MobaStructureBase.cpp) 中，对结构体的 `Collision` 胶囊及视觉子组件**显式设置 `SetCollisionResponseToChannel(ECC_Visibility, ECR_Ignore)`**（保留 `ECC_WorldDynamic` 以便 `TraceCombatCursor` 精确点选攻击可攻击的敌方防御塔）；
     - 在 [Scripts/build_mojia_1v1_map.py](../../Scripts/build_mojia_1v1_map.py) 中，将所有塔身、塔座、水晶核心、水晶底座、支柱等非地面建筑静态/骨骼网格统一设置对 `ECC_Visibility` 为 `ECR_Ignore`（例如新增或统一使用 `configure_structure_visual` 辅助函数），确保**只有可行走地面 Deck 才响应地面点击射线**。
  2. **地面寻路射线兜底与边缘推出**：
     - 在 [MobaClickMoveComponent.cpp](../../Source/MobaDemo/Private/Framework/MobaClickMoveComponent.cpp) `IssueMoveToCursor()` 中：优先做仅命中 `ECC_WorldStatic` 地面或过滤忽略非地面 Actor（`AMobaStructureBase`、`APawn`、带 `NavBlocker` 的辅助体）的 `LineTraceMulti`；若仍未命中合法地面，自动与地面平面 `FPlane(FVector(0, 0, OwnerZ), FVector::UpVector)` 求交兜底；
     - 在 `UpdatePathToLocation()` 中：若初始 `ProjectPointToNavigation` 在小范围内失败，扩大水平投影搜索（如 `FVector(420.f, 420.f, 600.f)`），若点击位置位于防御塔/水晶 `NavBlocker` Footprint 内，则沿“目标点 → 最近可行走边缘（优先沿玩家指向反推或从建筑中心辐射推出）”计算贴边落脚点并正常触发移动与绿色地面点击指示圈，**严禁静默吞点击**。

### 2.4 河道野怪（河蟹）游走巡逻机制
- **现状问题**：`AMobaNeutralAIController::Think()` 在 `State == EState::Idle` 时直接 `return;`，导致河蟹出生后永远龟缩在角落一动不动。
- **修改要求**：
  1. 在新紧凑地图（`X ∈ [-350, +350]` 中路河道）中将河蟹出生点摆放在河道中轴显眼侧（例如 `(0, -680)` 或 `(0, 680)` 偏内侧通道），让双方刚到河道就能看到河蟹刷新与游走；
  2. 在 [MobaNeutralCamp.h](../../Source/MobaDemo/Public/AI/MobaNeutralCamp.h) / `.cpp` 中为 `AMobaNeutralAIController` 补全 **`EState::Patrol` 巡逻状态机**：
     - 生成 3~4 个沿着中路河道南北向舒展的巡逻路径点（如横跨 `Y ∈ [-720, +720]`，小幅 S 形偏移）；
     - 河蟹刷新后自动进入 `Patrol`，以自然悠闲移速（如 `~190~220 cm/s`）来回游走，到达每个巡逻点后停顿 `1.2 ~ 2.0s` 喘息再转向下一个点；
     - 受到攻击时进入战斗（受击小幅躲闪/反击或按既有设定迎战），脱离仇恨回到巡逻路线后平滑切回 `Patrol`。

### 2.5 小地图防御塔、水晶、锚点与河蟹高对比度图标
重构 [MobaMinimapWidget.cpp](../../Source/MobaDemo/Private/UI/MobaMinimapWidget.cpp) 的地图实体绘制（替换原有直径仅 7px 的暗淡空心菱形）：
- **防御塔**：绘制醒目的**实心带白/金外描边堡垒塔楼轮廓图标**（直径约 `15~18px`，内部实心高亮蓝/红 + 顶部微缩生命值圆弧），被摧毁后立即变为暗灰空壳/隐去；
- **水晶**：绘制更大号的**实心八角/菱形发光基地核心图标**（约 `20~24px`），在处于无敌保护状态时外圈加一层淡金青保护环；
- **海诺时空锚点**：在蓝方/海诺小地图视角下绘制清晰的**青金色双环锚点徽标**（带倒计时外弧），**严禁赋予锚点任何战争迷雾或草丛侦测视野**；
- **河道野怪（河蟹）**：刷新前显示清晰的**金黄色刷新倒计时环形圆标**，存活巡逻期间在小地图实时跟随河蟹移动位置显示**亮金黄色小图标**。

---

## 3. 支柱三 · 三英雄机制精准还原、六耳悟空化重做与全局打击感（Phase 11C）

### 3.1 全英雄通用打击感与动作流畅度升级（告别僵硬）
为消除“人物动作僵硬、像木桩互抽”的体验问题，在 `AMobaHeroCharacter`、`UMobaHeroSkill` 与表现层系统统一接入四项机制：
1. **客户端本地命中顿帧（Hit-Stop）**：
   - 在 `AMobaHeroCharacter` 上提供客户端表现辅助方法 `PlayLocalHitStop(float Duration, float SlowRate = 0.08f)`（仅非 Dedicated Server 执行，使用本地计时器临时压低 `GetMesh()->GlobalAnimRateScale`，严禁改动服务端时间或物理速度）；
   - 触发场景：六耳强化普攻下砸与大招砸棒、海诺近战斩击、米莱狄大招引爆、关键命中瞬间，施加 `0.045s ~ 0.065s` 极短顿帧。
2. **微镜头震动（Camera Shake）**：
   - 在本地 `AMobaPlayerController` 上接入轻/重两档程序化或资产化的短促俯视角微震动（`UCameraShakeBase` 子类或 `MobaCameraRig` 短周期阻尼偏移震动，振幅克制在俯视角舒适区间 `4~12 cm`、`0.14~0.22s`，不影响点选精度）。
3. **受击闪白反馈（Hit-Flash）**：
   - 英雄/小兵/野怪受击触发 `GameplayCue.Combat.Hit` 时，在本地骨架网格材质动态参数上叠加 `0.08s` 脉冲受击高亮闪白，配合清晰的飞溅受击粒子与干脆音效。
4. **动作收招移动打断（Animation Recovery Cancel）**：
   - 普攻与释放技能在核心命中点（`ResolveHit`）完成后的收招阶段（Recovery Window），设置标志允许新移动指令通过 `Montage_Stop(0.14f)` 平滑 Blend Out 打断后摇动画并立即恢复行走，杜绝“放完技能原地卡半秒才走”的僵硬感。

### 3.2 海诺（Hainuo）精修
1. **Q 技能（命途之刃 / 远程神杖）强制穿透 + 多目标受击 VFX**：
   - 为 `AMobaProjectileBase` 新增 `UPROPERTY(EditDefaultsOnly) bool bPiercing = false;` 与去重集合 `TSet<TWeakObjectPtr<AActor>> PiercedActors;`；
   - 当 `bPiercing == true`（`BP_HainuoSpear` 开启）时，`Tick()` 中每次扫掠命中新敌方单位，**立即对该单位执行 `OnServerHit`（伤害 + 挂命运印记 + 触发命中点独立 `GameplayCue.Combat.Hit` 受击粒子与音效）**，并将其写入 `PiercedActors` 防止同一目标单次飞行被重复扣血，**弹体继续直线高速飞行直至 `Travel >= MaxRange`**；
   - **重要联动检查**：Q 穿透命中多个敌人都分别挂上命运印记后，若海诺触发印记追击/回响（`AMobaHainuoBolt`），所有带印记敌人的同步回响表现和受击特效也必须逐个完整生效。
2. **命运印记视觉位置精确规范**：
   - **英雄单位**：`MarkEmblem` 清晰显示在 **`[英雄名字 + 血条]` 的正上方**（英雄头顶信息层序由上到下为：`命运印记图标 → 控场读条(有控场时) → 英雄名字 → [等级徽章 | 分格血条 | 形态Logo]`）；
   - **小兵与野怪**：不显示名字，印记直接显示在 **`[血条]` 正上方**。
3. **远/近战图形 Logo 化（彻底去除 `远` / `近` 纯文字）**：
   - 在 `Scripts/Assemble11UI.py` 生成或装配两枚高辨识度图标（纹理或 UI 矢量材质：`T_Icon_Hainuo_Ranged` 发光金蓝法杖徽记、`T_Icon_Hainuo_Melee` 青金双刃徽记）；
   - 头顶血条右侧与底部战术中控台英雄头像旁均显示对应图形 Logo，切形态瞬间触发徽章脉冲缩放光效，**页面上不再出现“远”/“近”汉字标签**。
4. **大招（命运回溯）领域尺寸扩增 + 向外扩散圆环波纹**：
   - 将领域检测与视觉半径由 `420 cm` 扩大至 **`680 cm`**；
   - 更新领域地面材质与 Cue：释放瞬间从海诺脚下向 `680 cm` 边界**高速蔓延扩散一圈耀眼金蓝时间波纹环**，并在领域持续期保持清晰边界光幕与倒流光尘。
5. **锚点小地图显示与零视野红线**：
   - 保持并断言验证 `AMobaHainuoAnchor` 的 `Sight->VisionRadius == 0.f`，`ProvidesVision()` 永远返回 `false`；
   - 在小地图上清晰绘制己方时空锚点位置与倒计时环。

### 3.3 米莱狄（Milady）精修
1. **Q 技能（空中力量）完整四阶段运动曲线 + 末端淡出**：
   - 更新 `AMobaMiladyDroneActor` 与 `UMobaGA_Milady_Q`：
     - **发射**：1 段释放出 1 架主机沿施法方向前飞；
     - **分裂展开**：按下 2 段 Q（含 `0.14s` 前摇秒按预输入）后，分裂成 2 架子机在约 `0.18s` 内平滑横向展开至 `±95 cm`；
     - **并排扫射**：中段航程（例如总航程约 28% ~ 68% 区间）保持双机并排压进扫射，发射紫色能量激光，命中叠加双倍减速；
     - **重新合并**：航程后段（约 68% ~ 86% 区间）两架子机平滑向中心线收束重新合二为一（或合拢并肩贴合继续直飞）；
     - **极限距离平滑淡出（核心要求）**：无论全程是否分裂、无论处于何种形态，当飞行距离进入最后 `~170 cm`（约 `0.25s`）时，连续驱动无人机动态材质的透明度参数 `FadeAlpha: 1.0 → 0.0` 并平滑收起尾焰与激光束，结束后再安全 `Destroy()`，杜绝凭空闪烁消失。
2. **大招（浩劫磁场）眩晕 + 头顶悬浮累积无人机 + 结算爆发**：
   - 命中敌方英雄或防御塔瞬间施加 **`0.75s` 眩晕**（清晰触发头部旋转眩晕光效）；
   - 同时在目标头顶（血条上方或英雄头顶显著位置，防御塔亦在塔身显眼上方）生成一只**悬浮盘旋的微型机械磁场信标/无人机 + 环绕充能脉冲圈**（通过 `AGameplayCueNotify_Actor` 或复制挂载组件驱动）；
   - 在 3 秒标记期间，该目标每累计受到一次伤害（`AccumulatedTotalDamage` 增加），头顶悬浮无人机的转速、紫色脉冲光环频率与充能亮度随之逐级递增，让玩家直观看懂“正在往爆弹里灌伤”；3 秒结束时触发**大范围磁场坍缩爆裂 VFX/SFX + Micro Camera Shake**，折算累计伤害执行爆发结算（若提前击杀目标则原地引爆）。
3. **机械仆从去文字化**：
   - 彻底移除机械仆从头顶 `激活中`、`狂暴` 等中文提示；
   - 出生 1 秒部署期只展示**蹲伏起身动作 + 一条极细的纯图形化充能进度条**；被大招激发狂暴时，只用**紫色电流环绕特效 + 体型微膨胀红/紫高光**来直观表达，零冗余文字。

### 3.4 心魔六耳（LiuEr）— 矩形判定 + 悟空式重做（用户明确拍板）
1. **Q、W 技能统一为“朝向施法方向的长方形（OBB）”判定与指示器**：
   - 彻底放弃六耳 Q/W 服务端当前的圆形探测（`FindActorsInAimSphere`）；
   - 在 `UMobaGA_LiuErBase` 实现统一的**水平定向矩形（OBB）目标扫描函数**：输入原点 `Origin`、归一化方向 `Dir`、长度 `Length`、半宽 `HalfWidth`，过滤出水平投影满足 `0 <= ForwardProj <= Length` 且 `|RightProj| <= HalfWidth + TargetCapsuleRadius` 的所有有效敌方单位；
   - 同步使 `UMobaSkillIndicator` 对六耳 Q、W 显示与之完全等宽、等长的**朝向施法方向实心长方形指示器**（随心能增幅同步缩放长度与宽度，指示器看到多宽多长，服务端就砍多宽多长）。
2. **心魔能量条双位置纯图形显示（血条下 2/5 + 底部技能栏上）**：
   - **位置一（头顶血条下方）**：紧贴血条底部居中偏左起排布一条宽度严格等于**血条总宽 2/5（40%）**的紧凑分段心能条（无任何字样、无 `35/60` 数字），分 3 段刻度并在达 30 / 60 能量时依次亮起暗金/炽金流光；
   - **位置二（底部技能栏正上方）**：在方案 B 中控台正上方布置一条醒目的**3 段差分流光心能条**，满 30 格触发段间金红雷纹脉冲，满 60 格整条流光闪烁，彻底删掉此前丑陋的 `心能 35/60 · 范围 +14.6% · 强化普攻就绪` 文本串。
3. **普攻 & 强化普攻重做（孙悟空式：索敌范围圈 + 弧线跃击 + 一棒重砸）**：
   - **索敌范围圆环视觉**：只要六耳身上持有 `State.Buff.LiuErEnhancedAttack`，英雄脚下立即常驻显示一圈精致的**金红强化普攻索敌半径圆环**（当有效敌方目标进入圈内时，圆环边缘或目标脚下高亮锁定准星，直观提示可飞扑敲棒）；
   - **追击跃击 + 单次重砸一棒动作流程**：
     - 若索敌圈内有有效敌人（小兵/野怪/英雄/防御塔，按距离及英雄优先选择），触发快速且高张力的**短距弧线跃起追击（Travel Arc，落点止于目标攻击贴身距前）+ 空中举棒下砸一记重击**；若圈内无目标则原地向前方挥出强化重砸；
     - 命中瞬间伴随**扇形金红裂地贴花 + 清晰挥棒圆弧拖尾 + `0.055s` 命中顿帧 + Micro Camera Shake + 暴击/高额物理反馈**，彻底取代此前僵硬的 4 段连击。
4. **大招重做（孙悟空式：原地立起巨型金箍棒 + 范围击飞与伤害）**：
   - **彻底移除此前难看又僵硬的“分身四向冲锋”旧大招逻辑**，改为孙悟空招牌大招“如意金箍棒震地”：
     - 释放 E 时，六耳在原地同步猛砸/擎起一根**巨型金红发光金箍棒（`AMobaGoldenStaffActor`）**——金箍棒自地脉轰然拔起/天降立柱（两头耀眼金箍环绕、棒身铭文流光，约持续 `1.8s` 后金光消散），脚下同时炸开多层裂地冲击波圆环；
     - **服务端 AoE 击飞与伤害**：瞬间对圆形范围内（半径随当前心能 0/30/60 梯度扩大，例如基础 `420 cm` → 30能 `500 cm` → 60能 `580 cm`）所有敌方单位造成高额物理伤害 + **`0.85s` 范围击飞（挂 `State.CrowdControl.Airborne` + `LaunchCharacter` 显著抛空高度，再配合重型落地/顿帧/震屏）**，视觉、手感和辨识度一次到位。

---

## 4. 支柱四 · UI 系统全面重做 — 方案 B（王者国风美术 × PC 居中对称中控台 + 左上角小地图）（Phase 11D）

### 4.1 全局设计硬规则：零废话纯图形化（Zero-Prose Iconographic Rule）
参考《王者荣耀》战斗信息层级及现代 UE5 UMG Design Token / 材质驱动设计原则，本轮 UI 重做执行以下死命令：
1. **彻底封杀冗余文字与文本标签**：
   - 全局 HUD（除按 `Tab` 打开的详细战绩板、悬浮道具说明卡或商城明细外）**严禁出现任何带中文描述标签的长串**（彻底清理：`心能 35/60 · 范围 +14.6% · 强化普攻就绪`、`攻 60 法 0 护 20 速 450 暴 20%`、`远`/`近`、`激活中`、`狂暴`、`无锚点`、`分裂`、`K/D/A 0/0/0 CS 0` 等）；
   - **能用图形、进度条、扫光材质、灯珠、图标表达的，绝不用字**！
2. **仅保留必要高频单数字**：冷却剩余秒数（仅冷却中居中大字）、英雄等级（1~15）、金币数字、击杀比数字、比赛时间数字、极简图标旁单属性值。

### 4.2 方案 B 全屏布局与视觉构成（`1920×1080` 基准）
1. **左上角：高对比度圆角小地图 + 极简快购气泡**：
   - 圆角深蓝金双描边小地图框放置在**屏幕左上角**；
   - 内部渲染新版紧凑道路、实心防御塔图标（带血量圆弧）、实心发光水晶图标、英雄圆形头像（入草/入雾严格隐藏）、河蟹金标/倒计时环、己方海诺锚点图标；
   - 紧贴小地图右侧保留 1 枚悬浮式**圆形推荐出装快购按钮**（仅显示装备纯图标 + 底部金币数字 + 快捷键 `[G]` 小徽标，可买时边框流光闪烁，无多余中文名称条）。
2. **顶部居中：悬浮式国风对阵顶栏**：
   - 精巧窄幅对称对阵条：`蓝方大字击杀数 | 比赛时间 MM:SS | 红方大字击杀数`，两侧点缀小号图标化的个人 `战绩微标`（刀叉图标+数字 / 骷髅图标+数字 / 金币袋图标+数字），取代原有的 `K/D/A 0/0/0 CS 0` 文本。
3. **底部居中对称：王者国风 PC 战术中控台（核心改造区）**：
   - **底层质感**：深墨蓝半透明磨砂底板 + `1~2px` 暗金/亮金切角包边，紧凑收束在底部中央，占屏高度控制在合理区间不遮挡团战视线；
   - **左翼（身份与极简图标属性区）**：
     - 大尺寸圆形英雄头像 + 左下角金属立体等级徽章；
     - **形态图形 Logo 徽章**（海诺专属：发光神杖/双刃 Logo，非海诺自动折叠隐藏）；
     - 极简 `2×2` 或 `5` 枚纯图标微标栏：用极小清晰的**剑/法杖/盾牌/飞靴/暴击星**图标搭配纯数字（`60` / `0` / `20` / `450` / `20%`），彻底废除 `攻 60 法 0` 文本排版；
   - **中上方（英雄专属图形化机制区）**：
     - **六耳**：紧贴技能栏上方的 **3 格流光分段心能条**（纯图形，每格 20 点，内部渐变暗金→炽红+动态流光，强化普攻就绪时整条发光跳动）；
     - **米莱狄**：3 枚横向排布的**机械充能圆形灯珠** + 当前充能环形进度遮罩（可部署即亮起金紫核心灯，0 充能暗淡，无文字）；
     - **海诺**：1 枚精致的**时空锚点图形状态环**（有锚点时青金亮起并转圈显示剩余倒计时，无锚点时仅灰暗熄灭态，彻底废除 `无锚点` 文字）；
   - **中排（核心技能槽 `Q / W / E / 回城`）**：
     - 新建 UE5 UI 域扇形扫光材质 **`/Game/Blueprints/UI/M_UI_RadialCooldown`**：所有技能槽处于冷却时不再使用死板黑半透明方块遮罩，而是呈现**顺时针 360° 扇形扫光收窄进度** + 居中清晰粗体倒计时数字；
     - 技能就绪瞬间边界闪过一道金青流光脉冲；蓝量不足时叠加冷蓝色缺蓝暗调；处于硬控时叠加锁链图标提示；右下/左上角仅留极小 `Q / W / E / T` 键位标识；
   - **中下方（双层动态血蓝条 + 延迟扣血缓冲差分条）**：
     - 在宽幅分段血条背后叠加一层**延迟缓冲进度条（`DamageLagBar`：白色/暖橙红过渡色）**：当英雄瞬间吃到大伤害时，主绿/蓝血条立刻跌落，而缓冲条在约 `0.15s` 短暂滞留后平滑线性追赶回主血条末端，视觉打击感与商业质感瞬间拉满；
     - 血条下方为顺滑蓝色法力条（无蓝英雄如六耳可替换为纯净简洁能量底框或隐藏蓝条留给心能条）。
   - **右翼（装备与商店入口）**：
     - `2 × 3` 纯图形装备图标槽（已买装备显示图标，空槽显示暗金暗纹，悬停提示简化属性），旁侧放置一枚金色钱币图标 + 实时金币数按钮（点击可展开/收起视觉化商店浮层）。
4. **头顶信息层（`WBP_OverheadHealthBar`）纯图形重排**：
   - 英雄单位自上而下严格遵循：
     `[印记图标 MarkEmblem]` → `[控场读条(仅受控时显示)]` → `[英雄名称]` → `[金属等级盾] [分格血条 + 延迟扣血差分 + 护盾] [图形形态/强化微标]` → `[心能条 (宽=血条的2/5，仅六耳)]`；
   - 小兵/野怪/仆从：**隐藏名称、隐藏等级、隐藏冗余文字**，受印记时 `MarkEmblem` 紧贴血条正上方，仆从激活期只在下方显示极细白色充能条。
5. **`Tab` 战绩板 & `B` 商店浮层**：
   - 保留零额外 RPC，统一应用深蓝金国风材质与切角边框，全图形头像 + 图标化数据列（击杀/死亡/补刀/经济/6 格出装图标）。

---

## 5. 支柱五 · 全量自动化验收、视觉矩阵与里程碑 Git 留档（Phase 11E）

全部开发完成后，必须按顺序执行以下完整验证并输出视觉截图至 `Saved/Phase11_Verification/`：

1. **地图重建与资产装配脚本执行**：
   - 依次无错运行：
     - `Scripts/build_mojia_1v1_map.py`（重建紧凑版 `L_Mojia1v1` 及 NavMesh）；
     - `Scripts/Assemble11Arch.py`（12 份技能蓝图 Reparent 至独立 GA 子类 + 资产检验）；
     - `Scripts/Assemble11UI.py`（生成 `M_UI_RadialCooldown`、图形形态 Logo、方案 B 布局资产、2/5 头顶心能条、小地图建筑图标纹理/画刷）；
     - `Scripts/Assemble11FX.py`（海诺扩散波纹、米莱狄悬浮磁场无人机/激光淡出参数、六耳巨型金箍棒 `BP_LiuErGoldenStaff`、强化普攻索敌环与震屏/闪白）；
2. **UE 5.9 C++ 编译门禁**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 11 Build` → **0 Error、0 弃用警告**；
3. **静态架构审计门禁**：
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**；
   - 额外脚本/正则确认：`MobaPlayerController.cpp` **不再包含** `#include "Hero/MobaHainuo.h"`、`#include "Hero/MobaMilady.h"` 或 `Cast<AMobaMilady>` / `Cast<AMobaLiuErCharacter>` / `Cast<UMobaGA_LiuEr>` / `IsA<AMobaHainuo>()`。
4. **编辑器中文与启动冒烟测试**：
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 11 Startup Scripts/TestEditorStartup.py` → 全部通过。
5. **Phase 11 专项自动化验收与 1920×1080 视觉复核（`Scripts/Test11Overhaul.py`）**：
   必须在真实 PIE + Dedicated Server/客户端模式下跑通断言并截取清晰实机图逐张肉眼复核：
   - **P11_01_ArchitectureAndMap**：确认 12 份 GA 蓝图父类型各自独立；确认紧凑版墨家机关道新坐标（外塔/水晶缩水比例明显和谐）；
   - **P11_02_ClickNearStructures**：右键点击**己方防御塔脚下、己方塔后地面、受保护的敌方水晶边缘**，验证每次均产生合法地面寻路目标点且角色实际移动（100% 不吞点击）；
   - **P11_03_RiverCrabPatrolAndMinimap**：观测河蟹自动脱离出生原地并在河道巡逻移动，且左上角小地图清晰绘制出高对比度的实心防御塔、水晶、锚点与移动中的河蟹图标；
   - **P11_04_Hainuo_Pierce_Logo_Domain**：海诺 Q 一矛连续穿透前排小兵与后排英雄（双方同时掉血且均有受击特效与印记），印记处于英雄名字+血条正上方、小兵血条正上方；远程/近战使用纯图形神杖/双刃 Logo（无 `远`/`近` 字样）；大招显示扩大版领域与外扩光环；锚点 `VisionRadius == 0` 且小地图可见；
   - **P11_05_Milady_QMergeFade_UltDrone**：米莱狄 Q 依次验证“单机出击 → 二段分裂展开 → 并排扫射 → 重新合并 → 极限距离 `FadeAlpha` 渐隐淡出”；大招命中眩晕且敌方头顶生成悬浮旋转磁场无人机并随累计伤害升温最终爆裂；机械仆从头顶无 `激活中`/`狂暴` 文字；
   - **P11_06_LiuEr_Rect_WukongAA_GoldenStaffUlt**：六耳 Q/W 命中判定严格贴合定向长方形（站在侧面直角外不命中、矩形内必定命中）；血条下出现 2/5 宽纯图形心能条 + 底部技能栏上方 3 格流光心能条（零 `心能 35/60` 废话文本）；强化普攻开启脚下索敌环并触发悟空式跃击一棒；释放 E 原地拔起巨型金箍棒并造成范围击飞与伤害；
   - **P11_07_UISchemeB_RadialAndLagBar**：展示完整方案 B HUD——左上角小地图与快购气泡、顶部精简对阵条、底部居中对称战术中控台、技能径向冷却扫光扇形、受击后血条延迟缓冲白条、`Tab` 战绩板，画面零文本堆砌。
6. **核心玩法与键位回归**：
   - 更新并跑通 `Test10Core.py` 与 `TestKeyboard.py`（若部分旧测试依赖已重塑的地图坐标或悟空化后新的六耳技能行为，同步按新设计严谨更新测试断言，严禁靠删减校验蒙混过关）。
7. **进度台账与本地里程碑 Git 留档**：
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md) 记录 Phase 11 全量变更与实测截图路径；
   - 按里程碑清晰提交本地 Git Commit（`11A` 架构统一 → `11B` 地图与点击修复 → `11C` 三英雄与打击感 → `11D` 方案 B UI → `11E` 验收封版，**严禁 `git push`**）。
