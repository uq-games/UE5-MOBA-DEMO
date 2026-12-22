# MobaDemo 1v1 总验收及现场演示指南

2026 年 12 月 13 日，UE 5.9，Windows 64 位。地图 `/Game/Assets/Maps/L_Mojia1v1`。所有对局均在同一进程的 Dedicated Server 与两个独立客户端世界中执行。每个场景分别记录断言，跨场景重复的选人检查也计入数量。

**总验收通过 296 项，覆盖 13 组场景。** 双局 50，机械师 55，法师 19，猴子与法师对线 13，猴子 24，兵线与双方胜负 48，视野 42，经济 42，选人超时 3。双局中的 50 项已经计入 296 项。阶段之间有重复回归，不相加作为独立用例数。

[逐项结果](../../Saved/Phase6_Verification/FinalChecks.txt) · [构建日志](../../Saved/Phase6_Verification/EditorBuild.log) · [静态审计](../../Saved/Phase6_Verification/Audit.txt) · [全量 PIE](../../Saved/Phase6_Verification/PIE.log) · [回归截图目录](../../Saved/Phase6_Verification/)

## 直接开局

1. 保留 [原地图交接](../Cloudbridge1v1_Map_Handoff.md) 约定的默认地图 `L_Basic`。使用工程根目录下的 `./Scripts/OpenMobaArena.ps1` 直接打开 1v1 地图，或在已打开的编辑器中手动选择该关卡。脚本默认使用本机 G 盘的 UE 5.9，可传入 `-EngineRoot` 覆盖。
2. 在 Play 选项中设置 Play As Client、Number of Players 为 2、Run Under One Process 开启。两个客户端各点一张英雄卡，再点锁定。双方锁定即开局，超时 30 秒走默认选择。
3. 右键点地面寻路，点敌人追击并自动普攻。按住 Q、W 或 E 预览，松开施放，E 为大招。机械师 Q 在飞行期间可以再次按下分裂。B 打开商店，点商品购买，开店时点装备栏出售。
4. 左键点击或拖动小地图进入自由视角，Space 回到存活的英雄。Y 切换跟随，方向键平移，滚轮缩放。青色表示己方，红色表示敌方，金色空心菱形是固定营地位置，白框为相机中心附近的示意区域。
5. 先摧毁外塔，再拆水晶。任一玩家在结算界面点击“再来一局”即可触发服务器重开，双方回到选人界面。

## 演示命令

在有控制权的客户端控制台输入。仅在非 Shipping 版本挂载 CheatManager。专服校验调用者、对局阶段、英雄和参数。PIE、Standalone 以外的开发服务器需显式传入 `-MobaDemoCheats`。Shipping 下不挂载、不转发、不执行，保留反射声明以兼容 UHT。

| 输入 | 服务端行为 |
| --- | --- |
| `MobaAddGold 3100` | 只向调用者发放金币，单次最高 100 万 |
| `MobaSetLevel 15` | 按成长配置逐级补经验和属性，限制在 1 至 15 级，低于当前等级时不降级 |
| `MobaResetCooldowns` | 根据已授予技能的冷却标签清理 GE，回满蓝并补满充能 |
| `MobaSpawnWave` | 两侧刷兵器立即出兵，正在出兵的队列不会被覆盖 |
| `MobaToggleGod` | 切换 State.Debug.God，在清空 IncomingDamage 之后、结算护盾之前拦截伤害 |

## Phase 6 接口与兼容性

- `WBP_BattleHUD` 内挂载 `WBP_Minimap`。客户端每 0.1 秒从本世界的 VisionSubsystem 注册表读取存活单位，生成 FMobaMinimapMarker 数组并触发 OnMinimapMarkersUpdated。UMG 负责布局，原生绘制只生成标记和线条。敌方移动单位依赖 Phase 4 相关性，始终同步的敌方建筑另做视野半径检查。采用和迷雾一致的 X ±8500、Y ±2600 厘米边界，覆盖位于 X ±7750 的实际出生点。镜像坐标的正反变换共用相同参数。
- `Server_RequestRematch` 在已结算的对局中接受一次请求，默认延迟 1.5 秒。引擎另有切图和载入等待时间。绝对切图试验发现 PIE 丢失监听参数，改为相对 ServerTravel 并保留 Listen、端口和强制重新选人的选项。旧世界销毁后服务器和客户端重建 PlayerState、ASC、HUD、计时器及单位。属于自动重连式重载，有短暂加载间隔。
- 战况通知走所属控制器的单次 Client RPC，HUD 触发 OnMatchAnnouncement，横幅保留 2.8 秒。一血、击杀、拆塔、魔眼使用独立原生标签。通知不决定分数和奖励。技能 ActivationSound、ImpactSound，受击 GCN 的 HitSound，建筑 DestructionSound 及 PlayerState 的 PurchaseSound 均为可选的 USoundBase 插槽，留空时跳过。
- 编辑器资产注册表显示 BP_MobaGamemode 的旧备用 Pawn 经 BP_MobaHeroCharacter → ABP_MobaGreystone 引入 GreystonePlayerCharacter，触发缺失 VR 函数。只替换本工程的备用 Pawn 为 BP_Hero_LiuEr，实际选人仍读取 HeroCatalog。没有改写旧角色或素材包。最终 PIE 启动未出现该蓝图错误。

