# Phase 20 弱网联机体检、独立无头专服与客户端打包、性能量化及 1.0 正式封版规范

> **文档定位**：本规范为 `MobaDemo`（《墨家机关道》1v1 UE 5.9 C++ + GAS + Dedicated Server MOBA Demo）的**最终 1.0 封版交付阶段**。**本阶段严禁新增任何花哨新玩法或新英雄**，专注于把已打磨完成的全部系统真正推过**弱网实测、独立进程 Cook & Package、Dedicated Server 性能/带宽量化剖析、全项目架构自查与解耦优化、以及专业技术白皮书 `README.md`** 五道发布级终极门禁！
>
> **增量保留声明**：严禁执行 `git reset --hard` 或 `git clean`；严格守护 Phase 10~19 已验证的全部功能、美术、刀光、音效、Behavior Tree 与碰撞红线。

---

## 0. 全自动执行授权与硬性工程红线

1. **Zero-Confirmation 全自动执行**：按 **20A（弱网联机延迟/丢包体检与手感韧性修补） → 20B（UE 5.9 独立无头专服 + 客户端 Cook & Package 与真机独立进程联机连通验证） → 20C（Dedicated Server 性能与战争迷雾带宽裁剪实测剖析） → 20D（全项目架构自查、模块解耦重构与安全复测） → 20E（根目录专业技术白皮书 `README.md` 撰写、终极全量回归与 1.0 封版提交）** 顺序全自动推进；**严禁 `git push`**。
2. **硬性工程红线**：
   - `python Scripts/AuditPhase.py 9` 必须保持 **`Violations = 0`**；
   - 严禁修改二进制 `.uasset`/`.umap` 磁盘文件；所有配置/蓝图修复通过 UE Python 或标准 `.ini`/C++ 完成；
   - 独立打包产物（如 `Saved/StagedBuilds/`）与临时日志保留在本机 `Saved/` 目录，**严禁将几百 MB 打包二进制文件提交到 Git 仓库**（需确保 `.gitignore` 覆盖干净）。

---

## 1. 支柱一 · 弱网联机环境体检与手感韧性微调（Phase 20A）

在真实联机环境（而非 0ms 本机 PIE）下验证核心战斗与网络同步链路：
1. **自动化弱网测试脚本（`Scripts/Test20WeakNet.py`）**：
   - 在双客户端 Dedicated Server PIE 中注入引擎原生网络模拟参数：**`Net PktLag=90`、`Net PktLagVariance=15`、`Net PktLoss=2`**（往返约 180~210ms、2% 随机丢包，模拟真实国内跨省公网弱网）；
   - 实测并硬断言以下核心高频场景在弱网下**无死锁、无吞键、无永久脱同步**：
     1. 英雄选人锁定与进局同步；
     2. 六耳 `W → F → Q → F → E` 连招与输入缓冲（验证 `0.22s` 缓冲窗口在 90ms 单向延迟下仍能顺畅触发并正确结算伤害，无丢伤、无卡死在 `State.Combat.Casting`）；
     3. D 键「恢复」触发、虚血条显示与受敌方英雄攻击立即打断收敛；
     4. 海诺远程 Q 穿透、W 切态立锚点、E 领域回溯；
     5. 米莱狄 Q 分裂飞行器、W 空投机械仆从、E 磁场引爆；
     6. 商店 4+3 合成购买高级鞋（Reliable RPC 扣差价无重复扣款、无丢包卡交易锁 `bTrading`）。
2. **针对性韧性修补**：
   - 若在弱网测试中暴露任何因 RTT 导致的预测动画双播、目标数据超时过短（如 `AimDataTimeoutSeconds`）、或客户端临时状态未及时清理的问题，做最小侵入、干净的权威修复并复测通过。

---

## 2. 支柱二 · UE 5.9 独立无头专服与客户端打包 + 独立进程联机验真（Phase 20B）

1. **检查与补齐 Build Target & 打包配置**：
   - 核查 `Source/MobaDemo.Target.cs`、`Source/MobaDemoEditor.Target.cs`，按 UE 5.9 标准核查或补齐独立 Dedicated Server 目标 **`Source/MobaDemoServer.Target.cs`**（`Type = TargetType.Server`、`BuildSettingsVersion.Latest`、`EngineIncludeOrderVersion.Latest`，确保 `MobaTools` 仅限 Editor Target，绝不编入 Game/Server 运行包！）；
   - 核查 `Config/DefaultGame.ini` / `DefaultEngine.ini` 的 `MapsToCook`（包含 `/Game/Assets/Maps/L_Mojia1v1`）、`DirectoriesToAlwaysCook`（确保通过软引用 `TSoftObjectPtr` / 动态路径加载的 `/Game/Assets/Audio/`、`/Game/Blueprints/` 等全部纳入 Cook，绝不出现打包后音频或特效缺失！）。
