"""Verify saved PIE results and build a local, linked gallery. Run after RunPhase.ps1 14."""
from pathlib import Path
import re
import struct
from html import escape

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase14_Verification'
markers={'Anim':'PHASE14 COMBO PASS','Indicators':'PHASE14 INDICATORS PASS 18/18',
         'Defense':'PHASE14 DEFENSE PASS Red','Map':'PHASE14 NAV PASS 46/46',
         'EditorBuild':'Result: Succeeded','Audit':'Violations = 0','Startup':'EDITOR STARTUP PASS',
         'Combat':'PHASE14 COMBAT PASS 3/3','Feel':'PHASE13 FEEL PASS 4/4','Polish':'PHASE12 POLISH PASS 5/5',
         'Overhaul':'PHASE11 OVERHAUL PASS 7/7','Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
cases={'Combat':3,'Feel':4,'Polish':5,'Overhaul':4,'Core':7,'Keyboard':1}
html=["""<!doctype html><html lang="zh"><meta charset="utf-8"><title>Phase 14 实战验收</title>
<style>body{background:#071522;color:#f5f2e9;font:17px/1.6 system-ui;margin:4% auto;width:min(92%,1240px)}
h1,h2{color:#ffbc5e}a{color:#8fd1ff}ul{columns:2}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,480px),1fr));gap:24px}
img{width:100%;display:block}figure{margin:0}figcaption{font-size:15px;margin-top:8px}pre{overflow:auto}</style>
<h1>墨家机关道 · Phase 14</h1><p>UE 5.9 · 双客户端 PIE · 1920 × 1080</p><ul>"""]
total=0
for key,marker in markers.items():
    buf=(out/(key+'.log')).read_bytes()
    log=buf.decode('utf-16' if buf.startswith(b'\xff\xfe') else 'utf8',errors='replace')
    assert marker in log,key
    assert not re.search(r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Failed to compile Material|Blueprint Runtime Error',log),key
    if key=='Defense':assert 'PHASE14 DEFENSE PASS Blue' in log
    if key=='EditorBuild':assert not re.search('C4996|deprecated|error [A-Z]+[0-9]+:',log,re.I)
    if key in cases:
        counts=[int(v) for v in re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)]
        assert len(counts)==cases[key] and sum(counts)==log.count('MOBA3 CHECK PASS'),(key,counts)
        minimum={'Combat':47,'Feel':71,'Polish':121,'Overhaul':70,'Core':149,'Keyboard':58}
        assert sum(counts)>=minimum[key],(key,counts)
        marker+=f' · {sum(counts)} 项'
        total+=sum(counts)
    if key=='Keyboard':
        for side in ('Blue','Red'):
            assert f"MOBA3 CHECK PASS {side} ManualStrike ['F']" in log
    if key=='Polish':
        for event in ['LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Milady_Launch']:
            assert 'Authoritative montage contact AM12_'+event in log,event
    if key=='Combat':
        assert log.count('MOBA3 CHECK PASS projected landing before turret blocker')==2
        assert log.count('MOBA3 CHECK PASS landing cross at near short edge')==4
        assert log.count('MOBA3 CHECK PASS two high damage projectile impacts')==2
        hits=re.findall(r'P14 HIT .*',log)
        assert len(hits)==6
        for text in ['landing cross at near short edge','no backswing damage','landing at contact','no automatic enhanced','domain excludes','invading minion','tower no stalled','nexus no stalled']:
            assert text in log,text
    html.append(f'<li><a href="{key}.log">{key}</a> · {marker}</li>')
    print(key,marker)
html.append(f'</ul><h2>实战检查共 {total} 项</h2><pre>'+escape(chr(10).join(hits))+'</pre>')
notes={
    "P14_01_LiuEr_W_LandingRing_And_CobaltIndicators": "W 近跳。虚线从竖棍指向十字，落脚环压在矩形近边正中，目标位于前劈范围内。披风挡住部分脚部。",
    "P14_02_LiuEr_2A1A3A_ComboFlow": "连招第 5 击。可见 161、135、420 三个飘字与受击闪白，完整六击见日志。",
    "P14_03_Nexus_CounterAttack": "红水晶锁定法师。红线与警戒圈清晰，顶部被画幅截去。绿色数字来自测试补血。",
    "P14_04_MinionAndMech_NoStuck": "两波友军由草边推进，五只机械仆从沿塔座分散，最外侧小兵部分被草丛遮挡。",
    "P14_01_Hainuo_Cobalt": "法师 Q 的窄长钴蓝轮廓在亮石板上清晰，尽头与敌人血条略有重叠。",
    "P14_01_Milady_Cobalt": "机械师 Q 保持单箭头，填充下仍能看到石板纹路。",
    "P14_03_Blue_Nexus": "蓝水晶反击猴子。能看到光弹命中，弹光盖住一部分锁定线，警戒圈下缘在画幅外。",
    "P14_04_Nexus_Approach": "外塔倒塌后水晶转火小兵。红线、在途光弹与六只推进单位可见。",
    "P14_01_LiuEr_W_Forward": "W 远跳。矩形近边跟着落脚环前移，路径中的敌人处于身后。较大的金色虚线圈是强化普攻索敌范围。"
}
for phase,count in [(14,9),(13,14),(12,26),(11,22)]:
    directory=out if phase==14 else out.parent/f'Phase14_Regression{phase}'
    paths=sorted(directory.glob(f'P{phase}_*.png'))
    assert len(paths)==count,(phase,len(paths))
    html.append(f'<h2>Phase {phase} · {count} 张</h2><section>')
    for p in paths:
        with p.open('rb') as f:
            assert struct.unpack('>II',f.read(24)[16:24])==(1920,1080),p
            f.seek(-12,2)
            assert f.read()==bytes.fromhex('0000000049454e44ae426082')
        url=p.name if directory==out else '../'+directory.name+'/'+p.name
        caption=escape(notes.get(p.stem,p.stem.replace('_',' ')))
        html.append(f'<figure><a href="{url}"><img src="{url}" alt="{caption}" loading="lazy"></a><figcaption>{caption}</figcaption></figure>')
    html.append('</section>')
(out/'index.html').write_text(chr(10).join(html),encoding='utf8')
print('Phase 14 verified',total)
