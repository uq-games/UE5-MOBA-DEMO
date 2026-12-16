"""Fail closed on missing/inconsistent PIE evidence before publishing the Phase 16 gallery."""
from pathlib import Path
from html import escape
import json,re,struct,subprocess,sys

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase16_Verification'
markers={'Profile':'PHASE16 PROFILE PASS','Anim':'PHASE16 FIT PASS 7/7',
         'EditorBuild':'Result: Succeeded','Audit':'Violations = 0','Startup':'EDITOR STARTUP PASS',
         'Action':'PHASE16 ANIM PASS 7/7','Audio':'PHASE15 PIE PASS 3/3','Combat':'PHASE14 COMBAT PASS 3/3',
         'Feel':'PHASE13 FEEL PASS 4/4','Polish':'PHASE12 POLISH PASS 5/5','Overhaul':'PHASE11 OVERHAUL PASS 7/7',
         'Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
cases={'Action':(1,43),'Audio':(3,45),'Combat':(3,47),'Feel':(4,71),'Polish':(5,121),
       'Overhaul':(4,70),'Core':(7,149),'Keyboard':(1,58)}
logs={}
counts={}
links=[]
def read(name):
    return json.loads((out/(name+'.json')).read_text(encoding='utf8'))
for key,marker in markers.items():
    buf=(out/(key+'.log')).read_bytes()
    log=logs[key]=buf.decode('utf-16' if buf.startswith(b'\xff\xfe') else 'utf8',errors='replace')
    assert marker in log,key
    assert not re.search(r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Failed to compile Material|Blueprint Runtime Error',log),key
    if key=='EditorBuild':assert not re.search('C4996|deprecated|error [A-Z]+[0-9]+:',log,re.I)
    if key in cases:
        n,minimum=cases[key]
        checks=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
        assert len(checks)==n and sum(checks)==log.count('MOBA3 CHECK PASS')>=minimum,(key,checks)
        counts[key]=sum(checks)
        marker+=f' · {sum(checks)} 项'
    links.append(f'<li><a href="{key}.log">{escape(marker)}</a></li>')
assert 'PHASE12 ANIM PASS 3/3' in logs['Anim']
assert 'PHASE16 FIT PASS 7/7' in logs['Action']
for v in ('predicted stage','confirmed stage'):
    assert logs['Action'].count('P16 '+v+' AM12_LiuEr_Leap')==1,v
assert 'P16 predicted stage AM12_LiuEr_Charge' not in logs['Action']
times=list(map(float,re.findall(r'P14 HIT \d t=([\d.]+)',logs['Combat'])))
gaps=[round(b-a,3) for a,b in zip(times,times[1:])]
assert len(times)==6 and max(gaps)<.50
assert logs['Combat'].count('CHECK PASS landing cross at near short edge')==4
for event in ['LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Milady_Launch']:
    assert 'Authoritative montage contact AM12_'+event in logs['Polish'],event
for side in ('Blue','Red'):
    assert f"MOBA3 CHECK PASS {side} ManualStrike ['F']" in logs['Keyboard']
subprocess.run([sys.executable,str(root/'Scripts/Verify15Voices.py'),str(out/'Audio.log')],check=True)
voices=read('VoiceReport')
sounds=len(voices['counts'])
assert sounds>=50,sounds
ds=logs['Audio'].count('CHECK PASS dedicated server has zero audio components')
clips=read('WukongAnimProfile')['clips']
fit,live=read('Fitted16'),read('Live16')
names=dict(AttackA='普攻 A · 横扫',AttackB='普攻 B · 回扫',AttackC='普攻 C · 斜劈',
           Leap='强化普攻 · 跃击',Cleave='Q · 劈砍',Advance='W · 立棍跃砸',Pillar='E · 擎天金箍')
assert 'CHECK PASS giant rim at planted grip' in logs['Action']
assert logs['Action'].count('cloth simulation restored')==7
assert live.keys()==names.keys()==fit.keys()
assert len(clips)>=170 and f'PROFILE PASS {len(clips)} sequences' in logs['Profile']
assert live['Leap']['first']<.06 and not live['Leap']['backsteps']
for key in ('Leap','Advance'):
    ground=live[key]['ground']
    assert len(ground)==10 and not any(map(any,ground))
pngs=set()
def picture(file,label):
    path=out/(file+'.png')
    with path.open('rb') as f:
        assert struct.unpack('>II',f.read(24)[16:24])==(1920,1080)
        f.seek(-12,2)
        assert f.read()==bytes.fromhex('0000000049454e44ae426082')
    assert 'PHASE16 FRAME '+file+' 1920x1080' in logs['Action']
    pngs.add(path)
    return f'<figure><a href="{path.name}"><img src="{path.name}" alt="{label}"></a><figcaption>{label}</figcaption></figure>'
historical=sum(counts.values())-counts['Action']
html=["""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>六耳动作验收 · 16</title>
<meta name="viewport" content="width=device-width,initial-scale=1">
<style>
body{background:#081421;color:#ecf1f7;font:16px/1.65 system-ui;margin:3% auto;width:min(94%,1660px)}
h1,h2,strong{color:#ffce80}h2{margin-top:2em}a{color:#87cffe}ul{columns:2}
section{display:grid;grid-template-columns:repeat(3,1fr);gap:14px}
img{display:block;width:100%}figure{margin:0}figcaption{font-size:14px;background:#17273a;padding:6px 12px}
table{border-collapse:collapse;width:100%}td,th{padding:5px 12px;border-bottom:1px solid #30425b;text-align:left}
article{overflow:auto}details{margin-top:2em}summary{cursor:pointer}p{max-width:95ch}
@media(max-width:900px){section{grid-template-columns:1fr}ul{columns:1}}
</style><body><header>MOBA DEMO　 /　 UE 5.9　 /　 墨家机关道　 /　 PHASE 16</header>
<h1>六耳动作验收</h1>""",
f"""<p>单进程 Dedicated Server 与两个客户端。七招专项 <strong>{counts['Action']} 项</strong>，历史回归 <strong>{historical} 项</strong>。
强化普攻输入至首次观察播放为 {live['Leap']['first']*1000:.1f} ms，确认后时间轴回跳 0 次。
跃击和 W 各取落地后连续 10 帧，三端 Airborne 均为假。</p>
<p>2A1A3A 命中间隔为 {' / '.join(f'{g:.3f}' for g in gaps)} 秒。双客户端记录 {sounds} 种声音，
共 {len(voices['events'])} 次音频组件创建请求。服务端 {ds} 次抽查均为零。</p>
<p>点击图片可查看 1920 × 1080 原图。时间为慢放实战中的游戏秒，逐帧采样主控端骨骼。
峰值按棍端前伸、下落或 E 的握点下降测量。投影角度取三个平面中最大的展开角，含旋转累计。</p>"""]
times={(k,p):t for k,p,t in re.findall(r'P16 FRAME (\w+) (\w+) target=[\d.]+ sample=([\d.]+)',logs['Action'])}
for key,label in names.items():
    row,data=fit[key],live[key]
    assert abs(float(times[key,'Impact'])-row['strike'])<=.03
    assert data['error']<=.03 and max(data['reach'],data['world_reach'])<data['limit']
    assert 'P16 LIVE '+key+' '+json.dumps(data) in logs['Action']
    html.append(f"""<h2>{label}</h2><p>{row['source']} → AS16_{key}　·　淡入 {row['blend'][0]*1000:.0f} ms　·　淡出 {row['blend'][1]*1000:.0f} ms<br>
    目标 {row['strike']:.3f} s　·　实测峰值 {data['peak_time']:.3f} s　·　峰值误差 {data['error']*1000:.1f} ms　·　棍端距网格原点 {data['reach']:.1f} cm　·　距角色中心 {data['world_reach']:.1f} cm　·　挥幅 {data['excursion']:.1f} cm</p><section>""")
    for p,cn in [('Windup','起手蓄势'),('Impact','命中峰值'),('Follow','随动收势')]:
        html.append(picture(f'P16_{key}_{p}',f'{cn}　{times[key,p]} s'))
    source_frames=[int(i) if int(i)==i else i for _,i in row['knots']]
    anchors=' ｜ '.join(f'{t:.3f} s → {frame} 帧' for (t,_),frame in zip(row['knots'],source_frames))
    html.append(f'</section><details><summary>查看原片时间映射</summary>{anchors}</details>')
html.append('<h2>立棍蓄力</h2>'+picture('P16_Charge','W · 保留 AS13_RMB_Evade_Pose_C'))
html.append('<h2>首次命中对照</h2><p>先实战完成普攻 A、B、C 各一次，随后在相同位置采集七招。这里保留首次命中，用于和上方第二轮普攻 A 对照。</p>'+picture('P16_FirstContact','本场第一次普攻 A 命中'))
diagnostic=out.parent/'Phase16_Diagnostics/Initial_A.png'
if diagnostic.is_file():
    html.append('<p>复核记录 · 较早一轮的 <a href="../Phase16_Diagnostics/Initial_A.png">首次普攻 A</a> 以及本次 Q 命中图中，目标脚下出现短暂浅绿色方片。随动图中已消失，原因尚未确定。</p>')
assert len(pngs)==23 and pngs==set(out.glob('*.png'))
html.append(f"""<h2>原库选片 · {len(clips)} 条</h2><p>下表列出只读原片的 30 Hz 轨迹统计。全片自动估计的峰值用于筛选。
最终命中点按选段和动作方向单独标定。Q 采用 LevelStart 第 78–98 帧，取第一次向前挥落。
Q_Slam 保留双手下砸，分别重定棍身角度和伸缩长度。Jog_Fwd 支撑脚推算偏角 {clips['Jog_Fwd']['jog']['stance_yaw_from_y']}°，保留前跑。</p>
<article><table><thead><tr><th>原片</th><th>选用</th><th>长度 s</th><th>最大距离 cm</th><th>蓄势 s</th><th>峰值 s</th><th>随动末 s</th><th>投影角 °</th><th>叠加 / 根运动</th></tr></thead><tbody>""")
for k,v in sorted(clips.items(),key=lambda item:(item[0] not in {c['source'] for c in fit.values()},item[0])):
    usage=' / '.join(a for a,c in fit.items() if c['source']==k) or ('前跑' if k=='Jog_Fwd' else '—')
    html.append(f"""<tr><td>{escape(k)}</td><td>{usage}</td><td>{v['play_length']:.3f}</td>
    <td>{v['max_reach_cm']:.1f}</td><td>{v['apex_time']:.3f}</td><td>{v['impact_time']:.3f}</td>
    <td>{v['follow_through_end']:.3f}</td><td>{v['swing_arc_deg']:.1f}</td><td>{int(v['additive'])} / {int(v['root_motion'])}</td></tr>""")
html.append('</tbody></table></article><h2>日志与数据</h2><ul>'+''.join(links)+'</ul>')
html.extend(f'<a href="{k}.json">{k}</a>　' for k in ('WukongAnimProfile','Fitted16','Live16','VoiceReport'))
(out/'index.html').write_text(''.join(html)+'</body></html>',encoding='utf8')
print('PHASE16 REPORT PASS',counts,historical,gaps,sounds,len(voices['events']),ds)
