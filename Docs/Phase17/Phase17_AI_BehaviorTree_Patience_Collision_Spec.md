# Phase 17 兵线/野怪 UE5 Behavior Tree 重构、野怪耐心条与 MOBA 碰撞轨道矩阵规范

> **文档定位**：本规范一次性彻底根治实机暴露的三大核心玩法底层问题，并按商业级 UE 5.9 MOBA 架构标准完成工程化升级：
> 1. **支柱一（17A · MOBA 2-通道碰撞轨道矩阵 & 技能位移防撞兵丢伤）**：建立清晰的 UE5 碰撞轨道体系（地形/建筑 Block 一切；小兵/仆从/野怪互 Block；英雄与所有活体单位 Overlap 零阻挡），并让英雄位移/跃击扫掠严格只检测地形与建筑，彻底根除猴子浮空跃砸撞小兵胶囊体导致伤害丢失；
> 2. **支柱二（17B · 兵线小兵与机械师仆从 UE5 `BehaviorTree + Blackboard` 架构升级）**：淘汰易触发左右振荡的旧 `Think()` 定时器，改用标准 UE5 `UBehaviorTree` + `UBlackboardData` + 自定义 C++ `UBTService` / `UBTDecorator` / `UBTTaskNode` 实现确定性中路推进、活体目标刷新、塔边自适应投影与前向防卡死，彻底根治“中路清完敌兵后我方小兵/仆从原地巡逻不动”；
> 3. **支柱三（17C · 野怪 `BehaviorTree`、巡逻/追击范围限定、血条下“耐心条”与归零直返初始出生点）**：永久锁定野怪初始出生坐标 `SpawnHome`（绝不被巡逻受击覆写），基于 `BT_MobaNeutralCreep` 实现有界巡逻、超范围/丢视野耐心快速衰减、头顶血条正下方实时显示琥珀色 `PatienceProgressBar`，耐心归零后免疫打断、高速回血并沿 NavMesh 径直返回初始出生点 `SpawnHome`；
> 4. **支柱四（17D · 全场景专项 PIE 实机验收、编译审计与全量历史回归门禁）**。
>
> **增量保留声明**：严格保留 Phase 11~16 已验证的 12 GA 拆分架构、`MobaPlayerController.cpp` 零英雄硬编码、Phase 14 `2A1A3A` 连招与水晶反击、Phase 15 纯 SFX 分层音效与猴子立棍披风、Phase 16 猴子 7 招重塑与朱漆鎏金棒；**严禁**执行 `git reset --hard` 或 `git clean`。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **17A（碰撞轨道矩阵 & 位移防撞兵） → 17B（兵线/仆从 BehaviorTree 重构） → 17C（野怪 BehaviorTree、巡逻边界、血条下耐心条与直返初始点） → 17D（编译、静态审计、专项实机验收与 Phase 10~16 全量回归）** 顺序全自动推进，**全程无需向用户请求确认**；**严禁 `git push`**。
2. **UE 5.9 与 MOBA 架构红线（全部修改后 `python Scripts/AuditPhase.py 9` 必须保持 `Violations = 0`）**：
   - 严禁在 `Tick` 路径调用任何 `Reliable` RPC；
   - 严禁使用 `ConstructorHelpers`、`SNew`、`RebuildWidget`、`NetMulticast`、已弃用的 `AbilityTags` / `DynamicAbilityTags`、裸指针 `UObject*` `UPROPERTY`、`/Engine/BasicShapes/Cylinder`；
   - 严禁直接读写磁盘二进制 `.uasset` / `.umap` 文件（所有 `UBlackboardData`、`UBehaviorTree`、UMG 蓝图控件及角色蓝图默认配置必须通过 UE Python API 与 `MobaTools` C++ 编辑器工具创建/修改并保存）；
   - 运行时音效保持 `TSoftObjectPtr<USoundBase>`，Dedicated Server 严禁创建音频或 UI/Widget 组件；
   - `MobaPlayerController.cpp` 严禁回退任何 `#include "Hero/..."` 具体英雄头文件或 `Cast<AMoba...>` / `IsA<AMoba...>()` 硬编码特判；
   - 新增网络同步属性（如野怪 `Patience`）必须规范注册 `DOREPLIFETIME` / `DOREPLIFETIME_CONDITION` 并包含 `#include "Net/UnrealNetwork.h"`，且仅由 Dedicated Server 权威更新；C++ 服务端修改 `ReplicatedUsing` 属性后按需显式衔接逻辑。

