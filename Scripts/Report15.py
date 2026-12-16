"""Verify saved PIE results and build a local, linked gallery. Run after RunPhase.ps1 15."""
from pathlib import Path
import hashlib
import subprocess
import sys
import json
import wave as pcm
from array import array
import re
import struct
from html import escape

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase15_Verification'
from Audio15Catalog import catalog,variants
runtime=root/'Source/MobaDemo'
soft=0
for header in runtime.rglob('*.h'):
    for field in re.findall(r'UPROPERTY\s*\(.*?\)\s*([^;]+);',header.read_text(encoding='utf-8-sig'),re.S):
        if re.search(r'\bUSound(?:Base|Wave|Cue)\b',field):
            assert re.search(r'TSoftObjectPtr<\s*(?:class )?USoundBase\s*>',field),(header,field)
            soft+=1
assert soft>=20,soft
controller=(runtime/'Private/Framework/MobaPlayerController.cpp').read_text(encoding='utf8')
assert not re.search('LiuEr|Hainuo|Milady',controller)
for cpp in runtime.rglob('*.cpp'):
    if cpp.stem!='MobaBattleAudio':
        assert not re.search(r'UGameplayStatics::(?:Play|Spawn)Sound',cpp.read_text(encoding='utf8')),cpp
print('Runtime soft audio fields',soft)
markers={'Bind':'PHASE15 AUDIO BINDINGS PASS','Audio':'PHASE15 PIE PASS 3/3',
         'EditorBuild':'Result: Succeeded','Audit':'Violations = 0','Startup':'EDITOR STARTUP PASS',
         'Combat':'PHASE14 COMBAT PASS 3/3','Feel':'PHASE13 FEEL PASS 4/4','Polish':'PHASE12 POLISH PASS 5/5',
         'Overhaul':'PHASE11 OVERHAUL PASS 7/7','Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
cases={'Audio':3,'Combat':3,'Feel':4,'Polish':5,'Overhaul':4,'Core':7,'Keyboard':1}
html=["""<!doctype html><html lang="zh"><meta charset="utf-8"><title>Phase 15 实战验收</title>
<style>body{background:#071522;color:#f5f2e9;font:17px/1.6 system-ui;margin:4% auto;width:min(92%,1240px)}
h1,h2{color:#ffbc5e}a{color:#8fd1ff}ul{columns:2}section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,480px),1fr));gap:24px}
img{width:100%;display:block}figure{margin:0}figcaption{font-size:15px;margin-top:8px}pre{overflow:auto}</style>
<h1>墨家机关道 · Phase 15</h1><p>UE 5.9 · 双客户端 PIE · 1920 × 1080</p><ul>"""]
total=0
for key,marker in markers.items():
    buf=(out/(key+'.log')).read_bytes()
    log=buf.decode('utf-16' if buf.startswith(b'\xff\xfe') else 'utf8',errors='replace')
    assert marker in log,key
    assert not re.search(r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Failed to compile Material|Blueprint Runtime Error',log),key
    if key=='EditorBuild':assert not re.search('C4996|deprecated|error [A-Z]+[0-9]+:',log,re.I)
    if key in cases:
        counts=[int(v) for v in re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)]
        assert len(counts)==cases[key] and sum(counts)==log.count('MOBA3 CHECK PASS'),(key,counts)
        minimum={'Audio':32,'Combat':47,'Feel':71,'Polish':121,'Overhaul':70,'Core':149,'Keyboard':58}
        assert sum(counts)>=minimum[key],(key,counts)
        marker+=f' · {sum(counts)} 项'
        total+=sum(counts)
    if key=='Audio':
        for verdict in ['PHASE15 GRAPHS PASS 70 cues 177 waves','PHASE15 AUDIO BINDINGS PASS',
                        'PHASE15 NO LEGACY BINDINGS','held pose uses skinned cape','dismount restores simulated cloth',
                        'charge retired','dome bed retired','five replicated live mechs']:
            assert verdict in log,verdict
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

subprocess.run([sys.executable,str(root/'Scripts/Verify15Voices.py'),str(out/'Audio.log')],check=True)
wave=json.loads((out/'AudioReport.json').read_text())
voices=json.loads((out/'VoiceReport.json').read_text())
assert wave['errors']==[] and wave['waves']==177 and wave['cues']==70
assert len(wave['measurements'])==sum(len(variants(k)) for k in catalog)
def frame(path):
    raw=path.read_bytes()
    assert raw.startswith(b'\x89PNG') and raw.endswith(bytes.fromhex('0000000049454e44ae426082')),path
    assert struct.unpack('>II',raw[16:24])==(1920,1080),path
pic='P15_01_LiuEr_PoleStand_CleanCloth.png'
frame(out/pic)
for n,count in [(14,9),(13,14),(12,26),(11,22)]:
    group=list((out.parent/f'Phase15_Regression{n}').glob('*.png'))
    assert len(group)==count,(n,len(group))
    for path in group:frame(path)
    print('Screenshots',n,len(group))
html.append(f"""</ul><h2>实战检查共 {total} 项</h2>
<p>双客户端 PIE 实测含角色技能、穿透反馈、草丛、金币、建筑锁定。五只已复制仆从的同帧请求由编辑器探针触发，读回音频线程接纳数。
<a href="VoiceReport.json">查看客户端事件记录</a>　<a href="AudioReport.json">查看逐条波形测量</a>　<a href="../../Docs/Audio_Licenses.md">来源和配方</a></p>
<h2>六耳 · 立棍蓄力</h2><a href="{pic}"><img src="{pic}" alt="立棍时的背部轮廓"></a>
<h2>音效试听</h2><p>70 组 · 177 条 48 kHz 单声道 PCM。此处为源文件试听，游戏运行时另有距离衰减、随机音高和并发限制。下方计数为本次专项触发的组件数，包含两端视角和并发探针。</p>
<style>details{{background:#122b40;padding:.7em;margin:.35em 0;border-radius:8px}}summary{{cursor:pointer}}audio{{height:32px;max-width:100%}}small{{color:#acc7db}}label{{display:grid;gap:3px;margin-top:.5em}}</style>""")
def waveform(path):
    with pcm.open(str(path)) as f:
        data=array('h',f.readframes(f.getnframes()))
    span=len(data)
    columns=[]
    for i in range(240):
        chunk=data[i*span//240:(i+1)*span//240]
        columns.append(f'M{i} {25-round(max(chunk)/1310)}V{25-round(min(chunk)/1310)}')
    return '<svg aria-hidden="true" viewBox="0 0 240 50"><path stroke="#61cfc6" d="'+''.join(columns)+'"/></svg>'

labels=dict(zip(catalog,"""
六耳·挥棍 六耳·跃起 六耳·强化落棍 六耳·横扫 六耳·碎石脊 六耳·立棍 六耳·悬停风声 六耳·跃砸 六耳·蓄势 六耳·擎天金箍
海诺·掷矛 海诺·法球 海诺·近战挥刃 海诺·双刃环斩 海诺·折跃 海诺·切双刃 海诺·切星杖 海诺·定锚 海诺·展开领域 海诺·星尘 海诺·回溯
米莱狄·脉冲 米莱狄·起飞 米莱狄·旋翼 米莱狄·分裂 米莱狄·合并 米莱狄·空投 米莱狄·着陆 米莱狄·锁止 米莱狄·震击 米莱狄·磁场蓄能 米莱狄·内爆
六耳·棍击 六耳·暴击 六耳·裂岩 海诺·标枪穿透 海诺·印记回响 海诺·法球命中 海诺·利刃命中 米莱狄·脉冲命中 米莱狄·激光 米莱狄·电磁命中 英雄倒地
塔与水晶·锁定警告 防御塔·发射 水晶·发射 炮弹命中 建筑受击 建筑倒塌
仆从出拳 仆从自爆 兵线与仆从·建筑命中 近战兵 远程兵 小兵命中 河蟹 草丛
选人 锁定英雄 买装 升级 冷却 缺蓝 回城 复活 击杀 一血 推进目标 胜利 失败
""".split(),strict=True))
html.append("""<style>svg{width:240px;max-width:100%}details[open]{display:grid;gap:12px}label{display:flex;gap:14px;align-items:center;flex-wrap:wrap}input{padding:.85em;border:1px solid #70adbb;background:#071522;color:white;width:90%;max-width:600px}</style>
<input type="search" placeholder="按英雄、动作或音效名筛选" aria-label="筛选音效" oninput="for(let d of document.querySelectorAll('details'))d.hidden=!d.textContent.toLowerCase().includes(this.value.trim().toLowerCase())">
<script>document.addEventListener('play',e=>{for(let a of document.querySelectorAll('audio'))if(a!==e.target)a.pause()},true)</script>""")
for bus in ('HeroCombat','CombatImpact','Structure','MinionAmbient','UI'):
    html.append(f'<h3>{bus}</h3>')
    for name,(track,_,length,_) in catalog.items():
        if track!=bus:continue
        html.append(f'<details><summary>{labels[name]} · {name}　<small>{length} s · 组件 {voices["counts"].get(name,0)}</small></summary>')
        for v in variants(name):
            path=root/'AudioSource15'/(v+'.wav')
            report=wave['measurements'][v]
            assert hashlib.sha256(path.read_bytes()).hexdigest()==report['sha256'],v
            html.append(f'<label>{v} · 峰值 {report["peak"]:.2f} dBFS · RMS {report["rms"]:.2f} dBFS{waveform(path)}<audio controls preload="none" src="../../AudioSource15/{v}.wav"></audio></label>')
        html.append('</details>')
html.append('<h2>Phase 14 连招回归</h2><pre>'+escape(chr(10).join(hits))+'</pre></html>')
(out/'index.html').write_text('\n'.join(html),encoding='utf8')
print('TOTAL',total)
