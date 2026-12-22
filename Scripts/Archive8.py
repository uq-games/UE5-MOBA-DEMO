"""Cross-check raw build/PIE logs against the Phase 7 baseline and archive Phase 8 evidence."""
from pathlib import Path
import re
import struct
from html import escape

project=Path(__file__).resolve().parents[1]
out=project/'Saved/Phase8_VFX_Verification'
def log(name):
    return (out/name).read_text(encoding='utf8',errors='replace')
build=log('EditorBuild.log')
assert 'Result: Succeeded' in build and not re.search(r'C4996|deprecated|error [A-Z]+\d+',build,re.I)
assert log('Audit.txt').endswith('Violations = 0')
assert 'PHASE8 READY 28 styles / 45 systems' in log('AssetAssembly.log')
assert 'PHASE8 INDICATORS READY' in log('IndicatorAssembly.log')
for file in ('IndicatorAssembly.log','AssetAssembly.log','Gallery.log','PIE.log'):
    assert not re.search('Fatal error:|Ensure condition failed|Failed to compile Material .*Blueprints/Presentation|LogBlueprint: Error|LogLinker: Warning:.*?/Game/Blueprints/',log(file)),file

def verify(file,expected,archive):
    raw=log(file)
    records=[]
    for name,n in expected.items():
        run=raw.rsplit('LogPython: CASE '+name+'\n',1)[1].split('LogPython: CASE ')[0]
        checks=[line.split('CHECK ',1)[1] for line in run.splitlines() if 'MOBA3 CHECK ' in line]
        assert len(checks)>=n and all(c.startswith('PASS ') for c in checks),name
        assert f'MOBA3 PIE FINISHED ({len(checks)}, 0)' in run,name
        records.extend([f'{name} ({len(checks)})',*checks,''])
    (out/archive).write_text('\n'.join(records),encoding='utf8')
    print(file,sum(line.startswith('PASS ') for line in records),'passed')

verify('PIE.log',dict(energy=19,vault=12,rush=33,home=10,fate=14,forms=24,caps=10,tower7=12,
    planes=16,army=16,field=18,tempo=12,rewards=13,vision=42,economy=42,rematch=50),'FinalChecks.txt')
assert 'PHASE7 RELOAD HeroCatalog 3 / startup 15 / GCN 6 / required references OK' in log('PIE.log')
gallery=log('Gallery.log')
assert 'PHASE8 AUDIT PASS 28 styles 20 decals 45 systems' in gallery
assert 'PHASE8 GALLERY PASS 16/16' in gallery
verify('Gallery.log',dict(sun8=28,sea8=25,tower8=9,volt8=24,mech8=17),'VisualChecks.txt')
spec=(project/'Docs/Phase8/Phase8_Reference_VFX_And_Indicator_Spec.md').read_text(encoding='utf8')
names=re.findall(r'`((?:IND|VFX)_\w+\.png)`',spec)
assert len(names)==16 and set(names)=={p.name for p in out.glob('*.png')}
titles=['猴子 · 满心能劈击','猴子 · 立棍蓄力','法师 · 印记追芒','法师 · 近战预判','机械师 · 分裂航线','机械师 · 锁定',
        '猴子 · 裂风劈','猴子 · 腾跃重击','猴子 · 烈焰连击','猴子 · 筋斗云','法师 · 追加神杖','法师 · 领域与锚点',
        '法师 · 防御塔回溯','机械师 · 双机扫射','机械师 · 机兵空投','机械师 · 磁爆信标']
html="""<!doctype html><meta charset="utf-8"><meta name="viewport" content="width=device-width">
<title>MobaDemo · Phase 8</title><style>
body{background:#0e1925;color:#e3ebf6;font:16px system-ui;max-width:1450px;margin:auto;padding:4vw}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,430px),1fr));gap:24px}
figure{margin:0} img{width:100%;display:block} a{color:#83ddeb;text-decoration:none}
figcaption{padding:10px 0} h2{margin-top:2em} small{color:#f5c77c;margin-right:14px}</style>
<h1>云桥竞技场 · Phase 8</h1><p>UE 5.9 · 专用服务器与双客户端 PIE · 点击查看原图</p>"""
for i,name in enumerate(names):
    if i in (0,6):
        html+=('</main>' if i else '')+'<h2>'+('技能指示器' if i==0 else '战斗特效')+'</h2><main>'
    header=(out/name).read_bytes()[:24]
    assert header.startswith(b'\x89PNG') and f'"{name[:-4]}" taken' in gallery,name
    w,h=struct.unpack('>II',header[16:24])
    assert w>=800 and h>=500,(name,w,h)
    html+=f'<figure><a href="{name}"><img src="{name}" alt="{titles[i]}"></a><figcaption><small>{i+1:02}</small>{titles[i]}</figcaption></figure>'
html+='</main><h2>分阶段补帧</h2><main>'
sequence=re.findall(r'Tracing Screenshot "(SEQ_\w+)" taken',gallery)
assert len(set(sequence))==8
for stem in sequence:
    pic=out/'Sequence'/(stem+'.png')
    assert pic.stat().st_size>50000 and pic.read_bytes()[:8]==bytes.fromhex('89504e470d0a1a0a'),stem
    name=escape(pic.name)
    html+=f'<figure><a href="Sequence/{name}"><img src="Sequence/{name}">{name}</a></figure>'
(out/'Gallery.html').write_text(html+'</main>',encoding='utf8')
print('Verified 16 gallery captures and 8 supplemental frames')