---

## 1. 支柱一 · MOBA 2-通道碰撞轨道矩阵与位移防撞兵丢伤（Phase 17A）

### 1.1 定义统一碰撞通道与共享查询工具
1. **注册自定义对象通道（`Config/DefaultEngine.ini`）**：
   - 在 `[/Script/Engine.CollisionProfile]` 下注册自定义 Object Channel（使用首个空闲的 `ECC_GameTraceChannel1`）：
     `+DefaultChannelResponses=(Channel=ECC_GameTraceChannel1,DefaultResponse=ECR_Block,bTraceType=False,bStaticObject=False,Name="MobaCreep")`
2. **新增共享碰撞工具头文件**（例如 `Source/MobaDemo/Public/Combat/MobaCollision.h`）：
   - 明确声明常量：`inline constexpr ECollisionChannel ECC_MobaCreep = ECC_GameTraceChannel1;`；
   - 提供统一构造器，彻底杜绝各模块漏查 `ECC_MobaCreep`：
     - `MobaCollision::CombatUnitObjects()` → 包含 `ECC_Pawn`（英雄）、`ECC_MobaCreep`（小兵/仆从/野怪）、`ECC_WorldDynamic`（防御塔/水晶）；
     - `MobaCollision::LivingUnitObjects()` → 包含 `ECC_Pawn`、`ECC_MobaCreep`；
     - `MobaCollision::TerrainAndStructureObjects()` → 仅包含 `ECC_WorldStatic`、`ECC_WorldDynamic`（地形、桥面护栏、防御塔与水晶，**绝不包含任何活体单位**）。

### 1.2 精准落地的碰撞矩阵（在构造函数及 `BeginPlay` 强制收敛，防止旧蓝图覆盖）

| 单位 / 物体类别 | ObjectType | 对 `WorldStatic`（地形） | 对 `WorldDynamic`（防御塔/水晶） | 对 `ECC_Pawn`（英雄） | 对 `ECC_MobaCreep`（小兵/仆从/野怪） |
| :--- | :---: | :---: | :---: | :---: | :---: |
| **地形 / 墙体 / 护栏** | `WorldStatic` | Block | Block | **Block** | **Block** |
| **防御塔 / 水晶**（`AMobaStructureBase`） | `WorldDynamic` | Block | Block | **Block** | **Block** |
| **玩家英雄**（`AMobaHeroCharacter` 胶囊体） | `ECC_Pawn` | **Block** | **Block** | **Overlap** | **Overlap** |
| **兵线小兵 / 机械师仆从 / 中立野怪**（`AMobaMinionCharacter` 及子类胶囊体） | `ECC_MobaCreep` | **Block** | **Block** | **Overlap** | **Block** |
| **草丛区域**（`AMobaBushVolume`） | QueryOnly | Ignore | Ignore | **Overlap** | **Overlap** |
| **血包拾取区**（`AMobaHealPackActor`） | QueryOnly | Ignore | Ignore | **Overlap** | Ignore（仅英雄拾取） |

- **死亡与复活碰撞清理（`AMobaCharacterBase`）**：
  - `ApplyDeathPresentation()` 必须同步将胶囊体与网格对 `ECC_Pawn`、`ECC_MobaCreep`、`ECC_Visibility` 全部置为 `ECR_Ignore`（死亡小兵/野怪尸体绝不阻挡后排兵线推进）；`ResetDeathPresentation()` 精确还原原始响应。
