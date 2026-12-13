# Phase 9 演示与验收

## 单人启动

在工程根目录执行以下任一条命令。启动脚本使用本机 G 盘的 UE 5.9 UnrealEditor.exe，以 `-game -fullscreen -ResX=1920 -ResY=1080` 进入墨家机关道。首次启动可能需要等待引擎加载模型。

```powershell
./Scripts/PlayMobaSolo.ps1
./Scripts/PlayMobaSolo.ps1 -Hero LiuEr -Enemy Hainuo
./Scripts/PlayMobaSolo.ps1 -Hero Milady -Enemy LiuEr
```

默认先选英雄，再点「单人 1v1 人机对战」。此入口使用 `?Bot=1?Draft=1`，单人选人倒计时结束也会开启人机。传入 `-Hero` 可跳过选人。可用名称为 LiuEr、Hainuo、Milady。双人专服沿用正常地图 URL 和双锁流程，不传 Bot 参数。

右键移动，A 普攻，Q/W/E 按住预览、松开施放，T 回城。六耳在回城引导中再按 T 乘云。B 开关商店，G 购买当前高亮推荐装备，点击背包出售。Y 切换镜头锁定，空格回中，滚轮缩放。

## 从已提交资源复测

在 PowerShell 中执行，保持同一时间只有一套该工程的 PIE 验收进程。需要本地第三方内容齐备。日志位于 `Saved/Phase9_Verification/`。RunPhase 的验收进程使用离屏渲染和静音，演示启动脚本保留正常音频。

```powershell
./Scripts/RunPhase.ps1 9 Build
python Scripts/AuditPhase.py 9
./Scripts/RunPhase.ps1 9 Test9 Scripts/Test9.py
./Scripts/RunPhase.ps1 9 PIE7 Scripts/PIE7.py
$env:MOBA_VFX_ARCHIVE = Join-Path (Get-Location) 'Saved/Phase9_Verification/Phase8'
./Scripts/RunPhase.ps1 9 Gallery Scripts/Test8VFX.py
./Scripts/RunPhase.ps1 9 Keyboard Scripts/TestKeyboard.py
python Scripts/Report9.py
```

- `Report9.py` 核对三套 PIE 日志的分组、计数和错误，检查主图与动作补帧的原始尺寸，生成 `FinalChecks.txt` 与 `Gallery.html`。PIE7 自带失败用例热重试，最终汇总需要单次运行中 16 个不同组全部通过。
- `Test9.py` 通过编辑器接口读回蓝图和材质。前三组为专服加一个玩家客户端，后三组为专服加两个玩家客户端。AI 自动购买、索敌与施法。测试控制双方位置、目标血量、能量及部分冷却，使用可补刀的小兵验证奖励。G 键经 UE 的 Input.+key / Input.-key，其他大部分操作通过 Enhanced Input 或控件回调触发。
- `Test9Actions.py` 以 0.32 倍世界时间采集角色运动和表现。位移轨迹来自服务端，视口来自主控客户端。12 张主图各代表一个时刻。`Sequence/` 保存六耳 W 蓄力、E 终结、海诺回旋刃与穿行，便于对照分阶段动作。
- `Test7.py` 中六耳 Q 及海诺领域内受六耳 Q 的检查留出 0.15 秒前摇，W 提前松手后留出 0.24 秒腾空，E 按蓄势和位移完成后的时间采样。保留原有伤害、控制状态、资源、冷却返还和位移结果判定。
- `Test8VFX.py` 仍校验原有的粒子、预览和双端效果。环境变量只改变本次截图归档位置，避免覆盖 Phase 8 的验收图。
- 选人和击杀播报在 UMG 内绘制。截图助手位于编辑器模块 `Source/MobaTools/MobaAnimTools.cpp`，直接采集游戏视口，排除编辑器窗口装饰。

## 重新装配

正常运行可直接使用已提交资产。需要重新生成时，在 UE 编辑器模块已编译的前提下，依次执行以下脚本。它们会由编辑器保存目标项目资产和地图。

```powershell
./Scripts/RunPhase.ps1 9 AssembleA Scripts/Assemble9A.py
./Scripts/RunPhase.ps1 9 AssembleB Scripts/Assemble9B.py
./Scripts/RunPhase.ps1 9 AssembleD Scripts/Assemble9D.py
```

9B 内部调用 `Import9Icons.py`，已存在的目标纹理会复用并校验配置。9C 由原生 Controller 和 GameMode 实现。9D 会调用指示器装配并重存 L_Mojia1v1。请在完成 9D 后重新读回资源并运行验收，避免只看编辑器中尚未保存的对象。
