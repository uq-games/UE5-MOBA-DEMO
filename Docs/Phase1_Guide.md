# MobaDemo Phase 1 架构说明、学习指南与交接文档

> **文档定位**：本文档用于向**新的教学/答疑聊天窗口**交接 Phase 1 上下文，同时作为开发者的 Phase 1 闯关学习地图。
> **验收状态**：Phase 1 已完成实现、UE 5.9 编译和双客户端 Dedicated Server PIE 验收。第 2 至 4 节保留最初的学习任务与分工，用于复盘。当前编辑器配置、实测范围和后续手感调整见第 5 节。
> **协作约束**：新聊天窗口在辅导 Phase 1 时必须同步遵守项目根目录 [AGENTS.md](../AGENTS.md) 中的所有架构红线与代码分工原则——**除非开发者明确要求“直接帮我补全”，否则不要直接写出 `// TODO(USER)` 的完整答案代码**，而是先讲透 UE 5.9 Dedicated Server 移动预测、EnhancedInput 与 GAS 机制，引导开发者分关手写并做严格的代码 Review。

---

## 1. Phase 1 阶段目标与当前工程状态快照

- **前置状态**：Phase 0（`AMobaPlayerState`、`AMobaHeroCharacter` 双端 `InitAbilityActorInfo`、`UMobaAttributeSet`、`AMobaGameMode` 红蓝分队与出生点匹配）已全部验收通过，且已修复 `L_Mojia1v1` 出生点 `Team_Blue`/`Team_Red` 兼容与断线重连均衡分队隐患。
- **Phase 1 目标**：让 1v1 MOBA 在 **Dedicated Server + 2 个客户端（2P）PIE** 环境下真正跑起来：
  1. 俯视角 MOBA 相机（固定斜角跟随 + 鼠标滚轮缩放）；
  2. EnhancedInput 本地输入接入（右键单击/长按移动、滚轮缩放、S 键急停）；
  3. Dedicated Server 零拉扯的客户端预测式右键寻路（含死亡/眩晕状态拦截）；
  4. 服务端应用初始属性 GameplayEffect（`GE_HeroDefaultAttributes`）与双端 `MoveSpeed -> CharacterMovement->MaxWalkSpeed` 实时联动。

---

## 2. Phase 1 文件改动与分工清单

### 2.1 [MobaHeroCharacter.h](../Source/MobaDemo/Public/Character/MobaHeroCharacter.h) / [MobaHeroCharacter.cpp](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)
- **Agent 已完整实现（模块 1：俯视角相机与角色朝向）**：
  - `AMobaHeroCharacter()`：关闭控制器旋转影响；配置 `CharacterMovement` 自动朝向移动方向（`bOrientRotationToMovement = true`、`RotationRate = 720°/s`、`bConstrainToPlane = true`）；挂载 `CameraBoom`（`SetUsingAbsoluteRotation(true)`、斜角 `Pitch = -55° / Yaw = -90°`、默认臂长 `1350`、`bDoCollisionTest = false`）与 `TopDownCamera`。
  - `AdjustCameraZoom(float AxisValue)`：响应滚轮缩放并限制在 `[MinCameraZoomLength, MaxCameraZoomLength]`。
  - `PossessedBy()` / `OnRep_PlayerState()`：在保留 Phase 0 双端 `InitAbilityActorInfo` 的基础上，分别在末尾挂接了 `BindAttributeCallbacks()` + `InitializeDefaultAttributes()`（服务端）与 `BindAttributeCallbacks()`（客户端）。
