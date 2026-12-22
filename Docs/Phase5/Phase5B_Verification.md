# Phase 5B 法师验证说明

## 资产兼容

原 ParagonGideon/Characters/Heroes/Gideon/Animations 动作引用的是 ParagonGideon_Recovered 包的 Gideon_Skeleton。编辑器脚本逐个核对骨架和时长后，使用 /Game/Assets/Heroes/ParagonGideon_Recovered/Characters/Heroes/Gideon/Meshes/Gideon 及原路径动作。两个素材目录都需要保留。法杖使用工程中的 Hainuo_PrototypeStaff，绑定 hand_l。新建 ABP_MobaHainuo、七段动作蒙太奇和四个技能配置。没有改动第三方骨架和示例动画图。

## 规则

- 服务端通过两种无限时长 GE 切换，保留生命比例。近战额外 200 最大生命、30 护甲和 30 移速，切入时另加 80 点持续两秒的护盾。离开敌方英雄后 W 切远程并加速两秒。
- 普攻边缘射程由 GetCastRangeFor(ASC) 提供，远程 650，近战 260。Q 的 PreviewFor 根据同一个 ASC 返回 950 长的直线或 300 半径圆。追矛由首发投射物命中后在服务端生成，每个可见带印记目标最多一次，伤害 60%。近战 Q 使用 UMobaRecoveryEffect 逐目标累计，单次恢复上限 200。
- 法师在远程形态每 5 秒和 Q/W 起手时记录位置、生命与服务器时间，回到远程也刷新。锚点 8 秒过期。有效锚点在 E 引导过程中延长存活至引导结束，期间不刷新。E 通过可选中接口同时阻断普通目标查询和 IncomingDamage 结算。安全传送需要导航投影和 TeleportTo 成功。消耗与 25 秒冷却沿用统一提交时点。可选的重建外塔开关默认关闭，仅预留接口。
- 锚点具备独立 Minimal ASC、零视野半径及蓝金双环 GameplayCue。指针仅复制给主人，锚点本身按队伍视野和草丛规则决定网络相关性。移动、伤害和 HUD 使用原有客户端输入与服务端权威链路。

## 验证边界

L_Mojia1v1 的 2P Dedicated Server PIE 通过 UMG 按钮事件和 Enhanced Input 操作，传送、伤害 GE 和指定冷却重置用于构造条件。追矛试验固定副目标，避免小兵主动移动挡住首发弹道。完整日志保留探索与重跑记录，最终场景见 Saved/Phase5B_Verification/FinalChecks.txt。未验证独立打包客户端。

重放命令如下。

```powershell
./Scripts/RunPhase.ps1 5B Build
python Scripts/AuditPhase.py 5B
./Scripts/RunPhase.ps1 5B PIE Scripts/PIE5B.py
python Scripts/ArchivePhase.py 5B hainuo=19 duel=13 liuer=24 lane=41 mirror=7 vision=42 HainuoRanged.png HainuoMelee.png HainuoRecall.png HainuoReturn.png HainuoDuel.png HainuoBush.png MobaEnd.png MobaSlam.png MobaReveal.png MobaSelection.png
```
