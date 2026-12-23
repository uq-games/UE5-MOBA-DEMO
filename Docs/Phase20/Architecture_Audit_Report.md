# MobaDemo 1.0 架构审查与重构

后续的输入缓冲、商店报价、HUD 和视野调整见[运行时代码与回归入口](Runtime_Refactor.md)。下文统计保留 20C 和 20D 当时的口径。

本次审查以 20C 完成时的源代码为基线。重点检查控制器是否知道具体英雄、谁能改变权威状态、订阅能否随原发布者释放，以及编辑器依赖能否进入游戏包。保留 Runtime 与 Editor 两个模块、原始资产类型、行为树资产和 GAS 结算入口。

- [逐文件审查索引](Architecture_Sources.md)覆盖 249 个 C++ 文件与 5 个构建文件。合并同名头文件和实现后为 144 行，每个源文件都有链接。
- [架构审计脚本](../../Scripts/Audit20Architecture.py)输出[本机明细](../../Saved/Phase20_Verification/Architecture.json)。可按类、字段、函数或文件路径追到行号。哈希采用去 BOM、统一 LF 的 UTF-8 源文本。
- [编辑器回读](../../Scripts/Check20Architecture.py)通过 Asset Registry 和 CDO 核查继承关系、技能授予、输入绑定及状态限制。另见[弱网验证](Weak_Network.md)、[独立打包](Packaging.md)与[性能测量方法](Measurement.md)。

## 1 · 范围和依赖

| 统计口径 | 20C | 20D |
|---|---:|---:|
| 两模块 .h 和 .cpp 文件 | 218 | 249 |
| 物理行，含空行与注释 | 24,107 | 24,887 |
| 两模块 #include 次数，含引擎头 | 1,728 | 1,702 |
| Runtime 头文件跨目录直接包含 | 25 | 26 |
| Runtime 实现文件跨目录直接包含 | 503 | 439 |
| Framework / AI / AbilitySystem 中三名英雄英文标识的出现次数 | 4 / 19 / 3 | 0 / 0 / 0 |
| UI 中上述标识的出现次数 | 39 | 11 |

统计按文件所属一级目录划分，Hero 下三名英雄归同一层。20D 的 229 个运行模块文件共 22,323 行，20 个工具模块文件共 2,564 行。多出的代码主要来自明确的生命周期管理、状态校验、值类型和拆出的实现。新增小型头文件也会带来直接包含，不能用单一行数判断耦合程度。

### 构建边界

三个 Target 均选用 Latest 构建设置与包含顺序。Game 和 Server 仅指定 MobaDemo，Editor 加载 MobaTools。工具私有依赖 Runtime 和 UnrealEd，Python 与 EditorScriptingUtilities 仅对编辑器开放。开发包探针用 `IsModuleLoaded` 查询模块，未调用 LoadModule。除配置外还检查游戏目标链接响应文件、收据、IoStore 清单和独立进程。Launcher 版 UBT 拒绝 Server 目标，不能由配置或 Game 的链接结果推断已验证独立 Server 二进制。

### 包含方向

所有工程头文件的依赖图无环。Runtime 公共头未反向包含 Private，Runtime 源码未包含工具模块。Framework 的两条跨目录头依赖分别是战斗瞄准和单位死亡接口。AI 控制器通过瞄准接口提供目标，野怪继承兵线单位的自有 ASC 底座。保留仆从控制器继承兵线控制器、英雄技能继承 GAS 基类、技能指示器持有预览值、私有回血条辅助读取 Avatar 的必要依赖。各实现文件仍允许双向协作，例如控制器创建 HUD，HUD 请求拥有者交易。没有把目录包装成虚假的单向模块图。

开发期间另做关闭 Unity Build 和 PCH 的独立编译，首轮暴露了对间接包含的依赖。将完备类型移至实际使用的 .cpp，补齐 Montage、World、导航、角色与组件等定义。普通构建继续遵守 UE 5.9 的 UHT 包含顺序。

## 2 · 决策、执行和表现的职责