- **留给开发者手写（模块 4：`// TODO(USER)`）**：
  - `InitializeDefaultAttributes()`：服务端创建 `EffectContext` -> `EffectSpec` -> 应用 `DefaultAttributesEffect`。
  - `BindAttributeCallbacks()`：双端绑定 `MoveSpeed` 属性变化委托并同步初始 `MaxWalkSpeed`。
  - `OnMoveSpeedChanged(const FOnAttributeChangeData& Data)`：将最新 `MoveSpeed` 写入 `CharacterMovement->MaxWalkSpeed`。
  - `EndPlay(const EEndPlayReason::Type EndPlayReason)`：销毁英雄前从 `PlayerState` 的 ASC 显式移除 `MoveSpeedChangedDelegateHandle`。

### 2.2 [MobaPlayerController.h](../Source/MobaDemo/Public/Framework/MobaPlayerController.h) / [MobaPlayerController.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)
- **Agent 已搭建骨架**：
  - 声明 EnhancedInput 资产槽（`DefaultMappingContext`、`MoveAction`、`ZoomAction`、`StopMoveAction`）、寻路调优参数（`PathAcceptanceRadius = 60.0f`、`ContinuousMoveRepathInterval = 0.1f`）以及客户端寻路缓存字段（`CachedPathPoints`、`CurrentPathIndex`、`LastRepathTime`、`bLoggedMissingClientNavMesh`）。
  - 构造函数中启用 `bShowMouseCursor`、`bEnableClickEvents`、`bEnableMouseOverEvents`，所有必需头文件均已在 `.cpp` 顶部引入。
- **留给开发者手写（模块 2 & 模块 3：`// TODO(USER)`）**：
  - **模块 2（EnhancedInput）**：`BeginPlay()`、`SetupInputComponent()`、`OnZoomTriggered()`。
  - **模块 3（预测式右键寻路与状态拦截）**：`PlayerTick()`、`StopAutoMove()`、`OnMoveStarted()`、`OnMoveTriggered()`、`OnStopMoveStarted()`、`IssueMoveToCursor()`、`FollowCachedPath()`、`CanIssueMoveCommand()`。

---

## 3. 核心架构与底层机制导读（教学重点）

### 3.1 为什么 Phase 1 没写 `AIController` 却支持 1v1 双人联机（2P）？
- 在 UE5 Dedicated Server 架构中，每个真人客户端连入服务器时，服务端都会为其生成一套独立的 `AMobaPlayerController` + `AMobaPlayerState` + `AMobaHeroCharacter`。
- 在 PIE 中将 `Net Mode` 设为 **`Play As Client`**、`Number of Players` 设为 **`2`** 时：
  - **窗口 1（蓝方 1P）**：本地持有蓝方 `AMobaPlayerController`，操作蓝方英雄（Autonomous Proxy），看到的红方英雄是 Simulated Proxy；
  - **窗口 2（红方 2P）**：本地持有红方 `AMobaPlayerController`，操作红方英雄（Autonomous Proxy），看到的蓝方英雄是 Simulated Proxy；
  - **Dedicated Server（后台权威端）**：同时持有两套 PlayerController/Hero 权威实例，校验双方的移动并互相广播同步。
- `AIController` 只用于**非玩家电脑控制单位**（如后续 Phase 3 要做的兵线小兵、野怪或人机 AI 英雄）。Phase 1 不碰 `AIController` 也能完整跑通双人对线走位联调。

### 3.2 为什么 Dedicated Server 下的玩家右键寻路不能只在服务端调 `SimpleMoveToLocation`？
- `UCharacterMovementComponent` 对玩家控制的 `Character`（Autonomous Proxy）默认采用 **客户端移动预测 + 服务端权威重演校验** 架构：
  1. 主控客户端每帧把自身 `AddMovementInput` 生成的加速度/位移打包成 `FSavedMove_Character`，压缩为 `ServerMovePackedBits` 发给服务端；
  2. 服务端按同一套物理参数（如 `MaxWalkSpeed`）重演这一帧，若结果偏差超过阈值，服务端下发 `ClientAdjustPosition` 把客户端强行拉回服务端坐标。
