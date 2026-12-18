"""Compare the original 1080p PNGs. Require independent asset loads and the release build's regressions."""
from html import escape
from MobaGate import Evidence,ROOT,read_log
from VisualGate19 import visual,visual_lifecycle
import json,hashlib,re

report=Evidence(19)
out=report.out
for name,script in [('Weapons','ARMS PASS 3/3'),('Slash','SLASH PASS 12/12'),('Impact','IMPACT PASS 3/3')]:
    key='Readback'+name
    report.inspect(key,'PHASE19 '+script)
    assert (out/(key+'.log')).stat().st_mtime>=report.build_time
before=out/'Before.json'
assert hashlib.sha256(before.read_bytes()).hexdigest().upper()=='E161630922A84E37FFDB2B1BF4E5E871012355F7A22858774DE388FE93E934E1'
baseline=json.loads(before.read_text(encoding='utf-8-sig'))
first=report.inspect('Before','PHASE19 BEFORE PASS 24/24')
before_frames=report.images('Before',19,24,out/'Before')
assert len(re.findall(r'MOBA3 PIE FINISHED \(\d+, 0\)',first))==3
first_pass=out/'Round1/Visual19.json'
assert hashlib.sha256(first_pass.read_bytes()).hexdigest()=='766ee43d3679c3897fede53e54cb0c3e2375b82171812eb01a0f6193034f3740'
r1=visual(report,'Round1',earlier=True)
r2=visual(report,'Round2')
for p in before_frames:
    k=p.stem[4:]
    row=baseline[k]
    assert hashlib.sha256(p.read_bytes()).hexdigest()==row['sha256']
    for current in r1,r2:
        actual=current['frames'][k]
        assert row['boom']==actual['boom'] and row['distance']==actual['distance']
        assert actual['sha256']!=row['sha256']
visual_lifecycle(report)
control=out.parent/'ReleaseWork/Phase19History/PreBurst/BurstControl.log'
contrast=''
if control.is_file():
    baseline_burst=read_log(control)
    assert 'P19 BURST hits=12 feedback=[(2, 2), (2, 2)]' in baseline_burst
    assert 'P19 CONTROL COMPLETE' in baseline_burst and 'CHECK FAIL' not in baseline_burst
    contrast=('<p>同一目标、同一帧内结算 12 次伤害。'
              '<a href="../ReleaseWork/Phase19History/PreBurst/BurstControl.log">原设置的对照实验</a>中两端各仅收到 2 次表现。'
              '上限改为 12 后，两端各出现 12 个爆点和 12 个独立数字。'
              '这些瞬时通知在丢包时仍可能缺失，生命和伤害以服务端为准。</p>')
report.craft('Craft')
report.inspect('Layout','MOBA UI LAYOUT PASS 10/10',1,64)
report.images('Layout','UI',10)
regression=report.regressions()+report.counts['Craft']

titles=["海诺 · 远程握杖","海诺 · 御风悬停","海诺 · 星盘发射","海诺 · 远程 Q 光矛","海诺 · W 折跃","海诺 · 近战命刃","海诺 · 近战反扫","海诺 · 近战 Q 旋击","海诺 · E 时空穹顶","六耳 · 普攻 A","六耳 · 普攻 B","六耳 · 普攻 C","六耳 · 强化跃砸","六耳 · Q 棍气与石脊","六耳 · W 立棍","六耳 · W 十字落击","六耳 · E 擎天巨棒","米莱狄 · 紫金权杖","米莱狄 · 普攻脉冲","米莱狄 · Q 飞行器扫描","米莱狄 · W 空投","米莱狄 · 仆从狂暴","米莱狄 · E 磁场蓄力","米莱狄 · E 奇点内爆"]
extra={"D_Traverse":"海诺 · 折跃末段","D_Run":"海诺 · 近战跑动","D_Critical":"海诺 · 顺扫暴击","D_SpearHit":"海诺 · 远程 B 命中","D_Leap":"六耳 · 强普腾跃","D_Advance":"六耳 · W 下落","D_Heat0":"六耳 · 0 心能","D_Heat30":"六耳 · 30 心能","D_Heat60":"六耳 · 60 心能","D_Pulse":"米莱狄 · 脉冲中段","D_Split":"米莱狄 · 子机分离","D_Merge":"米莱狄 · 机翼合并","D_Release":"米莱狄 · 奇点释放","D_CommandC":"米莱狄 · 第三次号令"}
sheet=(ROOT/'Docs/Phase19/Visual_Reference_And_Scorecard.md').read_text(encoding='utf8')
def notes19(heading):
    block=sheet.split(heading,1)[1].split('\n##',1)[0]
    lines=re.findall(r'^\| (\d{2}) [^|]+\| ([^|]+) \|$',block,re.M)
    assert [int(x) for x,_ in lines]==list(range(1,25))
    return [escape(caption) for _,caption in lines]