| 原文件，按 .cpp 物理行数 | 拆分内容和保留理由 |
|---|---|
| MobaPlayerController 965 → 455 | `UMobaAbilityInputComponent` 管理本地预览、蓄力与一次缓冲请求。`FMobaCombatCursor` 只在调用栈解释鼠标命中与方向，`MobaLocalTargeting` 排序候选。PC 保留身份、输入注册、镜头、HUD 与有 Ownership 的 RPC。旧 Pawn 和当前 ASC 不匹配时拒绝旧输入。 |
| MobaGameMode 576 → 514 | `MobaRewards` 统一按召唤者追溯奖励、分配金币经验和被动收入。GameMode 保留选人、开战、复活、重赛和死亡广播。兜底取目录中首个有效英雄。 |
| MobaTargetedMontageAbility 437 → 397 | `MobaAbilityTargeting.cpp` 收拢锁定目标、区域命中与重复的远程普攻发射。保留同一个 GA 的预测键、目标数据等待、超时和结束顺序。 |
| MobaHeroBotCombat 173 → 139，MobaHeroAIController 304 → 309 | 三个具体英雄各自实现 `RankBotActions`，生成一次求值的 `FMobaBotPlan`。技能决定蓄力释放点，英雄报告撤退技能与落点。控制器重验视野、危险区与 ASC，再按输入标签执行、延时松手或第二次按下。保留血量阈值、守塔避让、补刀与远程拉扯。 |
| MobaNeutralCamp 369 → 124 | 拆出控制器、状态 Cue 与增益 GE。营地保留重生和耐心，交战、回营和清控交给控制器。兵线沿用自己的卡位恢复、追击上限、建筑扇形点和路径进度。两套 AI 共用可见性、敌我、碰撞通道及边缘距离查询。 |
| MobaHeroCharacter 399 → 416 | 保留 Avatar 绑定、权威位移和伤害反馈。阶段动作交给 `FMobaStagePlayback`，用关联预测键区分已播动作和迟到确认。角色暴露恢复阶段、撤退与连击所需的窄接口。 |
| MobaHUDWidget 539 → 523，MobaHealthBarWidget 449 → 302 | `MobaSkillBarView` 用同一服务器时间快照计算技能槽，`MobaOverheadLayout` 处理投影安全区和避让。UMG 负责订阅及控件赋值。头顶与底栏使用同一预期治疗计算。 |
| MobaGCN_Sigil 609 → 462，MobaVolumeFX 467 → 427 | `MobaSigilLayers` 拆分锚点指引与磁场组件，`FMobaVolumeBatch` 管理实例网格和局部变换。Cue 继续负责激活、隐藏、回收和销毁。斩击走曲面，激光走连续带。 |
| MobaAnimTools 371 → 164 | 保留原编辑器蓝图库入口。视口、输入和截图拆至 MobaViewportTools，PIE 夹具和测量拆至 MobaProbeTools，动作资产制作留在原处。 |

### 共享规则与有意保留项

- `IMobaCombatUnitInterface::CanAcquire` 在权威端先验证可见性，再验证可攻击、队伍和生命。AI 评估与实际执行分别重验。保留不要求锁定视野的区域技，否则草丛内真实范围命中会被过滤。英雄追击只向导航提交已确认的位置。
- `MobaTags::SkillInputs` 定义 UI、ASC 与移动取消共用的槽位顺序。`DefaultBlockers` 合并移动与施法共有的八项限制。禁锢仅阻止移动，连击锁限制新技能，特定引导限制移动与回城。单个 GA 仍可覆盖。回城飞行通过英雄能力查询，公共代码无需转换具体英雄。
- 仪表类型与被动文案进入三份 `DA_Hero_*`。UI 中保留的 11 处专有名来自具体状态标签，负责印记、颜色、发光和剩余时间，无具体英雄头文件与类型判断。特效层仍需要知道武器和特定技能的视觉规则。
- 删除空壳 MobaHeroDefinition.cpp 和无配置的旧普攻、Q 输入分支。旧 `MobaActionFX` 分段 Blade / Beam 路径无残留。旧普攻、Q 的原生类仍被 GA_BasicAttack 和 GA_SkillQ 蓝图继承，不能按当前英雄未授予就删除。早期制作脚本仍引用的原生标签同样保留。
- 公共恢复效果移入 AbilitySystem，地图泉水与血包仍在 Economy。报价中的物品指针只在同步调用栈使用，定义由目录持有。交易时在服务器重算差价、配方与槽位，失败不会消费材料。

## 3 · 生命周期、GC 和委托

