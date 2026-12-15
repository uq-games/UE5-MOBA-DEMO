"""Offline evidence check. Render both galleries without modifying any viewport captures."""
from pathlib import Path
from html import escape
import re
import struct

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase12_Verification'
regression=out.parent/'Phase12_Regression11'
pc=(root/'Source/MobaDemo/Private/Framework/MobaPlayerController.cpp').read_text(encoding='utf-8-sig')
assert not re.search(r'Hainuo|Milady|LiuEr|#include "Hero/(?!MobaHeroDefinition|Common/)',pc,re.I)
runs={'Anim':'PHASE12 ANIM PASS 3/3','Indicators':'PHASE12 INDICATORS PASS 14/14',
      'Scheme':'PHASE12 UI PASS','Map':'PHASE11 MAP PASS 6/6','EditorBuild':'Result: Succeeded',
      'Audit9':'Violations = 0','Startup':'EDITOR STARTUP PASS','Polish':'PHASE12 POLISH PASS 5/5',
      'Overhaul':'PHASE11 OVERHAUL PASS 7/7','Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
links=[]
galleries=[]
def gallery(directory,names):
    result=[]
    assert len(names)==len(set(names))
    assert set(names)=={p.stem for p in directory.glob('*.png')}
    for name in sorted(names):
        path=directory/(name+'.png')
        with path.open('rb') as file:
            header=file.read(24)
        assert header[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',header[16:])==(1920,1080)
        url=path.name if directory==out else '../'+directory.name+'/'+path.name
        result.append(f'<figure><a href="{url}"><img loading="lazy" alt="{name}" src="{url}"></a><figcaption>{escape(name)}</figcaption></figure>')
    return '<main>'+''.join(result)+'</main>'
for k,m in runs.items():
    f=out/(k+('.txt' if k=='Audit9' else '.log'))
    raw=f.read_bytes()
    log=raw.decode('utf16' if raw.startswith(b'\xff\xfe') else 'utf8',errors='replace')
    assert m in log and not re.search(r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Failed to compile Material|Blueprint Runtime Error',log),k
    if k=='Anim':
        assert len(re.findall('P12 ACTION ',log))==24
        assert 'Q_Flip_Fwd' in log and 'RMB_Push' not in '\n'.join(
            line for line in log.splitlines() if 'P12 ACTION ' in line)
    if k=='Scheme':
        assert 'PHASE12 ART PASS 15/15' in log
    if k=='EditorBuild':
        assert not re.search('C4996|deprecated|弃用|error C[0-9]',log,re.I)
    if k=='Audit9':
        assert 'Controller hero specifics = 0' in log
    if k=='Startup':
        smoke=len(re.findall(r'LogAutomationTest: .*成功',log))
        assert smoke>=434 and 'locale=zh-CN' in log
        m+=f' · {smoke} 项'
    if k in ('Polish','Overhaul','Core','Keyboard'):
        counts=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
        assert len(counts)==dict(Polish=5,Overhaul=4,Core=7,Keyboard=1)[k]
        assert sum(counts)==log.count('MOBA3 CHECK PASS') and sum(counts)>=dict(Polish=121,Overhaul=70,Core=149,Keyboard=56)[k],(k,counts)
        m+=f' · {sum(counts)} 项'
    if k=='Polish':
        for hit in ('LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Hainuo_Spear','Hainuo_AttackA',
                    'Milady_Launch','Milady_Deploy','Milady_Overload'):
            assert 'Authoritative montage contact AM12_'+hit in log
        assert log.count('MOBA3 CHECK PASS bounded staff through ')==3
        assert 'MOBA3 CHECK PASS crab marker follows patrol' in log
        frames=re.findall(r'PHASE12 FRAME (P12_\w+) 1920x1080',log)
        assert len(frames)==26
        galleries.append('<h2>专项实机画面</h2>'+gallery(out,frames))
    if k=='Overhaul':
        frames=re.findall(r'PHASE11 FRAME (P11_\w+) 1920x1080',log)
        assert len(frames)==22
        galleries.append('<h2>Phase 11 回归画面</h2>'+gallery(regression,frames))
    print(k,m)
    links.append(f'<a href="{f.name}">{escape(m)}</a>')
html="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>墨家机关道 · Phase 12</title>
<style>body{background:#071421;color:#e1edf4;max-width:1460px;margin:4% auto;padding:0 4%;font:16px/1.6 system-ui}
h1,h2,figcaption{color:#edc98a}nav{display:flex;gap:12px 28px;flex-wrap:wrap}a{color:#7bd6ee}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,540px),1fr));gap:24px}
figure{margin:0}img{width:100%}figcaption{font-size:15px;overflow-wrap:anywhere}</style>
<h1>墨家机关道 · Phase 12</h1><p>UE 5.9 · PIE 专用服务器与两个客户端 · 1920 × 1080<br>
点击画面查看原图，点击测试结果打开日志。动作和指示器部分使用 0.32 倍速采样，命中和位移以服务端记录为准。</p><nav>"""
(out/'index.html').write_text(html+''.join(links)+'</nav>'+''.join(galleries)+'</html>',encoding='utf8')
