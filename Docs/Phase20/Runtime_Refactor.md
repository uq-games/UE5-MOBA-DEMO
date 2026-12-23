# 运行时代码与回归入口

## 从哪里查问题

| 现象 | 入口 | 要核对的状态 |
|---|---|---|
| 商店价格、补差价或背包空间不一致 | [MobaItemPricing.cpp](../../Source/MobaDemo/Private/Economy/MobaItemPricing.cpp) | 每件材料只能抵扣一次。界面读取报价快照，服务端交易时重新检查当前物品和金币。 |
| 冷却与可用状态不一致 | [MobaAbilityQuery.cpp](../../Source/MobaDemo/Private/AbilitySystem/MobaAbilityQuery.cpp) 和 [MobaSkillBarView.cpp](../../Source/MobaDemo/Private/UI/MobaSkillBarView.cpp) | 同一技能槽一次查询。费用读取技能定义，激活资格优先使用空闲实例。查询只用于同步读，不能跨帧或跨取消、授予操作保存。 |
| 换角色后仍在移动或显示技能预览 | [MobaPlayerController.cpp](../../Source/MobaDemo/Private/Framework/MobaPlayerController.cpp) | 控制器单独记录接收命令的 Pawn。切换时同时释放路径、追击、蓄力、缓冲和小地图查看状态。 |
| 点塔、点基地后绕路 | [MobaClickNavigation.cpp](../../Source/MobaDemo/Private/Framework/MobaClickNavigation.cpp) 和 [MobaMoveGoal.h](../../Source/MobaDemo/Private/Framework/MobaMoveGoal.h) | 普通地面点击只试一个目标。建筑按方形边缘生成候选点，投影后拒绝通往建筑的残缺路径。 |
| 重建 HUD 或进出草丛后血条不对 | [MobaHealthBarWidget.cpp](../../Source/MobaDemo/Private/UI/MobaHealthBarWidget.cpp) | PlayerState 可长于英雄存活。只有原世界、ASC、属性集和 Avatar 仍然匹配时才恢复绑定。 |
| 防御塔血条、飘字和命中特效的显隐不同步 | [MobaStatusTimeline.cpp](../../Source/MobaDemo/Private/Presentation/MobaStatusTimeline.cpp) 和 [MobaOverheadLayout.cpp](../../Source/MobaDemo/Private/UI/MobaOverheadLayout.cpp) | 角色和建筑从自身取血条组件。一次可见性检查可同时返回组件，避免再按类型遍历。客户端显示条件不参与服务端命中判定。 |
| 迷雾或小地图不一致 | [MobaSight.h](../../Source/MobaDemo/Private/Vision/MobaSight.h)、[MobaFogOfWarActor.cpp](../../Source/MobaDemo/Private/Vision/MobaFogOfWarActor.cpp) 和 [MobaMinimapProjection.h](../../Source/MobaDemo/Private/UI/MobaMinimapProjection.h) | 服务端依据队伍、距离、草丛和显隐标签计算掩码。客户端各自持有渲染目标和绘制缓冲，地图点击和标记共用一对坐标变换。 |

## 如何读连招日志

[输入队列](../../Source/MobaDemo/Private/Framework/MobaBufferedInput.cpp)只保存一条命令。[时间窗口](../../Source/MobaDemo/Private/Framework/MobaComboWindow.h)区分按键有效期和已接纳指令的确认期限。

1. 从按键时刻起算 220 毫秒。前一个动作必须已给出落在窗口截止前的预测接触点，才会记录 `Buffered admit`。
2. 入队时比较本地 PlayerState Ping、连接的 AvgLag 和最近处理的包的 RawPingInSeconds，统一为秒并取最大值。确认预算仍为 `clamp(3 × RTT + 0.12, 0.12, 0.90)` 秒，从预测接触点起算。之后的包不会延长期限。
3. `Buffered ready` 说明前一个动作已结束且后续条件已就绪。接下来仍要通过正常的费用、冷却、目标和服务端校验。停止、打断、死亡、换 Pawn 或超时都会使旧请求失效。
4. 排查长间隔时，分别对照入队、确认、客户端出队、服务端动作开始与命中。命中次数正确和最长间隔小于 0.95 秒是两项独立检查。历史样本见[弱网验证](Weak_Network.md)。

## 复测

先增量编译 `MobaDemoEditor Win64 Development`。在 UE 自动化面板运行 `MobaDemo.`，覆盖定价、移动、输入、界面和视野。下面的 PowerShell 命令从工程根目录执行，使用一个新批次名，避免替换以往批次的记录。

```powershell
$phase = 'Review' + (Get-Date -Format 'yyyyMMddHHmmss')
.\Scripts\RunPhase.ps1 $phase Widgets .\Scripts\Test20WidgetLifecycle.py
.\Scripts\RunPhase.ps1 $phase Layout .\Scripts\TestMobaUI.py
.\Scripts\RunPhase.ps1 $phase Keyboard .\Scripts\TestKeyboard.py
.\Scripts\RunPhase.ps1 $phase Craft .\Scripts\Test18CraftRecoveryBotBT.py
.\Scripts\RunPhase.ps1 $phase Weak .\Scripts\Test20WeakNet.py
.\Scripts\RunPhase.ps1 $phase Delayed .\Scripts\Test20DelayedAck.py
.\Scripts\RunPhase.ps1 $phase Recovery .\Scripts\Test20MovementRecovery.py
.\Scripts\RunPhase.ps1 $phase Stress .\Scripts\Test20ChainStress.py
```

[界面回归](../../Scripts/Test20WidgetLifecycle.py)使用一个 PIE 专服和两个客户端，检查迷雾像素、防御塔与英雄血条、镜头、控件重建、进出草丛、购买、死亡和复活。脚本在对局内构造临时状态，不保存工程资产。

[RunPhase.ps1](../../Scripts/RunPhase.ps1)按测试脚本核对通过标记、错误日志和相应的原始数据。批次名决定输出目录。跨批次运行时，原始网络数据和对应日志同目录，界面截图另存于该批次的 RegressionUI 目录。日志没有更新时，旧的通过记录不会被当作本次结果。PIE 成绩只代表这组场景，独立包需要另行验证。