玩家 ASC 和 AttributeSet 由 PlayerState 持有。服务端从 `PossessedBy`、客户端从 `OnRep_PlayerState` 进入同一绑定函数，先解绑被替换的 ASC，再设 OwnerActor 为 PS、AvatarActor 为当前 Pawn。尚未收到有效 PS 时保留旧 Avatar 在交接帧所需的属性。授予和初始属性只在服务端执行。结束时取消本 Avatar 的恢复，清除位移、阶段计时、武器 Cue 和旧回调。小兵、仆从、野怪、塔和水晶在自身持有 ASC 与属性集。

审计覆盖 670 处 UPROPERTY 声明。扫描记录 242 处 `TObjectPtr<`、85 处 `TWeakObjectPtr<`、32 处 `TSoftObjectPtr<`，这些次数包含局部类型和参数。反射对象成员未发现裸 UObject 指针。需随所有者保活的组件、材质和嵌套 USTRUCT 用反射强引用，跨 Pawn、跨目标或跨帧的观察关系用弱引用。战斗声音资产由 `TSoftObjectPtr<USoundBase>` 指向，运行时按需加载，独立包再验证音频目录与播放资源。

68 处订阅包含 AddUObject 47 处、AddUniqueDynamic 12 处、AddDynamic 5 处、AddWeakLambda 2 处和工具模块 AddRaw 2 处。每处均找到了对应的移除路径。代码按事件和调用点配对，循环中的一处注册可能覆盖多个属性或按钮。输入动作与 Ticker 另行检查。

| 发布者和场景 | 生命周期配对 |
|---|---|
| 兵线与营地 AI | OnPossess 订阅 GameMode 的 OnUnitDamaged，OnUnPossess 停树、停移动并移除。塔和机械师的伤害订阅在 EndPlay 或标记结束路径释放。 |
| ASC 与 GA | CharacterBase 对应解除四个具体 Tag 事件。英雄和小兵释放属性监听，恢复能力结束时还原目标、解除生命和上限监听。目标数据回调以 SpecHandle 和 PredictionKey 定位。蒙太奇 Completed、Interrupted、Cancelled 在 EndAbility 移除。重新等待命中通知前先撤销上一次 EventReceived。 |
| HUD 与商城 | 记录原 World、Controller、PS、GS 和目标 Pawn。重复构造、换身、离开视口或重赛时撤销旧订阅与刷新、结算计时器。HUD 属性绑定逐对保存属性与句柄，玩家列表重建前先释放分数回调。八个按钮逐个核过，商城格自行解绑。 |
| 头顶血条 | 绑定 ASC 前清理旧订阅。在 UnbindFromAbilitySystem 和 NativeDestruct 路径释放 OnPatienceChanged、OnPendingHealChanged、时间线、物品、标签和六个属性监听，清掉状态计时与预览。 |
| 表现与可见性 | 锚点指引按 TransformUpdated 原组件及句柄解绑。Sigil 在 StopLayers 清除视野监听，覆盖 Cue 回收和结束。时间线撤销 GAS 事件。雾图 Canvas 与相机、视觉观察关系不延长 Pawn 生命周期。 |
| 输入、诊断和编辑器 | Enhanced Input 仅移除本次 Setup 添加的句柄。开发包探针退出模块时移除 Ticker，工具模块 Shutdown 解除两个自动化测试事件。伤害与动作采样改由 PIE WorldSubsystem 持有，逐世界释放 World Tick、Montage 和能力提交事件。 |

## 4 · 权威与复制字段

项目自有网络字段共 52 个，分布在 18 个类型中。每个字段恰有一处注册。其中 39 个声明 RepNotify，6 个仅拥有者同步，1 个仅初次同步。其余 45 个按正常相关性复制。上述范围不包含引擎 ASC、CharacterMovement、Actor 本身的内部字段。

