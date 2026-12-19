# Phase 14 六耳 2A1A3A 丝滑连招与自动普攻协同、W 落点与高对比指示器、水晶反击与小兵/仆从防卡死规范

> **文档定位**：本规范用于解决 `MobaDemo`（UE 5.9 + GAS + Dedicated Server + 墨家机关道 1v1）在 Phase 13 之后的五大实战痛点：**① 六耳 `2A1A3A` 连招卡顿僵硬；② 自动普攻抢打/误砍强化普攻；③ 六耳 W 缺少明确落脚点标示 & 亮石板指示器过淡；④ 水晶完全不会反击；⑤ 兵线小兵与米莱狄机械仆从寻路卡死**。
>
> **增量保留声明**：严格保留 Phase 11~13 已落地的对称英雄结构、一技能一 GA 子类、`MobaPlayerController.cpp` 零英雄硬编码解耦、方案 2 防遮挡地面 Mesh 指示器技术、全 3D 立体特效与 GPT Image 美术资源体系，**严禁**执行 `git reset --hard` 或 `git clean`。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **支柱一（14A 六耳 `2A1A3A` 后摇互消+输入缓冲 + 连招保护型自动普攻） → 支柱二（14B 六耳 W 两段式落点环 + 不暗地图的深海钴蓝/深琥珀金高对比指示器） → 支柱三（14C 水晶防御反击体系） → 支柱四（14D 兵线小兵/米莱狄仆从防卡死与 NavMesh 修复） → 支柱五（14E 全量自动化验收与 1920×1080 视觉门禁）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（全部修改后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件（所有蓝图、材质、控件与关卡改动必须通过 UE Python API 与 C++ 工具完成并保存）；
   - 所有音效引用统一使用 `TSoftObjectPtr<USoundBase>`；
   - Dedicated Server 严禁生成任何 UMG、Decal、地面指示器 Mesh、纯表现载体或粒子/音频组件；
   - `MobaPlayerController.cpp` 严禁回退任何 `#include "Hero/..."` 具体英雄头文件或 `Cast<AMoba...>` / `IsA<AMoba...>()` 硬编码特判。

---

## 1. 支柱一 · 六耳 `2A1A3A` 丝滑连招架构（方案 3A）与连招保护型自动普攻（方案 4A）（Phase 14A）

### 1.1 彻底根治 `2A1A3A`（`W → 强化A → Q → 强化A → E → 强化A`）卡顿与动作僵硬（方案 3A）
**现状根因**：当前每放完一招（Q、W、E 或普攻），`Spec.IsActive()` 与 `State.Combat.Casting` 会持续占据整段 `0.72~0.95s` 收棍动画，出伤后的 **`0.45~0.60s` 后摇期间按键全被吞掉**；且 [MobaGA_LiuEr_W.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuEr_W.cpp) 位移耗时 `0.36s` 而接触点 `0.38s` 错拍。

**重构方案 3A（动作级连招底层机制）**：
1. **开放后摇互消窗（Combo Cancel Window）**：
   - 在 [MobaTargetedMontageAbility.h/.cpp](../../Source/MobaDemo/Public/AbilitySystem/Abilities/MobaTargetedMontageAbility.h)、[MobaHeroSkill.cpp](../../Source/MobaDemo/Private/Hero/Common/MobaHeroSkill.cpp) 及 `UMobaAbilitySystemComponent` 上建立规范的**命中后可互消状态**：
     - 一旦当前普攻或技能完成核心出伤（`bHitResolved == true` 进入收招/Recovery 阶段，以及 W/强化 A 落地完成判定），立即解锁连招互消（提前解除/放行后摇期对新激活技能与普攻的 `State.Combat.Casting` 阻塞）；
     - 玩家此时按下任何下一招（技能取消普攻后摇、普攻取消技能后摇、技能衔接技能），服务端与主控预测端**立即干净终止当前剩余收尾动作与 Recovery 蒙太奇并毫秒级启动下一招**，由 AnimGraph `Inertialization` 惯性节点自然吃掉姿态切换接缝，完全无需干等 `0.5s` 收棍播完！
