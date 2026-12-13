# MobaDemo Phase 4 — ChatGPT 全量开发任务书（草丛隐身、服务端权威视野 `IsNetRelevantFor` 与战争迷雾）

> **用途**：交给 **ChatGPT（Codex / 桌面端）** 执行 **Phase 4** 全量实现与验收。
> **前置必读**：[AGENTS.md](../../AGENTS.md)、[总路线图](../Master_Roadmap_Phase3B_to_6.md)、[Progress_Ledger.md](../Progress_Ledger.md)（务必核对 Phase 3B 新增资产与接口）。
> **核心测试地图**：`/Game/Assets/Maps/L_Mojia1v1`（Dedicated Server + 2 Clients PIE）

---

## 1. Phase 4 目标与核心技术选型（决策 2A）

本阶段实现 MOBA 联机架构中最具含金量的模块之一——**草丛隐身 + Dedicated Server 服务端真断流（`IsNetRelevantFor` 防透视）+ 客户端战争迷雾**：
1. **中路 4 段对称草丛（`AMobaBushVolume`）**：对接 `L_Mojia1v1` 现有的 4 个 `Trigger_Bush_*` 区域，实现草内隐身、同草丛互见、普攻/施法暴露视野（`State.Revealed`）。
2. **服务端权威视野子系统（`UMobaVisionSubsystem`）+ `IsNetRelevantFor` 真断流**：
   - 仅 Dedicated Server 按 `10 Hz` 计算蓝红双阵营可见性掩码；
   - 对敌方不可见的英雄、小兵、野怪（及后续 Phase 5 召唤物），服务端**直接阻止 Actor 网络同步**（真正从敌方客户端内存销毁，外挂抓包也读不到敌方坐标）。
3. **客户端战争迷雾（Fog of War）与入草半透明反馈**：
   - 客户端利用 `UCanvasRenderTarget2D` 实时绘制己方存活单位视野圆，驱动关卡迷雾表现；己方英雄入草呈半透明视觉反馈。

---

## 2. 新增标签、接口与数据结构

### 2.1 新增原生标签（[MobaGameplayTags.h](../../Source/MobaDemo/Public/MobaGameplayTags.h)）
- `State.InBush`（单位当前位于草丛内）
- `State.Revealed`（草内出手或被技能照出后的显形窗口状态）
- `State.Vision.TrueSight`（可选反隐/真实视野标签，为防御塔反隐或后续技能预留）

### 2.2 视野提供者接口 / 组件（`IMobaVisionSourceInterface` 或 `UMobaVisionComponent`）
- 建议实现统一接口 `IMobaVisionSourceInterface`（或轻量 `UMobaVisionComponent` 挂载到英雄、小兵、野怪、防御塔、基地水晶，以及后续 Phase 5 召唤物上）：
  - `float GetVisionRadius() const`：
    - 英雄默认 `1100.0f`；
    - 小兵默认 `750.0f`；
    - 防御塔默认 `1050.0f`（含可选 `bProvidesTrueSight` 反隐范围，或与草丛保持正常遮挡）；
    - 基地水晶默认 `1200.0f`；
    - 中立野怪默认 `0.0f`（野怪自身不替红蓝双方开图）。
  - `FGameplayTag GetVisionTeamTag() const`
  - `int32 GetCurrentBushId() const`（`-1` 表示不在草丛中）
  - `bool ProvidesTeamVision() const`（存活且未结束对局返回 `true`）

---

## 3. 模块 1：草丛系统（`AMobaBushVolume`）与出手显形

1. **`AMobaBushVolume : public AActor`**（`Public/Vision/MobaBushVolume.h`）：
   - 挂载 `UBoxComponent`（只检测 `ECC_Pawn` 重叠，忽略 `ECC_Visibility` 与 `ECC_Camera`，绝不挡右键寻路与镜头）；
   - `UPROPERTY(EditInstanceOnly, BlueprintReadOnly, Category = "Bush") int32 BushId = 0;`（4 段草丛分别赋 `1, 2, 3, 4`，对齐 `/Game/Assets/Maps/L_Mojia1v1` 既有 `Trigger_Bush_*` 坐标与尺寸）；
   - **仅 `HasAuthority()` 维护入草/出草状态**：
     - 单位进入时记录其 `CurrentBushId = BushId`，并通过 ASC 施加无限时长 `GE_State_InBush`（授予 `State.InBush`）或复制 Tag；
     - 单位离开时清回 `-1`（注意边界：若两个 Box 边缘轻微重叠，用计数/集合追踪，不能因离开 A 误清 B）并移除 `State.InBush`。