| 归属 | 字段数 | 条件及服务端动作 |
|---|---:|---|
| AttributeSet | 15 | 可见属性逐一以 REPNOTIFY_Always 注册，用 GAMEPLAYATTRIBUTE_REPNOTIFY 对齐预测。PreAttributeChange 限幅，PostGameplayEffectExecute 读取并清零非复制的 IncomingDamage，扣盾、扣血、处理死亡和归属。只由服务器改变战斗结果。 |
| PlayerState / Inventory | 7 + 2 | 队伍、选人锁定、战绩、复活时刻、钱包与装备。服务端更新后通知相关监听，补刀数直接读。当前对局的等级、装备和钱包都可为其他玩家所见。 |
| GameState | 3 | 选人截止和开战时刻使用服务器时钟，结算结构触发本地与远端通知。HeroCatalog 是蓝图类默认数据，网络同步的是选择及对局状态。 |
| Hero / AbilityCharges | 4 + 2 | ComboIndex、RecoveryClip、State、Period 限拥有者。MotionStage 和 PendingHealAmount 允许相关观察者接收。虚血改变时调度当前 Pawn 与存放真实生命的 PS，客户端按当前生命上限裁剪。两条通道允许先后到达。 |
| 法师 / 锚点 / 机械师飞行器 | 1 + 2 + 2 | 锚点引用和记录时间限拥有者，队伍随 Actor 同步。飞行终点 InitialOnly，扫描结果在脉冲刷新。阶段动作里 FPredictionKey 按 GAS 的连接归属序列化。 |
| 兵线 / 召唤 / 野怪 / 营地 | 2 + 1 + 3 + 1 | 攻击序号、队伍、召唤来源、耐心及显示与回营开关、下次出生时刻。三个耐心相关字段共用 OnRep_Patience，专服单独执行回营与脱战。 |
| 建筑 / 防御目标 / 血包 / 投射物 | 2 + 1 + 1 + 1 | 队伍、摧毁和重建、当前目标、可用性及命中标志。服务端立即处理碰撞、锁敌、可用性，客户端接收表现通知。 |
| 状态时间线 | 2 | Clocks 与 Lifetime 同步截止时刻和跨度。服务端合并同帧效果变化，客户端按统一时钟显示。 |

**33 处 ForceNetUpdate** 分布在权威事件、离散状态切换、命中和开发命令中。位移在起止时调度，视野在可见性增加时调度。效果重建只在集合、跨度或结束时刻变化超过精度阈值时调度，结束时刻容差 2 毫秒。飞行器 Tick 中的一处位于飞行结束分支，随后关闭 Tick。扫描以 0.25 秒定时脉冲更新。上述数字是源代码位置数，实际连接吞吐另见[带宽报告](../../Saved/Phase20_Verification/MetricsReport.json)。

**12 个项目 RPC** 共有 20 个 C++ 直接调用点。8 个可靠 Server RPC 在拥有者 PC，覆盖选人、锁定、单人开局、重赛、买卖、演示命令与技能通道。第 9 个在被控制的机械师英雄上，服务端重验二次分裂。3 个不可靠 Client RPC 只作公告、反馈和奖励表现。开发命令在 Shipping 排除实现，非 PIE 联机默认拒绝。无项目自定义 NetMulticast 持续效果。

PC 的技能通道使用动作枚举。服务端检查 Pawn、Controller、ASC Avatar、角色存活、点位有限性与结算状态，再处理允许的打断、回城、移动或松键。输入轮询每帧最多一次，打断普攻只在有效状态转换时发送一次。独立检查 Tick 直接调用，并运行原有 AuditPhase 的 Tick 调用链检查。持续效果由 GAS 和 GameplayCue 驱动。瞬时 Cue 走引擎自身的网络通道，仍会受包丢失和单次更新配额影响。

## 5 · 回归暴露的问题

### 重复预测动作

在一次猴子完整连招中，三次跃击结算正确，主控却创建了四个 Leap 实例。只判断当前是否正在播相同蒙太奇，无法排除迟到的阶段确认。现在同步片段、GAS 预测键和递增序号，拥有端只记最近四个弱引用和实例 ID。确认能对应到已经结束的旧实例，取消和阶段清空也只能停止相应实例。换 Avatar 时清空本地记录。模拟代理可借序号分辨连续两次相同片段。

复测时单独在确认前停掉主控动画，服务器仍结算 135 点。原生 OnMontageStarted 只观测到一次开始，确认时当前实例已不存在。每套完整连招同时比对逐帧实例 ID 和原生开始次数，避免短动作从两次采样间隙漏过。

### 阻塞标志与仆从抢野

原兵线测试偶发发现一台仆从在观察窗口内只前进约 12 厘米。保持一秒激活 GE、0.15 秒行为树服务、碰撞和 20 厘米要求不动，补记激活标签、黑板、目标与速度。六局对照有三局未通过。12 台中有 8 台在首次记录到激活标签已消失时，黑板仍为阻塞。下一条解除阻塞的采样比上一条晚 165 到 191 毫秒，含采样间隔。

