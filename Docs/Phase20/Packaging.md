# Win64 Development 构建与跨进程验收

从项目根目录运行。需要本机完整 Content、UE 5.9、Visual Studio 的 C++ 工具链和带 Pillow 的 Python 3.11+。把示例中的引擎路径换成本机安装目录。所有验收命令都使用当前工作树，结果不进入 Git。

```powershell
$engine = 'G:\Program Files\Epic Games\UE_5.9\Engine'
pwsh -NoProfile -File Scripts/Package20.ps1 -Engine $engine -Kind Both
pwsh -NoProfile -File Scripts/Smoke20.ps1 -Engine $engine -Port 7777
python Scripts/PackagedGate20.py
```

## 三种目标

| 目标 | 构建用途 | 可加载的项目模块 |
| --- | --- | --- |
| MobaDemoEditor | 资产装配、PIE、编辑器命令行专服 | MobaDemo、MobaTools |
| MobaDemo | Win64 Development Game，可作为客户端或监听主机 | MobaDemo |
| MobaDemoServer | 支持 Server 目标的引擎构建下运行的无头专服 | MobaDemo |

`Package20.ps1` 会先调用 UBT 构建 Server 目标。只在收到引擎发行版明确拒绝 Server 目标的诊断时切换路径。其他编译错误会停止脚本。本机 Launcher 版给出 `Server targets are not currently supported from this engine distribution`，详情在 `PackageServer.log`。这个环境没有生成 `MobaDemoServer.exe`。有服务器构建能力的环境会继续执行 Server 的 BuildCookRun。

## 资源怎样进入发布包

- Windows 地图配置指定 `/Game/Assets/Maps/L_Mojia1v1`，目标地图同时列入 MapsToCook。游戏模式、三份英雄定义、AI、GameplayCue、特效、输入、战斗单位和音频等由 DefaultGame.ini 显式收录。角色类、开局技能、装备和控件跟随实际使用者的依赖。
- 首次将整个 Blueprints 目录交给 Cook 时，废弃的 `BP_MobaHeroCharacter` 通过 `ABP_MobaGreystone` 引入素材包的 VR 示例。它在 UE 5.9 找不到 `ResetOrientationAndPosition`。注册表确认现役资源没有引用旧角色。保留示例，缩小收录范围。整目录收录 Items 也会带上 5 件下架装备，改由 `BP_MobaGameState → DA_Economy` 关联 7 件现役装备。
- 六条精确的 PackageRedirects 处理迁移前的悟空、近远程兵动画预览网格和三件材质预览网格。保留资产包原件。注册表检查会验证这些目标存在。
- `Check20CookRoots.py` 在新 UE 进程中读取注册表，遍历硬、软依赖，验证 301 个必需包、三套黑板和行为树。随后 `InspectPackage20.ps1` 用 UnrealPak 导出真实 IoStore 目录，交叉核对地图、必需包、行为树、GameplayCue、曲面特效及排除项。测试不解包或改写原始资产。

## 验收口径

`Smoke20.ps1` 为各进程分配独立用户目录，只绑定本机回环地址。脚本先检查端口归属，再连接客户端。监听主机使用六耳，远端客户端使用米莱狄。专服对局使用海诺和六耳。为稳定验证跨进程复制，选角利用现有的 `SkipHeroSelect`、`BlueHero`、`RedHero` 地图选项。手动锁定和丢包场景由 [弱网测试](Weak_Network.md) 单独覆盖。

`-MobaPackageSmoke` 仅在 Development 构建的打包游戏或独立专服中启用。检查器观察网络世界和对象，不发起 RPC、不创建英雄、不补载媒体。验收依据包括以下项目。

1. 主机端口属于新进程，客户端获得服务器欢迎消息，两端的地图、GameState 类型、复制的开局时间和锁定阵容相符。
2. 客户端由已加载的 GameState 蓝图默认值取得三英雄目录。目录自身未复制。玩家锁定、阵营、比赛阶段与开局时间由网络同步。每名主控玩家的 ASC 属于 PlayerState，Avatar 指向实际受控英雄，血量有效且拥有六项开局能力。视野外不要求创建敌方英雄代理。
3. 有渲染的进程启用真实 RHI 与音频，等待正常的异步预加载完成。逐条核对 70 个 SoundCue、177 个 SoundWave、ImpactDuck、图标、材质和体积网格，保存带 HUD 的 1920×1080 游戏截图。
4. 客户端连续满足条件至少 23 秒，主机至少 18 秒，覆盖第一波兵交锋。脚本确认所有进程都完成采样，再向各自的测试目录写入放行文件。两个客户端自行请求正常退出，主机等待连接数归零后退出。超时强制关闭只针对脚本拉起的进程，任何一次强退都无法通过验收。
5. `PackagedGate20.py` 独立回读 Cook 摘要、UBT 收据、链接对象计数、容器目录、进程记录、网络日志和截图。每次重打包都要重跑烟雾测试。正式使用时无需传入诊断开关。

构建输出位于 `Saved/Phase20_Builds/Client/Windows/`。本机 `Saved/Phase20_Verification/` 保留 PackageClient.log、CookClient.log、PackageServer.log、ReceiptClient.json、CookRoots.json、IoStore.csv、Packaged/ 分进程原始日志与截图，以及 PackagedSmoke.json 和 PackagedSmoke.log。


