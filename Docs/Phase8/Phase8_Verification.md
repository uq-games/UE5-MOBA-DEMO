# Phase 8 双客户端表现验收方法

验证基线为本地 main 的 `b23524d`。在 UE 5.9 的 `/Game/Assets/Maps/L_Mojia1v1` 使用单进程 Dedicated Server 和两个客户端。所有落盘的材质、蓝图与 DataAsset 均由 Unreal Editor Python 创建或保存。地图、灯光、英雄原始模型与 Paragon 粒子模板未改动。

## 2026-12-13 验收结果

UE 5.9 Win64 Development Editor 编译成功，0 错误、0 弃用警告。静态审计 0 违规。重启后读回 28 种样式、20 个贴花和 45 个粒子模板。画廊 5 组分别通过 28、25、9、24、17 项，合计 103/103。实拍 16 张指定图与 8 张分阶段补帧，均为 1299 × 904。原版 PIE7 一次运行 16 组 343/343 通过，含视野 42、经济 42 和再战 50。编辑器启动仍记录基线已有的 13 条 AutomationTest Condition failed、旧 Rig 与 KiteDemo 碰撞警告。

## 复现

已提交装配后的资产。完整复现含两条装配命令，归档器需要对应日志。已有本轮装配日志及匹配的资产时可跳过这两条命令。编译前关闭本工程的编辑器。

```powershell
./Scripts/RunPhase.ps1 8_VFX Build
python Scripts/AuditPhase.py 8_VFX
./Scripts/RunPhase.ps1 8_VFX IndicatorAssembly Scripts/Assemble8Indicators.py
./Scripts/RunPhase.ps1 8_VFX AssetAssembly Scripts/AssembleCombatFX.py
./Scripts/RunPhase.ps1 8_VFX Gallery Scripts/Test8VFX.py
./Scripts/RunPhase.ps1 8_VFX PIE Scripts/PIE7.py
python Scripts/Archive8.py
```

`Saved/Phase8_VFX_Verification/` 保存上述日志、`VisualChecks.txt`、`FinalChecks.txt` 和 `Gallery.html`。本地画廊按规范的编号排列 16 张原图，跨阶段效果另存 `Sequence/`。原始截图由客户端视口的 Shot 输出，未拼接。Saved 由 Git 忽略。归档器检查编译、审计、装配成功标志、蓝图加载、场景结束标志、各组 PASS 数、规范文件名和 PNG 尺寸。已有的 Phase 7 装配不需要重跑。

## 代码和资产入口

### 键盘与鼠标

双端选人锁定后，点击要控制的客户端画面。鼠标指向战场，按住 Q、W 或 E 可预览，松开施放。猴子 W 在按下时开始蓄力，期间右键可取消。机械师 E 需要锁定有效目标。底部技能栏用于显示状态。

| 键位 | 操作 |
| --- | --- |
| 鼠标右键、S | 移动或追击、停止 |
| A | 普攻 |
| B、T | 商店、回城 |
| Y、方向键、空格 | 切换跟随、自由镜头平移、重新居中并跟随 |
| 鼠标滚轮 | 镜头缩放 |

用 `./Scripts/RunPhase.ps1 8_Input Keyboard Scripts/TestKeyboard.py` 单独回归键位。测试会读回 `/Game/Blueprints/Player/IMC_MobaDefault`，检查两个客户端当前生效的按键，再用 UE 的 `Input.+key` 和 `Input.-key` 经 PlayerController 发送按键，覆盖从键位映射到动作触发的链路。原有画廊及玩法测试直接注入 InputAction，无法发现键名写错。两类测试均不模拟 Windows 输入法和前台焦点。

### 表现层