2. **入草半透明表现（纯客户端）**：
   - `AMobaCharacterBase` 监听 `State.InBush` Tag 变化（复用 `BindCombatStateCallbacks()`）：当角色在客户端拥有 `State.InBush` 时（此时能看到它的只有己方或已经显形的敌方），触发 `BlueprintImplementableEvent OnBushStateChanged(bool bInBush)`（或调低自身网格材质透明度/启用半透材质参数），出草恢复不透明。
3. **草内攻击/施法暴露（`State.Revealed`）**：
   - 仅 `HasAuthority()` 触发：
     - 监听 `AMobaGameMode::OnUnitDamaged`（或技能进入 `CommitAbility` / 造成伤害）：若攻击者或施法者当前处于草丛（`State.InBush`）且对敌方单位发起攻击/伤害，立刻给攻击者施加持续 **`2.0s`** 的 `GE_State_Revealed`（授予 `State.Revealed`）。
     - 持有 `State.Revealed` 期间，即便身处草丛内也对所有在视野半径或被攻击目标所在阵营可见（或全队可见），2 秒不攻击后自动消失重回隐身。

---

## 4. 模块 2：Dedicated Server `10 Hz` 视野裁决与 `IsNetRelevantFor` 真断流

### 4.1 服务端视野子系统 `UMobaVisionSubsystem : public UWorldSubsystem`
- **运行边界**：仅在 `World->GetNetMode() != NM_Client`（Dedicated Server / Standalone）激活 `0.1s`（`10 Hz`）周期定时器。
- **可见性掩码（`uint8 TeamVisibilityMask`）**：
  - Bit 0（`1 << 0`）：对 `Team.Blue` 可见；
  - Bit 1（`1 << 1`）：对 `Team.Red` 可见。
- **核心裁决规则（针对每个动态单位 `Target`：英雄、小兵、野怪、召唤物）**：
  1. 若 `Target` 属于 `Team.Blue` 或 `Team.Red`，默认对自己所属阵营可见；
  2. 对敌方阵营 `EnemyTeam` 是否可见？当且仅当满足：
     - **情况 A**：`Target` 当前带有 `State.Revealed` 且距离任意存活的 `EnemyTeam` 视野源（或被攻击受害方附近 `1300 cm`）内；
     - **情况 B**：存在至少一个存活的 `EnemyTeam` 视野提供者 `Viewer`，满足：
       - 2D 水平距离 `Dist2D(Viewer, Target) <= Viewer->GetVisionRadius()`；
       - 且满足以下任意一条：
         - `Target` 不在草丛中（`TargetBushId < 0`）；
         - `Viewer` 处于同一片草丛中（`ViewerBushId == TargetBushId`）；
         - `Target` 带有 `State.Revealed`；
         - `Viewer` 带有 `State.Vision.TrueSight` 且距离在反隐范围内。
  3. **中立野怪（`Team.Neutral`）**：对蓝方和红方均遵循相同的 `VisionRadius` 与草丛遮挡裁决（没视野看不见野怪血量与打野动向；注意野怪出生点若不在草内，玩家走近视野半径即同步，走远即断流）。
  4. **建筑（`AMobaStructureBase`：外塔、基地水晶）**：保持 `bAlwaysRelevant = true`（MOBA 玩家始终能在战争迷雾下看到防御塔和水晶的建筑位置，仅迷雾暗度覆盖；其具体受击状态在有视野时同步，避免塔在客户端凭空消失）。
- **零延迟唤醒**：每当某单位对某个阵营的可见性从 **`false` 翻转为 `true`** 时，服务端立刻对该 Actor 调用 **`ForceNetUpdate()`**，消除引擎默认同步间隔导致的“出草半秒后才现身”的卡顿感。

### 4.2 `IsNetRelevantFor` 覆写与连接阵营识别
- 在 `AMobaCharacterBase` 重写：
  ```cpp
  virtual bool IsNetRelevantFor(const AActor* RealViewer, const AActor* ViewTarget, const FVector& SrcLocation) const override;
  ```
