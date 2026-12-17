"""Fail closed on missing/inconsistent PIE evidence before publishing the Phase 17 gallery."""
from pathlib import Path
from html import escape
import ast,json,re,struct,subprocess,sys

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase17_Verification'
markers={'Bind17':'PHASE17 ASSEMBLY PASS','Readback17':'PHASE17 READBACK PASS',
         'Special':'PHASE17 PIE PASS 3/3',
         'EditorBuild':'Result: Succeeded','Audit':'Violations = 0','Startup':'EDITOR STARTUP PASS',
         'Action':'PHASE16 ANIM PASS 7/7','Audio':'PHASE15 PIE PASS 3/3','Combat':'PHASE14 COMBAT PASS 3/3',
         'Feel':'PHASE13 FEEL PASS 4/4','Polish':'PHASE12 POLISH PASS 5/5','Overhaul':'PHASE11 OVERHAUL PASS 7/7',
         'Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
cases={'Special':(3,47),'Action':(1,43),'Audio':(3,45),'Combat':(3,47),'Feel':(4,71),'Polish':(5,121),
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

assert ds>=1
for marker in ('BB_MobaNeutral BT_MobaNeutralCreep','BB_MobaMinion BT_MobaLaneMinion','PatienceProgressBar'):
    assert marker in logs['Readback17'],marker
for token in ('lane BT running','tower then nexus','continuous replicated drain','back at original spawn',
              'single full damage BasicAttack','single full damage SkillW','W stops short of tower','bridge edge blocks hero'):
    assert 'CHECK PASS '+token in logs['Special'],token
live=json.loads((out.parent/'Phase17_Regression16/Live16.json').read_text())
assert live['Leap']['first']<.06 and not live['Leap']['backsteps']
for name in ('Leap','Advance'):
    ground=live[name]['ground']
    assert len(ground)==10 and not any(map(any,ground))
paths={k:ast.literal_eval(s) for k,s in re.findall(r'P17 LANE (\w+) (\[.*\])',logs['Special'])}
assert len(paths)>=4 and any('Mech' in k for k in paths)
for name,path in paths.items():
    assert len(path)>5 and all(x<=y for x,y in zip(path,path[1:])),name
samples=ast.literal_eval(re.search(r'P17 PATIENCE (.*)',logs['Special']).group(1))
assert samples[-1][1:3]==(0,0) and any(0<p<.5 for _,_,p,_ in samples)
special=logs['Special']
for kind in ['WidgetComponent','AudioComponent']:
    assert 'CHECK PASS server zero '+kind+' []' in special
damage=[float(a)-float(b) for a,b in re.findall(r'CHECK PASS real wave damage \w+ \(([\d.]+), ([\d.]+)\)',special)]
assert len(damage)==2 and min(damage)>0
dist=float(re.search(r'CHECK PASS back at original spawn with full health and mana \(([\d.]+),',special).group(1))
assert dist<70
hits=re.findall(r'CHECK PASS single full damage \w+ \[([\d.]+)\]',special)
assert list(map(float,hits))==[135,260]
html=["""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width, initial-scale=1">
<title>Phase 17 · 行为树与碰撞验收</title><style>
body{background:#101922;color:#e2ecf0;font:16px/1.7 system-ui;margin:4vw}h1,h2{color:#ffd08a}
a{color:#96ddd9;text-decoration:none}ul{padding:0}li{display:inline-block;padding:4px 14px;background:#1e303f;margin:3px}
section{display:grid;gap:18px;grid-template-columns:repeat(auto-fit,minmax(min(440px,100%),1fr))}
img{display:block;width:100%;border-radius:6px;margin-bottom:6px}a:hover{color:#fff}
</style><small>MOBADEMO　 /　 UE 5.9　 /　 双客户端专服 PIE</small><h1>Phase 17　行为树、野怪耐心与碰撞</h1>"""]
html.append(f'<p>专项 {counts["Special"]} 项　历史回归 {sum(counts.values())-counts["Special"]} 项</p>')
html.append(f'<p>2A1A3A 间隔 {gaps} 秒　音频组件创建请求 {len(voices["events"])} 次</p>')
html.append(f'<p>客户端 {sounds} 种音效　专服 {ds} 次音频组件检查均为零</p>')
html.append(f'<p>兵线首次造成外塔掉血 {damage[0]:.1f}，水晶掉血 {damage[1]:.1f}。清兵和外塔补刀由测试脚本完成，清兵后没有传送单位。</p>')
html.append(f'<p>河蟹满血归位时距初始出生点 {dist:.1f} cm。六耳穿过六只小兵，强化普攻和 W 对目标各命中一次，伤害为 {hits[0]} 和 {hits[1]}。</p>')
html.append('<nav>'+ '　'.join(f'<a href="#phase{i}">Phase {i}</a>' for i in range(17,10,-1))+'</nav>')
html.append('<details open><summary>清兵后沿中路推进的 X 坐标，单位为厘米</summary>')
for k,v in paths.items():
    html.append(f'<div>{escape(k)}　{v[0]} → {v[-1]}　共 {len(v)} 次采样</div>')
html.append('</details><details><summary>河蟹耐心衰减 · 点击查看服务器与客户端采样</summary>')
html.append('<table><tr><th>秒</th><th>服务器耐心</th><th>客户端进度</th><th>距出生点 cm</th></tr>')
for t,a,b,d in samples:
    html.append(f'<tr><td>{t}</td><td>{a:.1%}</td><td><meter min="0" max="1" value="{b}"></meter> {b:.1%}</td><td>{d}</td></tr>')
html.append('</table></details>')
html.append('<ul>'+''.join(links)+'</ul>')
titles=['清兵后向外塔推进','摧毁外塔后攻击水晶','河蟹耐心衰减','回到出生点','强化普攻穿兵重砸','W 穿兵跃砸']
images=0
for phase,key,num in [(17,'Special',6),(16,'Action',23),(15,'Audio',1),(14,'Combat',9),(13,'Feel',14),(12,'Polish',26),(11,'Overhaul',22)]:
    folder=out if phase==17 else out.parent/f'Phase17_Regression{phase}'
    files=sorted(folder.glob('P*.png'))
    assert len(files)==num,(key,len(files))
    html.append(f'<h2 id="phase{phase}">Phase {phase}</h2><section>')
    for i,file in enumerate(files):
        with file.open('rb') as f:
            assert struct.unpack('>II',f.read(24)[16:24])==(1920,1080),file
            f.seek(-12,2)
            assert f.read()==bytes.fromhex('0000000049454e44ae426082')
        assert f'PHASE{phase} FRAME {file.stem} 1920x1080' in logs[key],file
        images+=1
        url='../'+file.relative_to(out.parent).as_posix()
        caption=titles[i] if phase==17 else file.stem
        html.append(f'<a href="{url}"><img loading="lazy" alt="{escape(caption)}" src="{url}">{escape(caption)}</a>')
    html.append('</section>')
(out/'index.html').write_text('\n'.join(html)+'</html>',encoding='utf8')
print('PHASE17 REPORT PASS',counts,gaps,images)
