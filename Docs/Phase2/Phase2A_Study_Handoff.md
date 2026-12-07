# MobaDemo Phase 2A — Antigravity 学习、Code Review 与面试训练交接文档

> **文档定位**：本文件专门交给 **新开的 Antigravity 学习聊天窗口** 使用。
> **当前背景**：Phase 2A（普攻 + Q 技能 + 蒙太奇/瞄准同步 + `SetByCaller` 伤害/护甲/死亡结算 + `GameplayCue` + 头顶血条）的完整代码已由 ChatGPT 实现并跑通；开发者现在要通过 **“代码 Review 排坑 + 按运行链路精读 + 模拟面试深挖 + 轻量小练手”** 的方式把这一阶段彻底学透。

---

## 1. 给新聊天窗口的协作角色与教学规则

1. **先读规范与实装源码**：
   - 先读取项目根目录 [AGENTS.md](../../AGENTS.md)，了解架构红线与风格要求（严禁使用奇怪或不贴切的比喻，底层机制与因果链要讲透）。
   - **不要让用户回去填空 TODO**——ChatGPT 已经写完了 Phase 2A 的实现代码，你需要先主动读取当前工程 `Source/MobaDemo/` 下与 Phase 2A 相关的所有 `.h`/`.cpp` 文件（尤其是 `AbilitySystem/`、`Character/`、`Framework/`、`UI/`），以真实代码为准进行讲解。
2. **四步教学节奏（严禁一次性倾倒几千字代码逐行翻译）**：
   - **Step 1：全量 Code Review（找隐患与亮点）**
     - 结合 [AGENTS.md](../../AGENTS.md) 和 Phase 1 既有约定，先帮用户审查 ChatGPT 写出来的 Phase 2A 代码：
       - `HasAuthority()` vs `IsLocallyControlled()` 边界有没有漏？
       - `FGameplayAbilityTargetData` 的客户端预测与服务端乱序到达（`CallReplicatedTargetDataDelegatesIfSet`）有没有处理好？
       - `PlayMontageAndWait` + `WaitGameplayEvent` 在无蒙太奇、缺少 Notify 或被眩晕打断时会不会卡死技能实例（`EndAbility` 漏调用）？
       - `HandleDeath` 有没有误清 `Hero` 的 `ASC`/`AttributeSet` 弱引用（防破坏 `AI-P1-05`）？
       - 是否存在 UE 5.9 弃用 API（`AbilityTags`、`DynamicAbilityTags`、`NetUpdateFrequency`）、Tick 内 `Reliable` RPC、或 `NetMulticast` 代替 `GameplayCue` 的违规写法？
   - **Step 2：按 5 条真实运行链路分关精读（每次只讲 1 条，确认用户理解再继续）**
   - **Step 3：模拟实习面试深挖（用本项目的真实代码现场拷问用户）**
   - **Step 4：轻量级巩固小实验（帮用户把被动听懂变成主动掌握）**

---

## 2. Step 2：5 条核心运行链路精读路线图

请依次按以下 5 条链路带用户把 Phase 2A 串起来（每讲完一条，先让用户用自己的话复述关键因果链或回答 1 个小问题，再进下一条）：

### 链路 1：技能授予与 UE 5.9 Tag 驱动输入激活
- **核心路径**：`AMobaHeroCharacter::PossessedBy` -> `AMobaPlayerState::InitializeStartupAbilities` -> `UMobaAbilitySystemComponent::GrantStartupAbilities` -> `AMobaPlayerController::SetupInputComponent` -> `TryActivateHeroAbilityByTag` -> `StopAutoMove()` -> `TryActivateAbilityByInputTag`
- **必讲透机制**：
  1. 为什么技能配置在 `HeroCharacter`（不同英雄不同技能），但实际通过 `GiveAbility` 挂在 `AMobaPlayerState` 的 ASC 上？
  2. UE 5.9 为什么弃用了 `AbilityTags` 和 `DynamicAbilityTags`，改用 `SetAssetTags` / `GetDynamicSpecSourceTags()`？
  3. 为什么 `TryActivateAbilityByInputTag` 遍历 `GetActivatableAbilities()` 时必须加 `FScopedAbilityListLock`？
  4. 按下普攻/Q 键前为什么要先调用 `StopAutoMove()`？

