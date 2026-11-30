# AGENTS.md — MobaDemo 工程规范、分工机制与架构约束

本文件定义 `MobaDemo` 项目的技术栈、代码编写分工机制、联机架构红线与 Agent 协作规则。本项目作为核心履历工程，采用「Agent 负责外围样板与架构辅助 + 开发者亲手编写核心战斗与网络同步代码」的协作模式。所有后续开发任务均必须严格遵守。

---

## 1. 引擎与技术栈

- **引擎版本**：Unreal Engine 5.9
- **语言**：C++（遵循 `BuildSettingsVersion.Latest` 与 `EngineIncludeOrderVersion.Latest`）
- **核心模块**：
  - GAS：`GameplayAbilities`、`GameplayTags`、`GameplayTasks`
  - 输入与网络：`EnhancedInput`、`NetCore`
  - AI 与寻路：`AIModule`、`NavigationSystem`
- **网络架构**：Dedicated Server（权威服务端 + 客户端预测/表现分离）
- **UE5 C++ 编码规范**：
  - 严格遵守 UE 命名前缀：`A`（Actor）、`U`（UObject）、`F`（Struct / 普通类）、`E`（Enum）、`I`（Interface）、`b`（bool）。
  - `UObject` 派生类成员变量必须使用 `TObjectPtr<T>`，避免裸指针作为 `UPROPERTY` 成员；禁止使用已弃用的旧版 UE5 API。
  - 规范编写 UHT 反射宏（`UCLASS`、`USTRUCT`、`UENUM`、`UPROPERTY`、`UFUNCTION`）与模块导出宏（`MOBADEMO_API`）。
  - 头文件优先使用前向声明，`*.generated.h` 必须置于头文件所有 `#include` 的最末一行。
  - 涉及网络属性同步的 `.cpp` 必须包含 `#include "Net/UnrealNetwork.h"`，并规范重写 `GetLifetimeReplicatedProps`。

---

## 2. 代码编写分工机制（严格执行）

为确保开发者对 GAS 与网络同步核心机制的真实掌握，所有代码任务必须按以下边界严格划分：

### 2.1 由 Agent 直接完整生成（样板与外围代码）
- 类的头文件声明与基础框架、`*.Build.cs` 模块依赖、`#include` 头文件管理。
- UE 反射宏样板：`ATTRIBUTE_ACCESSORS` 宏定义、属性声明、委托（Delegate）声明、基础 Getter / Setter。
- 外围与表现层辅助代码：MOBA 俯视角镜头移动与缩放、右键寻路移动与 EnhancedInput 输入绑定基础框架、UMG 血条/技能栏基础数据绑定、日志分类/打印与调试控制台命令。

### 2.2 由 Agent 仅写框架 + 注释 + `// TODO`（留给开发者亲自手写的核心代码）
以下模块严禁由 Agent 直接代写实现体（除非开发者明确要求“这段直接帮我补全”）：
1. **GAS 双端初始化**：
   - `APlayerState` 中创建 ASC / AttributeSet 后的网络同步模式与注册衔接。
   - `ACharacter` 在 `PossessedBy`（服务端）与 `OnRep_PlayerState`（客户端）中调用 `InitAbilityActorInfo(PS, this)` 及相关初始化衔接。
2. **网络同步与 RPC 核心链路**：
   - `GetLifetimeReplicatedProps` 中的 `DOREPLIFETIME` / `DOREPLIFETIME_CONDITION` / `DOREPLIFETIME_CONDITION_NOTIFY` 注册。
   - `Server` / `Client` RPC 的 `_Implementation` 权限校验与核心业务逻辑（如购买装备校验与扣款、技能目标校验等）。
   - 服务端修改 `ReplicatedUsing` 属性后的 `OnRep_` 手动调用或服务端独立逻辑衔接。
3. **GAS 伤害结算闭环**：
   - `UGameplayAbility` 内构建 `FGameplayEffectContextHandle` / `FGameplayEffectSpecHandle`、注入 `SetByCaller` 数值并应用到目标 ASC 的完整流程。
   - `UAttributeSet::PreAttributeChange` 中的数值 Clamp 逻辑。
   - `UAttributeSet::PostGameplayEffectExecute` 中读取并清零 `IncomingDamage`、护盾抵消、扣血、死亡判定与击杀归属结算。
4. **核心技能逻辑**：
   - 代表性 `UGameplayAbility` 内的 `CommitAbility`、服务端命中判定（如射线/球体检测与目标过滤）、`GameplayTag` 状态校验/打断逻辑与 `GameplayCue` 触发。