## 双局实测

[小地图](../../Saved/Phase6_Verification/MobaMap.png) · [击杀横幅](../../Saved/Phase6_Verification/MobaNews.png) · [首局结算](../../Saved/Phase6_Verification/MobaRound1.png) · [再次选人](../../Saved/Phase6_Verification/MobaRepick.png) · [第二局对线](../../Saved/Phase6_Verification/MobaRound2.png)

场景 `rematch` 在一次 PIE 中完成 50 项检查。第一局蓝方机械师、红方猴子，第二局双方改选为蓝方猴子、红方法师。运行日志中的时间为 UTC。

| 检查 | 观测结果 |
| --- | --- |
| 初始镜头与地图 | 两方出生点的本方 UV 均约为 (0.0742, 0.9258)。向两侧小地图控件模拟左键按下与抬起，镜头都移到 (1330, -420, 95)，各轴偏差小于 0.01 cm。注入回中动作后双端回锁 |
| 经济与野区 | 血包回复 200 生命。买满 6 件再出售 1 件。补刀、两营地刷新、击杀增益和魔眼横幅通过 |
| 演示命令 | 从玩家控制台调用全部 5 条，服务器与所属客户端均升至 15 级，额外出兵让服务器观测数由 6 变为 12。恢复法力、W 层数、清冷却及无敌开关均生效 |
| 视野与战斗 | 两个英雄图标在进草后降至 1，远端英雄实例同步消失，猴子 Q 出手后恢复。双方 Q/W/E、分身和飞行器生效。机械师仆从与大招集火后外塔由 2500 降至约 1887。推塔解除保护，水晶位置的迷雾采样从 0 变成 1 |
| 重开 | 第一局蓝方胜。结算面板触发再来一局时仍有装备和大招冷却。05:41:15 记录 ProcessServerTravel，05:41:19 重新监听 17777，05:41:20 两端 Join succeeded，未退出 PIE |
| 第二局 | 回到选人时双方均为 500 金、1 级、经验清零、空背包，击杀死亡和复活计时归零。双侧满血建筑、水晶保护、血包均恢复。未见旧兵、野怪、投射物、召唤物及被动收入。锁定后每人四项能力、满蓝、无旧冷却，首波共 6 兵，两个营地按新局计时出现。法师 Q 命中，红方摧毁蓝方水晶后两侧结算正确 |

两次重载试验保存在 `AbsoluteTravel.log` 和 `TravelReview.log`。前者记录定位问题的失败现场，后者为修复后的首轮双局。替换备用角色后首次全量运行的结果见 `PIE.log` 和 `FullRunChecks.txt`，上表所列时间与读数均来自该次全量运行。

## 材质修复与补测

全量运行出现 M_BushVeil 缺少 Clothing 和 MorphTargets 用途的告警。只修改本项目的草丛材质，通过 UE 5.9 MaterialEditingLibrary.SetBaseMaterialUsage 保存。先启用布料用途重测双局 50 项，再启用形变用途重测对线 13 项和视野 42 项。[补测日志](../../Saved/Phase6_Verification/VeilReview.log) 没有再出现 missing usage flag、Ensure 或 Fatal。FinalChecks.txt 合并各场景最后一次完整记录，仍为 296 项。26 张截图保存在同一目录。

## 证据范围

