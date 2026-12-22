# Phase 5C 机械师验证说明

## 技能与网络

- 使用 /Game/ParagonGadget 的 Gadget 网格、Idle、Run_Fwd、Cast、Ability_Q、Ability_Reload 与 Death_Fwd。ABP_MobaMilady 使用工程自己的动画图，地面机器人使用 Quaternius_GroundAttendant 及同骨架四段动画，空中机体为 gadget_bot。
- 服务器在仆从生成时采样法强，UMobaMechStats 通过 SetByCaller 写入最大生命、生命和攻击，基础移速为 420。每个召唤者最多 5 只，存活 8 秒。AI 优先集火标记目标，其次搜索普通敌人，无目标时跟随前方路点。控制器接管会更改 Pawn.Owner，击杀归属从 SummonerActor 读取，且在派发击杀通知之前保存，防止最早的击杀者被召唤上限淘汰。
- Q 首发消耗 40 法力，冷却 6 秒。携带分裂标签时，同一输入改由所控英雄请求分裂，服务端验证 Pawn、无人机归属和状态。子机共享每个目标的首次接触记录，后命中的一架按 50% 结算。分裂后取消第二次请求入口。
- W 的 UMobaAbilityCharges 按所属连接复制，满 3 层，每 5 秒恢复一层，施法间隔 0.5 秒。HUD 显示剩余层数与下一层的秒数。W/E 使用 TargetData 中的位置和可选 Actor，服务器先校验再提交。W 水平距离上限 750 cm，沿瞄准方向从远到近寻找有效导航投影，再检查两个偏移位置。
- E 在施法和命中时检查目标，保护状态通过 IsTargetableForCombat 生效。非建筑眩晕 0.75 秒。3 秒内只累计本人和己方仆从造成的实际生命伤害，乘 35% 后作为引爆附加值。先解绑监听再通过 IncomingDamage 结算引爆。提前死亡时移除标记并额外生成三只，符合击杀被动的单位还会产生一只，仍受上限约束。
- 结算时取消充能、印记及伤害监听，清理无人机与受管理的召唤物。EndPlay 和 AI 失去控制时释放相应定时器与委托。

导入模型的 Main 材质槽引用 /Engine/VREditor/TransformGizmo/Main，缺少 SkeletalMesh 用途。仅在 BP_Summon_MiladyMech 的网格组件覆盖为自有 M_MechAlloy，保留导入资产。MechReview.log 单独记录覆盖后的召唤、英雄标记和推塔回归。

## 测试方式

测试在 L_Mojia1v1 的两客户端专服 PIE 中通过 UMG 点击事件、Enhanced Input、真实技能和交易 RPC 运行。用受控传送安排距离、伤害 GE 构造击杀、重置指定冷却以隔离场景。分裂的连续采样用于检查复制，不能据此证明所有硬件与网络条件均无闪烁。UE 原素材包留在本机，未进行打包验证。

初轮观察发现仆从的 Owner 变为控制器，以及子机定时器顺序影响伤害。修正后独立复编并从头重跑。InitialPIE.log 留存初轮记录，PIE.log 包含后续采样调整，FinalChecks.txt 记录每个场景最后一次结果。连续采样放在截图之前，以免截图干扰飞行寿命内的观测。

```powershell
./Scripts/RunPhase.ps1 5C Build
python Scripts/AuditPhase.py 5C
./Scripts/RunPhase.ps1 5C PIE Scripts/PIE5C.py
./Scripts/RunPhase.ps1 5C MechReview Scripts/MechReview.py
python Scripts/ArchivePhase.py 5C --mech-review drone=16 swarm=16 magnet=13 siege=10 hainuo=19 duel=13 liuer=24 lane=41 mirror=7 vision=42 HainuoRanged.png HainuoMelee.png HainuoRecall.png HainuoReturn.png HainuoDuel.png HainuoBush.png MobaEnd.png MobaSlam.png MobaReveal.png MobaSelection.png economy=42 MiladySplit.png MiladyDrone.png MiladySquad.png MiladyMagnet.png MiladySiege.png MobaShop.png MobaBuff.png
```

到期对照试验先让五只仆从脱离交战，移到安全位置并解除 AI 控制，避免继续击杀触发被动补员。到期前编号 3 至 7，观测时全部消失，敌方经验保持 0。另有独立场景验证主动攻击、集火、击杀及顶替。