绑定仆从自身激活标签的 NewOrRemoved 边沿，立即重评原行为树黑板，不强制移动、不改变攻速或碰撞。独立六局的十二台在首次无标签时均已解除黑板阻塞。另设贴近兵线的空闲营地验证，发现路过仆从确实可被未交战的野怪吸引。首次旧日志没有逐帧目标，无法倒推出那一次停顿必然由抢野造成。

仆从现在允许大招标记优先转火，也能支援正在和己方单位交战的营地。无标记的支援用例隔离敌兵，避免把优先攻击近处敌兵判为支援失败。有标记的用例保留真实兵线。额外六局仍照常验证兵线先拆塔再攻击水晶。检查脚本分别核对清场起点与循环首帧，要求存活单位造成真实伤害，排除仆从到期自爆。

### 弱网漏接

额外随机丢包复测中，Q 后有效 F 已入队却少了 135 点。三端生命一致，伤害记录与蒙太奇计数同时缺一。单独对上行施加延迟阶跃重现了确认等待早于强化标签的情况。保留 220 毫秒提前输入门槛，只有已接受且与原预测动作匹配的请求可等待应答。单槽、主动停止和硬超时仍有效。详见[标准设置与额外对照](Weak_Network.md)。

## 6 · 如何核验

在项目根目录依次运行下列命令。独立构建用于排查跨编译单元依赖，之后再恢复项目平时的构建模式。

```powershell
$engine = 'G:\Program Files\Epic Games\UE_5.9\Engine'
& "$engine\Build\BatchFiles\Build.bat" MobaDemoEditor Win64 Development "-Project=$PWD\MobaDemo.uproject" -WaitMutex -NoHotReloadFromIDE -DisableUnity -NoPCH -MaxParallelActions=6
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Build
python Scripts/AuditPhase.py 9
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Bindings Scripts/Check20Architecture.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 ReadbackHeroUI Scripts/Bind20HeroUI.py
python Scripts/Audit20Architecture.py --controls --bindings
```

`ReadbackHeroUI` 只读。只有专门的 `BindHeroUI` 制作入口会通过编辑器写入三份英雄数据。静态审计采用工程代码风格下的文本扫描，在内存中制造 30 种反例并检查是否被拒绝，涵盖反向依赖、具体技能槽泄漏、错句柄、漏解绑、错误网络条件和 Tick 内可靠调用。对蓝图运行时调用、委托实际执行顺序和网络丢包，仍需新进程回读、世界生命周期与独立包复测。

## 7 · 解耦后的独立复核

关闭 PCH 和 Unity 后构建 137/137，通过后再以工程默认设置构建 105/105。两轮均为 0 Error、0 弃用警告。核心架构规则脚本返回 0 违规。新进程识别 231 份蓝图，工程原生父类 62 种，共对应 124 份蓝图。三套英雄授予、六个技能输入和 17 组状态限制与重构前读回相同。新仪表类型和被动描述另由三份数据资产读回。对照前后按键和数组的实际顺序，集合类的阻断标签排序后再比较。新增的界面数据未改变技能授予。

下表只记录 20D 定位和复核使用的样本。[本机存档](../../Saved/ReleaseWork/Phase20History/Final20D/)保留了相应证据。最终数量和独立包结果应使用后续重新编译后的[封版复测](../../Saved/Phase20_Verification/index.html)，不把排错重跑叠加到总数。

