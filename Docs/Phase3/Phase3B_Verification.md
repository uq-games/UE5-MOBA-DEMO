# Phase 3B 联机复测

以下命令在 Windows 工程根目录执行。运行环境为 UE 5.9，脚本默认使用 G 盘 Epic 安装目录。项目依赖本机已安装的 Paragon 和 MonsterForSurvivalGame 等资源。先关闭本项目编辑器，保留要对照的旧日志和截图。

```powershell
./Scripts/RunPhase.ps1 3B Build
python Scripts/AuditPhase.py 3B
./Scripts/RunPhase.ps1 3B PIE Scripts/PIE3B.py
python Scripts/ArchivePhase.py 3B lane=36 mirror=2 economy=37 MobaSpawn.png MobaEnd.png MobaShop.png MobaBuff.png
```

资产已经纳入版本控制。仅在需要重新装配时，在编译完成后运行 `./Scripts/RunPhase.ps1 3B AssetAssembly Scripts/Assemble3B.py`。此操作会经编辑器保存地图、蓝图和装备数据，适用于本阶段版本，后续阶段的布局和数据可能已有调整。

## 检查方法

- 三局使用 Play As Client，同进程专用服务器和两个客户端。脚本在真实关卡里等候英雄、阵营和 ASC 就绪，按服务端游戏时间推进。
- 第一局通过 Enhanced Input 注入镜头、右键移动、追击与 Q。等待自然兵线相遇，核对两个客户端的血条、弹道和动作。为缩短复测，使用传送、暂时固定一名小兵和服务端伤害 GE 布置塔下、解锁和结算场景。第二局反向摧毁外塔与水晶。
- 第三局用 GE_QA_Shield 设置 100 护盾和 10 法力，按实际护甲反推所需原始伤害。让敌方靠近以保证能在两端观测，记录服务端护盾事件。实际等待血包、营地定时器。用伤害 GE 布置补刀和连续击杀，主控端通过 IA_Shop 开店并直接调用拥有者的购买和出售 RPC。验证独立装备句柄、数值和复制，未模拟操作系统鼠标逐件点击。
- 每局成功后自动进入下一局。调试过程中若遇断言或脚本异常，PIE 停止，编辑器等待当前用例更新后重试。外层脚本设有超时，进程退出码不能代替验收。ArchivePhase.py 会检查每个必需场景最后一次运行的断言数、失败数、结束标志和截图，再生成 FinalChecks.txt。完整 PIE.log 保留调试历史。
- 测试为本阶段专用。涉及英雄选择、视野过滤、胜负重置等规则变化时应使用对应版本的复测场景。