- `BP_SkillIndicator` 在每个本地控制器下实例化。四个主层和六个复用标记均在 BeginPlay 创建。材质来自 `/Game/Blueprints/Presentation/Indicators/`。旧 ShowPreview 转发到 ShowPreviewState。猴子 Q 的箭头只修改 PreviewFor 返回的副本，伤害继续取原技能的偏移球体。法师 W 色彩基于理论终点附近可见英雄，障碍物或目标移动可能使实际停点与提示不同。
- 机械师 E 的直接命中优先，其次在光标附近 140 cm 内按英雄优先再按距离选取候选。松手时在原本的 TargetData 生成期间再筛一次。客户端沿用动态单位网络相关性和建筑血条可见性。服务端仍检查敌对、可命中、可见和施法距离。
- `BP_MobaGameState.CombatEffects` 仍指向 `/Game/Blueprints/Presentation/CombatFX/DA_CombatEffects`。源粒子完整路径见 [Moba8Assets.py](../../Scripts/Moba8Assets.py)，每种样式使用的粒子、时长、偏移、缩放和 GE 入口见 [AssembleCombatFX.py](../../Scripts/AssembleCombatFX.py)。45 个粒子模板都通过 UParticleSystem 类型检查。法师使用 Characters 下的 SM_Gideon_Ring_Outer，入口粒子位于 Skins/Undertow，机械师的电门侧弧位于 ElectroGate/FX。
- `MobaFXMaterial.py`、`Moba8Patterns.py` 分开计算暗衬、主色笔触、细亮线与透明度。20 份贴花的 Gain 默认值为 1.40，内填参数为 0.10 至 0.20，外圈为 0.065。领域时钟按 1.5 秒倒转一周，磁场按 3 秒六格计时。原三份 Ribbon 材质已通过编辑器检查引用后移除。
- 新增的五个持续通知分别挂到猴子强化与陷地、机械师双机减速、仆从激活和狂暴的现有 GE。仅追加 GameplayCue。其余五个新标签用于猴子劈击、普攻、第四击、法师传送起点和终点。持续通知在 OnRemove、Recycle、EndPlay 共用清理路径。瞬发效果由本地 Impact Actor 持有，随 Actor 生命周期释放。
- 法师三种神杖、机械师导弹和信号装置通过 `TrailTemplate`、`SecondaryTrail`、`TrailScale` 和 `ImpactParticles` 配置。小兵和塔也使用同一 C++ 基类，迁移到客户端创建粒子后保留原模板和缩放 0.34、1.0。飞行中的投射物沿用 Phase 4 的网络相关性约定。
- 猴子 Q 在服务器收到 TargetData 后立即产生劈击。该次特效没有在主控客户端提前执行，直接继承输入预测键会让拥有者跳过回传 Cue。仅在服务端发送瞬发表现时用局部 FScopedPredictionWindow 隔离输入键，离开函数自动恢复。双端分别检查裂地、棍影、火花三个组件。

## 截图取样

| 组 | 主图序号 | 其他验证点 |
| --- | --- | --- |
| sun8 | 1、2、7–10 | 心能放大、W 金色进度、Q 双端粒子、E 分身与满能冲刺、乘云中断 |
| sea8 | 3、4、11、12 | 可见印记、远程与近战预判、双神杖、领域时钟与锚点网格 |
| tower8 | 13 | 先保留超过 5 秒历史，再击毁己方塔、回溯，敌方泉水看不到重生特效 |
| volt8 | 5、6、14、16 | 分裂角、双机、空目标保留射程、锁定连线和双端标记 |
| mech8 | 15 | 落地等待、激活和自然到期后的爆破 |

画廊通过 Enhanced Input 注入瞄准、按住与松开。测试世界中使用传送、调整生命与心能、重置冷却、修改镜头距离和统一慢放来取样，塔回溯使用受控伤害。分身与终结、导弹与分裂、空投与自爆、磁场与终爆在游戏中分时发生，主图选取其中一个阶段，另一阶段可从补帧查看。计数包含每局共用选人检查。玩法独立运行原版 [PIE7.py](../../Scripts/PIE7.py)，各项标准沿用 [Phase 7 双端测试记录](../Phase7/Phase7_Verification.md)。

截图与组件检查覆盖指定视角和时刻。未做 Cook、打包、物理鼠标手感、弱网、长局负载或 GPU 性能评估。美术品质仍需开发者主观验收。
