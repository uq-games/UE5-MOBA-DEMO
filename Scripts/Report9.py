"""Summarise complete, single-run logs. Use Python outside the editor."""
from pathlib import Path
from struct import unpack
import re

root = Path(__file__).resolve().parents[1] / 'Saved/Phase9_Verification'
lines = []
def log(name):
    data = (root/name).read_bytes()
    return data.decode('utf-16' if data.startswith(b'\xff\xfe') else 'utf-8-sig', errors='replace')

def verify(name, groups, checks, marker):
    s = log(name+'.log')
    cases = re.findall(r'LogPython: CASE (\w+)', s)
    results = [(int(a),int(b)) for a,b in re.findall(r'LogPython: MOBA3 PIE FINISHED \((\d+), (\d+)\)',s)]
    assert not re.search(r'MOBA3 CHECK FAIL|LogPython: Error|Fatal error|Ensure condition failed',s), name
    assert len(results)==groups and all(b==0 for _,b in results), (name,results)
    assert len(set(cases))==len(cases)==groups, (name,cases)
    passed = sum(a for a,_ in results)
    assert passed==checks==s.count('LogPython: MOBA3 CHECK PASS') and marker in s, (name,passed)
    lines.append(f'{name}  {passed}/{checks}  '+', '.join(f'{c} {a}' for c,(a,_) in zip(cases,results)))
    return s

build = log('EditorBuild.log')
assert 'Result: Succeeded' in build and not re.search(r'C4996|deprecated|弃用|error (C|LNK)\d+',build,re.I)
assert 'Violations = 0' in log('Audit.txt')
lines.append('MobaDemoEditor Win64 Development  Succeeded    Audit  0 violations')
s = verify('Test9',6,67,'PHASE9 SHOWCASE PASS 12/12')
assert 'PHASE9 ASSETS PASS 22 icons, 12 abilities, 2 spears' in s
verify('PIE7',16,343,'CASE rematch')
verify('Gallery',5,103,'PHASE8 GALLERY PASS 16/16')
if (root/'Keyboard.log').exists():
    keys=log('Keyboard.log')
    assert 'KEYBOARD PASS' in keys and 'MOBA3 PIE FINISHED (50, 0)' in keys
    assert 'INPUT ASSET valid keys 16' in keys and 'MOBA3 CHECK FAIL' not in keys
    lines.append('Keyboard  50/50  16 valid IMC entries')

titles = ['三英雄选人', '对战界面', '心魔六耳 · 强化四连击', '冲霄撼岳 · 腾空',
          '十方俱焚 · 化身', '筋斗云回城', '海诺 · 命运神杖', '命运回溯 · 领域',
          '米莱狄 · 飞行器与空投', '浩劫磁场 · 集火', '分裂轨迹与草丛', '人机交锋与防御塔警戒']
extras = {'PoleLoop':'立棍蓄势','FinalRush':'终结突进','PhaseStep':'命途行游','ReturningBlade':'命刃旋击'}
source = (Path(__file__).parent/'Test9.py').read_text(encoding='utf8')
names = source.split('names="""')[1].split('"""')[0].split()
assert len(set(names))==12
tiles = []
for index,(name,title) in enumerate([*zip(names,titles), *extras.items()],1):
    path = ('Sequence/' if name in extras else '')+name+'.png'
    assert f'PHASE9 FRAME {name} 1920x1080' in s
    with (root/path).open('rb') as file:
        assert unpack('>II',file.read(24)[16:24])==(1920,1080)
    if index==13:tiles.append('<h2>分阶段动作补帧</h2>')
    tiles.append(f'<a href="{path}"><img src="{path}" loading="lazy" alt="{title}"><span>{index:02}　{title}</span></a>')
lines.append('1920 x 1080  12 stills + 4 additional action frames')
(root/'Gallery.html').write_text("""<!doctype html><html lang="zh-CN"><meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>墨家机关道 · 对局实拍</title>
<style>
body{background:#091322;color:#efdbab;margin:4vw auto;width:92%;max-width:1580px;font:16px/1.6 system-ui}
h1,h2{font-weight:500;letter-spacing:.1em}p{color:#a7c6df}h2{grid-column:1/-1}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,530px),1fr));gap:2vw}
a{color:inherit;text-decoration:none;background:#10243a;border:1px solid #244258}
a:hover,a:focus{border-color:#efc666}img{display:block;width:100%;aspect-ratio:16/9}span{display:block;padding:12px 18px}
</style><h1>墨家机关道　对局实拍</h1>
<p>Phase 9　 ·　UE 5.9　 ·　1920 × 1080　 ·　点击查看原图</p><main>"""+'\n'.join(tiles)+'</main></html>',encoding='utf8')
(root/'FinalChecks.txt').write_text('\n'.join(lines)+'\n',encoding='utf8')
print(*lines,sep='\n')