2. **执行真实 Cook & Package（Development 配置）**：
   - 分别编译与打包：
     - **客户端**：`Win64 Development`（`MobaDemo`）→ 输出至 `Saved/Phase20_Builds/Client/`；
     - **独立无头专服**（若当前安装引擎为 Launcher 二进制版不支持源码编译 Server Target，则如实记录引擎限制，改为验证 **独立客户端 Standalone 打包 + `-server` 命令行或 Listen/Client 真机多进程联机连通**，严禁造假！若支持 Server Target 则完整打出 `MobaDemoServer.exe` → `Saved/Phase20_Builds/Server/`）；
   - 记录完整构建与 Cook 日志至 `Saved/Phase20_Verification/PackageClient.log`（及 `PackageServer.log`），确认 **0 Cook 致命 Error、0 缺失核心 Blueprint/Audio/VFX 引用**。
3. **真实独立进程启动与联机连通验证**：
   - 通过 PowerShell 自动化脚本实际拉起打包后的独立进程（如无头专服/服务端监听端口 `7777` + 独立客户端连入 `127.0.0.1:7777` 或启动 SoloBot 对局），运行数秒后检查日志确认：
     - 成功加载 `/Game/Assets/Maps/L_Mojia1v1`、无 Crash、无 `Ensure condition failed`、客户端成功收到 `GameState` 与 `HeroCatalog (3)`、无缺失音频/材质报错；
     - 测试结束后干净关闭所有子进程，日志归档至 `Saved/Phase20_Verification/PackagedSmoke.log`。

---

## 3. 支柱三 · Dedicated Server 性能与战争迷雾带宽量化剖析（Phase 20C）

编写自动化采样脚本（`Scripts/Test20Metrics.py`），在标准 1v1 中路兵线 + 野怪 + 米莱狄 5 仆从 + 三英雄交锋场景下采集**真实、可复现的量化工程指标**并输出至 `Saved/Phase20_Verification/MetricsReport.json`：
1. **战争迷雾 `IsNetRelevantFor` 视野裁剪有效性量化**：
   - 统计敌方英雄/小兵/野怪在**视野外（草丛/远端迷雾） vs 视野内**时，Dedicated Server 对客户端复制的 Actor 相关数量对比（验证视野外零泄露、零冗余同步）；
2. **同屏战斗服务端/客户端帧时基线**：
   - 记录中路两波兵（6~12 兵）+ 5 只米莱狄仆从 + 2 只野怪（三套 Behavior Tree 全开）+ 双英雄放技能混战期间的平均帧时、P95 帧时及 UObject/Actor/AudioComponent 稳态计数（确认长时间战斗无内存/组件泄漏）；
3. **资产与质量门禁总计**：
   - 汇总最终源码规模、GA/BT/SFX/VFX 资产数量、`AuditPhase.py 9` 违规数（`0`）、全量自动化 PIE 检查总项数。

---

## 4. 支柱四 · 全项目架构自查、模块解耦优化与死代码清理（Phase 20D）

在正式 1.0 封版前，对 `Source/MobaDemo/` 与 `Source/MobaTools/` 执行一次系统性的**架构体检与克制解耦重构**（只做高收益、零行为回归的清晰解耦，严禁过度设计破坏稳定功能），并落盘审查报告 **`Docs/Phase20/Architecture_Audit_Report.md`**：

1. **依赖边界与零硬编码复核**：
   - 核查 `Framework/`（`MobaPlayerController`、`MobaGameMode`、`MobaGameState`、`MobaPlayerState`）、`AbilitySystem/`、`UI/`、`Presentation/`、`AI/` 之间的头文件依赖与包含方向，彻底清除不必要的跨层耦合与反向 `#include`；
   - 确认 `MobaPlayerController.cpp` 仍保持零三英雄头文件与类型硬编码，核心交互完全接口化/数据驱动；
   - 核查 `MobaHeroAIController` / `MobaHeroBotNodes` 中是否存在可抽离到 `UMobaHeroDefinition` 或通用战斗评估辅助器的重复英雄判断逻辑，尽量收口为清晰策略或数据驱动参数。