notes={'Before':notes19('## 改造前实拍'),'Round2':notes19('## Round 2 · ')}
scores=[]
for line in sheet.split('## 六维复评结果')[-1].splitlines():
    if re.match(r'\| D[1-6] ',line):
        label,maximum,before,s1,s2=[s.strip() for s in line.split('|')[1:6]]
        scores.append((label,*map(float,[maximum,before,s1,s2])))
assert len(scores)==6 and all(row[-1]/row[1]>=.85 for row in scores)
totals=list(map(sum,zip(*(s[1:] for s in scores))))
assert [row[0][:2] for row in scores]==[f'D{i}' for i in range(1,7)]
assert [row[1] for row in scores]==[20,20,20,15,15,10]
assert all(0<=s<=row[1] for row in scores for s in row[2:])
assert totals[:3]==[100,37,79.5] and totals[-1]>=88
scoretable='<table><thead><tr><th>自评维度</th><th>满分</th><th>基线</th><th>首轮</th><th>终评</th></tr></thead><tbody>'
for title,*values in scores+[('合计',*totals)]:
    scoretable+='<tr><td>'+title+'</td>'+''.join(f'<td>{x:g}</td>' for x in values)+'</tr>'
scoretable+='</tbody></table>'
peaks=[p for row in r2['measures'].values() for p in row['peaks']]
maximum=max(p['ms'] for p in peaks)
mark=max(m['error_ms'] for m in r2['compressed'].values())
grip=[max(entry['max_grip'] for entry in r2['measures'][hero]['grip'].values()) for hero in ['ocean19','queen19']]
body=f"""<style>
.comparison{{display:grid;grid-template-columns:repeat(2,minmax(0,1fr));gap:14px;margin-top:20px}}
header small span,strong,.measure{{white-space:nowrap}}
@media(max-width:520px){{header small span{{display:block}}}}
.comparison h3{{grid-column:1/-1;margin:12px 0 0;font-weight:550;color:#eac287}}
.comparison a{{overflow-wrap:anywhere;color:#c6d9e0}}
.comparison b{{color:#91e0d7;font-weight:600;margin-right:.85em}}
.comparison a:hover b{{color:white}}
.comparison img{{aspect-ratio:16/9;object-fit:contain}}
tbody tr:last-child{{color:#ffdf9f;font-weight:700}}table td:not(:first-child),table th:not(:first-child){{text-align:right}}
.report{{display:grid;grid-template-columns:minmax(0,1fr) minmax(0,1fr);gap:4vw}}
@media(max-width:880px){{.report{{grid-template-columns:1fr;gap:0}}.comparison{{grid-template-columns:1fr}}td,th{{padding:7px 3px}}table{{font-size:14px}}}}
</style>
<header><small>MOBADEMO　/　19　　UE 5.9　<span>专服 · 双客户端</span></small>
<h1>同一场地，三种出手</h1>
<nav><a href="#ocean">海诺</a><a href="#staff">心魔六耳</a><a href="#queen">米莱狄</a><a href="#extra">动作细节</a><a href="#review">首轮记录</a><a href="#checks">复测</a></nav></header>
<div class="report"><div>
<h2>从 {totals[1]:g} 到 {totals[3]:g} 分</h2>
<p>两轮评分来自逐张对照。沿用基线的场景、镜头角度和臂长，按同一动作节点触发。角色的位移、手势、飘字与命中振动会造成帧间差异。点击可查看 1920 × 1080 原图，用左右键切换。</p>
<p>终测的 16 种动作中，平台压缩采样偏差最大 <strong>{mark:.3f} ms</strong>，实机播放最大 <strong>{maximum:.3f} ms</strong>。主控与观察两端，腕骨到握点至多为海诺 <span class="measure">{grip[0]:.2f} cm</span>、米莱狄 <span class="measure">{grip[1]:.2f} cm</span>。</p>
<a href="../../Docs/Phase19/Visual_Reference_And_Scorecard.md">评分依据及返工记录 ↗</a></div>
<div><h2>六项逐轮自评</h2>{scoretable}</div></div>"""
for anchor,title,group in [('ocean','海诺 · 神杖与星轨',range(9)),('staff','心魔六耳 · 棍影与震地',range(9,17)),('queen','米莱狄 · 号令与电弧',range(17,24))]:
    body+=f'<h2 id="{anchor}">{title}</h2><section class="comparison">'
    for i in group:
        body+=f'<h3 id="shot{i+1:02d}">{i+1:02d}　{titles[i]}</h3>'
        for key,label in [('Before','改造前'),('Round2','精修后')]:
            name=report.frames[key][i].name
            assert name==before_frames[i].name
            path=key+'/'+name
            body+=f'<a href="{path}"><img loading="lazy" src="{path}" alt="{label} · {escape(titles[i])}" width="1920" height="1080"><b>{label}</b>{notes[key][i]}</a>'
    body+='</section>'