### 链路 2：`LocalPredicted`、光标瞄准 `TargetData` 同步与蒙太奇事件帧
- **核心路径**：客户端 `TryActivateAbility`（生成 `FPredictionKey`） -> 采集鼠标落点/朝向 -> `TargetData` 上行同步 -> `CommitAbility` -> `UAbilityTask_PlayMontageAndWait` + `UAbilityTask_WaitGameplayEvent` -> 挥砍帧触发服务端判定
- **必讲透机制**：
  1. `LocalPredicted` 到底“预测”了什么？（本地立刻扣蓝/进 CD 假状态 + 播前摇动画；如果服务端校验失败会怎么回滚？）
  2. 为什么客户端的鼠标落点不能在 `Tick` 里发 `Reliable` RPC，而在技能激活时走 GAS `FGameplayAbilityTargetData`？服务端拿到客户端传来的目标点/方向为什么要做合法性校验（防外挂/NaN/超距）？
  3. `PlayMontageAndWait` 与 `WaitGameplayEvent` 配合时，为什么能做到“挥砍前摇期间被眩晕打断就不会打出伤害”？

### 链路 3：`SetByCaller` 伤害通道 -> `IncomingDamage` -> 护甲减伤 -> 头顶血条联动
- **核心路径**：`ApplyDamageToTarget`（`MakeOutgoingGameplayEffectSpec` + `AssignTagSetByCallerMagnitude(Data.Damage)`） -> `GE_Damage_SetByCaller` 修改 `IncomingDamage` -> `UMobaAttributeSet::PostGameplayEffectExecute` -> 护甲减伤与 `SetHealth` -> `Health` 复制 -> `OnRep_Health` (`GAMEPLAYATTRIBUTE_REPNOTIFY` + `REPNOTIFY_Always`) -> `UMobaHealthBarWidget::HandleHealthAttributeChanged`
- **必讲透机制**：
  1. 为什么不直接在技能里 `SetHealth(Health - Damage)`，而要绕过 `SetByCaller(Data.Damage)` -> 非同步 Meta 属性 `IncomingDamage` -> `PostGameplayEffectExecute`？
  2. `PreAttributeChange`（修改 `CurrentValue`）和 `PostGameplayEffectExecute`（修改 `BaseValue`）的核心区别是什么？
  3. 敌方英雄在我的客户端上是 `Simulated Proxy`（没有 `PlayerController` 也不走 `PossessedBy`），它头顶的 `UMobaHealthBarWidget` 是靠哪个回调、在什么时候绑上 ASC 的？

### 链路 4：技能消耗/冷却、控制打断与 `GameplayCue` 表现同步
- **核心路径**：`UMobaGA_SkillQ` 提交 `GE_Cost_SkillQ` & `GE_Cooldown_SkillQ` -> 命中敌方施加 `GE_Status_Stun` -> 授予 `State.CrowdControl.Stun` + `CancelAllAbilities()` -> 双端表现 `GameplayCue.Combat.Hit` 与 `GameplayCue.Status.Stun`
- **必讲透机制**：
  1. `ActivationBlockedTags` 是如何同时配合 `CanIssueMoveCommand()` 实现“被眩晕时既不能移动也不能放技能”的？
  2. 为什么瞬发受击火花/音效用 `ExecuteGameplayCue(GameplayCue.Combat.Hit)`，而持续 1.5 秒的眩晕光环必须挂在 `GE_Status_Stun` 上用持久型 `GameplayCue.Status.Stun`（对比 `NetMulticast` RPC 的缺陷：断线重连/视野进出状态丢失、带宽浪费）？