2. **大类职责拆解与高内聚重构**：
   - 审查体量较大的核心类（如 `MobaHUDWidget`、`MobaHealthBarWidget`、`MobaGCN_Sigil`、`MobaActionFX` / `MobaVolumeFX`、`MobaMinionAIController`）：
     - 若存在明显混杂职责（例如 UI 渲染与数据计算耦合、已淘汰的旧版 14 节直棒 `Blade()` / 5 节短棍 `Beam()` 死代码残留、重复的碰撞/视野/团队过滤样板），做清晰、安全的函数/辅助类抽取与死代码清理；
3. **内存、GC、Delegate 与网络同步安全体检**：
   - 逐文件复核所有新增 `UPROPERTY` 均使用 `TObjectPtr<T>`、弱引用使用 `TWeakObjectPtr<T>`、所有动态/多播 Delegate（尤其是 `OnUnitDamaged`、`OnPatienceChanged`、`OnPendingHealChanged`、Attribute 监听）在 `EndPlay` / `OnUnPossess` / `NativeDestruct` / `UnbindFromAbilitySystem` 中 100% 成对解绑；
   - 核查所有 `Replicated` / `ReplicatedUsing` 字段的网络带宽合理性（无高频无谓 `ForceNetUpdate`、无在 `Tick` 路径调用 `Reliable` RPC）；
   - 核查 `MobaTools` 编辑器模块严格隔离在 Editor Target，绝不泄露进 Game/Server 运行时。
4. **解耦后必须重跑完整编译、静态审计与核心验证**：
   - 任何架构重构修改完成后，**必须在 20E 终极门禁中重新跑通编译、审计、弱网、打包烟雾与全量历史回归**，确保解耦重构零回归！

---

## 5. 支柱五 · 根目录专业技术白皮书 `README.md` 与 1.0 正式封版（Phase 20E）

1. **撰写高质量根目录 `README.md`**（面向游戏研发工程师与面试官，专业、精炼、真实可核验，严禁夸大未实测指标）：
   - **项目简介与核心对标**：UE 5.9 C++ + GAS + Dedicated Server 1v1 MOBA Demo（对标《王者荣耀·墨家机关道》）；
   - **系统架构总览（Mermaid 架构图）**：Hero ASC 在 `PlayerState` vs 非玩家 ASC 在自身、`IncomingDamage` Meta Attribute 闭环、Dedicated Server 权威与表现彻底分离、三套 UE5 Behavior Tree（兵线/野怪/敌方英雄）、MOBA 2-通道碰撞矩阵；
   - **三英雄核心玩法与视听特色**：心魔六耳（2A1A3A 互消 + 150Hz 重塑动作 + 立棍/巨棒 + 赤金棍影）、海诺（远近同持神杖形态质变 + 穿透印记 + 3D 穹顶外塔回溯 + 300° 青金旋击刀光）、米莱狄（权杖指挥 + 分裂无人机连续激光 + 5 仆从军团 + 浩劫磁场内爆）；
   - **关键工程难点与解决方案**：`IsNetRelevantFor` 战争迷雾真裁剪、C++ `OnRep_` 手动衔接、MOBA 碰撞防撞兵丢伤、150Hz 单调对拍与曲面刀光材质、70 组 CC0 纯 SFX 音频管线、装备合成差价抵扣、D 键恢复虚血预览、弱网联机韧性及 20D 架构解耦总结；
   - **量化验收与性能实测汇总**：直接引用 `Saved/Phase20_Verification/MetricsReport.json`、`Docs/Phase19/Visual_Reference_And_Scorecard.md` 与全量 PIE 回归实测数据；
   - **一键运行、打包与自动化验收命令指南**（注明 `Scripts/OpenMobaArena.ps1`、`AuditPhase.py 9`、SoloBot 与双端联机步骤）。
2. **终极全量验收与 1.0 里程碑提交**：
   - 跑通最终全套门禁：`RunPhase.ps1 20 Build`（0 Error / 0 弃用警告）、`python Scripts/AuditPhase.py 9`（`Violations = 0`）、`TestEditorStartup.py`、`Test20WeakNet.py`、`Test20Metrics.py` 及 **`Test19` ~ `Test10Core` + `TestKeyboard` 全量历史回归**（且若 20D 改动了运行时 C++，需同步复跑 20B 打包烟雾确认独立包依然零报错）；
   - 运行 `python Scripts/Report20.py` 生成 `Saved/Phase20_Verification/index.html`；
   - 核查 `git status`（确保 `Saved/` 大体积打包产物未被误加进暂存区）；
   - 更新 [Docs/Progress_Ledger.md](../Progress_Ledger.md)，按 `20A` → `20B` → `20C` → `20D` → `20E` 分段提交本地 Git Commit（**严禁 `git push`**），正式交付 **MobaDemo 1.0**！
