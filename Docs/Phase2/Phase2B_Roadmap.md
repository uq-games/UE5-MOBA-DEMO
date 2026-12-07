# MobaDemo Phase 2B — 后续扩展规划路线图（待 Phase 2A 消化后启动）

> 本阶段承接 Phase 2A 的核心战斗闭环，聚焦于 **完整单局战斗循环（死亡复活）、本地战斗 HUD、MOBA 选敌操作手感与战斗表现抛光**。待 Phase 2A 代码实现并完成源码精读后，再单独下发给 ChatGPT/Agent 实施。

---

## 1. 死亡倒计时与泉水复活闭环
- **目标**：打破 Phase 2A“死后停留在原地”的状态，形成完整的击杀 → 观战倒计时 → 泉水复活继续对线循环。
- **核心设计要点**：
  - `AMobaGameMode` / `AMobaPlayerState` 维护权威复活倒计时（Dedicated Server 定时器 + 同步复活时间戳 `RespawnServerTime` 给客户端显示倒计时，不在 Tick 发 RPC）。
  - 复活时服务端移除 `GE_State_Dead`（清除 `State.Dead`）、通过 Instant GE 恢复满血满蓝、重新启用角色碰撞与移动，并将英雄传回或重新生成在对应阵营 `Team_Blue` / `Team_Red` 泉水出生点。
  - 验证与 Phase 1 `AMobaCameraRig` 联动：锁定视角下的玩家复活后相机自动顺滑切回英雄；主动解锁为自由视角的玩家保持自由观察，按 `Space` 回锁。

## 2. 本地战斗屏幕 HUD（`IsLocalController()` 专属）
- **目标**：为主控玩家提供清晰的自我状态、技能冷却与 1v1 比分反馈。
- **核心设计要点**：
  - 创建 `UMobaHUDWidget`（仅由主控客户端在 `AMobaPlayerController` 创建并 `AddToViewport`，Dedicated Server 与非本地控制器绝不创建）。
  - **自我状态条**：绑定 `PlayerState` 上 ASC 的 `Health/MaxHealth`、`Mana/MaxMana` 委托。
  - **Q 技能状态与冷却倒计时**：监听 ASC 的 `Cooldown.Skill.Q` Tag 添加/移除事件及 `ActiveGameplayEffect` 剩余时间，显示精准冷却倒计时与缺蓝置灰提示。
  - **顶部 1v1 击杀比分**：监听蓝红双方 `AMobaPlayerState` 的 `Kills` / `Deaths` 变化并刷新比分（注意 C++ 服务端 `OnRep_` 规则与客户端 `OnRep_` 委托广播）。

## 3. 右键点击敌方英雄自动追击普攻
- **目标**：还原 MOBA 经典操作手感——右键地面寻路移动，右键敌方单位自动走近到 `AttackRange` 内触发普攻。
- **核心设计要点**：
  - `AMobaPlayerController` 右键射线命中 `AMobaCharacterBase` 且 `IsHostileTo` 为 `true` 时，进入“追击目标”状态（弱引用目标 Actor，持续更新目标位置）。
  - 当水平距离进入普攻射程时立即 `StopAutoMove()` 并触发 `Ability.Attack.Basic`；若玩家中途右键点击地面或按 `S` 急停，立刻取消追击目标。

## 4. 战斗表现抛光（飘字 + 技能范围指示器）
- **受击伤害飘字**：在 `GCN_Combat_Hit`（客户端本地执行）读取本次伤害上下文与受击位置，弹出伤害数字 Widget，零额外网络带宽。
- **Q 技能地面范围指示器**：按住或预瞄 Q 技能时，仅在主控客户端借用地面 Decal 显示 `SkillForwardOffset` + `SkillRadius` 圆形提示框（参考 `AMobaMoveFeedback` 的纯客户端瞬态 Actor 模式）。