| 验证 | 结果与观察 |
|---|---|
| [仆从激活与兵线衔接](../../Scripts/Test20LaneHandoff.py) | 八局 109 项。两局验目标优先级，六局从清线追到塔、水晶的真实扣血。12 台仆从在激活结束后的首个样本中均已解除黑板阻塞。采样间隔约 0.1 秒，最慢 191 ms 后观测到前进。第十次采样的最小推进距离 34 cm。 |
| [提前输入和迟到应答](../../Scripts/Test20DelayedAck.py) | 三局 47 项。485 ms 上行下，0.9538 秒观测到强化标签、出队和唯一一次跃击。主动停止 25.3 ms 后观测到缓冲清空。上行 1,200 ms 时，1.0993 秒清空，1.6864 秒才收到强化状态，没有补发。 |
| [标准弱网](../../Scripts/Test20WeakNet.py) | 九局 224 项。四连接共报丢失 319 / 16,349 包，RTT 中位数 238.61 ms。六套连招 36 次命中，最大间隔 0.6198 秒。两端清空恢复预览耗时 102.2 ms。 |
| [连续连招压力](../../Scripts/Test20ChainStress.py) | 六局 306 项，丢包 539 / 26,261。30 套 180 次命中，最大间隔 0.8909 秒。150 次入队与确认逐一匹配，4 次超过此前 550 ms 上限，包括两次强化普攻和两次 E，实测最长等待 608.4 ms。这个时间从预测接触点起算。 |
| [锚点生命周期](../../Scripts/Test20CueLife.py) | 一局 36 项。两次回溯、一次死亡。三次均在 220 cm 内隐藏，离开范围时恢复同一根箭头，根组件方向与 141 cm 偏移误差均低于 0.2 cm。对手在视野内可见场景锚点，但没有私有引用、方向箭头或地图标记。退出后双方与专服均无残留指引。 |
| 原有对局 | 解耦后分别复跑兵线、野怪与碰撞 47 项，连招、防御与水晶 47 项，合成、恢复与机器人 105 项，键盘实按 60 项。无失败或瞬时通知配额告警。 |
| [极高延迟后的地面移动](../../Scripts/Test20MovementRecovery.py) | 一局 20 项。单独将上行设为 2,400 ms，确认 96 条移动历史触顶三次。恢复 90 ms 后约 2.80 秒达到新应答的判据，随后服务器位移 322.92 cm，历史降至 10 条。三方停稳后连续观察 540 ms，最大位置偏差 0.002 cm。未见过期攻击补发。 |

这里的 47 项指初次修复后的攻击专项。其后增加了测量移动恢复的步骤，保留原来的攻击判断。为区分网络参数恢复与积压包发完，记录恢复前后的原始 RTT、客户端移动记录、收包量和停稳前后逐帧位置。另将 2,400 ms 过载场景单列，未提高 UE 的缓存上限。测试使用本机回环 PIE，记录的最佳收敛精度不能外推到其他连接。具体时序见[延迟对照与移动恢复](Weak_Network.md)。 扩充后的三局共 59 项，实际恢复后履行一次地面移动指令。停止和过期两局均没有补发普攻。最高 1,200 ms 的那局也触及过 96 条移动历史，停稳后剩 13 条。

20D 选取每组最终结果核对，共 1,013 项，包括 59 项延迟验证，未再累加最初的 47 项。各组原始日志都已正常关闭，没有出现失败、Ensure、项目运行错误或瞬时反馈超限。30 项源码变异和 46 项证据变异均被拒绝，另行计数。

复测命令如下。最后一行读取已完成的正式弱网、延迟、兵线、压力、性能和绑定证据，在内存里逐项改坏副本，验证漏报、重放、伪造延迟配置、雾中通道残留和回收异常均被拒绝。它与源码变异测试分开统计。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Lane Scripts/Test20LaneHandoff.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Guide Scripts/Test20CueLife.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Weak Scripts/Test20WeakNet.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Delayed Scripts/Test20DelayedAck.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Saturation Scripts/Test20MovementRecovery.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Stress Scripts/Test20ChainStress.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Metrics Scripts/Test20Metrics.py
python Scripts/Test20Proofs.py
```

## 8 · 20E 法师动作衔接复核

终极回归的领域至回溯切换暴露了主控端播放路径的差异。服务端执行 `BeginSequence`，W 和 E 的主控原先进入普通蒙太奇任务。预测实例没有记录在阶段播放器中，服务端确认到达又会启动一次。两次施放 W、两次施放 E，首轮主控实际各播四次，专服各两次。

- 这两个技能现在覆盖 `UsesStagedMotion()`，与各自的服务端阶段路径对应。只预测首段动画。W 的碰撞位移、E 的二段回溯、消耗与命中仍由原有服务端流程决定。正常完成时不重启已经淡出的动作，取消时只停止同一实例。
- 逐文件表已包含 W 和 E 两个头文件各增的一行，封版计数为 22,325 行运行代码加 2,564 行工具代码，共 24,889 行。未增加依赖、委托、RPC 或复制字段。审计脚本检查所有覆写 `BeginSequence` 的运行能力是否明确声明客户端阶段策略。各移除一处声明作为反例，源码反例增至 32 个。
- [联机记录](Weak_Network.md)与本机日志保留修复前后的实测。另发现技能回溯首帧承接了领域的高举手势。通过编辑器仅调整法师 `AS19_Rewind` 中派生的本地动作，保留原蒙太奇、混合时长、握持骨骼及命中时间。用组件空间的手腕轨迹核对混合首帧和第二次抬手的真实峰值。