- **全代码库战斗与光标查询统一收口**：
  - 逐一检查并升级以下全部查询为 `MobaCollision::CombatUnitObjects()`（或 `LivingUnitObjects()`）：
    - [MobaCombatUnitInterface.cpp](../../Source/MobaDemo/Private/Combat/MobaCombatUnitInterface.cpp)（`FindTarget`）；
    - [MobaProjectileBase.cpp](../../Source/MobaDemo/Private/Combat/MobaProjectileBase.cpp)（直线/追踪弹道命中检测）；
    - [MobaTargetedMontageAbility.cpp](../../Source/MobaDemo/Private/AbilitySystem/Abilities/MobaTargetedMontageAbility.cpp)（`FindPawnOverlaps`）；
    - [MobaMiladyMechCharacter.cpp](../../Source/MobaDemo/Private/Hero/Milady/MobaMiladyMechCharacter.cpp)（自爆范围与 `SelectPriorityTarget`）；
    - [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)（鼠标悬停/点选单位与锁定候选查询）；
    - [MobaVision.cpp](../../Source/MobaDemo/Private/Vision/MobaVision.cpp)（草丛 `Region` 重叠开启 `ECC_Pawn` + `ECC_MobaCreep`）。

### 1.3 彻底根治英雄浮空/跃击撞小兵丢伤害（`SweepDash` + `AdvanceKinetic`）
1. **修改 [MobaHeroSkill.cpp](../../Source/MobaDemo/Private/Hero/Common/MobaHeroSkill.cpp#L84-L121) `SweepDash()`**：
   - 将 `World->SweepSingleByChannel(...)` 替换为 `World->SweepSingleByObjectType(Hit, Safe + Lift, Next + Lift, FQuat::Identity, MobaCollision::TerrainAndStructureObjects(), Shape, Query)`；
   - 跃击与位移路径预测**严格只被地形墙体与防御塔/水晶阻挡**，彻底忽略沿途所有小兵、仆从、野怪与英雄！
2. **修改 [MobaHeroCharacter.cpp](../../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp#L225-L255) `AdvanceKinetic()`**：
   - **严禁**再依赖会受 `ECC_Pawn` 影响或误撞单位胶囊体的 `SetActorLocation(Next, true, &Hit)` 来直接取消技能；
   - 在 `AdvanceKinetic()` 每帧移动前，先用 `World->SweepSingleByObjectType(Hit, Current, Next, FQuat::Identity, MobaCollision::TerrainAndStructureObjects(), CapsuleShape, Query)` 仅对地形与建筑做防穿墙校验：
     - 若撞到墙体或防御塔/水晶（`Hit.bBlockingHit`），在碰撞点前停下并 `FinishKinetic(false)`；
     - 否则直接 `SetActorLocation(Next, false)` 顺滑穿过任意小兵/仆从/野怪/英雄上方或身侧抵达 `MotionTarget`，落地瞬间 `FinishKinetic(true)` **100% 触发 `Slash()` / 强化普攻重砸伤害，绝不因撞到小兵碰撞体而丢失伤害**！

---

## 2. 支柱二 · 兵线小兵与机械师仆从 UE5 `BehaviorTree + Blackboard` 重构（Phase 17B）

### 2.1 架构设计（标准 UE5 `AIModule`：C++ 节点内核 + 编辑器可调试 BT/BB 资产）
1. **模块依赖更新**：在 `Source/MobaTools/MobaTools.Build.cs` 中添加 `"AIModule"`（如构建图表可视化节点需要，可按需引入 `"BehaviorTreeEditor"` / `"AIGraph"`，确保 Editor 编译 0 警告且 runtime 模块零编辑器依赖）。
2. **共享黑板资产 `/Game/Blueprints/AI/BB_MobaMinion`**（由 `MobaTools` 装配保存，键名由 C++ 常量统一定义）：
   - `CombatTarget`（`Object: AActor`）：当前锁定攻击的敌方活体单位或建筑；
   - `LaneGoalActor`（`Object: AActor`）：当前中路推进目标（存活的下一个航点、敌方外塔或敌方水晶）；
   - `MoveDestination`（`Vector`）：经 NavMesh 校验后的安全移动坐标（含塔边扇形站位点）；
   - `bBlocked`（`Bool`）：硬控、死亡、比赛结束或召唤物落地激活中（`State.Summon.Activating`）；
   - `bInAttackRange`（`Bool`）：当前 `CombatTarget` 是否处于自身普攻射程内。
3. **自定义 C++ 行为树节点**（置于 `Source/MobaDemo/Public/AI/` & `Private/AI/`，纯服务端权威运行）：
   - **`UMobaBTS_MinionEvaluate : public UBTService`**（默认刷新间隔 `0.15s`，机械师仆从/小兵共用，通过虚方法或 Controller 接口解耦）：
     1. **状态门禁**：若单位死亡、`IsMoveCommandBlocked()` 或持有 `State.Summon.Activating`，写 `bBlocked = true`、清空 `CombatTarget` 并返回；
     2. **彻底修复死目标与 `EngagementOrigin` 锁死 Bug**：
        - 检查当前 `Target`：若 `!IMobaCombatUnitInterface::CanAttack(Unit, Target)`（**注意：死亡尸体 `IsTargetableForCombat() == false`，立刻视为失效！**）或丢失视野或超距，**必须立即清空 `Target` 并重置 `EngagementOrigin`**，绝不允许拿旧战点的 `EngagementOrigin` 去拒绝中路之后的敌方防御塔与下一波兵线！
        - 仅对**追击敌方英雄**应用 `LeashDistance` 拉扯上限（防止小兵被英雄引去满图绕圈）；对**沿兵线前方的敌方小兵与敌方建筑**永不因旧战点 `LeashDistance` 丢仇恨！
     3. **目标优先级**：调用 Controller 的 `SelectPriorityTarget()`（机械师仆从优先打带 `State.Mark.MiladyUlt` 的标记目标，其次最近非建筑敌方单位）→ 协防攻击己方英雄的敌方英雄（`AssistUntil`）→ `IMobaCombatUnitInterface::FindTarget(*Unit, AggroRadius, false)`（小兵 > 建筑 > 英雄）；
     4. **确定性中路推进链（根治“清完中路兵线后原地巡逻”）**：
        - 计算沿己方推进方向 `Forward = (Blue ? +1 : -1)` 的有效下一目标：
          - 遍历 `Route` 时，自动跳过：无效指针、**已摧毁的 `AMobaStructureBase`（`IsUnitDead()`）**、已越过（`(Goal.X - Self.X) * Forward <= 60.f`）或已抵达验收半径内的中间纯路标；
          - 当路标走完或仅剩建筑时，明确选择**沿推进方向最近的存活敌方建筑**（优先存活敌方外塔，外塔摧毁后立即无缝切换敌方水晶）；
        - **绝不允许**出现“中路清完敌兵后 `LaneGoalActor` 为空或卡在已到达的 `LaneWaypoint_Center` 导致原地停滞”的情况！
   - **`UMobaBTD_BlackboardBool` / 标准 `UBTDecorator_Blackboard`（带 `FlowAbortMode = Both / LowerPriority`）**：
     - 实时响应 `bBlocked` 变化自动中止移动/攻击分支；
     - 实时响应 `bInAttackRange` 与 `CombatTarget` 变化，进射程秒停步开打、目标死亡或出射程秒切推进/追击！
   - **`UMobaBTT_MinionAttack : public UBTTaskNode`**：
     - 停止移动、面向 `CombatTarget`、按 `AttackInterval`（含机械师狂暴 `State.Buff.MechFrenzy` 0.5× 攻速）触发 `Ability.Attack.Basic` 并播攻击动画，同步累加 `AttackCount`（**严格保持 `GetAttackCount()` 与 `IsBetweenAttacks()` 接口行为与 Phase 14 兼容**）。
   - **`UMobaBTT_MinionAdvance : public UBTTaskNode`**：
     - 朝 `CombatTarget`（追击）或 `LaneGoalActor`（中路推塔）平滑推进：
     - **自适应塔边/建筑投影**：若目标是 `AMobaStructureBase`，不再写死可能落进 `NavBlocker` 边缘的单一小半径，而是按扇形角度（结合 `Unit.GetUniqueID()` 分散站位）从 `CombatRadius + CapsuleRadius + 30` 到 `+95 cm` 逐档投影到合法 NavMesh 点，确保每只近战兵/远程兵/仆从都能找到建筑外圈可走且在普攻射程内的攻击点；
     - **`bAllowPartialPath = true` 兜底**：允许先沿 NavMesh 走到离目标最近的可达边界点，绝不因为瞬间路径微阻断就直接 `MoveTo Failed`；
     - **取消左右 `±90°/±135°` 折返振荡**：若超过 `0.85s` 位移不足 `20 cm` 且未在攻击冷却内，仅在**前向半球扇区（`±35°`、`±60°`）**做一次短距离前向绕行（`180 cm`）并检测前向 `ECC_MobaCreep` 空隙，绝不向侧面/后方来回摇摆形成“原地巡逻”！
4. **行为树资产 `/Game/Blueprints/AI/BT_MobaLaneMinion`**：
   - 结构清晰（打开编辑器可直接可视化实时调试）：
     - `Root`（挂载 `UMobaBTS_MinionEvaluate`）
       - `Selector`
         1. `Blocked` 分支（Decorator: `bBlocked == true` → `StopMovement` + `Wait`）
         2. `CombatAttack` 分支（Decorator: `CombatTarget IsSet && bInAttackRange == true` → `UMobaBTT_MinionAttack`）
         3. `ChaseOrPush` 分支（Decorator: `CombatTarget IsSet || LaneGoalActor IsSet` → `UMobaBTT_MinionAdvance`）
   - `AMobaMinionAIController`（含子类 `AMobaSummonAIController`）在 `OnPossess` 中通过 `UseBlackboard` + `RunBehaviorTree(BehaviorTreeAsset)` 启动行为树（Dedicated Server 权威运行），在 `OnUnPossess` 安全停止 BT 并解绑 `OnUnitDamaged` 委托。

---

## 3. 支柱三 · 野怪 `BehaviorTree`、巡逻/领地限定、头顶“耐心条”与归零直返初始点（Phase 17C）

### 3.1 永久初始出生点 `SpawnHome` 与领地/巡逻范围限定
1. **永久锚定初始出生点（修复 [MobaNeutralCamp.cpp](../../Source/MobaDemo/Private/AI/MobaNeutralCamp.cpp#L82-L84) Bug）**：
   - 在 `AMobaNeutralCreepCharacter` 中保存权威出生坐标 `FVector SpawnHome`（由 `AMobaNeutralCampSpawner::Spawn()` 注入并在 `OnPossess` 兜底初始化）；
   - **严禁**在受击或巡逻时覆写 `SpawnHome`！无论河蟹在巡逻途中哪一点被玩家打中，脱战归零时**一律返回初始出生点 `SpawnHome`**（而非巡逻最近点）。
2. **限定野怪巡逻范围与领地半径**：
   - 河蟹（`Unit.Neutral.Crab`）巡逻路线收缩并限定在以出生点为核心的明确河道区间内（兼容 `Test11` / `Test12` 的 `> 55 cm` 巡逻移动与小地图动态位移检测，但绝不漫游出中路河道领地）；
   - 领地半径配置：默认 `LeashRadius = 520.f`（河蟹围绕自身合理巡逻领地 / 精英怪围绕 `SpawnHome` 半径 `520 cm`，可在 `AMobaNeutralCampSpawner` 上按营地调节；同时设定最大硬追击上限 `HardLeashRadius = LeashRadius * 1.4f`）。

### 3.2 服务端权威“耐心值（Patience）”机制与网络同步
1. **属性同步（`AMobaNeutralCreepCharacter`）**：
   - 新增网络同步字段（`GetLifetimeReplicatedProps` 注册 `DOREPLIFETIME`）：
     - `UPROPERTY(ReplicatedUsing=OnRep_Patience) float Patience = 1.f;`（范围 `0.f ~ 1.f`）
     - `UPROPERTY(ReplicatedUsing=OnRep_Patience) bool bShowPatience = false;`（仅在进战 `Engaged` 或脱战返航 `Returning` 时为 `true`，回归初始点并恢复巡逻/待机后立即置 `false` 隐藏耐心条）
     - `UPROPERTY(ReplicatedUsing=OnRep_Patience) bool bReturningHome = false;`（用于 UI 区分正常衰减与脱战返航状态）
   - 提供轻量多播委托 `FSimpleMulticastDelegate OnPatienceChanged;`（本地表现通知，服务端 `OnRep_Patience` 按需触发），供头顶血条控件实时监听刷新。
2. **权威耐心衰减规则（由 `UMobaBTS_NeutralEvaluate` 每 `0.10s` 在服务端驱动）**：
   - **脱战待机 / 巡逻（`Patrol / Idle`）**：`Patience = 1.f`，`bShowPatience = false`，`bReturningHome = false`；
   - **首次受击进战（`Engaged`）**：`Patience = 1.f`，`bShowPatience = true`，切入战斗移速；
   - **领地内正常交战**（野怪在巡逻/领地范围内、且目标存活可见且在领地外扩缓冲内）：耐心保持满格（若此前刚回拉回领地，以慢速 `+0.18/s` 缓回，防止卡边界无限白嫖重置）；
   - **超过巡逻/领地范围继续追击，或目标逃出领地、进入草丛丢失视野、不可选中**：
     - 耐心**快速下降**：常规超范围衰减速率 **`-0.38/s`**（约 `2.6s` 归零）；若野怪被拉出硬上限 `HardLeashRadius` 或目标丢失视野/死亡，衰减速率加速至 **`-0.75/s`**；
   - **耐心下降到 `0`（`Patience <= 0.f`） → 强制进入 `Returning`**：
     - 置 `Patience = 0.f`、`bReturningHome = true`、清空 `CombatTarget`、调用 `ASC->CancelAllAbilities()`；
     - **重置保护**：返航途中忽略新的受击拉仇恨（`Damaged` 在 `Returning` 下直接忽略）、免疫减速/硬控阻断（或挂 `State.Neutral.Returning` 标签免疫新仇恨与控制），并启用高速返航移速（如 `1.35×`）与每秒 **`+35% MaxHealth`** 快速回血；
     - **径直返回初始出生点 `SpawnHome`**（`MoveToLocation(SpawnHome, 40.f, ...)`，`bAllowPartialPath = true`）；
     - 抵达 `FVector::Dist2D(Loc, SpawnHome) <= 65.f`：瞬间回满 100% 血蓝、恢复 `Patience = 1.f`、`bShowPatience = false`、`bReturningHome = false`，切回 `Patrol`（河蟹）或 `Idle`（精英怪）！

### 3.3 野怪标准 UE5 Behavior Tree 资产（`/Game/Blueprints/AI/BB_MobaNeutral` & `BT_MobaNeutralCreep`）
- **Blackboard `BB_MobaNeutral`**：`CombatTarget (Object)`、`SpawnHome (Vector)`、`PatrolPoint (Vector)`、`bReturningHome (Bool)`、`bInAttackRange (Bool)`、`bBlocked (Bool)`、`Patience (Float)`；
- **Behavior Tree `BT_MobaNeutralCreep`**：
  - `Root`（挂载 `UMobaBTS_NeutralEvaluate` 0.10s 更新领地距离、耐心值与返航判定）
    - `Selector`
      1. `ReturningHome` 分支（Decorator: `bReturningHome == true`，`FlowAbortMode = Both` → `UMobaBTT_NeutralReturnHome`：高速回血径直跑回 `SpawnHome`，到点满血复位）
      2. `Blocked` 分支（Decorator: `bBlocked == true` → 停步等待）
      3. `CombatAttack` 分支（Decorator: `CombatTarget IsSet && bInAttackRange == true` → `UMobaBTT_NeutralAttack`）
      4. `ChaseTarget` 分支（Decorator: `CombatTarget IsSet` → 追击 `CombatTarget`）
      5. `PatrolOrIdle` 分支（河蟹沿限定河道区巡逻，精英怪原地待机）。

### 3.4 头顶血条正下方新增野怪专属“耐心条”（`WBP_OverheadHealthBar` & `UMobaHealthBarWidget`）
- 在 [MobaHealthBarWidget.h/.cpp](../../Source/MobaDemo/Public/UI/MobaHealthBarWidget.h) 中新增：
  - `UPROPERTY(meta = (BindWidgetOptional)) TObjectPtr<UProgressBar> PatienceProgressBar;`
  - 绑定到 `AMobaNeutralCreepCharacter::OnPatienceChanged`（`UnbindFromAbilitySystem()` 时规范解绑，防止悬空委托）：
    - 仅当中立野怪 `bShowPatience == true` 时将 `PatienceProgressBar` 设为 `HitTestInvisible` 并实时设置 `Percent = Patience`；
    - 颜色策略：正常追击时为醒目**琥珀金（`#F5B027`）**，低于 `35%` 或处于 `bReturningHome` 时切换为**警示橙红/灰退色**，一眼看清即将脱战！
    - 英雄、小兵、仆从、建筑以及未进战/已归位野怪的 `PatienceProgressBar` 严格保持 `Collapsed`，绝不遮挡或污染现有血条排版！
- 通过 UE Python 脚本（更新 `Scripts/Assemble11UI.py` 或新增 `Scripts/Assemble17AIAndUI.py`）在 `WBP_OverheadHealthBar` 的 `OverheadTracks` 中紧贴 `HealthProgressBar` 正下方添加 `PatienceProgressBar`（坐标 `(116, 104)`、尺寸 `(128, 4)`、暗底框 + 琥珀金填充、默认 `Collapsed`）。

---

## 4. 支柱四 · 专项 PIE 实机验收、编译审计与全量回归门禁（Phase 17D）

全部改动完成后，按顺序执行以下完整校验并在 `Saved/Phase17_Verification/` 输出报告与 1920×1080 实机截图：

1. **资产装配、编译、静态审计与中文启动冒烟**：
   - 运行 `Scripts/Assemble17AIAndUI.py` 在 UE 编辑器中创建并保存 `BB_MobaMinion`、`BT_MobaLaneMinion`、`BB_MobaNeutral`、`BT_MobaNeutralCreep`，绑定到小兵/仆从/野怪 AI 蓝图或 CDO 默认值，并在 `WBP_OverheadHealthBar` 装配 `PatienceProgressBar`；重启编辑器独立回读校验全部 BT/BB 节点与绑定零缺失；
   - `powershell -ExecutionPolicy Bypass -File Scripts\RunPhase.ps1 17 Build` → **0 Error、0 弃用警告**；
   - `python Scripts\AuditPhase.py 9` → **`Violations = 0`**；
   - `Scripts/TestEditorStartup.py` 全通过。
2. **Phase 17 专项双端专服 PIE 验收（`Scripts/Test17AIBTPatienceCollision.py`）**：
   - **场景 1 · 中路清兵后无停滞无缝推塔（BT 兵线 + 机械师仆从）**：
     - 蓝红双方各刷出一波真实兵线在中路 `X ≈ 0` 正面交锋（另召唤机械师机械仆从参战）；
     - 确认小兵与仆从的 `BrainComponent` 均为运行中的 `UBehaviorTreeComponent` 且加载了 `BT_MobaLaneMinion`；
     - 清掉红方全部中路小兵后，**不做任何人工传送**，连续追踪蓝方全部存活小兵与机械师仆从：硬断言在清兵后持续朝红方外塔前进（`X` 单调增长、无原地左右巡逻停滞），并成功推进至红方外塔射程内对红方外塔造成真实伤害；摧毁红方外塔后继续无缝推进攻击红方水晶！
     - 截取实机图：`P17_01_MidWaveCleared_PushToTower.png`、`P17_02_TowerDown_PushToNexus.png`。
   - **场景 2 · 野怪 BT 巡逻限界、血条下“耐心条”衰减与归零直返初始点**：
     - 确认河蟹与精英怪运行 `BT_MobaNeutralCreep`；记录初始出生点 `SpawnHome`；
     - 河蟹先正常巡逻离开 `SpawnHome` 一段距离后（确保 `Dist2D(Loc, SpawnHome) > 80 cm`），英雄攻击河蟹并将其持续风筝引出领地范围：
       - 硬断言客户端头顶 `PatienceProgressBar` 变为可见且百分比随追击超出范围从 `~1.0` 连续快速下降至 `< 0.5` 再到 `0.0`（抓取衰减中截图 **`P17_03_Neutral_PatienceDraining.png`**，清晰拍到血条正下方可见的琥珀色耐心条！）；
       - 耐心归零后，硬断言进入返航状态（忽略中途补刀拉扯、血量快速回复），并**最终回到初始出生点 `SpawnHome`（`Dist2D < 70 cm`，而非挨打位置！）**，血量 100% 回满且 `PatienceProgressBar` 重新折叠隐藏（抓取归位截图 **`P17_04_Neutral_ReturnedToSpawnHome.png`**）。
   - **场景 3 · MOBA 碰撞轨道矩阵 + 猴子浮空跃砸穿兵零丢伤**：
     - 硬校验实机运行态碰撞通道：
       - 英雄胶囊体：`ObjectType == ECC_Pawn`，对 `WorldStatic / WorldDynamic == Block`，对 `ECC_Pawn / ECC_MobaCreep == Overlap`；
       - 小兵/仆从/野怪胶囊体：`ObjectType == ECC_MobaCreep`，对 `WorldStatic / WorldDynamic / ECC_MobaCreep == Block`，对 `ECC_Pawn == Overlap`；
       - 英雄可直接无阻挡穿过己方与敌方小兵堆/敌方英雄，但仍被防御塔与桥面边缘阻挡；
       - **猴子浮空穿兵重砸硬验收**：在猴子与敌方法师之间的路径及落点处密集摆放 4~6 只敌方/己方小兵，分别释放 **猴子强化普攻跃击（Leap）** 与 **W 立棍冲霄撼岳跃砸（Advance）** 从小兵头顶直砸目标：硬断言 `AdvanceKinetic` 全程不因小兵碰撞中断、落地精准到达目标点、**伤害 100% 稳定结算（零吞伤害！）**，同时贴塔施放 W 仍被防御塔合法截停不穿塔！
       - 抓取实机图：**`P17_05_LiuEr_LeapOverMinions_FullHit.png`**、**`P17_06_LiuEr_W_OverMinions_FullHit.png`**。
3. **全量历史回归（零回退硬门禁）**：
   - 完整跑通并全过：`Test16LiuErAnim.py`（43）、`Test15AudioAndCloth.py`（45 + `Verify15Voices.py`）、`Test14ComboAINexus.py`（47）、`Test13FeelAndVFX.py`（71）、`Test12Polish.py`（121）、`Test11Overhaul.py`（70）、`Test10Core.py`（149）、`TestKeyboard.py`（58）。
4. **验收画廊、进度台账与本地里程碑 Git 提交**：
   - 运行 `python Scripts/Report17.py` 生成 `Saved/Phase17_Verification/index.html`，逐张肉眼检查全部 6+ 张 1920×1080 专项实机图与历史回归截图；
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md)；
   - 按 `17A` → `17B` → `17C` → `17D` 分段提交本地 Git Commit（**严禁 `git push`**），全部验收无误后汇报交付。