### 2.3 留白与代码 Review 规范
- **保证可编译**：所有留白函数必须能够正常通过编译（有返回值的函数先提供合法默认占位返回值，未使用的形参不引发编译错误，避免阻塞工程构建）。
- **高质量 `// TODO` 引导**：每个 `// TODO` 区域必须包含：
  1. 清晰的编号步骤与实现思路；
  2. 双端执行环境说明（明确标出当前函数运行在 Server、Autonomous Proxy 还是 Simulated Proxy）；
  3. 关键 UE API 名称与注意事项提示；
  4. **不直接写出完整实现代码**（除非开发者明确要求补全）。
- **代码 Review 重点**：开发者完成 `// TODO` 提交 Review 时，Agent 必须重点检查以下维度并讲透根因与潜在隐患：
  - `HasAuthority()` 与 `IsLocallyControlled()` 分支是否准确；
  - RPC 的客户端 Ownership 与可靠性（Reliable / Unreliable）是否合规；
  - 空指针防御（`IsValid()` / `nullptr` 检查）与网络异步就绪时序问题；
  - UObject 内存管理与 GC 安全性（`UPROPERTY`、`TObjectPtr`、`TWeakObjectPtr`、Delegate 解绑）；
  - 是否违反本文件中的 MOBA 架构红线。

---

## 3. MOBA 架构红线（严禁违反）

1. **ASC 与 AttributeSet 归属规则**
   - **玩家英雄（Hero）**：`UAbilitySystemComponent` 与 `UAttributeSet` 必须挂载在 `APlayerState` 上。
     - 服务端在 `ACharacter::PossessedBy` 中调用 `InitAbilityActorInfo(PS, this)`。
     - 客户端在 `ACharacter::OnRep_PlayerState` 中调用 `InitAbilityActorInfo(PS, this)`。
   - **非玩家单位（小兵、野怪、防御塔等）**：`UAbilitySystemComponent` 与 `UAttributeSet` 直接挂载在自身 `AActor` 上。
2. **权威边界划分（`HasAuthority()` vs `IsLocallyControlled()`）**
   - **仅服务端执行（`HasAuthority()`）**：伤害结算、属性修改、死亡/复活判定、击杀归属、经济与商店交易、小兵与野怪生成控制。
   - **仅主控客户端执行（`IsLocallyControlled()`）**：本地输入绑定与采集、HUD/UI 刷新、纯本地表现逻辑。
3. **C++ `OnRep_` 触发规则**
   - C++ 中 `ReplicatedUsing` 绑定的 `OnRep_` 函数在服务端修改属性时**不会自动触发**。
   - 若双端响应逻辑一致，服务端修改属性后必须手动调用对应的 `OnRep_` 函数。
   - 若服务端与客户端职责分离，服务端必须显式执行独立的服务端逻辑，不得依赖 `OnRep_`。
4. **RPC Ownership 与带宽约束**
   - `Server` RPC 只能定义在具备客户端 Ownership 的 Actor 或 Component 上（例如 `APlayerController`、已被 Possess 的 Hero `ACharacter`、`APlayerState` 及其组件）。
   - 严禁在 `Tick` 等高频路径中调用 `Reliable` RPC。
5. **伤害系统与 Meta Attribute 规范**
   - 伤害结算必须使用非同步 Meta Attribute（`IncomingDamage`）。
   - `PreAttributeChange` 仅用于数值 Clamp，禁止编写任何业务逻辑。
   - 所有实际扣血、护盾抵消、清零 `IncomingDamage`、死亡触发与击杀归属结算必须统一收敛在 `PostGameplayEffectExecute` 中完成。
6. **状态标签与表现层同步**
   - 使用 `GameplayTag` 管理控制（眩晕、沉默、禁锢等）、互斥与技能打断状态。
   - 持续型表现层特效与音效必须使用 `GameplayCue`（Tag 必须以 `GameplayCue.` 开头），禁止使用 `NetMulticast` RPC 同步持续状态特效。

---

## 4. UE 5.9 资产操作与协作风格

1. **二进制资产操作限制**
   - 严禁在磁盘上直接读写或修改二进制 `.uasset` / `.umap` 文件。
   - 若后续接入 UE 5.9 内置 Unreal MCP 或通过编辑器 Python 脚本操作蓝图/资产，必须先经开发者明确确认后再执行。
2. **编辑器配置清单**
   - 每次新增或修改需要编辑器配合的 C++ 代码后，必须在回复末尾附带一份「UE 5.9 编辑器配置清单」，明确列出需要创建的蓝图派生类、GameplayEffect / GameplayTag 配置或默认属性赋值项。
3. **编译与工程文件提醒**
   - 修改 `.h` 头文件、`*.Build.cs` 或 `*.uproject` 后，必须提醒重新编译或重新生成工程文件。
   - 未经明确确认，不擅自执行耗时的完整构建命令。
4. **沟通风格**
   - 以并肩开发的技术搭档方式自然对话，不为了刻意简短而省略关键机制。
   - 讲解原理、排查报错、做代码 Review 时，把底层机制、因果链和易错点讲透；直接切入技术重点，不使用奇怪或不贴切的比喻。
