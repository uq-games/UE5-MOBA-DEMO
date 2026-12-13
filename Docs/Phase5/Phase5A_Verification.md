# Phase 5A 选人与心魔六耳

## 接入方式

- /Game/Blueprints/Game/BP_MobaGameState 的 HeroCatalog 硬引用 Heroes/DA_Hero_LiuEr。开发时可在地图 URL 追加 `?SkipHeroSelect=1?BlueHero=LiuEr?RedHero=LiuEr`，正常双端从选人开始。开局前只有 PlayerState 和本地 UI，双方锁定或 30 秒到期时才 RestartPlayer 并启动兵线、野怪与收入。
- 选人界面采用 BattleCanvas 下的 HeroSelectPanel。Hero0 到 Hero2 按目录顺序显示最多三个英雄。确认键 LockHeroButton。Q、W、E 按住预览、松开释放，Q 是无范围的自身增益。英雄数据提供技能名称和说明，当前 HUD 使用文字与冷却秒数，肖像与图标字段可选。
- 英雄从 PlayerState 取得 ASC，授予四个技能。六耳被动由同一 UMobaGA_LiuEr 的四个配置类共享。预览和追击查询来自能力默认对象，动态距离显式传入所属 ASC。选人后普通攻击边缘距离 155 cm，强化后为 305 cm。判定使用服务端目标过滤、能见度、方向与范围。
- Q 通过持续 GE 管理速度、状态和 GameplayCue。只在服务端累加本次护盾并监听 OnShieldAbsorbedDamage，过期、死亡或离场只回收本次剩余值。敌方英雄首次消耗护盾时触发一次 1 秒加速。W 每 20 cm 检查导航投影和胶囊扫掠，最大 480 cm。E 复用控制标签并独立配置 GE_LiuEr_Stun 为 1 秒，建筑仅受 65% 伤害。命中时刻由蒙太奇开始后的服务端计时器控制，取消和死亡清理计时器。
- 分身由 PlayerState.Summons 追踪。分身以自身 ASC 提供 500 cm 视野，复用近战小兵 AI。自然消失或顶替不会经过死亡结算，击杀奖励 12 金币、10 经验。召唤者离开或结算时统一销毁。
- MobaTools 仅编入 Editor，提供编辑器动画图构建与测试按钮事件桥接。ABP_MobaLiuEr 的 Idle 和 Jog_Fwd 由速度切换，DefaultSlot 负责动作。资产由 UE 编辑器脚本生成并保存。工程已有的第三方素材包不随本地提交归档。

## 重放

在工程根目录执行下列命令，运行前关闭本工程编辑器。已随提交保存所需蓝图，常规验证无需重新装配。

```powershell
./Scripts/RunPhase.ps1 5A Build
python Scripts/AuditPhase.py 5A
./Scripts/RunPhase.ps1 5A PIE Scripts/PIE5A.py
python Scripts/ArchivePhase.py 5A liuer=24 lane=41 mirror=7 vision=42 economy=42 timeout=3 MobaSelection.png MobaSpawn.png MobaGuard.png MobaClone.png MobaSlam.png MobaEnd.png MobaBush.png MobaReveal.png MobaShop.png MobaBuff.png
```

脚本按场景在 L_Mojia1v1 启动真实双客户端专服 PIE。对局操作通过 UMG OnClicked、Enhanced Input 和所属控制器 RPC 触发。对照实验用服务端传送、伤害 GE、回满生命与清除一次 W 冷却隔离变量。选人按钮通过编辑器桥接广播可用按钮的 OnClicked，未进行物理鼠标人工验收。服务器直接修改测试条件的步骤不能视作自然对局或打包版性能证据。

原始 PIE.log 包含探索和重试。ArchivePhase 只读取每个场景最后一次完整运行，保留失败现场并拒绝缺失检查、断言失败、Fatal 和 Ensure。初次验证发现公用眩晕超过 1 秒，改为六耳独立 GE。分身测试先前受其他单位伤害干扰，改为在远离防御塔处复位目标，再观察存活的红方视角。