## 首次进入打包游戏时的两处渲染问题

首个可运行包的 SHA-256 前缀为 `8f4782b1dfa2`。监听主机和客户端都成功进入对局，第一轮截图中血条下方却没有角色。第二次启动的专服联机图中模型出现了。随后一名客户端在小兵交锋时触发 `PSOPrecache.cpp:297`。两类故障都可能通过进程退出码检查。原始失败现场保存在本机 `Saved/ReleaseWork/Phase20History/FirstStage/`。

使用同一个游戏程序进行三个 35 秒的 SoloBot 对照。六耳对海诺，记录 LogSkinnedMeshComp 和 LogParticles，限制 PSO 预编译线程池上限为 1 以便观察编译期间的组件注册。下表统计日志事件，包括同一个组件的多次代理重建。次数不能当作伤害次数。

| 粒子池 | 代理策略 | 跳过英雄网格代理创建 | 近战兵受击粒子代理创建 | 预缓存断言 |
| --- | --- | ---: | ---: | ---: |
| 开 | 1，等待编译 | 13 | 79 | 1 |
| 关 | 1，等待编译 | 10 | 75 | 0 |
| 关 | 0，立即创建 | 0 | 79 | 0 |

- `USkinnedMeshComponent::CreateSceneProxy` 在仍有 PSO 请求且策略为 1 时可直接返回空。Windows 使用 UE 5.9 的 `r.PSOPrecache.ProxyCreationStrategy=0` 保留首次绘制。仍允许组件预缓存。冷驱动需要的管线可能阻塞首次绘制，本测试没有跨显卡或清空系统驱动缓存。
- `FPSCPool::Reclaim` 注销组件，`UPrimitiveComponent::OnUnregister` 清理图元预缓存状态。UE 5.9 的 `UFXSystemComponent` 保有另一份已经请求的标记。复用后创建渲染代理可能跳过重新登记。对照日志可追踪同一组件地址先注销、再于 12.35 秒重新注册并触发断言。
- 在 `UMobaCuePalette::BurstAt` 统一处理命中、升级与退场的一次性粒子。仅开启组件预缓存时使用新实例与完成后自动销毁，保留其余场景的池化。项目没有关闭全局粒子池或 PSO 预缓存，也没有修改引擎。原始对照在 `Saved/ReleaseWork/Phase20History/PSO/{Before,Unpooled,Eager}/Game.log`。
- 额外用普通打包游戏执行 35 秒 SoloBot，检查全局粒子池开启、两处营地出怪、海诺 AI 实际施法、权威蒙太奇通知与 12 秒之后仍有小兵受击粒子。该项没有加载测试计时器。


## 发行版限制与警告

本机的 Game 进程带 `-server -nullrhi` 加载目标地图后实测为 `NM_Standalone`，没有 GameNetDriver。另行使用打包版 `?listen` 主机连接一个打包客户端，并用 `UnrealEditor.exe MobaDemo.uproject ... -server -nullrhi -nosound` 接纳两个打包客户端。后者是未 Cook 的编辑器专服进程。真实网络模式、`cooked` 标志、玩家数以及 MobaTools 加载标志均由各进程输出。

Cook 有四条非致命警告。KiteDemo 的 `SM_FieldGrass_01`、`SM_MountainRock_Closed` 在加载时重算碰撞，容器中有两项网格，跨次 Cook 的二进制确定性仍有限。历史 `Orion_Proto_Retarget` 和 `Paragon_Proto_Retarget` 使用已移除的 Rig 类型，均未进入游戏容器。没有为消除这些警告重写第三方素材包原件。

独立无头编辑器服务器载入未烘焙的引擎和项目材质时，UE 5.9 的 `WITH_EDITOR` 路径还会记录丢弃材质表达式的警告。保留完整日志。打包进程逐一排查材质、链接和流式加载警告，并验证实际显示。平台音频设备重采样、着色器预载等待和工具注册提示也保留在对应进程日志中。以上测试限本机 Windows 回环环境，未覆盖源码版 Server 二进制、Shipping、异地公网或跨硬件兼容性。

## 20E 已完成的独立进程对照（编辑器试玩不需要）

- 海诺 W、E 的预测路径修改后，UBT 重新编译两个能力实现和对应模块，重新链接游戏目标。Cook 完成 3,479 个包，保留前述四条警告。Win64 Development 目录共 3,675,372,615 字节。游戏主程序 `Windows/MobaDemo/Binaries/Win64/MobaDemo.exe` 的 SHA-256 为 `5d49f0e4baed91e633e0fe7cebccd0d677b591dbdea5ee9bca634c20b42b8690`。
- 启动七个独立进程。35 秒人机局中记录 17 次权威动画接触通知、73 次近战兵受击粒子代理创建。监听局两端的 `BattleStart` 同为 5.440387，专服与两个游戏包客户端同为 1.519634。数值是各局的世界时钟。客户端在报告就绪后继续运行至少 23 秒。四张联机原图均有角色、技能及血条。
- 七个进程的退出码均为 0，测试结束后本机 UDP 7777 无占用。无头 UE 编辑器专服本轮记录 303 条警告，包含前述未 Cook 编辑器载入路径。逐进程日志、平台、时间、退出码和图像摘要见 [PackagedSmoke.json](../../Saved/Phase20_Verification/PackagedSmoke.json)。
