# Phase 4 视野与联机复测

## 开发环境

复测本阶段提交时，关闭 MobaDemo 编辑器，在工程根目录执行以下命令。首次检出仍需要本机的外部资产包。

```powershell
./Scripts/RunPhase.ps1 4 Build
python Scripts/AuditPhase.py 4
./Scripts/RunPhase.ps1 4 PIE Scripts/PIE4.py
python Scripts/ArchivePhase.py 4 lane=36 mirror=2 vision=37 MobaSpawn.png MobaEnd.png MobaBush.png MobaReveal.png
```

`Scripts/Assemble4.py` 是本阶段的编辑器装配入口，复测已提交资产无需重建。材质结构由 `MobaAssemble4.py` 生成，编辑器脚本会重建两个专用材质的节点。

## 视野规则与可观测结果

**服务器**

- 启动后通过 Vision 组件注册，销毁时注销。视野子系统每 0.1 秒收集存活视野源，再计算目标掩码。蓝为 1，红为 2。以角色中心到草丛本地盒的距离判定归属，重叠区按最小编号稳定选取。攻击提交和实际命中都可以刷新显形。
- UE 默认会让打开的网络通道在失去相关性后继续复制一段时间。项目对不再可见的动态单位主动按连接关闭 Actor 通道，使用 Relevancy 关闭原因，重新可见时 ForceNetUpdate。英雄本体与玩家状态分开验证。英雄的属性集、背包仍由常驻 PlayerState 持有，野怪和小兵的属性集则随代理一并销毁和重建。
- 视野过滤用于塔、兵线和指向性攻击选取目标。范围攻击可以打中草内单位。飞行中的投射物保持原有相关性和命中检验。
- 建筑始终存在，客户端根据能见度控制其血条与受击反馈。建筑 ASC 与玩家状态仍可复制，不能据此宣称所有战斗信息均已从网络中隔离。测量针对动态单位 Actor 实例与位置复制。

**客户端**

- /Game/Blueprints/Vision/PP_MobaFogOfWar 从本地动态材质实例读取 VisionMap，以 WorldPosition、Origin 和 Extent 映射到 UV。X 边界为 ±8500 cm，包含两端泉水，Y 为 ±2600 cm。每 0.05 秒绘制一张 512×160 的本地画布，外圈 18% 渐变，暗区保留 36% 的场景色。草内是否可见由服务器决定。
- 入草时保存原材质，使用 M_BushVeil 显示半透明轮廓，出草后恢复。血条直接读取重绑后的 ASC 当前值。
- 复测时在两个客户端分别枚举英雄、野怪、兵线和建筑，在 VisionMap 上读取样点，检查双方纹理不是同一个对象。用真实输入执行 Q 与追击，使用传送及伤害 GE 布置边界条件。四片常规草丛均在塔射程外，针对塔丢失目标的用例仅在 PIE 服务端临时把一片草移入塔下，之后恢复，不保存到关卡。

## 诊断路径

查看 `Saved/Phase4_Verification/PIE.log` 的 CASE、CHECK 和 PIE FINISHED 记录。FinalChecks.txt 只提取每个场景最后一次完整运行。截图来自蓝方 PIE 视口，其他客户端的状态通过各自 UWorld 的查询记录验证。
