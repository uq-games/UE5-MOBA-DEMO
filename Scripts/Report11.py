"""Check the evidence left by RunPhase.ps1 11. Generate a local, offline review index."""
from pathlib import Path
from html import escape
import re
import struct

root=Path(__file__).resolve().parents[1]
out=root/'Saved/Phase11_Verification'
pc=(root/'Source/MobaDemo/Private/Framework/MobaPlayerController.cpp').read_text(encoding='utf-8-sig')
assert not re.search(r'Hero/(?:Hainuo|Milady|LiuEr|MobaHainuo|MobaMilady)|(?:Cast|IsA)\s*<\s*(?:AMobaMilady|AMobaLiuErCharacter|UMobaGA_LiuEr|AMobaHainuo)',pc)
markers={'Map':'PHASE11 MAP PASS 6/6','Architecture':'PHASE11 ARCH PASS 12/12',
         'SchemeB':'PHASE11 UI PASS','Effects':'PHASE11 FX PASS','EditorBuild':'Result: Succeeded',
         'Audit':'Violations = 0','Startup':'EDITOR STARTUP PASS','Overhaul':'PHASE11 OVERHAUL PASS 7/7',
         'Core':'PHASE10 CORE PASS 7/7','Keyboard':'KEYBOARD PASS'}
results=[]
for name,marker in markers.items():
    file=out/(name+'.log')
    raw=file.read_bytes()
    log=raw.decode('utf16' if raw.startswith(b'\xff\xfe') else 'utf8',errors='replace')
    assert marker in log and not re.search(r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Failed to compile Material /Game/Blueprints/',log),name
    if name=='EditorBuild':assert not re.search('C4996|deprecated|error C[0-9]',log,re.I)
    if name in ('Overhaul','Core','Keyboard'):
        checks=[int(k) for k in re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)]
        assert len(checks)==dict(Overhaul=4,Core=7,Keyboard=1)[name] and sum(checks)==log.count('MOBA3 CHECK PASS'),(name,checks)
        assert sum(checks) >= dict(Overhaul=70,Core=148,Keyboard=56)[name], (name,checks)
        marker+=f' · {sum(checks)} 项'
    if name=='Startup':
        smoke=len(re.findall(r'LogAutomationTest: .*成功',log))
        assert smoke > 0 and 'locale=zh-CN' in log
        marker+=f' · {smoke} 项'
    if name=='Overhaul':
        frames=re.findall(r'PHASE11 FRAME (P11_\w+) 1920x1080',log)
        assert len(frames)==len(set(frames))==22
    results.append(f'<a href="{file.name}">{escape(marker)}</a>')
assert set(frames)=={p.stem for p in out.glob('*.png')}
captions = {
    '01_ArchitectureAndMap': '紧凑中路与己方外塔。蓝图继承关系见 Architecture.log。',
    '02_ClickNearStructures': '点击己方塔脚，落点沿底座推出。',
    '02_Behind': '点击塔后地面，角色向塔后寻路。',
    '02_Protected': '外塔仍在，点击敌方受保护水晶边缘。',
    '03_RiverCrabPatrolAndMinimap': '河蟹巡逻。小地图标出河蟹、己方锚点与双方建筑。',
    '04_Pierce': '法师远程 Q 同时标记前排小兵和后排英雄。',
    '04_Melee': '切换近战后检查头像、头顶双刃徽标和锚点。',
    '04_Hainuo_Pierce_Logo_Domain': '法师领域外扩，观察时钟刻度和回溯位置。',
    '05_Single': '机械师 Q 单机起飞。',
    '05_Split': '二段分裂，子机横向分离扫射。',
    '05_Merge': '两条航迹逐渐靠拢。',
    '05_Fade': '末段淡出。透明度采样见 Overhaul.log。',
    '05_Activation': '机械仆从进入激活期，血条下显示细进度条。',
    '05_Milady_QMergeFade_UltDrone': '目标头顶出现无人机、磁场印记与控制读条。',
    '05_Heat': '磁场累计伤害，检查无人机、受击闪白和多段飘字。',
    '06_Rectangle': '猴子定向矩形预览。内外命中对照见 Overhaul.log。',
    '06_Enhanced': '强化普攻就绪，观察金色索敌圈和三段心能条。',
    '06_Leap': '强化普攻举棒起手。追击高度、落点和单次伤害见 Overhaul.log。',
    '06_LiuEr_Rect_WukongAA_GoldenStaffUlt': '原地立棒、裂地冲击与范围击飞。',
    '07_UISchemeB_RadialAndLagBar': 'Q 和 E 径向冷却，受击后的暖白差分条。',
    '07_Board': 'Tab 战绩板显示双方经济与六格装备。',
    '07_Shop': '商店展开，左侧展示可买与金币不足两种状态。'
}
assert set(frames) == {'P11_' + name for name in captions}
gallery=[]
for frame in frames:
    path=out/(frame+'.png')
    with path.open('rb') as fp:
        assert struct.unpack('>II',fp.read(24)[16:24])==(1920,1080)
    gallery.append(f'<figure><a href="{path.name}"><img loading="lazy" src="{path.name}" alt="{frame}"></a><figcaption>{escape(captions[frame[4:]])}<br><small>{frame}</small></figcaption></figure>')
html="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><title>云桥竞技场 · Phase 11</title>
<style>body{background:#071421;color:#e1edf4;max-width:1460px;margin:4% auto;padding:0 4%;font:16px/1.6 system-ui}
h1,figcaption{color:#edc98a}nav{display:flex;gap:12px 28px;flex-wrap:wrap}a{color:#7bd6ee}
main{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(100%,540px),1fr));gap:24px;margin-top:30px}
figure{margin:0}img{width:100%}figcaption{font-size:16px}small{color:#9cabb8;overflow-wrap:anywhere}</style>
<h1>云桥竞技场 · Phase 11</h1><p>UE 5.9 · PIE 专用服务器与两个客户端 · 1920 × 1080<br>
按拍摄顺序排列。点击画面可查看原图，点击测试结果可打开日志。部分镜头以 0.32 倍速采样。<br>位移、伤害、技能时序与状态复制请对照专项和核心回归日志。</p><nav>"""
(out/'index.html').write_text(html+''.join(results)+'</nav><main>'+''.join(gallery)+'</main></html>',encoding='utf8')
print('Report PASS',len(frames),'frames',*results[-3:])