2. **新增 `~0.22s` 连招输入缓冲队列（Input Buffer）**：
   - 在 `AMobaPlayerController`（纯本地客户端输入状态管理，**零新增高频 RPC**）维护一个 `0.22s` 有效期的单槽缓冲请求（记录最新按下的 `InputTag`、方向与目标位置）；
   - 当玩家在 W 空中蓄力/下坠跃击末尾、强化普攻弧线跃击末尾、或技能前摇最后瞬间提前按键时，不再把按键丢弃——系统在打开后摇互消窗或位移到达着陆的第一帧，自动按既定 GAS 激活链路瞬间无缝发出缓冲技能/普攻，彻底消灭吞键感。
3. **六耳技能节奏与接触点同步校准**：
   - **W（二技能）**：消除 `0.36s` 位移与 `0.38s` 出伤错拍，确保**落地着陆瞬间同步出伤、同步赋予强化普攻并立刻开放取消窗接下一击强化 A**；
   - **强化普攻（悟空跃击一棒）**：紧缩弧线追击与下砸节奏为干脆利落的 **`~0.20s` 跃起 + `~0.12s` 重砸**，砸实瞬间触发 `0.055s` 顿帧 + XY 震屏，并立刻开启取消窗接 Q/E；
   - **普攻重置与衔接**：每次释放 Q / W / E 落地出伤后同步清零普通普攻后摇等待，保证 `2A1A3A` 全套 6 段衔接行云流水、无半拍卡顿。

### 1.2 连招保护型自动普攻（方案 4A：协同而不捣乱）
修改 [MobaClickMoveComponent.cpp](../../Source/MobaDemo/Private/Framework/MobaClickMoveComponent.cpp) 与 [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)：
1. **严禁自动普攻乱抢强化 A**：
   - 当英雄持有强化普攻 Buff（如 `State.Buff.LiuErEnhancedAttack`）且距离上次技能施放/着陆尚不足 `~0.45s` 连招保护窗口时，待机自动普攻**主动让权不偷偷抢打强化 A**，把打击落点控制权完整留给玩家手动连招（若玩家停手超过 `0.45s` 且处于射程内非草丛状态，再自然自动补出）；
2. **严禁 `YieldToManualInput()` 粗暴砍废已挥出的普攻/强化 A**：
   - **彻底禁止**在强化普攻跃击中或普通普攻已经快要砸实的挥击期间直接调用 `K2_CancelAbility()` 吞伤！
   - 若玩家在普攻/强化普攻前摇期间按下 `Q / W / E`，统一转入 `0.22s` **输入缓冲队列**，等当前这一棒砸实出伤后顺滑接入技能；仅当玩家右键明确点击地面撤退/走位且普通平 A 尚未进入最后命中瞬间时，才允许走位取消平 A 前摇；
3. **顺手的主动普攻/锁敌键**：
   - 保持 `A` 键攻击移动（Attack-Move）畅通；同时新增/绑定 **`F` 键（主动锁敌普攻键）**：一键直接锁定射程内优先敌方目标（英雄优先，无需鼠标精准点中小人碰撞体）立刻敲出普攻/强化普攻，让 PC 键鼠玩家能像手机端那样舒爽地按 `W → F → Q → F → E → F` 打出标准 `2A1A3A`。

---

## 2. 支柱二 · 六耳 W 明确落点标示（方案 1A）与不暗地图的高对比指示器（方案 2B）（Phase 14B）