- 如果只在服务端调用 `SimpleMoveToLocation`（它底层只会在服务端调 `AddMovementInput`），客户端本地的输入向量是 0，每帧预测结果都会和服务端分叉，画面就会出现剧烈的瞬移/回拉抖动。
- **Phase 1 采用的标准解法（零拉扯、零额外高频 RPC）**：
  - 在编辑器开启 `Project Settings -> Navigation System -> Allow Client Side Navigation`，让客户端也能读取关卡烘焙好的 `RecastNavMesh`；
  - 主控客户端右键点击后，在本地调用 `UNavigationSystemV1::FindPathToLocationSynchronously` 算出路点数组 `CachedPathPoints`；
  - 在 `PlayerTick`（仅 `IsLocalController()`）中逐帧沿路点调用 `ControlledPawn->AddMovementInput(...)`，完全复用引擎内置的移动预测与服务端权威校验管线，且**不需要在 Tick 里发任何自定义 RPC**。
- **为什么长按右键需要节流（`ContinuousMoveRepathInterval`）？**
  - 按住右键拖动时 `ETriggerEvent::Triggered` 每帧都会触发；每帧做 NavMesh 同步寻路既浪费 CPU 又可能让路径频繁微抖。加 `0.1s` 节流（单击 `Started` 时 `bForceRepath = true` 立刻算一次，长按 `Triggered` 时 `bForceRepath = false` 按间隔重算）能兼顾跟手度与性能。

### 3.3 为什么 GAS `MoveSpeed` 必须双端同步到 `CharacterMovement->MaxWalkSpeed`？
- `UMobaAttributeSet::MoveSpeed` 只是 GAS 里的一个浮点数值，引擎自带的 `UCharacterMovementComponent` 并不会自动读取它，移动组件只认自己的 `MaxWalkSpeed`。
- 当服务端通过 `GE_HeroDefaultAttributes` 把 `MoveSpeed` 设为 `450`（而 `CharacterMovement` 默认是 `600`）时：
  - **如果只改服务端不改客户端**：客户端仍以 `600` 速度预测位移，服务端按 `450` 校验，角色每走半步就会被服务端往回拽。
  - **如果双端都绑定 `GetGameplayAttributeValueChangeDelegate(MoveSpeed)`**：服务端在 `ApplyGameplayEffectSpecToSelf` 修改 `MoveSpeed` 时触发回调把服务端 `MaxWalkSpeed` 设为 `450`；`MoveSpeed` 复制到客户端触发 `OnRep_MoveSpeed` -> `GAMEPLAYATTRIBUTE_REPNOTIFY` 时同样会触发客户端的 `GetGameplayAttributeValueChangeDelegate`，把客户端 `MaxWalkSpeed` 也同步设为 `450`，双端速度完全一致。
- **为什么绑定委托后还要手动检查并同步一次 `AttributeSet->GetMoveSpeed()`？**
  - 网络复制时序不固定：客户端收到 `MoveSpeed` 初始同步值的时间点，有可能早于 `OnRep_PlayerState` 里调用 `BindAttributeCallbacks()`。如果不补一次当前值初始化，可能会漏掉首帧 `MoveSpeed` 同步。

### 3.4 为什么要在 `EndPlay` 显式解绑 `MoveSpeedChangedDelegateHandle`？
- 回忆 Phase 0 架构红线：英雄的 `ASC` 挂在 `AMobaPlayerState` 上，而 `AMobaHeroCharacter` 死亡后会被销毁、复活时重新 Spawn 新实例。
- 虽然 `AddUObject` 内部使用弱引用不会立刻崩溃，但在 `EndPlay` 里用保存的 `FDelegateHandle` 显式 `.Remove(...)` 再 `.Reset()`，能保证持久存活的 `PlayerState` 上不会堆积大量已失效的委托槽位，是 UE5 C++ 标准的 GC 与委托安全规范。

