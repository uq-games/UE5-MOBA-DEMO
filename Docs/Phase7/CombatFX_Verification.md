# 三英雄技能特效

`BP_MobaGameState.CombatEffects` 引用 `/Game/Blueprints/Presentation/CombatFX/DA_CombatEffects`。客户端通过 GameplayCue 标签查找样式。地面贴花和立体光带共用本地世界时间，光带使用无碰撞、无阴影的材质载体。没有新的网络属性、持续多播或每帧 RPC。没有样式时保留原有特效路径。

| 英雄 | 技能反馈 |
| --- | --- |
| 猴子 | 蓄力时升起金色旋锋，分身阶段显示四道冲击。终结冲刺以实际位移和前伸 100 cm 的方向绘制扫过路径，半宽 150 cm。回城飞行改用青白色。 |
| 法师 | 蓝色时钟与回转指针，领域外沿固定在 420 cm。近战 Q 增加半径 300 cm 的环扫。回溯塔恢复时在塔基升起青色光柱，修复旧事件缺少位置和半径被忽略的问题。 |
| 机械师 | 飞行器和锁定使用分段准星，锁定每 0.5 秒变化一段。仆从落点、自爆和大招引爆分别用蓝、紫、玫红脉冲，沿用已有粒子资源。 |

**复现方法**

在 UE 5.9 工程根目录执行。当前版本已完成编译和装配，仅复测时运行后三条。重做早期 Phase 7 蓝图装配时，将本轮特效装配放在最后一步。

```powershell
./Scripts/RunPhase.ps1 VFX Build
./Scripts/RunPhase.ps1 VFX AssetAssembly Scripts/AssembleCombatFX.py
python Scripts/AuditPhase.py VFX
./Scripts/RunPhase.ps1 VFX PIE Scripts/PIECombatFX.py
python Scripts/ArchivePhase.py VFX
```

**测试边界**

在 `L_Mojia1v1` 单进程 2P Dedicated Server PIE 实测。脚本复用 Phase 7 的受控场景，通过 Enhanced Input 触发技能，包含传送、固定属性、冷却重置和伤害注入。用例按场景取最后一次完整结果，包括选人和原技能断言。检查组件和材质只证明客户端确实创建了效果，画面另看实机截图。未验证 Cook、弱网、长时间负载或显卡性能。

**双端验证记录**

2026-12-13，提交 `8f53d8e`。Win64 Development Editor 编译成功，0 错误、0 UE 5.9 弃用警告。审计包含反射成员、复制字段注册、反向依赖及高频可靠 RPC，0 违规。编辑器资产注册表内没有项目 Niagara 系统，使用已有 Cascade 粒子和 10 个新材质，装配 18 种样式、4 个独立命中蓝图。未修改地图及原视觉润色资产。

| 场景 | 通过项 | 专项观察 |
| --- | ---: | --- |
| planes | 22 | 己方与敌方都能看到飞行器准星，飞行结束清除 |
| forms | 34 | 回溯锚点归属、近战 Q、领域外沿与双端光带 |
| vault | 19 | 蓄力、取消、落点、清理 |
| field | 26 | 磁场标记、六次伤害、三档引爆、清理 |
| rush | 42 | 分身、终结轨迹、中断与冷却返还 |
| tower7 | 20 | 己方塔恢复时生成专属特效，敌方泉水视角没有该特效 |
| home | 17 | 普通回城与筋斗云、中断及清理 |
| army | 21 | 仆从部署、自然到期、顶替、被击杀及自爆命中 |
| **总计** | **201** | **最终同次运行无失败** |

初测发现 Minimal 模式下的持续效果会跳过拥有者。飞行器及锚点改为按客户端 Actor 的 BeginPlay / EndPlay 调用既有纯表现 GE 中的 GameplayCue，保留服务器的 Actor 归属与网络相关性。两项均通过拥有者和对手端检查。

开发轮遇到着色器编译卡顿和密集瞬时 GameplayCue 限流。最终运行中 field、rush 将三个 PIE 世界的时间倍率统一设为 0.5，按原游戏时间判定。其余六组按默认速度运行。正式对局时间倍率未改变。最终日志没有特效编译失败或 GAS 限流警告，不能由此保证满负载下没有丢帧或特效限流。启动仍有 13 条既有 AutomationTest 条件错误、旧 Rig 和 KiteDemo 碰撞数据警告。退出时有 CrowdManager 导航警告。

`Saved/PhaseVFX_Verification/` 中的 EditorBuild.log、Audit.txt、AssetAssembly.log、PIE.log 和 FinalChecks.txt 对应本轮最终结果。24 张截图包含 Moba7Clones.png、Moba7Domain.png、FX_field_VoltSigil.png、Moba7Rewind.png。Development.log 与 Assembly.log 保留开发轮诊断记录。