### 2.1 心魔六耳 W 技能两段式明确落点指示器 + 精准落脚（方案 1A）
改造 [MobaSkillIndicator.h/.cpp](../../Source/MobaDemo/Public/Presentation/MobaSkillIndicator.h) 与 [MobaGA_LiuEr_W.cpp](../../Source/MobaDemo/Private/Hero/LiuEr/Abilities/MobaGA_LiuEr_W.cpp)：
1. **三件套明确落点可视化**：
   - **长方形砸击区**：沿瞄准方向在离人物 `ForwardOffset` 处显示清晰偏移长方形；
   - **明确角色落脚圆环 + 中心十字/锚标**：随玩家鼠标拖动在合法跃距区间（`[ForwardOffset + 15, ForwardOffset + BoxLength]`）内实时移动，清晰标出松手后六耳**双脚真正落地的位置**（使用高对比深琥珀金描边，视觉一眼锁定）；
   - **出发引导虚线**：从立棍脚下向该落脚圆环拉出一条极细克制的引导虚线，清晰串起“立棍起跳点 → 落脚圆环 → 砸击长方形”；
2. **指哪落哪的精准一致性**：
   - 确保服务端 `ReleaseW` 的 `SafeDash` 与 `Travel` 着陆坐标与前端渲染的落脚圆环中心 100% 对齐（遇阻挡墙体时按真实合法投影边界动态贴边限制落点圈，做到完全所见即所得）。

### 2.2 不调暗地图前提下的高对比深色系指示器（方案 2B）
- **硬性禁令**：**严禁调暗或压低《墨家机关道》现有地面石板/光照亮度！** 保持当前明快通透的地图画面质感。
- **方案 2B 视觉升级**：保留 Phase 12/13 的贴地双层防遮挡平面 Mesh（防御塔稳压主层 + 极淡透视轮廓线）和 Phase 13 的极简几何结构（米莱狄 Q 干净单箭头、六耳强化圈克制单环），**全面提升色彩饱和度与明暗反差**：
  - **常规技能指示器**：从融进亮石板的浅天蓝，切换为高对比 **深海钴蓝（Deep Cobalt Blue，如近似 `(0.04, 0.24, 0.72)`）**，边框锐利清晰度调至等效 `3~4px`，薄雾内部填充保持克制半透明（约 `0.20~0.24`）；
  - **蓄力态 / 六耳强化普攻索敌环 / W 落脚锚环**：采用高对比 **深琥珀金 / 炽橙铜（Deep Amber Gold，如近似 `(0.82, 0.36, 0.04)`）**，在亮白大理石地砖和青绿草地上均有极强辨识度，同时保持不油腻不抢战斗特效。

---

## 3. 支柱三 · 水晶（Nexus）防御反击系统补齐（Phase 14C）

### 3.1 现状根因
[MobaNexusActor.h](../../Source/MobaDemo/Public/Structure/MobaNexusActor.h) / [MobaNexusActor.cpp](../../Source/MobaDemo/Private/Structure/MobaNexusActor.cpp) 直接继承 `AMobaStructureBase` 且仅包含 11 行构造代码，没有任何目标扫描、激光警告线、攻击范围圈或发射弹体的能力，导致敌方英雄和小兵走到水晶贴脸拆家时水晶完全处于“木桩挨打”状态。

### 3.2 重构规格与防坑红线
1. **抽取或统一建筑防御战斗组件/基类能力**：
   - 将防御塔（[MobaTurretActor.h/.cpp](../../Source/MobaDemo/Public/Structure/MobaTurretActor.h)）的攻击扫描、仇恨逻辑（优先小兵/召唤物，敌方英雄在射程内攻击己方英雄时立刻转移锁定）、红色/蓝色警告激光束 `TargetBeam`、地面攻击范围警告环 `RangeRingDecal`、弹体发射 `AMobaProjectileBase::Launch` 能力抽离到公共层或让 `AMobaNexusActor` 复用统一防御体系（保持 `AGENTS.md` 不重复逻辑原则！）；
