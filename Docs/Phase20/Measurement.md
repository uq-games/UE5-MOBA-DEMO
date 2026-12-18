# 20C · 复现实测

`Scripts/Test20Metrics.py` 在同一个编辑器进程内先开一局双客户端专服，再开两局单客户端对 AI 的专服比赛。三个世界或两个世界共享进程资源。外设、驱动、当前负载和编辑器缓存都会影响结果。统计脚本保留高耗时样本。

```powershell
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Build
python Scripts/AuditPhase.py 9 | Tee-Object Saved/Phase20_Verification/Audit.log
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 CookRoots Scripts/Check20CookRoots.py
powershell -NoProfile -ExecutionPolicy Bypass -File Scripts/RunPhase.ps1 20 Metrics Scripts/Test20Metrics.py
```

原始数据在本机 `Saved/Phase20_Verification/` 下。打开 `Metrics.html` 可切换对手、查看每秒的平均值和峰值。独立命令 `python Scripts/MetricGate20.py` 会从原始 CSV 和日志重算 `MetricsReport.json`，此时检查数仅含 Metrics。所有回归完成后由 `python Scripts/Report20.py` 复核各组日志，再将同轮通过的总数写入 JSON。报告中 `scope` 区分这两次输出。

## 一名观察者与六个目标

- 敌方英雄、近战兵两名、远程兵一名和两只野怪取自实战生成器。只在这组对照里暂停小兵与野怪 AI，把己方兵移出观察区。可见、草丛、可见、远端四个窗口重复两遍。目标在每个窗口里按相同的横向轨迹移动 30 步，过程中不施法触发暴露。八次进出视野的等待时间单独统计，不把开关通道的包混入稳态。
- 每帧记录 `IsNetRelevantFor`、服务器这条连接上未关闭的 ActorChannel、正在关闭的通道，以及客户端用相同 NetGUID 找到的存活角色。`fog20_Channels.csv` 的最低位是英雄，随后三位为小兵，最后两位为野怪。六位全开为 63。只要一个角色、一次采样不相符，或观测帧不连续，测试就失败。
- 字节率是观察者连接 `OutTotalBytes` 的差值除以窗口秒数，合并时先加总分子和分母。另给出每包字节数，便于看帧率变化造成的影响。保留计分、选人和经济等公开 PlayerState 信息、常驻建筑、协议与确认流量。零通道的论证范围是这六个角色及其运动副本。它不证明 PlayerState 上的 GAS 属性或公共技能通知不存在其他信息，也不等于整个连接静默。

## 交战负载与计时

- 米莱狄玩家分别对战六耳和海诺。每局两个英雄，两队首波各三名小兵、两个真实营地的野怪及上限五只仆从。控制变量为暂停后续增援、把两处营地锚点与首波移至中路、令双方英雄生命上限为 35 万、补充法力、重复移除测试角色的单技能 CD 和缩短 W 补充周期。玩家用 Enhanced Input，敌方英雄、兵线、野怪由正式行为树控制。未改变全局时间倍率、伤害公式、召唤上限或仆从寿命。
- 每轮持续输入九秒，共十二轮。每轮采集双方英雄的受伤次数，记录两方 ASC 在服务端提交的技能。每个英雄每帧仅保留最后一次提交。过滤最初九秒和停止补充后的尾段得到持续交战区间。在持续区间内，进一步要求专服与客户端帧号、存活阵容相符，三类行为树确实运行，最近 200 ms 内所有角色主网格均有上屏时间戳。六耳额外核对实际 LOD0。此子集即满编同屏样本，含单独两局及按帧合并的结果。
- `MobaTools` 仅在 PIE 按世界注册 Tick 起止回调。游戏线程区间含网络收发和世界模拟。角色与树的计数在停止计时后进行，开销另记。服务端相邻两次 Tick 起点的间隔还包含客户端、渲染等待、编辑器、GC 和采样。两者均不能直接换算成独立服吞吐或玩家端 GPU 帧率。以两边实际记录到的 World Tick 对齐，要求帧号一一对应且严格递增。进程级 GFrameCounter 的跳号分布保存在 engineFrameSteps，跨号用时计入帧间隔。P95 取排序后第 ⌈0.95 × N⌉ 个值。

首轮长测把英雄生命设为 15 万。海诺损失 75,282 点后低于半血，第 11、12 轮仍有技能提交但受击次数为零，双向交战门禁失败。保留当次日志和 CSV 于本机 `Saved/ReleaseWork/Phase20History/MetricsRetreat/`。复测提高双方的测试血量，增加每轮距离、剩余比例和补给黑板检查。未关闭 AI 的补给分支。

## 稳态和边界

每秒统计各世界 Actor、Actor 拥有的组件、已注册的 AudioComponent（包括没有 Actor 所有者的声音），以及项目战斗 Actor 上的表现组件。角色自带的主骨架用于服务端动作通知，地图环境与碰撞几何另计。比较 `GUObjectArray` 估算的进程占用对象槽和操作系统进程工作集时，编辑器与两个 PIE 世界均在内，只记一次。

每轮请求一次垃圾回收并在 0.3 秒后取样。用后四轮与预热后的第 2–5 轮中位数比较，最后留九秒让仆从自然到期，兵线和英雄继续战斗。每项波动上限可查 `MetricGate20.steady` 和 `permittedIncrease`。上限用于发现重复积压，不构成任意时长无泄漏的证明。服务端音频、Widget、贴花、灯光、粒子和纯外观网格各自的容许数始终为 0。

首轮扩展统计找到专服的四个建筑模型、飞行物模型和米莱狄无人机模型。它们的根节点分别为阻挡体、场景节点和飞行节点。保留这些根、ASC 与逻辑，在专服分支中于分派组件 BeginPlay 前销毁纯外观子组件。客户端与 Listen 主机继续显示各自的资源。先前对照保存在本机 `Saved/ReleaseWork/Phase20History/MetricsMeshBefore/`。

源码统计覆盖两个模块中的 .h / .cpp / .inl 物理行，含注释与空行。资产统计以本轮 UE Asset Registry 可达包为准。VFX 计数是 CombatFX、SlashFX 两目录的独立包，包含材质、模板、配色与网格。GCN 另列。两者均不代表一局触发的特效种类。