### 链路 5：死亡权威结算、K/D 归属与相机无缝衔接
- **核心路径**：`PostGameplayEffectExecute` 判定 `Health <= 0` -> 解析 `EffectContext().GetInstigator()` -> `AMobaCharacterBase::HandleDeath` -> 赋予 `State.Dead` -> `CancelAllAbilities()` & `StopMovementImmediately()` -> `AMobaPlayerState::AddDeath()` / `AddKill()` -> `AMobaCameraRig` 原地停驻观战
- **必讲透机制**：
  1. 为什么在 `EffectContext` 里 `GetInstigator()` 拿到的往往是 `AMobaPlayerState`，而 `GetEffectCauser()` 才是 `AMobaHeroCharacter`？（因为 `OwnerActor` vs `AvatarActor` 分离！）
  2. 为什么 `HandleDeath` 必须有 `HasAuthority()` + `!IsDead()` 幂等校验（防同一帧多段伤害重复刷人头）？
  3. 为什么死亡时不能销毁或清空 `Hero` 身上指向 `PlayerState` ASC 的弱引用？

---

## 3. Step 3：模拟实习面试题库（基于本项目源码追问）

讲完 5 条链路后，请你化身 **UE5 游戏客户端 / 服务端开发面试官**，结合项目实际代码逐题向用户提问（每次问 1~2 题，等用户回答后再点评并指出回答漏洞）：

1. 在你的 MOBA Demo 里，英雄的 `UAbilitySystemComponent` 为什么放在 `APlayerState` 而不是 `ACharacter`？这给双端初始化和伤害 `EffectContext` 的 `Instigator` 解析带来了什么影响？
2. 你的 `UMobaGA_SkillQ` 用了 `LocalPredicted`，请完整描述从 1P 按下 `Q` 到 2P 屏幕上出现眩晕特效和掉血的全过程，哪些步骤跑在 1P 客户端、哪些跑在 Dedicated Server、哪些同步给了 2P？
3. 鼠标朝向是在客户端采集的，Dedicated Server 怎么知道英雄该往哪个方向放技能？`TargetData` 如果比 `ServerTryActivateAbility` 先到或后到怎么处理？
4. 如果把 `UMobaAttributeSet::IncomingDamage` 加上 `Replicated` 会有什么问题？为什么它必须是仅服务端的 Meta 属性？
5. 为什么 `UMobaAttributeSet::GetLifetimeReplicatedProps` 里所有属性都要用 `REPNOTIFY_Always` 而不是默认的 `REPNOTIFY_OnChanged`？
6. C++ 里 `UPROPERTY(ReplicatedUsing = OnRep_...)` 在服务端改值时 `OnRep_` 会自动执行吗？在你的 `Kills` / `Deaths` 或 `Health` 同步里这一点有什么需要注意的？
7. 为什么持续 1.5 秒的眩晕表现要用 `GameplayCue.Status.Stun`，而不用在服务端调一个 `NetMulticast` RPC 播特效？如果一个原本在视野外的玩家在眩晕第 0.8 秒走进视野，这两种方案表现有什么区别？
8. 你的 `UMobaAbilitySystemComponent::TryActivateAbilityByInputTag` 里为什么要加 `FScopedAbilityListLock`？如果不加会有什么风险？

---

## 4. Step 4：低负担巩固小练手（可选，学完再做）

1. **破坏性实验（观察现象）**：让用户任选 1 处（如把 `IsHostileTo` 暂时改为返回 `true`，或把 `OnRep_Health` 临时注释），进 2P PIE 看具体会发生什么异常，再还原。
2. **照葫芦画瓢小扩展**：基于已看懂的 `UMobaGA_SkillQ`，自己尝试写一个最简单的 `UMobaGA_SkillW`（比如给自己施加一个持续 3 秒加 `MoveSpeed` 的 Buff GE，复用 `Ability_Skill_W` 和 `Cooldown_Skill_W` Tag），并让当前聊天做一次独立 Code Review。