2. **水晶专属战斗配置与视觉校准**：
   - 炮口发弹点 `MuzzleOffset` 对齐双方水晶核心顶部悬浮发光晶体高度（如 `Z ≈ 280~330 cm`）；
   - 合理配置水晶参数：攻击范围 `AttackRange ≈ 760~850 cm`、单发伤害更高（如 `BaseAttackDamage ≈ 140~160`）、攻击间隔 `AttackInterval ≈ 0.90~1.00s`；
   - **独立防御反击与保护机制**：即使敌方或己方外塔尚未倒塌（水晶自带 `State.Structure.Protected` 免伤护盾期间），只要敌方英雄或小兵非法闯入水晶攻击范围，水晶依然**正常锁定、显示警告圈/目标激光并发射高伤水晶光弹驱逐反击**；
3. **三条架构防坑硬红线**：
   - **严格保留 `UnitTypeTag = MobaTags::Unit_Structure_Nexus`**：绝不可为了复用代码把水晶标成 `Unit.Structure.Tower`，**确保海诺大招“防御塔回溯”绝不会错误地把水晶当外塔加血或复活！**；
   - **安全生命周期**：一旦水晶被摧毁或比赛进入 `State.Match.Ended`，立刻停止扫描开火并隐去 `TargetBeam` 与 `RangeRingDecal`；
   - **不阻挡地面点击**：沿用 Phase 11/12 规范，水晶自身与激光/范围圈对 `ECC_Visibility` 保持 `ECR_Ignore` 且关闭 `bReceivesDecals`。

---

## 4. 支柱四 · 兵线小兵与米莱狄机械仆从卡死根治 & NavMesh 修复（Phase 14D）