- **如何从 `RealViewer` 准确取到观察者阵营？**
  - `RealViewer` 在 Dedicated Server 下通常是该客户端连接对应的 `APlayerController`（例如 `AMobaPlayerController`）；
  - 通过 `Cast<APlayerController>(RealViewer)->GetPlayerState<AMobaPlayerState>()` 获取 `ViewerTeamTag`；
  - 若 `ViewerTeamTag` 无效（如观察者尚未分队或为特殊调试连接），安全回退 `Super::IsNetRelevantFor(...)`；
  - 否则向 `UMobaVisionSubsystem` 查询 `IsActorVisibleToTeam(this, ViewerTeamTag)`，返回 `false` 即直接断开该客户端的网络相关性！
- **特别注意 `AMobaPlayerState` 与 `AMobaGameState`**：
  - `AMobaPlayerState`（含所有玩家英雄的 ASC 与 `AttributeSet`）必须保持 **`bAlwaysRelevant = true`**，**绝不能受视野断流影响**！否则敌方英雄进草时连玩家名字、K/D、出装都会从客户端消失。

### 4.3 网络断流重入的「容错与幂等性加固」（本阶段最易踩坑点，务必自检！）
当 `IsNetRelevantFor` 返回 `false` 一段时间后，UE Dedicated Server 会**销毁敌方客户端上对应的 Simulated Proxy `AMobaHeroCharacter` / `AMobaMinionCharacter`**；当敌方重新走入视野时，服务端会重新向该客户端下发 Spawn 并走一遍初始化。因此 **ChatGPT 必须检查并修补前序 Phase 3A/2B 代码中的以下 5 个重入隐患**：
1. **`AMobaHeroCharacter` 重进视野**：
   - 客户端重新生成敌方 `AMobaHeroCharacter` 后，会触发 `OnRep_PlayerState()` -> `AttachAbilitySystem()`。
   - **必须核查**：此时 `AMobaPlayerState` 上早就保留着旧的 `ASC`、`Health`、`State.CrowdControl.Stun` 等状态，重绑时 `BindHealthBarWidget()`、`BindCombatStateCallbacks()`、`RefreshMovementSpeed()`、`OnDeadTagChanged` 必须立刻读取一次当前快照，且不重复注册多份委托（先校验句柄 / 解绑再绑）。
   - 如果敌方英雄是在视野外死亡又进入视野（或死亡状态留在视野边缘），需保证 `ApplyDeathPresentation()` 不会在重复触发时错乱保存原始碰撞响应。
2. **`AMobaMinionCharacter` 与 `AMobaNeutralCreepCharacter` 重进视野（Phase 3A 回归关键点）**：
   - 小兵/野怪的 ASC 在自身 Actor 上；重进视野客户端重新走 `BeginPlay()` 和属性 `OnRep_` 时，确保头顶血条 `WBP_OverheadHealthBar`、`OnRep_TeamTag()` 材质颜色、当前血量百分比都能正确还原，且若首次复制早于 `BeginPlay` 也不触发断言。
3. **追击与塔仇恨丢失视野打断**：
   - 客户端 `UMobaClickMoveComponent`：当被右键追击的敌方英雄走入未插眼草丛导致本地 Actor 被服务器销毁（`!IsValid(ChaseTarget)`）时，追击定时器必须立刻调用 `CancelChase()` 安全停止，不出现空指针或朝原点傻跑；
   - 服务端 `AMobaTurretActor`：当塔正在锁定的敌方单位躲入无人视野的草丛（对塔所属阵营不可见）时，防御塔在下一轮 `Scan()` 必须主动丢弃该目标并恢复索敌。
4. **飞行中的 `AMobaProjectileBase`**：
   - 敌方在草丛边缘射出普攻飞弹后立刻缩回草丛，该飞弹本身已有有效目标且即将命中己方单位，建议为敌方发射后飞往己方单位的投射物在靠近己方时保持可见（或保持正常相关性），避免看不见飞弹却突然掉血。

---

## 5. 模块 3：客户端战争迷雾（Fog of War）表现

