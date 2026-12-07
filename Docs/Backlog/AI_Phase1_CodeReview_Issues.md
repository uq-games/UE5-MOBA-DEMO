# AI Code Review 问题记录（Phase 1）

> 本文记录 Phase 1 Review 的原始现象和修复结果。`AI-P1-01` 至 `AI-P1-07` 已完成代码修复、编译、静态核查和双客户端 PIE 抽测。

---

## 第 1 关：EnhancedInput 本地输入接入
- **C++ 代码本身无 Bug**。
- **配置已核查**：`BP_PlayerController` 的四个输入槽位已正确挂载，`IA_Zoom` 为 `Axis1D (float)`。

---

## 第 2 关：GAS 状态拦截与右键鼠标算路（`MobaPlayerController.cpp`）

### [AI-P1-01] `IssueMoveToCursor` 拒绝局部路径且投影范围保守（高风险手感问题）
- **位置**：`Source/MobaDemo/Private/Framework/MobaPlayerController.cpp` 第 164~174 行
- **现象与根因**：
  1. `ProjectPointToNavigation(Hit.ImpactPoint, Goal, INVALID_NAVEXTENT, NavData)` 使用默认较小查询盒，点击防御塔底座、墙体或悬空桥外深渊时容易投影失败直接 `return`。
  2. `if (!IsValid(Path) || !Path->IsValid() || Path->IsPartial())` 直接抛弃了局部路径（Partial Path），导致玩家右键点到不可行走区域时英雄原地罚站，而不是走向离目标最近的可站立边界。
- **已修复**：接受有效的局部路径。先用 NavMesh 默认范围投影，失败后用 `(500, 500, 300)` cm 的查询半径重试。

### [AI-P1-02] 节流时间戳 `LastRepathTime` 更新过早（小细节）
- **位置**：`Source/MobaDemo/Private/Framework/MobaPlayerController.cpp` 第 142~148 行
- **现象与根因**：在 `GetHitResultUnderCursorByChannel` 射线检测之前就更新了 `LastRepathTime = Now;`。若按住右键拖动时鼠标短暂扫到无碰撞空白处提前 `return`，实际并未算路却白白消耗了 `0.1s` 的节流冷却。
- **已修复**：确认射线命中阻挡面且 `ControlledPawn` 有效后才更新 `LastRepathTime`。扫过无命中区域不会消耗节流窗口。

### [AI-P1-03] `ControlledPawn` 缺少显式判空保护（防御规范）
- **位置**：`Source/MobaDemo/Private/Framework/MobaPlayerController.cpp` 第 150~151 行
- **现象与根因**：虽然前置 `CanIssueMoveCommand()` 间接校验了 `GetPawn()`，但本函数直接解引用 `ControlledPawn->GetNavAgentLocation()` 缺少显式 `if (!IsValid(ControlledPawn)) return;`，后续若重构 `CanIssueMoveCommand()` 存在空指针隐患。
- **已修复**：在 `IssueMoveToCursor()` 取得 `ControlledPawn` 后显式检查 `IsValid()`，再读取导航代理位置。

---

## 第 3 关：逐帧客户端预测路点追踪（`MobaPlayerController.cpp`）

### [AI-P1-04] 中间拐角路点收敛半径压小至 `20.0f` cm，高速拐弯易绕圈抖动（中风险手感问题）
- **位置**：`Source/MobaDemo/Private/Framework/MobaPlayerController.cpp` 第 204~205 行
- **现象与根因**：`const float AcceptanceRadius = bIsLastWaypoint ? PathAcceptanceRadius : FMath::Min(PathAcceptanceRadius, 20.0f);`。英雄带加减速惯性与 `720°/s` 转向速度，胶囊体半径本身约 `34~42 cm`，高速经过急弯中间点时容易以 `25~35 cm` 切线擦过 `20 cm` 圈外，导致下一帧向量反向指向身后，出现原地画圈/回头抽搐。
- **已修复**：中间点和终点统一使用 `PathAcceptanceRadius`。C++ 默认值为 `60 cm`。

---

## 第 4 关：GAS 初始属性 GE 与 `MoveSpeed` 双端联动及委托清理（`MobaHeroCharacter.cpp` / `MobaPlayerState.cpp`）

### [AI-P1-05] `DetachAbilitySystem()` 解绑条件耦合错误，且 `UnPossessed()` 过早清空 `ASC` 与 `AvatarActor`（中-高风险）
- **位置**：`Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp` 第 54~64 行、第 104~124 行
- **现象与根因**：
  1. `DeadTagDelegateHandle` 和 `StunTagDelegateHandle` 的 `UnregisterGameplayTagEvent` 被包在 `if (MoveSpeedChangedDelegateHandle.IsValid())` 分支里，没有各自独立检查 `IsValid()`，存在漏解绑隐患。
  2. 在 `UnPossessed()`（仅服务端）和 `EndPlay()` 调用 `ASC->SetAvatarActor(nullptr)` 会重走一遍完整的 `InitAbilityActorInfo(OwnerActor, nullptr)`（触发所有技能 `OnAvatarSet(..., nullptr)` 并重置蒙太奇信息），且把 Hero 自身的 `AbilitySystemComponent`/`AttributeSet` 弱引用清空——若未来英雄死亡后需保留尸体播死亡动画，尸体期间将无法再通过 `Hero` 查询 ASC/属性。