- 测试使用真实 PIE 世界、GAS、UMG 按钮委托、模拟指针事件、Enhanced Input 与拥有者 RPC。部分场景使用服务端传送、注入伤害 GE、清冷却或临时移动草丛以核验特定边界。双局中用 GE 构造补刀、击杀、外塔与水晶的最后一击。另有兵线、索敌、真实普攻与攻城伤害检查。未做真人双人全程对局、物理鼠标拖动、多进程弱网、断网恢复、性能或 Cook/打包验收。
- 法师与猴子对线首轮在击飞起始帧采样 Z=102.43，未达到 105 的断言。改为连续 0.58 秒采样，同时检查眩晕、已提交冷却、施法解除、无不可选中和全程无飞矛，重测峰值 189.65。原始失败保留，归档使用该场景完整重测的 13 项。
- 双端 PIE 的启动日志和 Phase 3A 一样有 13 条 `LogAutomationTest: Error: Condition failed`，发生在第一组对局开始前。旧素材仍有重保存和已移除 Rig 类的告警。重载等待期间有两条客户端移动缓存到达 96 条的告警，双方均重新加入。另见一次寻找导航网格时的 CrowdFollowing 告警。集火时出现过 GAS 单次网络更新中瞬时 GameplayCue 次数超限提示，可能少显示受击反馈，伤害、归属和摧毁断言通过。未修改引擎全局发送上限。编辑器以 `-nosound` 启动，仅验证空音效插槽的安全路径。
- 关卡、项目蓝图及数据资产以本地 Git 提交留档。Saved 下的报告原始附件和第三方内容包留在本机，克隆源码无法自动取得这些素材。法师的可选重建外塔开关保持关闭。

## 前五阶段结果

基线为 `2586464`。各阶段已分别通过 MobaDemoEditor Win64 Development 编译、源码审计和双客户端 PIE，提交后的短哈希另以文档提交写入[进度台账](../Progress_Ledger.md)。每阶段构建日志均列出 Result: Succeeded，未发现 UE 弃用警告。静态扫描按源码函数调用关系检查 Tick 到 Reliable RPC 的路径，不能穷举所有运行时反射、委托和蓝图路径。

| 阶段 | 本地功能提交 | PIE 通过数 | 场景与说明 |
| --- | --- | ---: | --- |
| [3B](../Phase3/Phase3B_Verification.md) | `28e201c` | 75 | 兵线与双方胜负 38，经济、装备、恢复和野怪 37 |
| [4](../Phase4/VisionVerification.md) | `cdbbab0` | 75 | 兵线与双方胜负 38，视野、草丛与迷雾 37 |
| [5A](../Phase5/Phase5A_Verification.md) | `cef9643` | 159 | 选人、猴子、定时开局、兵线、视野及经济 |
| [5B](../Phase5/Phase5B_Verification.md) | `ff07fc2` | 146 | 法师、双英雄对线、猴子、兵线与视野 |
| [5C](../Phase5/Phase5C_Verification.md) | `64bb4a9` | 243 | 飞行器、仆从、集火和攻城 55，其他回归 188 |

## 本地提交索引

| 阶段 | 功能提交 | 台账提交 |
| --- | --- | --- |
| 开工基线 | `2586464` | — |
| 3B | `28e201c` | `a330808` |
| 4 | `cdbbab0` | `562c1f2` |
| 5A | `cef9643` | `67786d8` |
| 5B | `ff07fc2` | `fce3e7e` |
| 5C | `64bb4a9` | `3091679` |
| 6 | `c6b1e19` | `53e56da` |

## 现场复验

使用已提交的编辑器资产即可开局。只有需要重建本阶段资产时才运行 `./Scripts/RunPhase.ps1 6 AssetAssembly Scripts/Assemble6.py`。自动验收前关闭 MobaDemo 编辑器，依次运行以下命令。PIE 驱动在场景失败后会等待脚本修正再重试。归档脚本要求每个场景最后一次完整运行全部通过，并校验对应截图与日志。

```powershell
./Scripts/RunPhase.ps1 6 Build
python Scripts/AuditPhase.py 6
./Scripts/RunPhase.ps1 6 PIE Scripts/PIE6.py
./Scripts/RunPhase.ps1 6 VeilReview Scripts/VeilReview.py
python Scripts/ArchivePhase.py 6 --veil-review drone=16 swarm=16 magnet=13 siege=10 hainuo=19 duel=13 liuer=24 lane=41 mirror=7 vision=42 HainuoRanged.png HainuoMelee.png HainuoRecall.png HainuoReturn.png HainuoDuel.png HainuoBush.png MobaEnd.png MobaSlam.png MobaReveal.png MobaSelection.png economy=42 MiladySplit.png MiladyDrone.png MiladySquad.png MiladyMagnet.png MiladySiege.png MobaShop.png MobaBuff.png timeout=3 rematch=50 MobaMap.png MobaNews.png MobaRound1.png MobaRepick.png MobaRound2.png MobaSpawn.png MobaBush.png MobaClone.png MobaGuard.png
```
