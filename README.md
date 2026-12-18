# MobaDemo 1.0 · 墨家机关道 · 编辑器试玩版

**UE 5.9 · C++ · Gameplay Ability System · Dedicated Server · Development Editor**

一个以《王者荣耀》墨家机关道为玩法参考的单路 1v1 联机工程。双方选人后抢线、打野、买装，推掉外塔后进攻水晶。支持两名玩家对战，也可以单人迎战使用相同技能、经济和视野规则的行为树对手。

**本地试玩**　用 UE 5.9 打开 [MobaDemo.uproject](MobaDemo.uproject)，进入 `L_Mojia1v1`。把 PIE 玩家数设为 1，点运行、选择英雄，再点「单人 1v1 人机对战」。右键移动，F 普攻，按住 Q / W / E 预瞄，松开发动。无需打包。

读代码时可以从一次连招入手。六耳的 Q 挥击还没结束时按 F，客户端需要记住指令，服务端仍要独立判断这次普攻能否强化。只看双方最后的血量，很难发现一次漏接，或只有主控看到的重复起跳。[弱网实测](Docs/Phase20/Weak_Network.md)把按键、预测动作、命中和两端生命放进了同一条时间线。

[运行对局](#运行对局) · [战斗与复制](#战斗与复制) · [量化验收](#量化验收) · [复测入口](#复测入口) · [逐文件审查](Docs/Phase20/Architecture_Sources.md)

## 三名英雄的玩法与实拍

下图取自双客户端专服 PIE，同一镜位、同一动作阶段。WebP 预览保留 1920 × 1080 分辨率，点击可放大。原始 PNG、首轮返工和 24 组对照在本机 `Saved/Phase19_Verification/index.html`。

| 改造前 | 第二轮精修 |
|:---:|:---:|
| [![六耳第三次普攻，改造前](Docs/Phase20/Media/Before_12_StaffC.webp)](Docs/Phase20/Media/Before_12_StaffC.webp) | [![六耳第三次普攻，赤金棍影](Docs/Phase20/Media/Round2_12_StaffC.webp)](Docs/Phase20/Media/Round2_12_StaffC.webp) |
| [![海诺近战 Q，改造前](Docs/Phase20/Media/Before_08_Blade.webp)](Docs/Phase20/Media/Before_08_Blade.webp) | [![海诺近战 Q，命刃光锋](Docs/Phase20/Media/Round2_08_Blade.webp)](Docs/Phase20/Media/Round2_08_Blade.webp) |
| [![米莱狄手部，改造前](Docs/Phase20/Media/Before_18_Scepter.webp)](Docs/Phase20/Media/Before_18_Scepter.webp) | [![米莱狄右手持紫金指挥权杖](Docs/Phase20/Media/Round2_18_Scepter.webp)](Docs/Phase20/Media/Round2_18_Scepter.webp) |

| 英雄 | 核心决策 | 画面传达的信息 |
|---|---|---|
| [心魔六耳](Source/MobaDemo/Private/Hero/LiuEr/) | W 立棍起跳，衔接强化普攻、Q、强化普攻、E 巨棒、强化普攻。技能和普攻在命中后可互消后摇。 | 三段平 A 有不同挥击方向。赤金棍影、心能焰芒、强化重击和位移残影区分蓄势与出手。 |
| [海诺](Source/MobaDemo/Private/Hero/Hainuo/) | 远程 Q 穿兵并附印记，W 进入近战并留下锚点，E 领域回溯自身及符合条件的外塔。 | 两种形态同握一柄命运神杖。远程星晶掷矛，近战命刃光锋扫出318° 的青金弧面，穹顶标出回溯范围。 |
| [米莱狄](Source/MobaDemo/Private/Hero/Milady/) | Q 飞行器可再次分裂，W 消耗充能空投仆从，上限五台。E 标记目标，驱动集火、分段伤害和引爆。 | 权杖指挥、连续激光、狂暴红眼与拖尾标识集火。电弧环收束到内爆中心。 |

[六维自评与扣分依据](Docs/Phase19/Visual_Reference_And_Scorecard.md)记录了 **37 → 79.5 → 89.5 / 100** 的变化。终评六项得分率均在 85% 至 92.5% 之间。最弱项是竞技可读性，窄范围内仍可见飘字与磁场交叠。这是作者侧逐图自评，未做外部盲测。

## 战斗与复制

`MobaDemo` 负责运行时。`MobaTools` 仅供编辑器装配资源和采样。下图按运行职责与数据流组织，客户端预测和服务端结算可以在不同帧完成。

```mermaid
flowchart TB
    input["主控 · Enhanced Input<br/>预瞄、寻路、缓冲"]
    subgraph auth["专服权威世界"]
        ai["三棵行为树<br/>英雄、兵线、野怪"]
        guard["指令验权<br/>目标、状态、资源"]
        hero["英雄 PlayerState<br/>ASC + AttributeSet<br/>Avatar 为当前 Pawn"]
        unit["兵、仆从、野怪、建筑<br/>自有 ASC + AttributeSet"]
        hit["命中 · GameplayEffect<br/>目标 IncomingDamage"]
        trace["双通道查询<br/>Pawn 与 MobaCreep<br/>英雄穿兵，兵间互阻"]
        damage["PostGameplayEffectExecute<br/>取值清零、减伤、扣盾扣血"]
        match["GameMode / GameState<br/>死亡、奖励、复活、胜负"]
        ai --> guard
        guard --> hero & unit
        hero & unit --> hit
        trace -.-> hit
        hit --> damage --> match
    end
    view["客户端可见状态<br/>OnRep 与 GAS 委托<br/>HUD、GameplayCue"]
    input -->|"拥有者指令 / 预测键"| guard
    damage -->|"属性与命中"| view
    match -->|"对局复制"| view
    classDef local fill:#103646,stroke:#388a94,color:#f4fffc
    classDef server fill:#203853,stroke:#7096ae,color:#eef7ff
    classDef health fill:#54371c,stroke:#c18335,color:#fff2cb
    class input,view local
    class ai,guard,hero,unit,trace,match server
    class hit,damage health
    style auth fill:#e9f1f6,stroke:#88aaba,color:#18364b
```

### 一次命中如何落到账上

1. **绑定。** [英雄](Source/MobaDemo/Private/Character/MobaHeroCharacter.cpp)在服务端 `PossessedBy` 和客户端 `OnRep_PlayerState` 汇入同一个初始化入口。`InitAbilityActorInfo(PS, this)` 让 [PlayerState](Source/MobaDemo/Private/Framework/MobaPlayerState.cpp) 持有 Mixed 模式 ASC，换 Pawn 时重新绑定 Avatar。人机英雄同样拥有 PlayerState。
2. **输入。** [输入组件](Source/MobaDemo/Private/Framework/MobaAbilityInputComponent.cpp)按 GameplayTag 查找技能，主控预瞄并记录目标。服务端重验距离、阵营、视野和状态，负责提交消耗与命中。远端代理只接收同步结果。可靠指令放在拥有者对象上，移动沿用 CharacterMovement。
3. **结算。** 伤害 GE 写入不复制的 `IncomingDamage`。[AttributeSet](Source/MobaDemo/Private/AbilitySystem/MobaAttributeSet.cpp)在 `PreAttributeChange` 限制数值边界，在 `PostGameplayEffectExecute` 取值并立即清零，再算减伤、护盾、实际掉血与死亡归属。[GameMode](Source/MobaDemo/Private/Framework/MobaGameMode.cpp)衔接奖励、复活和对局结束。
4. **呈现。** C++ 在服务端直接写复制属性不会自动回调 `OnRep_`。装备、待治疗量等需要双端刷新时，服务端显式调用通知，客户端收到复制后走同一委托。属性使用 GAS 的 RepNotify 宏。持续状态通过 GameplayCue 驱动。专服保留执行权威蒙太奇通知的主骨骼，跳过游戏外观、音频和界面。

### 三类 AI，共用两种活体碰撞通道

| 行为树 | 负责的单位 | 关键约束 |
|---|---|---|
| `BT_MobaHeroBot` | 人机英雄 | 服务端评估塔和水晶威胁、恢复与血包、补刀、拉扯、合鞋。英雄实现各自的技能优先级。 |
| `BT_MobaLaneMinion` | 近战兵、远程兵、仆从、分身 | 路点向前推进，建筑边缘选位。仆从激活标签解除即重评目标，路过空闲营地时不主动脱离兵线。 |
| `BT_MobaNeutralCreep` | 河蟹、精英怪 | 以出生点判断领地，耐心耗尽后清控制、返航并恢复，拒绝继续受伤。 |

| 胶囊响应 | 英雄 `Pawn` | 兵、仆从和野怪 `MobaCreep` | 地形与建筑 |
|---|---|---|---|
| 英雄 | 重叠 | 重叠 | 阻挡 |
| 兵、仆从和野怪 | 重叠 | 阻挡 | 阻挡 |

[单位胶囊](Source/MobaDemo/Private/Character/MobaCharacterBase.cpp)决定谁能穿过谁。[查询集合](Source/MobaDemo/Public/Combat/MobaCollision.h)另行决定谁能被打中。位移预判与实际位移只扫地形和建筑，排除触发体。战斗查询覆盖两种活体通道，需要打建筑时加入 WorldDynamic。这样六耳可以穿过兵堆落到英雄身边，海诺的矛仍能逐个命中沿途小兵。

## 容易出错的几条路径

### 延迟下的攻击指令

修复前，六次输入在弱网下一度只打出四次伤害。另一次服务端结算了三次跃击，主控却实际播了四次。两类问题需要分别处理。

- **漏接。** 保留预测命中前 220 ms 的提前输入窗口。只有已入队并关联到前一动作的请求才等待确认，按当前连接延迟限制等待时长，最长 900 ms。停止、换角色、结算或超时会清掉请求。客户端不能因此提前绕过冷却或扣费。
- **重播。** [阶段播放记录](Source/MobaDemo/Private/Character/MobaStagePlayback.cpp)结合预测键、片段、序号和蒙太奇实例识别迟到的确认。即使上一段动画已经自然结束，也能识别它。测试同时计数原生开始事件和伤害，覆盖停止后迟到、超时后迟到及连按。

### 视野、交易和恢复

- **战争迷雾。** `IsNetRelevantFor` 按查看者队伍查询[视野系统](Source/MobaDemo/Private/Vision/MobaVision.cpp)。计量时逐帧检查服务端相关性、连接上的 Actor 通道及客户端 NetGUID 对应副本。隐藏动态角色后，公开 PlayerState、部分 GAS 数据、建筑和网络协议仍有流量。
- **六格背包。** [交易组件](Source/MobaDemo/Private/Economy/MobaInventoryComponent.cpp)为 4 件基础装和 3 双高级鞋提供同一套报价。每件材料只抵扣一次，容量按消耗后的槽位算。服务端重算差价、检查旧 GE 句柄，成装效果成功后移除材料、更新槽位和余额。以满包影忍之足为例，只有疾行靴补 430 金，再有布甲则补 150 金并空出一格。
- **D 恢复。** [恢复技能](Source/MobaDemo/Private/Hero/Common/MobaGA_Recovery.cpp)冷却 45 秒，服务端连续四秒每秒恢复最大生命的 7% 和最大法力的 5%。复制 `PendingHealAmount`，头顶和主控底栏以半透明浅绿段预览目标血量。敌方英雄、归属敌方英雄的召唤物或防御建筑造成实际掉血时，服务端立即取消并清零，两端按复制进度收起预览。

### 动作、特效和声音

- [动作工具](Source/MobaTools/MobaAnimTools.cpp)按 150 Hz 进行单调三次插值和打击峰值对拍，混入区间 36–44 ms。[握姿工具](Source/MobaTools/MobaGripTools.cpp)调整手臂和指骨。对压缩后的动作与实战通知分别计时，握姿按腕骨到握点、指骨到杖轴的距离抽样，不能由此保证每个角度的蒙皮都无穿插。
- [编辑器脚本](Scripts/SlashArt19.py)生成 160°、318° 和 180° 的连续弧面。[挥击组件](Source/MobaDemo/Private/Presentation/MobaStrikeEffects.cpp)按动作选择平面和弧长，`M_MobaSlashArc` 控制三层渐变与动态消融。激光使用连续带，命中按来向生成火星，位移用短寿命姿势残影。
- [音频台账](Docs/Audio_Licenses.md)追溯 7 个 CC0 素材包。177 条 48 kHz、16 位单声道波形组成 70 组纯音效。运行时资源统一以 `TSoftObjectPtr<USoundBase>` 引用。波形检查和真实播放请求分别统计。

### 20D 解耦与生命周期

[架构审查报告](Docs/Phase20/Architecture_Audit_Report.md)逐项说明保留的依赖和变更理由。控制器从 965 行降至 455 行，输入缓冲、光标与选目标分开，Framework、AI 和 AbilitySystem 均无三名英雄的具体标识。HUD 读取技能槽快照，血条布局、锚点指引、体积特效批次、奖励和营地状态各有独立实现。Runtime 的跨目录实现文件包含从 503 次降到 439 次，头文件从 25 次增到 26 次。

两模块共 249 个 C++ 文件、24,889 行，另查 5 个构建文件。核对 68 个委托订阅点、52 个复制字段和 12 个项目 RPC。6 个字段仅同步拥有者，包括米莱狄的充能周期。以关闭 Unity 与 PCH 的独立编译排查隐式依赖，再核对 231 份蓝图和 17 组状态限制。详细记录见[源码检查](Scripts/Audit20Architecture.py)和[编辑器读回](Scripts/Check20Architecture.py)。

## 量化验收

### 编辑器试玩检查

本机 `Saved/Phase20_Verification/MetricsReport.json` 和各组日志的结果见[当前编辑器构建摘要](Docs/Phase20/Release_Baseline.json)。这份摘要只统计海诺动作修复后实际跑过的五组。构建 0 错误、0 弃用，静态审计 0 违规。启动、231 份蓝图回读和 32 个源码反例单列。

| 编辑器场景 | PIE 局数 | 通过项 | 核对内容 |
|---|---:|---:|---|
| 三英雄动作 | 3 | 129 | 真实握持、爆点、位移、峰值和专服表现边界 |
| 双端弱网 | 9 | 226 | 选人、连招、切态、恢复与合成 |
| 玩法与人机 | 6 | 105 | 满包交易、虚血、机器人补给、塔与水晶 |
| 键盘操作 | 1 | 60 | 实际输入映射 |
| 视野与性能 | 3 | 78 | 同一连接的相关性与同屏计时 |
| **合计** | **22** | **598** | **0 失败，68 张实机图** |

Phase 18 的 822 项和 Phase 19 的 1,025 项属于各自版本，未在当前构建重复计入。海诺 W、E 与回溯手势修复后未逐项重跑此前所有历史用例。详见[验收记录](Docs/Progress_Ledger.md)。

### 预测、命中和联机

- **输入。** 双端和专服的四条出站连接在选人前设为 90 ± 15 ms，随机丢包 2%。实测报告丢失 288 / 15,154 包，RTT 中位数 / P95 为 245.8 / 287.2 ms。六耳 6 套共 36 次命中，每套 1,246 点。最大相邻间隔 0.6607 秒。
- **双播。** 海诺 W 和 E 原本主控走普通蒙太奇，服务器走阶段确认。两次施放会播放四次起手。两端统一阶段策略后，穿行、领域、回溯均各自播放两次。回溯在 0.18 秒再次抬杖，混合首帧也参与峰值测量。海诺与米莱狄最大时差分别为 4.518、6.484 ms，最大握点距离 12.3868、11.8079 cm。
- **恢复和交易。** 敌方命中后 123.0 ms 观测到双方待恢复量归零。三双鞋各扣 150 金，非法或超容量请求均被拒绝。

弱网是本机模拟。较早的额外压力测试曾有两次慢帧使脚本误判出队，另两套全命中但间隔超过 0.95 秒。脚本改为观察真实入队后再等待出队。随机丢包无法保证固定最长时延，原始对照和附加测试见[排查记录](Docs/Phase20/Weak_Network.md)。

### 战争迷雾和同屏负载

Windows 11，i7-13650HX，RTX 4050 Laptop。UE 5.9 Development Editor，1920 × 1080 离屏渲染、音频开启、时间倍率 1。以下口径限定在本机同进程 PIE，详见[采样方法](Docs/Phase20/Measurement.md)。

- **视野。** 敌方英雄、三兵和两只野怪在可见窗口 606 帧均有 6 个通道。隐藏窗口 610 帧，相关性、打开通道和副本均降为零。该连接下行从 3,821.07 降至 2,269.95 B/s，减少 40.59%。
- **两局 1v1。** 米莱狄分别对战六耳和海诺。两名英雄、六兵、五仆从、两野怪和三类行为树。每局 12 轮，每轮 9 秒。为持续交战，测试提高生命上限，补充法力并重置技能冷却和充能。下表取 6,307 个符合满编和近期绘制条件的双端配对帧。

| 专服 World Tick | 客户端 World Tick | 单进程 PIE 帧间隔 |
|---:|---:|---:|
| 3.06 / 6.18 | 6.78 / 14.01 | 23.55 / 37.55 |

均为平均值 / P95，单位毫秒。World Tick 取游戏线程分世界耗时，帧间隔包含渲染等待、采样和 GC，不能据此推算独立服吞吐或稳定帧率。两局共 244 次普查，专服游戏侧的外观附属网格、贴花、灯光、粒子、音频与 UI 均为零。样本时间有限。

注册表按资源包统计 16 份技能蓝图、3 棵行为树、3 份黑板、40 份 GameplayCue 通知，以及 91 份 CombatFX / SlashFX 资产，含材质、模板与网格。

## 运行对局

**素材前提**　Git 保留 C++、配置、脚本、项目蓝图、自建地图和部分自制素材。[忽略规则](.gitignore)排除了第三方角色、兵线与地图素材。新检出需按原挂载路径补齐 `Content/Assets/Heroes/`、`Content/Assets/Minions/`、`Content/ParagonGadget/` 及 `Content/Assets/Maps/` 下的 KiteDemo、ParagonProps、SampleMap 等依赖。仅凭源仓库无法还原完整美术。本机已有完整工程时可直接从编辑器启动。

### 使用 UE 5.9 编辑器

安装 UE 5.9、Windows C++ 工具链与 Windows SDK，补齐资源。将 `$ue` 指向本机 UE 的 Engine 目录。新增 Target、头文件或模块配置后可重新生成项目文件，关闭本工程的编辑器再编译。

```powershell
$ue = 'G:\Program Files\Epic Games\UE_5.9\Engine'
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Build -Engine $ue
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/OpenMobaArena.ps1 -EngineRoot $ue
```

- **人机**　在 `L_Mojia1v1` 用一个玩家运行 PIE。选择己方英雄，再点「单人 1v1 人机对战」。命令行还可使用 `-SoloBot` 或地图参数 `?Bot=1`。
- **双端专服**　将 PIE 玩家数设为 2，网络模式选 Play As Client。两窗口分别选择并锁定英雄。自动化使用同进程 PIE，独立进程测法见下节。
- **操作**　右键移动或追击，S 停止，A 连续普攻，F 手动出击。按住 Q / W / E 预瞄，松开发动。D 恢复，T 回城，B 商店，G 快购，按住 Tab 查看战绩。Y 切换镜头锁定，方向键平移，空格回中，滚轮缩放。[按键回归](Scripts/TestKeyboard.py)读取实际输入映射。

## 复测入口

本轮使用 Windows、PowerShell 7、系统 Python 3.11 以上版本及 `numpy`、`scipy`、`Pillow`。UE 内脚本使用引擎 Python。复测前关闭正在运行的本工程实例。`$ue` 沿用上节路径。

```powershell
pwsh -NoProfile -ExecutionPolicy Bypass -File Scripts/Verify20.ps1 -Stage Editor -Engine $ue
```

[复测脚本](Scripts/Verify20.ps1)默认走编辑器路径。先编译，执行 `python Scripts/AuditPhase.py 9`，再读资源注册表和蓝图、检查启动、运行五组 PIE。该路径不会启动打包工具。单独定位问题时可以只运行相关场景。下面两条命令分别用于查看规则和从已有日志重建本地报告。

```powershell
python Scripts/AuditPhase.py 9
python Scripts/Report20.py --editor
```

本机 `Saved/Phase20_Verification/index.html` 展示原图、测量与日志。`WeakNet.html` 可切换六套连招的输入时序，`Metrics.html` 可切换对局与视野窗口。原图与报告摘要分别保存在 `Frames.sha256`、`Evidence20.sha256`。日志和运行产物留在本机。

### 早先完成的独立进程验证

[打包记录与可选命令](Docs/Phase20/Packaging.md)保留软引用、PSO 与联机排查。编辑器试玩无需这些步骤。此前 Win64 Development 游戏包完成 3,479 个包的 Cook，0 错误、4 条警告。IoStore 内核对了 373 个必需资源包。35 秒人机对照、监听主机与客户端、独立无头编辑器专服与两个游戏包客户端均实际运行，七个进程退出码均为 0。Launcher 引擎拒绝编译 Server Target，本机没有独立 Server.exe。

显式选择 `-Stage All` 会执行打包、额外故障注入与全部历史回归。它使用独立的全套通过条件，耗时更长。本轮按编辑器范围交付。

### 工程索引

- [开发进度与历史验收](Docs/Progress_Ledger.md) · [工程规范](AGENTS.md) · [地图搭建](Docs/Mojia1v1_Map_Handoff.md)
- [早期 GAS 练习](Docs/Phase0_Guide.md) · [移动练习](Docs/Phase1_Guide.md) · [移动 Review](Docs/Backlog/AI_Phase1_CodeReview_Issues.md) · [相机与死亡观战](Docs/Backlog/Camera_Decoupling_And_Death_Spectate.md)
- [早期战斗 Review](Docs/Backlog/AI_Phase2A_CodeReview_Issues.md) · [战斗实测与交接](Docs/Phase2/Phase2B_Study_Handoff.md) · [早期 UI 源图](ArtSource/Phase2A/)