- **已修复**：移除 `UnPossessed()` 的自定义覆盖和主动清空 Avatar 的调用。客户端收到解除控制后的空 `PlayerState` 时保留旧 Hero 的 ASC 和属性弱引用。`EndPlay()` 或切换到另一个有效 ASC 时，单独检查并解绑剩余的 `MoveSpeedChangedDelegateHandle`，随后重置句柄。按 `AI-P1-06` 移除了两个 Tag 委托。新 Hero 由既有 `InitAbilityActorInfo()` 接管。

### [AI-P1-06] `RefreshMovementSpeed()` 将控制状态硬耦合进 `MaxWalkSpeed = 0.0f` 且存在初始移速为 `0` 窗口（中风险）
- **位置**：`Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp` 第 77~83 行、第 152~163 行
- **现象与根因**：
  1. `UMobaAttributeSet` 构造时 `MoveSpeed` 默认为 `0`，在客户端刚收到 `PlayerState` 但初始 `MoveSpeed = 450` 尚未复制到达的窗口期（或忘记在 `BP_MobaHeroCharacter` 配置 `DefaultAttributesEffect` 时），`MaxWalkSpeed` 会被设为 `0.0f`，导致开局短暂拉扯或角色完全卡死。
  2. 将 `State_Dead` / `State_CrowdControl_Stun` 直接映射为强行把 `MaxWalkSpeed` 设为 `0.0f` 并 `StopMovementImmediately()`，未来 Phase 2 做技能击退/强制位移或减速叠加时容易和 `CharacterMovement` 状态打架。
- **已修复**：仅当 GAS `MoveSpeed > 0` 时更新 `MaxWalkSpeed`，初始零值保留移动组件当前速度。死亡和眩晕由 `IsMovementBlocked()` 以及 Controller 的发令和追路检查处理。已移除 Tag 回调与强制瞬停。

---

## 工程构建状态提醒

### [AI-P1-07] `MobaPlayerController.cpp` 改动晚于 DLL 编译时间，尚未生效
- **现象**：`Binaries/Win64/UnrealEditor-MobaDemo.dll` 编译时间为 `2026/12/6 11:01:09`，而 `MobaPlayerController.cpp` 最后修改时间为 `2026/12/6 11:04:25`（且编辑器以 `-NoLiveCoding` 启动）。
- **已验证**：关闭本项目编辑器后编译 `MobaDemoEditor Win64 Development`，结果为 `Succeeded`，零编译错误。`Binaries/Win64/UnrealEditor-MobaDemo.dll` 于 `2026-12-06 13:58:06`（北京时间）重新链接，时间晚于本次源码修改，SHA-256 已变化。

## UE MCP 只读核查

- `BP_PlayerController` 的 `DefaultMappingContext`、`MoveAction`、`ZoomAction`、`StopMoveAction` 分别指向 `IMC_MobaDefault`、`IA_Move`、`IA_Zoom`、`IA_StopMove`。
- `IA_Move` 和 `IA_StopMove` 为 `Digital (bool)`，分别映射右键和 `S`。`IA_Zoom` 为 `Axis1D (float)`，映射 `Mouse Wheel Axis`。
- `GE_HeroDefaultAttributes` 为 `Instant`，七条属性均为 `Override`。`MaxHealth/Health = 600`、`MaxMana/Mana = 300`、`AttackDamage = 60`、`Armor = 20`、`MoveSpeed = 450`。`BP_MobaHeroCharacter` 的 `DefaultAttributesEffect` 已挂载该 GE。
- `/Game/Assets/Maps/L_Mojia1v1` 有有效的静态 `RecastNavMesh-Default`，共 `74` 个活动瓦片。

## 2P PIE 验证结果（2026-12-06）

打开 `L_Mojia1v1`，以 **Play As Client** 启动同进程 PIE。MCP 确认有一个 `NM_DedicatedServer` 和两个 `NM_Client`，三个世界都已加载 NavMesh。测试使用真实的 Slate 输入事件，塔区与桥缘场景通过 PIE 临时摆位。测试结束后已停止 PIE，并恢复编辑器原来的播放设置。

- [x] **寻路与联机同步**。蓝方点击塔身时，对应的 NavMesh 查询返回局部路径，英雄停在可达端的接收半径内。红方点塔后地面，沿塔外侧绕到目标，采样的前进轴未反向。桥缘墙面点击停在可行走边缘内，斜坡移动时 Z 高度随地形变化。三个世界的到达位置在抽样中相符。另在客户端 NavMesh 查询中，桥外点 `(-2530, -1475, 0)` 默认投影失败，扩大范围后投影到桥缘。
- [x] **长按、节流、急停和缩放**。按住右键从无命中区域移回地面，`50 ms` 的首个采样已经有速度。红方按住右键时按 `S`，速度归零，继续按着并移动光标也未重新下令，下一次点击后可走。两窗口的弹簧臂分别从 `1350` 变到 `1230` 和 `1470`，彼此的滚轮操作不联动。
- [x] **初始移速和控制状态**。出生后的服务端和主控端速度上限均为 `450`。在服务端临时施加 `State.CrowdControl.Stun` 和 `State.Dead`，主控端收到各自的标签，旧路线停止、新点击受阻，双方的 `MaxWalkSpeed` 保持 `450`。解除标签后，旧路线未重新执行。
- [x] **Pawn 与 ASC 交接**。在 PIE 给红方 `Health` 写入调试值 `413`，再解除控制并用同一 `PlayerState` 生成新 Hero。服务端和所属客户端上的旧 Hero 仍可读 ASC 与属性，新 Hero 复用同一 ASC 和 AttributeSet，`Health` 保持 `413` 并能响应右键移动。

本轮覆盖同一台机器上同进程 Dedicated Server PIE 的上述样本。真实网络延迟下的手感和打包版联机未测。