### 3.5 GAS 应用 GameplayEffect 的标准三步闭环（`Context -> Spec -> Apply`）
- 在 `InitializeDefaultAttributes()` 中你会第一次亲手写出 GAS 最核心的 GE 应用链路：
  1. **构建上下文（`FGameplayEffectContextHandle`）**：`ASC->MakeEffectContext()` + `AddSourceObject(this)`，记录“是谁/什么对象发起了这个效果”；
  2. **实例化规格（`FGameplayEffectSpecHandle`）**：`ASC->MakeOutgoingSpec(DefaultAttributesEffect, 1.0f, ContextHandle)`，把蓝图类资产（CDO）实例化成带等级与上下文的可执行数据包（到 Phase 2 做技能伤害时，还会在这里注入 `SetByCaller` 伤害数值）；
  3. **权威应用**：`ASC->ApplyGameplayEffectSpecToSelf(*SpecHandle.Data.Get())`，且必须用 `HasAuthority()` 和 `bAttributesInitialized` 双重保护，防止客户端非法修改或复活时重复覆盖当前属性。

---

## 4. Phase 1 分关学习与 `// TODO(USER)` 实操路线

建议按以下 **4 关** 顺序在新聊天窗口里逐关学原理、亲手写代码并提交 Code Review：

### 第 1 关：EnhancedInput 本地输入接入
- **目标文件**：[MobaPlayerController.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)
- **需要填写的函数**：
  1. `AMobaPlayerController::BeginPlay()`：`IsLocalController()` 守卫 + `FInputModeGameAndUI` 配置 + 通过 `ULocalPlayer` 获取 `UEnhancedInputLocalPlayerSubsystem` 并注册 `DefaultMappingContext`。
  2. `AMobaPlayerController::SetupInputComponent()`：转型 `UEnhancedInputComponent` 并绑定 `MoveAction`（`Started` 与 `Triggered`）、`ZoomAction`（`Triggered`）、`StopMoveAction`（`Started`）。
  3. `AMobaPlayerController::OnZoomTriggered(const FInputActionValue& Value)`：读取浮点滚轮值并调用 `AMobaHeroCharacter::AdjustCameraZoom`。
- **关键知识点**：`IsLocalController()` 与服务端隔离、`FInputModeGameAndUI` 参数意义、`ETriggerEvent::Started` vs `Triggered` 区别。

### 第 2 关：GAS 状态拦截与右键鼠标算路
- **目标文件**：[MobaPlayerController.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)
- **需要填写的函数**：
  1. `CanIssueMoveCommand()`：经 `IAbilitySystemInterface` 获取 ASC，拦截 `MobaTags::State_Dead` 与 `MobaTags::State_CrowdControl_Stun`。
  2. `StopAutoMove()`、`OnMoveStarted()`、`OnMoveTriggered()`、`OnStopMoveStarted()`：路径清理与入口转发。
  3. `IssueMoveToCursor(bool bForceRepath)`：长按重算节流 + `GetHitResultUnderCursor(ECC_Visibility, ...)` + `UNavigationSystemV1::FindPathToLocationSynchronously` 算路 + 未开启客户端 NavMesh 时的 Warning 与直线兜底。
- **关键知识点**：为什么用 `ECC_Visibility`（对应 `L_Mojia1v1` 阻挡体碰撞预设）、`NavPath->PathPoints` 索引 0 与索引 1 的含义、长按节流避免每帧同步寻路开销。

### 第 3 关：逐帧客户端预测路点追踪
- **目标文件**：[MobaPlayerController.cpp](../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp)
- **需要填写的函数**：
  1. `PlayerTick(float DeltaTime)`：仅在 `IsLocalController()` 下调用 `FollowCachedPath()`。
  2. `FollowCachedPath()`：校验索引与 `CanIssueMoveCommand()` -> `while` 循环用 `FVector::Dist2D` 推进到达的路点 -> 计算水平 2D 单位方向向量并调用 `ControlledPawn->AddMovementInput(...)`。