### 4.1 四大卡死根因与对应彻底修复
1. **根因一：`MoveToActor` 直接寻路到位于 `NavBlocker` 内部中心点的塔/水晶**（[MobaMinionAIController.cpp](../../Source/MobaDemo/Private/AI/MobaMinionAIController.cpp#L116-L119)）：
   - 当兵线小兵或米莱狄仆从锁定防御塔、水晶或经过建筑附近路点时，调用 `MoveToActor(Goal, ...)` 请求直抵目标建筑中心点，但塔和水晶底座内部全是 `NavBlocker` 禁走区，导致 RecastNavMesh 返回寻路失败而原地罚站！
   - **修法**：一旦目标 `Goal` 是建筑（`AMobaStructureBase`）或其位置不在合法 NavMesh 上时，计算从“建筑中心指向单位当前位置”的边缘接近点（半径 = `StructureCombatRadius + PawnRadius + 25cm`），并按小兵/仆从自身唯一索引分配微小的角度扇形偏移（`±12°~36°`），随后通过 `ProjectPointToNavigation` 投影至合法边缘点并改用 **`MoveToLocation`** 推进！多只单位自动围绕塔座形成扇形包围圈输出，不会全部堵死在同一个点或卡进 `NavBlocker`。
2. **根因二：多只仆从/小兵拥挤推进时无避让互相刚体死锁**：
   - 在 `AMobaMinionCharacter` 与 `AMobaMiladyMechCharacter` 构造函数中为 `UCharacterMovementComponent` 启用平滑的 **RVO 群体避让（`bUseRVOAvoidance = true`、`AvoidanceConsiderationRadius ≈ 110~140.f`、适当 `AvoidanceWeight`）**，并微调小兵/机械仆从物理胶囊半径与相互推进时的贴边分流，确保 5 只机械仆从 + 两波小兵同时过窄道或绕塔时顺滑错身不卡死。
3. **根因三：米莱狄 W 机械仆从出生即卡入墙角/塔座/不可走区**：
   - 修改 `AMobaMilady::Deploy`：生成每只机械仆从时，使用 `UNavigationSystemV1::ProjectPointToNavigation`（若偏移角点在墙体/建筑 `NavBlocker` 内，则自动向施法中心/最近合法地面方向退回投影），保证 **100% 出生在连通的可行走 NavMesh 上**；同步清理 `BeginPlay` 中对 `MinionRoute` 的筛选容错（避免仆从恰好投在敌方半场外缘附近时漏配路点导致无路可走）。
4. **根因四：AI 卡顿自救（Stuck Recovery）+ 地图 NavMesh 走廊全面核查**：
   - 在 `AMobaMinionAIController::Think()` 中增加轻量化位移监测：当 AI 处于寻路移动状态但连续 **`0.8~1.0s`** 水平实际位移 `< 20 cm` 时，立即判定为短暂阻塞——执行切线绕行重投影（向目标方向左/右 `45°` 偏移重投 NavMesh 并 `MoveToLocation`；若靠近某路点则自动向前推进 `WaypointIndex`），彻底杜绝任何单兵卡在塔边或路沿不动；
   - 核查 [Scripts/build_mojia_1v1_map.py](../../Source/MobaDemo/Scripts/build_mojia_1v1_map.py) 整个紧凑版通道的 RecastNavMesh 烘焙结果：确保左右两侧塔旁绕行廊道、水晶周围环形廊道宽度足够 3~4 个单位并行无断裂，必要时微调 `Turret_NavBlocker` / `Crystal_NavBlocker` 边缘并重新构建保存 `L_Mojia1v1`。

---

## 5. 支柱五 · 全量自动化验收、1920×1080 视觉矩阵与里程碑本地 Git 留档（Phase 14E）

全部开发完成后，按顺序执行以下完整校验并在 `Saved/Phase14_Verification/` 输出 1920×1080 实机图逐张复核：

1. **地图重建与资产重编译**：按需运行 `build_mojia_1v1_map.py` 与指示器/水晶装配脚本；
2. **UE 5.9 C++ 编译门禁**：`powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 14 Build` → **0 Error、0 弃用警告**；
3. **静态架构审计门禁**：`python Scripts\AuditPhase.py 9` → **`Violations = 0`**；确认 `MobaPlayerController.cpp` 仍零英雄硬编码、无 `Tick -> Reliable RPC`；
4. **编辑器冒烟测试**：`Scripts/TestEditorStartup.py` 全通过；
5. **Phase 14 专项自动化实战验收（`Scripts/Test14ComboAINexus.py`）**：
   - **`P14_01_LiuEr_W_LandingRing_And_CobaltIndicators.png`**：展示六耳 W 蓄力时清晰的偏移长方形 + 高亮落脚圆环 + 中心锚标 + 引导虚线，以及不调暗地图下亮石板上的高对比**深海钴蓝 / 深琥珀金**三英雄指示器；断言松手后六耳精准落地于指示圆环中心；
   - **`P14_02_LiuEr_2A1A3A_ComboFlow.png`**：实机自动连续执行完整 **`W → 强化A → Q → 强化A → E → 强化A`（`2A1A3A`）6 段连招**（并测试输入缓冲 + 后摇互消 + 连招保护型自动普攻 + `F` 锁敌普攻键），硬断言 **6 段动作 100% 顺利打满且每击皆产生合法伤害、零强化 A 被自动普攻乱抢或误砍取消、整套连招流畅无半秒罚站**；
   - **`P14_03_Nexus_CounterAttack.png`**：分别验证蓝方与红方水晶在敌方英雄/小兵进入射程时亮起范围圈、激光锁定线并持续发弹反击造成伤害，同时硬断言海诺 E 大招绝不会错误回溯水晶；
   - **`P14_04_MinionAndMech_NoStuck.png`**：在实战场景中于防御塔旁、墙边及水晶前生成并推进完整兵线与米莱狄 W 5 只机械仆从，持续监测轨迹并硬断言 **0 只单位卡死**（全部持续有效推进或扇形围攻输出，无停滞死锁）；
6. **全量历史回归**：更新并跑通 `Test13FeelAndVFX.py`、`Test12Polish.py`、`Test11Overhaul.py`、`Test10Core.py`、`TestKeyboard.py`；
7. **进度台账与本地里程碑 Git 提交**：更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md)，按 `14A` → `14B` → `14C` → `14D` → `14E` 分段提交本地 Git Commit（**严禁 `git push`**），肉眼核查全部截图后交付汇总。