body+='<h2 id="extra">连续动作的其他时刻</h2>'
def secondary(key):
    items=report.frames[key]
    return report.gallery(key,[extra[f.stem[3:]] for f in items],[next(i for i,v in enumerate(items) if v.stem[3:]==k) for k in extra])
body+=secondary('Round2Extra')
body+=f"""<h2 id="review">首轮记录</h2>
<details><summary>首轮 24 个对照机位及 14 张补拍</summary>{report.gallery('Round1',titles)}{secondary('Round1Extra')}</details>
<h2 id="checks">最终构建与门禁</h2>
<p>视觉专项 {report.counts['Round2']} 项，武器生命周期与并发受击 {report.counts['Lifetime']} 项，首次受击贴花 {report.counts['Contact']} 项，历史回归 {regression} 项，布局 {report.counts['Layout']} 项，共 <strong>{sum(report.counts.values())} 项</strong>。基线和首轮另列，不计入最终构建的通过数。观察端只在目标可见时测握持。回溯与二段指挥是动作节拍，另 14 项以实际战斗通知为准。</p>
<nav><a href="Checks.json">统计</a><a href="Before.json">基线镜头</a><a href="Round1/Visual19.json">首轮实测</a><a href="Round2/Visual19.json">终评实测</a><a href="VoiceReport.json">双端音频</a></nav>
<details><summary>同帧十二次受击 · 双端飘字逐笔核对及上沿血条避让</summary>
{contrast}
{report.gallery('Lifetime',['专服同帧应用 12 个 GE，两个客户端各自核对 21 到 32 的数值','普通俯视镜头下，敌方名字与头顶血条让开计分栏'])}</details>
<details><summary>首次普攻、再次普攻、Q · 每次连续 8 帧</summary>
<p>双端确认原贴花和粒子仍在，另在 24 张攻击端原图的接触区按同一色域核查绿色方块。</p>
{report.gallery('Contact',order=sorted(range(24),key=lambda i:['Strike','Repeat','Sunk'].index(report.frames['Contact'][i].stem.split('_')[1])))}</details>
<details><summary>Phase 18 · {report.counts['Craft']} 项</summary>{report.gallery('Craft')}</details>
<details><summary>布局 · 10 张</summary>{report.gallery('Layout')}</details>"""
report.save(body+report.archive())
