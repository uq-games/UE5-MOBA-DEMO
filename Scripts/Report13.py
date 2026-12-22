"""Offline evidence check. Render both galleries without modifying any viewport captures."""
from pathlib import Path
from html import escape
import re
import struct

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase13_Verification'
regression=out.parent/'Phase13_Regression11'
pc=(root/'Source/MobaDemo/Private/Framework/MobaPlayerController.cpp').read_text(encoding='utf-8-sig')
assert not re.search(r'Hainuo|Milady|LiuEr|#include "Hero/(?!MobaHeroDefinition|Common/)',pc,re.I)
runs={'Spear':'PHASE13 SPEAR PASS 2/2','Anim':'PHASE12 ANIM PASS 3/3','Indicators':'PHASE12 INDICATORS PASS 14/14',
      'FX':'PHASE13 FX PASS','UI':'PHASE13 UI PASS','EditorBuild':'Result: Succeeded','Audit':'Violations = 0',
      'Startup':'EDITOR STARTUP PASS','Feel':'PHASE13 FEEL PASS 4/4','Polish':'PHASE12 POLISH PASS 5/5',
      'Overhaul':'PHASE11 OVERHAUL PASS 7/7','Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
links=[]
galleries=[]
notes={
    '01_AutoAttack_And_AttackMove':'走 A 命中。画面捕捉到目标受击闪白和两种伤害飘字，停步延迟及重新寻路见日志。',
    '02_Anchor':'法师 W 位移后，原地保留双层旋转星盘和晶体。锚点视野半径为零。',
    '02_Hainuo_HorizontalSpear_3DDomain':'领域已展开。淡青色罩壁可见，中心透明度较高，下缘部分被 HUD 挡住。',
    '02_Pierce':'金色矛尖朝向前方，蓝金拖尾穿过小兵。近身碎晶与小兵、飘字有少量重叠。',
    '03_LiuEr_PoleStandW_OffsetRect':'血条上移，角色立在红金棍上。俯视角下披风遮住部分脚部，脚掌高度另有骨骼采样。',
    '04_LiuEr_3DRockUlt_And_QWRidge':'中心巨棒外形成一圈掀起的岩石。取景在烟尘向外扩散后，可见飞散的小石块。',
    '04_Q_Ridge':'贴身劈击。受击角色挡住石脊中段，末端可见岩块。',
    '04_W_Ridge':'落棍后的石脊和金红棍影。近身时两个角色会遮住部分岩块。',
    '05_Airdrop':'光束下降中，画面上沿截去高空部分。此帧未捕捉到触地火花。',
    '05_Field':'目标右上方可见悬浮核心、三环和连接躯干的电弧。浅地面上紫色电弧较淡。',
    '05_Implosion':'紫金球体收缩时，仍可透过球壳看见目标。伤害飘字集中在上沿。',
    '05_Milady_SimpleQIndicator_3DDrop_UltCore':'机械师 Q 只有一个箭头，主体贴地，角色遮住中段。',
    '06_LeapGuide_Stats':'细金色虚线圈和目标准星。中控台左侧依次为物攻、法攻、护甲、移速和暴击。',
    '06_StatIcons_And_HeroSelectText':'猴子选人卡与下方详情均已更新，五枚属性图标见战斗画面。'
}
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
        note=notes[name[4:]] if directory==out else ''
        result.append(f'<figure><a href="{url}"><img loading="lazy" alt="{name}" src="{url}"></a><figcaption>{escape(name)}<br><span>{escape(note)}</span></figcaption></figure>')
    return '<main>'+''.join(result)+'</main>'
for k,m in runs.items():
    f=out/(k+'.log')
    raw=f.read_bytes()
    log=raw.decode('utf16' if raw.startswith(b'\xff\xfe') else 'utf8',errors='replace')
    assert m in log and not re.search(r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Failed to compile Material|Blueprint Runtime Error',log),k
    if k=='Anim':
        assert len(re.findall('P12 ACTION ',log))==24
        actions=[x for x in log.splitlines() if 'P12 ACTION ' in x]
        assert all('), (' not in a for a in actions)
        assert any('AS13_RMB_Evade_Pose_C' in a for a in actions)
        assert any('AS13_PortalBlast_Start' in a for a in actions)
    if k=='FX':assert log.count('PHASE13 ROCK ISM ')==2
    if k=='UI':assert log.count('PHASE13 BOUND T_StatIcon_')==5
    if k=='EditorBuild':
        assert not re.search('C4996|deprecated|弃用|error C[0-9]',log,re.I)
    if k=='Startup':
        smoke=len(re.findall(r'LogAutomationTest: .*成功',log))
        assert smoke>=434 and 'locale=zh-CN' in log
        m+=f' · {smoke} 项'
    if k in ('Feel','Polish','Overhaul','Core','Keyboard'):
        counts=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
        assert len(counts)==dict(Feel=4,Polish=5,Overhaul=4,Core=7,Keyboard=1)[k]
        assert sum(counts)==log.count('MOBA3 CHECK PASS') and sum(counts)>=dict(Feel=67,Polish=121,Overhaul=70,Core=149,Keyboard=56)[k],(k,counts)
        m+=f' · {sum(counts)} 项'
    if k=='Feel':
        assert 'missing usage flag InstancedStaticMeshes' not in log
        frames=re.findall(r'PHASE13 FRAME (P13_\w+) 1920x1080',log)
        assert len(frames)==14
        assert all('MOBA3 CHECK PASS '+test in log for test in ('stationary acquisition','Q accepted on release','staff charge breath','HainuoSpear world','HainuoEcho world','foot sockets','14 pillars','three rings'))
        galleries.append('<h2>Phase 13 实机画面</h2>'+gallery(out,frames))
    if k=='Polish':
        for hit in ('LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Hainuo_Spear','Hainuo_AttackA',
                    'Milady_Launch','Milady_Deploy','Milady_Overload'):
            assert 'Authoritative montage contact AM12_'+hit in log
        assert log.count('MOBA3 CHECK PASS bounded staff through ')==3
        assert 'MOBA3 CHECK PASS crab marker follows patrol' in log
        frames=re.findall(r'PHASE12 FRAME (P12_\w+) 1920x1080',log)
        assert len(frames)==26
        galleries.append('<h2>Phase 12 回归画面</h2>'+gallery(out.parent/'Phase13_Regression12',frames))
    if k=='Overhaul':
        frames=re.findall(r'PHASE11 FRAME (P11_\w+) 1920x1080',log)
        assert len(frames)==22
        galleries.append('<h2>Phase 11 回归画面</h2>'+gallery(regression,frames))
    print(k,m)
    links.append(f'<a href="{f.name}">{escape(m)}</a>')
html="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>云桥竞技场 · Phase 13</title>
<style>body{background:#071421;color:#e1edf4;max-width:1460px;margin:4% auto;padding:0 4%;font:16px/1.6 system-ui}
h1,h2,figcaption{color:#edc98a}nav{display:flex;gap:12px 28px;flex-wrap:wrap}a{color:#7bd6ee}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,540px),1fr));gap:24px}
figure{margin:0}img{width:100%}figcaption{font-size:15px;overflow-wrap:anywhere}span{color:#ccdce4}figure{min-width:0}</style>
<h1>云桥竞技场 · Phase 13</h1><p>UE 5.9 · PIE 专用服务器与两个客户端 · 1920 × 1080<br>
点击画面查看原图，点击测试结果打开日志。动作和指示器部分使用 0.32 倍速采样，命中和位移以服务端记录为准。</p><nav>"""
(out/'index.html').write_text(html+''.join(links)+'</nav>'+''.join(galleries)+'</html>',encoding='utf8')
