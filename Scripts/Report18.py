"""Rebuild the local gallery only after all server, owner and observer checks have passed."""
from MobaGate import Evidence
import re

report=Evidence(18)
report.inspect('Bind18','PHASE18 ASSEMBLY PASS')
loaded=report.inspect('Readback18','PHASE18 READBACK PASS')
for token in ['ITEMS PASS 7/7','RECOVERY PASS','IMC_MobaDefault','BB_MobaHeroBot BT_MobaHeroBot',
              'WBP_OverheadHealthBar PendingHealBar','WBP_BattleHUD PendingHealBar','3x6',
              'Blue core mesh cosmetic','Red core mesh cosmetic']:
    assert token in loaded,token

report.craft('Special')
log=report.logs['Special']
for token in ('bot commands second split','bot release becomes a real leap','bot W hits and lands by the enemy','Q and E committed after vault',
              'low health E chooses safe anchor','rewinds to saved position'):
    assert 'CHECK PASS '+token in log,token
tower=float(re.search(r'CHECK PASS projected tower .*?, ([\d.]+)\)\s*$',log,re.M)[1])
before,after=map(float,re.search(r'CHECK PASS mechs turn around .*?\(([\d.]+), ([\d.]+),',log).groups())
assert tower>=6 and before>after
duration,error=map(float,re.search(r"CHECK PASS bot completes real four second recall .*?, ([\d.]+), ([\d.]+)\)\s*$",log,re.M).groups())
assert 3.87<duration<4.15 and error<50
report.inspect('Layout','MOBA UI LAYOUT PASS 10/10',1,64)
report.images('Layout','UI',10)
regression=report.regressions()
special=report.counts['Special']
captions=[
    '合成后只剩战神之靴，物攻与移速只计算成装效果',
    '按下 D 时，头顶和底栏标出 50% 到 78% 的可恢复区间',
    '机械师普攻击中，恢复环与两条预览同时消失',
    '机械师在安全距离开启恢复',
    f'外塔血条与顶部比分框相距 {tower:.0f} px',
    '铁剑与疾行靴各抵 300 金，两处报价均为 150 金',
    '六格满包消耗疾行靴，影忍之足保留原槽位',
    '对手视角也能看到法师头顶的恢复预览',
    '机械师指挥仆从交战并分裂飞行器',
    f'仆从从背后折返攻击，水晶首笔扣血 {before-after:.1f}',
    '猴子主动蓄力并释放 W',
    '法师降到安全回溯阈值后施放 E',
    '同一时刻，防守方拖动小地图查看水晶后的两台仆从',
]
head=f"""<header><small>墨家机关道　/　UE 5.9　/　专服 PIE　/　1920 × 1080</small>
<h1>18　装备合成、恢复与英雄行为树</h1>
<p>6 场专项对局 <strong>{special} 项</strong>　历史回归 <strong>{regression} 项</strong>　另有布局检查 <strong>{report.counts['Layout']} 项</strong>。合计 <strong>{sum(report.counts.values())} 项</strong>，共 {sum(len(group) for group in report.frames.values())} 张实机原图。点击任一张可用左右键切换。</p></header>
<nav><a href="#shop">装备</a><a href="#heal">恢复</a><a href="#bot">对线与推进</a><a href="#qa">验证范围</a><a href="Checks.json">统计</a><a href="VoiceReport.json">双端音频</a></nav>
<h2 id="shop">01　买入、合成与出售</h2>
<p>镜头记录玩家点击商店时的实际报价。战神之靴付差价 150 金，卖出按全价的 70% 返还 525 金。影忍之足只抵扣一双疾行靴时补 430 金，卖出返还 511 金。满包同时持有布甲和疾行靴则补 150 金，合成后空出一格。</p>"""
body=head+report.gallery('Special',captions,[5,0,6])
body+=f"""<h2 id="heal">02　血条的右端保持在目标血量</h2>
<p>法师生命从 300 / 600 上升至 342 / 600 时，待恢复量由 168 变为 126，目标线仍在 468。另取原图 55% 和 73% 处的颜色，主控头顶、底栏和对方视角都能看到薄荷绿。主控底栏 55% 处从 RGB {report.colors['hud']['at55']} 回到 {report.colors['hudAfter']['at55']}。另一组测试实测四次恢复，验证小兵和野怪伤害不打断、移动不中断、满血仍回蓝，以及敌方建筑、召唤物、死亡和结算的清理路径。</p>"""
body+=report.gallery('Special',captions,[1,7,2])
body+=f"""<h2 id="bot">03　三个角色各跑一场单人对局</h2>
<p>玩家只控制蓝方。红方使用正式英雄黑板和行为树。专项检查自动合成、恢复、血包、两者都不可用时回城、无兵线时避开两种建筑、补刀、远程走位与角色技能。机械师在安全位置回城耗时 {duration:.3f} 秒，距红方出生点的平面误差 {error:.2f} 厘米。建筑场景从真实相机投影定位潜在遮挡。</p>"""
body+=report.gallery('Special',captions,[3,8,10,11,4,9,12])
body+=f"""<h2 id="qa">验证范围与返工</h2>
<p>测试用编辑器工具设置起始位置和生命，在临时经济配置中暂停被动收入。按键、交易、技能命中、AI 决策、伤害和网络复制使用实际游戏逻辑。为单独验证水晶背后的寻路，脚本等敌方整波小兵生成并清场，再通过 W 投放。历史兵线测试另行覆盖有兵推进。</p>
<p>首轮发现根节点选错黑板、主控 HUD 漏接 Pawn 复制通知、连续普攻挤掉远程走位窗口。修正绑定和后摇处理后重新运行，另加深血条底色，给塔血条留出边距。生命上限增加时，拖尾按绝对生命重算，避免把购买装备表现成受伤。法师回溯时的治疗飘字曾被印记挡住，飘字生成时改为避开可见血条和标记，并在实机里测量两个控件的实际绘制位置。密集推塔时的伤害数字还需避开头顶比分框，排布时预估上浮终点，镜头移动后按视口边界修正，在 <a href="../Phase18_Regression14/P14_04_MinionAndMech_NoStuck.png">Phase 14 的拥挤场景</a>复查实际绘制坐标。</p>
<p>水晶背后的仆从原先已经找对目标，却被装饰骨骼网格挡在近战射程外约 9 厘米。两侧现由原有建筑胶囊与静态阻挡体负责碰撞。猴子机器人也将落点收在目标前方，使目标处于矩形命中区内。两项都核对了实际扣血。</p>
<p>一轮历史推进在两只仆从到期自爆时观察到水晶扣血 178.67，判定失败。复测记录自爆前一帧接近水晶的仆从，若它们恰好消失，只更新计血起点。成功还要求存活的原队成员在 730 cm 内、黑板锁定该建筑、攻击计数增加且建筑继续扣血。没有延长仆从寿命、移动队伍或放宽 23 秒时限。</p>
<p>2A1A3A 相邻命中间隔为 {'、'.join(map(str,report.gaps))} 秒。音频记录含 {len(report.voices['counts'])} 种声音，共 {len(report.voices['events'])} 次客户端请求。</p>
<details><summary>界面布局 · 10 张</summary>{report.gallery('Layout')}</details>"""
report.save(body+report.archive())