- **关键知识点**：为什么用 `Dist2D` 而不是 `Dist`（避免斜坡/胶囊体半高 Z 轴误差导致永远到不了路点）、`AddMovementInput` 如何触发 Dedicated Server 移动预测同步。

### 第 4 关：GAS 初始属性 GE 与 `MoveSpeed` 双端联动及委托清理
- **目标文件**：[MobaHeroCharacter.cpp](../Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)
- **需要填写的函数**：
  1. `InitializeDefaultAttributes()`：服务端 `HasAuthority()` + `!bAttributesInitialized` 防重入 + `Context -> Spec -> ApplyGameplayEffectSpecToSelf`。
  2. `BindAttributeCallbacks()`：双端防重复绑定 `GetGameplayAttributeValueChangeDelegate(UMobaAttributeSet::GetMoveSpeedAttribute())` + 立即同步一次当前 `MoveSpeed`。
  3. `OnMoveSpeedChanged(const FOnAttributeChangeData& Data)`：写入 `CharacterMovement->MaxWalkSpeed`。
  4. `EndPlay(const EEndPlayReason::Type EndPlayReason)`：移除并重置 `MoveSpeedChangedDelegateHandle`。
- **关键知识点**：`Context / Spec / Apply` 流程、`HasAuthority()` 权威边界、双端 `MaxWalkSpeed` 一致性与移动预测、跨生命周期对象（`PlayerState` vs `Character`）的委托解绑安全。

---

## 5. UE 5.9 编辑器配置与 2P PIE 联调验收清单

2026-12-06 已完成并保存本节配置。默认启动关卡 `L_Basic` 的地面已烘焙 `RecastNavMesh`，日常打开工程即可在该图测试右键移动。`L_Mojia1v1` 用于红蓝出生点、防御塔和桥面寻路验收。

1. **开启客户端寻路（必做）**
   - `Project Settings -> Navigation System` -> 勾选 **`Allow Client Side Navigation`**。
2. **创建 EnhancedInput 资产并挂载到 `BP_PlayerController`**
   - 创建 3 个 `InputAction`：
     - `IA_Move`：`Digital (bool)`
     - `IA_StopMove`：`Digital (bool)`
     - `IA_Zoom`：`Axis1D (float)`
   - 创建 `IMC_MobaDefault`（`InputMappingContext`），配置键位：
     - `IA_Move` -> `Right Mouse Button`
     - `IA_StopMove` -> `S`
     - `IA_Zoom` -> `Mouse Wheel Axis`
   - 打开 `BP_PlayerController`，将 `DefaultMappingContext`、`MoveAction`、`ZoomAction`、`StopMoveAction` 分别指向上述资产。
   - 右键按下通过 `Started` 立即下达一次移动命令。`IA_Move` 的 `Hold` 阈值为 `0.15 s`，过阈值才开始通过 `Triggered` 更新目标。`BP_PlayerController` 将长按寻路间隔设为 `0.15 s`。
3. **创建初始属性 GE 并挂载到 `BP_MobaHeroCharacter`**
   - 创建蓝图 `GE_HeroDefaultAttributes`（继承 `UGameplayEffect`）：
     - `Duration Policy`：`Instant`
     - `Modifiers` 添加 7 条 `Override`：`MaxHealth = 600`、`Health = 600`、`MaxMana = 300`、`Mana = 300`、`AttackDamage = 60`、`Armor = 20`、`MoveSpeed = 450`。
   - 打开 `BP_MobaHeroCharacter`：
     - 将 `GAS | Attributes -> Default Attributes Effect` 设为 `GE_HeroDefaultAttributes`；
     - Mesh 使用 `Greystone`，动画类使用 `/Game/Blueprints/Character/ABP_MobaGreystone`。其 `Ground Locomotion` 从 Greystone 原版状态机复制，调短起跑接跑步、停步接站立之间的混合，保留原有的转弯倾斜。`BP_MobaHeroCharacter` 的水平转速上限为 `420°/s`，最大加速度为 `1500 cm/s²`。