1. **纯客户端迷雾控制器（`AMobaFogOfWarActor` 或本地子系统，仅 `GetNetMode() != NM_DedicatedServer`）**：
   - 覆盖 `L_Mojia1v1` 世界空间矩形边界（暴露可配置 `WorldMin` / `WorldMax`，适配墨家机关道单线矩形，例如 `X: [-6500, 6500]`, `Y: [-2600, 2600]`，可在关卡实例或蓝图配置）；
   - 创建瞬态 `UCanvasRenderTarget2D`（如 `256x128` 或 `256x256` 灰度贴图），以 `15~20 Hz` 定时更新：
     - 先全图清黑（或暗灰探索底色 `0.25`，代表战争迷雾阴影）；
     - 遍历当前客户端世界内所有**同阵营存活单位**（英雄、小兵、防御塔、基地水晶，及未来 Phase 5 召唤物），按其 `GetVisionRadius()` 将世界坐标映射到 RenderTarget UV，绘制柔和径向渐变白圆（**注意处理草丛遮挡：若观测者在草外，迷雾圆不应把草丛内部错误点亮得像开了透视，可通过材质/简化遮罩或在圆内对草丛区做局部压暗区分，或草内单位本身已通过 `IsNetRelevantFor` 隐藏**）；
   - 将该 `CanvasRenderTarget2D` 写入全局 `UMaterialParameterCollection`（`MPC_FogOfWar`），在地面主材质或轻量全屏后处理材质（`PP_MobaFogOfWar`）中进行世界坐标采样压暗无视野区域（保持桥面、血条、HUD 文字清晰可读，不要把迷雾压成纯黑看不清地图轮廓）。

---

## 6. 明确排除范围（留到 Phase 5 / 6）

- 插眼道具 / 侦查守卫（可在 `IMobaVisionSourceInterface` 预留插槽，暂不制作商店眼位道具）
- 多英雄选人与钟无艳/心魔六耳/海诺/米莱狄技能（Phase 5）
- 小地图上的战争迷雾与敌我图标（Phase 6）

---

## 7. 编译与 2P Dedicated Server PIE 验收清单（必过门禁）

| 验收项 | 操作与预期结果 | 实测状态 |
| :--- | :--- | :--- |
| **编译与红线审计** | `MobaDemoEditor Win64 Development` 0 Error、0 弃用警告；零 `ConstructorHelpers`、零 `SNew`、无 `Tick` `Reliable` RPC | `[ ]` |
| **草丛进出与半透明** | 蓝方英雄走入中路 `Bush_1`，服务端赋予 `State.InBush`，蓝方自己画面看到英雄半透明；走出草丛恢复正常 | `[ ]` |
| **`IsNetRelevantFor` 真断流验证** | 蓝方在草外敌方视野外或躲进草丛（红方视野外）时，**在红方客户端 `UWorld` 遍历 `AMobaHeroCharacter` 只能找到红方 1 个实例（蓝方 Actor 数量严格为 0，非仅隐藏渲染！）**；同时红方顶部比分板与 `PlayerState` 数据仍正常存在 | `[ ]` |
| **草内出手显形** | 蓝方躲在草丛中朝处于附近视野内的红方单位普攻/放 Q，蓝方立刻获得 2 秒 `State.Revealed`，红方客户端立即同步出现蓝方英雄并看到掉血与受击 Cue；停手 2 秒后 `State.Revealed` 移除，蓝方再次从红方客户端断开同步 | `[ ]` |
| **同草丛互见** | 红方走入同一段 `Bush_1` 后，双方立即彼此可见并可相互点选追击；其中一方出草后草外方丢失对草内方的视野，自动中止追击 | `[ ]` |
| **重进视野幂等性（循环 3 次）** | 蓝方连续 3 次进草隐藏 → 出草现身，每次现身红方客户端均正常显示头顶血条（数值准确）、无重复绑定崩溃、无残留尸体状态 | `[ ]` |
| **战争迷雾 RenderTarget** | 两端客户端各自迷雾贴图仅点亮己方英雄、己方兵线与己方塔周边区域，蓝方推线推进时迷雾随兵线实时向前打开 | `[ ]` |
| **Phase 3A/3B 回归** | 小兵/野怪（包含隐身出草后的小兵重入视野）血条与材质正常，防御塔进草丢目标正常，商店买装备正常 | `[ ]` |

> 通过全部验收后，请将验证日志与截图保存至 `Saved/Phase4_Verification/` 并更新 [Progress_Ledger.md](../Progress_Ledger.md)。