4. **2P Dedicated Server PIE 验收步骤**
   - 打开 `/Game/Assets/Maps/L_Mojia1v1`，确认 `World Settings -> GameMode Override` 设为 `BP_MobaGamemode`（且其默认 Pawn / Controller / PlayerState / GameState 均指向对应蓝图）。
   - PIE 设置为 **`Net Mode: Play As Client`**、**`Number of Players: 2`**，启动测试：
     - 验证 1P 出生在蓝方泉水、2P 出生在红方泉水；
     - 验证两扇窗口都能独立右键点地/长按绕开防御塔丝滑寻路、S 键急停、滚轮缩放视角，且彼此看到的对方移动流畅无回拉；
     - 按 `` ` `` 打开控制台输入 `showdebug abilitysystem`，确认双方 `Health = 600`、`MoveSpeed = 450` 已生效，且角色实际移动速度与 `MoveSpeed` 一致。

本次编辑器配置在两张地图上分别以专用服务器加双客户端运行。`L_Basic` 实测双方右键移动、按住右键时用 `S` 停下、重新点击恢复移动和独立缩放。两张地图均验证了双端位移及 Greystone 动画速度，默认属性在 `L_Basic` 的服务端和两主控端全部读到了配置值。防御塔与桥缘的专项测试见 [Phase 1 Code Review 记录](Backlog/AI_Phase1_CodeReview_Issues.md#2p-pie-验证结果2026-12-06)。

移动手感调校后在两张地图复测。`L_Basic` 的反向点击采样中，水平转速从约 `720°/s` 降至约 `420°/s`。短按立即下令，拖动中的新目标在达到 `Hold` 阈值后生效，`S` 停止后继续按住右键也保持静止。双端动画均读取到移动和停步速度。`L_Mojia1v1` 的红蓝客户端均从出生区移动到点地目标并停步。

**长按画圈与地面反馈**

- 连续指令的投影目标移动至少 `80 cm` 才替换当前路线。最后一段距离充足时对移动方向做逐帧缓动，转向滞后上限 `32°`。候选方向遇到 NavMesh 边界时退回原路点方向，中间拐点与终点附近也直接追踪路点。
- 右键按下时，地面闪现扩散圆环。按住右键期间，控制器在更新相机后逐帧做一次光标射线，蓝色菱标跟随光标命中的地面。碰到墙面或光标无命中时，显示当前路线的可达终点。松手后，菱标回到实际终点，局部路径或落点偏移较大时显示琥珀色。到达终点或按 `S` 停止后收起终点菱标。每个客户端只创建自己的 `AMobaMoveFeedback`，使用 `M_MobaMoveFeedback` 贴花材质。
- 同一段画圈输入在 `L_Basic` 实测，相邻移动方向采样的第 95 百分位跳变从约 `18.4°` 降到 `8.7°`。双客户端 PIE 核对了标记仅本地可见，并在 `L_Mojia1v1` 测到桥边真实落点、琥珀色改道提示、到达与急停清理。
- `L_Basic` 双客户端复测了不足 `80 cm` 的小幅拖动，菱标仍跟随光标。松手后恢复路线目标，短按松手和按住右键时用 `S` 停止都能退出预览。

**最终复查（2026-12-06）**：修正了 `AMobaGameMode` 在分队后仍沿用登录阶段缓存出生点的问题。最新版 `MobaDemoEditor Win64 Development` 编译通过。`L_Basic` 和 `L_Mojia1v1` 均实测红蓝队伍与 `PlayerStart` 对应，`L_Mojia1v1` 还复测了双端点地移动、独立缩放、死亡后阻止移动与自由观察、销毁旧 Pawn 后重新占有。蓝方重新占有时回到蓝方出生点，保留相机、缩放和 PlayerState 属性。
