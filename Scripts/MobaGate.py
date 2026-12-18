"""Evidence shared by release qualification runs. Reject incomplete PIE cases and stale frames."""
import ast
from html import escape
import json
import hashlib
from pathlib import Path
import re
import struct
import subprocess
import sys

ROOT=Path(__file__).resolve().parents[1]
BAD=r': Error:|MOBA3 CHECK FAIL|Ensure condition failed|Fatal error:|Failed to compile Material|Blueprint Runtime Error|LogBehaviorTree: Warning: .*Failed to find key'
REGRESSIONS={
    'AI':(17,3,47,6,'PHASE17 PIE PASS 3/3'),
    'Action':(16,1,43,23,'PHASE16 ANIM PASS 7/7'),
    'Audio':(15,3,45,1,'PHASE15 PIE PASS 3/3'),
    'Combat':(14,3,47,9,'PHASE14 COMBAT PASS 3/3'),
    'Feel':(13,4,71,14,'PHASE13 FEEL PASS 4/4'),
    'Polish':(12,5,121,26,'PHASE12 POLISH PASS 5/5'),
    'Overhaul':(11,4,70,22,'PHASE11 OVERHAUL PASS 7/7'),
    'Core':(10,7,149,0,'PHASE10 CORE PASS 7/7'),
    'Keyboard':('Keyboard',1,60,0,'KEYBOARD PASS'),
}

def read_log(path):
    data=path.read_bytes()
    return data.decode('utf-16' if data.startswith(b'\xff\xfe') else 'utf-8-sig',errors='replace')

def full_hd(path):
    with path.open('rb') as f:
        header=f.read(24)
        assert header[:8]==b'\x89PNG\r\n\x1a\n' and struct.unpack('>II',header[16:])==(1920,1080),path
        f.seek(-12,2)
        assert f.read()==bytes.fromhex('0000000049454e44ae426082'),path

def heal_colors(files):
    # Read the original 1080p frames. A valid Slate percent alone cannot
    # detect an opaque layer above the preview or insufficient contrast.
    from PIL import Image
    import math
    samples={}
    for key,frame,x,y,w in (('own',2,896,369,128),('hud',2,787,1031,346),('observer',8,1132,216,128),
                            ('ownAfter',3,896,369,128),('hudAfter',3,787,1031,346)):
        with Image.open(files[frame-1]) as image:
            hp,mint,tip,empty=[image.getpixel((x+round(w*p),y))[:3] for p in (.14,.55,.73,.85)]
        if frame==3:
            assert math.dist(mint,empty)<12 and math.dist(tip,empty)<12,(key,mint,tip,empty)
        else:
            r,g,b=mint
            assert 110<r<175 and 186<g<243 and 164<b<216 and r<b<g,(key,mint)
            assert math.dist(mint,tip)<12 and math.dist(hp,mint)>26 and math.dist(mint,empty)>160,(key,hp,mint,tip,empty)
        samples[key]=dict(health=hp,at55=mint,at73=tip,at85=empty)
    return samples

class Evidence:
    def __init__(self,phase):
        self.phase=phase
        self.out=ROOT/f'Saved/Phase{phase}_Verification'
        self.counts={}
        self.logs={}
        self.frames={}
        self.links=[]
        self.build_time=(self.out/'EditorBuild.log').stat().st_mtime
        build=self.inspect('EditorBuild','Result: Succeeded')
        assert not re.search(r'C4996|deprecated|弃用|\berror( [A-Z]+\d+)?:',build,re.I)
        self.inspect('Audit','Violations = 0')
        startup=self.inspect('Startup','EDITOR STARTUP PASS')
        for value in ['FUnifiedErrorTest_CreateErrorMessage:', 'FUnifiedErrorTest_CreateErrorMessageWithContext:', 'FStructuredLogFormatTest:']:
            assert 'LogAutomationTest: '+value in startup,value

    def inspect(self,key,marker,runs=0,minimum=0):
        path=self.out/(key+'.log')
        if runs or key=='Startup':
            assert path.stat().st_mtime>=self.build_time,('log predates this build',key)
        log=self.logs[key]=read_log(path)
        assert marker in log and not re.search(BAD,log),key
        if runs and self.phase>=19:
            assert 'when no more RPCs are allowed' not in log,('clipped transient feedback',key)
        if runs:
            checks=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
            assert len(checks)==log.count('MOBA3 PIE FINISHED')==runs,(key,checks)
            assert sum(checks)==log.count('MOBA3 CHECK PASS')>=minimum,(key,checks)
            self.counts[key]=sum(checks)
            marker+=f' · {sum(checks)} 项'
        self.links.append(f'<a href="{key}.log">{escape(marker)}</a>')
        return log

    def images(self,key,phase,count,folder=None):
        folder=folder or (self.out if phase==self.phase else self.out.parent/f'Phase{self.phase}_Regression{phase}')
        files=sorted(folder.glob(('UI_' if phase=='UI' else f'P{phase}_')+'*.png'))
        assert len(files)==count,(key,len(files),count)
        finish=(self.out/(key+'.log')).stat().st_mtime
        for file in files:
            full_hd(file)
            assert -2<=finish-file.stat().st_mtime<=1100,('stale frame',file)
            assert f' FRAME {file.stem} 1920x1080' in self.logs[key],file
        self.frames[key]=files
        return files

    def regressions(self):
        for key,(n,runs,checks,shots,marker) in REGRESSIONS.items():
            self.inspect(key,marker,runs,checks)
            if shots:self.images(key,n,shots)
        for side in ['Blue','Red']:
            for key,value in [('ManualStrike','F'),('Recovery','D')]:
                assert f"MOBA3 CHECK PASS {side} {key} ['{value}']" in self.logs['Keyboard']
        for event in ('LiuEr_Leap','LiuEr_Pillar','LiuEr_Cleave','LiuEr_Advance','Hainuo_Traverse','Milady_Launch'):
            assert 'Authoritative montage contact AM12_'+event in self.logs['Polish'],event
        times=list(map(float,re.findall(r'P14 HIT \d t=([\d.]+)',self.logs['Combat'])))
        self.gaps=[round(b-a,3) for a,b in zip(times,times[1:])]
        assert len(times)==6 and 0<min(self.gaps)<=max(self.gaps)<.5
        assert self.logs['Combat'].count('CHECK PASS landing cross at near short edge')==4
        assert 'P14 SCORE CLEARANCE ' in self.logs['Combat']
        subprocess.run([sys.executable,str(ROOT/'Scripts/Verify15Voices.py'),str(self.out/'Audio.log')],check=True)
        self.voices=json.loads((self.out/'VoiceReport.json').read_text(encoding='utf8'))
        assert len(self.voices['counts'])>=50
        assert 'CHECK PASS dedicated server has zero audio components' in self.logs['Audio']
        assert 'PHASE16 FIT PASS 7/7' in self.logs['Action']
        for v in ('predicted stage','confirmed stage'):
            assert self.logs['Action'].count('P16 '+v+' AM12_LiuEr_Leap')==1,v
        assert 'P16 predicted stage AM12_LiuEr_Charge' not in self.logs['Action']
        live=json.loads((self.frames['Action'][0].parent/'Live16.json').read_text())
        assert live['Leap']['first']<.06 and not live['Leap']['backsteps']
        for name in ('Leap','Advance'):
            ground=live[name]['ground']
            assert len(ground)==10 and not any(map(any,ground))
        ai=self.logs['AI']
        paths={name:ast.literal_eval(s) for name,s in re.findall(r'P17 LANE (\w+) (\[.*\])',ai)}
        assert len(paths)>=4 and any('Mech' in name for name in paths)
        assert all(len(p)>5 and all(x<=y for x,y in zip(p,p[1:])) for p in paths.values())
        for kind in ('WidgetComponent','AudioComponent'):
            assert 'CHECK PASS server zero '+kind+' []' in ai
        damage=[float(a)-float(b) for a,b in re.findall(r'CHECK PASS real wave damage \w+ \(([\d.]+), ([\d.]+)\)',ai)]
        assert len(damage)==2 and min(damage)>0,damage
        assert ai.count('P17 LIVING STRIKE ')==2
        assert float(re.search(r'CHECK PASS back at original spawn with full health and mana \(([\d.]+),',ai)[1])<70
        hits=re.findall(r'CHECK PASS single full damage \w+ \[([\d.]+)\]',ai)
        assert list(map(float,hits))==[135,260],hits
        samples=ast.literal_eval(re.search(r'P17 PATIENCE (.*)',self.logs['AI']).group(1))
        assert samples[-1][1:3]==(0,0) and any(0<p<.5 for _,_,p,_ in samples)
        for token in ('lane BT running','tower then nexus','continuous replicated drain','back at original spawn',
                      'single full damage BasicAttack','single full damage SkillW','W stops short of tower','bridge edge blocks hero'):
            assert 'CHECK PASS '+token in self.logs['AI'],token
        return sum(self.counts[key] for key in REGRESSIONS)

    def craft(self,key):
        log=self.inspect(key,'PHASE18 PIE PASS 6/6',6,105)
        for token in ('two guard ingredients','two materials free one slot','four remaining swords and no cloth GE',
                      'buy slot consumes two','full bag upgrade','war boots only','caster fast buy','HUD target line start',
                      'observer target line pulse 1','first hero damage','both views collapsed','exactly four pulses',
                      'bot recalls safely','bot completes real four second recall','neutral damage preserves D',
                      'hostile summon hit','lethal minion hit','match end clears','bot crafts','travels to and consumes pack',
                      'uncovered retreat BP_Nexus','uncovered retreat BP_Turret','solo bot last hit','ranged hero steps back',
                      'projected tower','blackboard chooses closest','mechs turn around',
                      'max HP increase is not damage','defender sees mechs','healing text clears the fate mark'):
            assert 'CHECK PASS '+token in log,token
        for kind in ('WidgetComponent','AudioComponent'):
            assert log.count('CHECK PASS server zero '+kind+' []')==6
        files=self.images(key,18,13)
        self.colors=heal_colors(files)
        return files

    def gallery(self,key,captions=None,order=None):
        files=self.frames[key]
        cards=[]
        for i in (order or range(len(files))):
            f=files[i]
            url='../'+f.relative_to(self.out.parent).as_posix()
            caption=escape(captions[i] if captions else f.stem)
            cards.append(f'<a href="{url}"><img loading="lazy" alt="{caption}" src="{url}" width="1920" height="1080">{caption}</a>')
        return '<section>'+''.join(cards)+'</section>'

    def archive(self):
        entries=['<h2>历史回归</h2>']
        for key,(phase,*_) in REGRESSIONS.items():
            if key not in self.frames:continue
            entries.append(f'<details><summary>Phase {phase} · {self.counts[key]} 项 · {len(self.frames[key])} 张</summary>{self.gallery(key)}</details>')
        entries.append('<h2>构建、审计与运行日志</h2><nav><a href="Frames.sha256">原图 SHA-256</a>'+''.join(self.links)+'</nav>')
        return '\n'.join(entries)

    def save(self,body,*,editor_only=False):
        (self.out/'index.html').write_text(HEAD.replace('PHASE_TITLE',f'MobaDemo · Phase {self.phase}')+body+'</main>'+VIEWER+'</html>',encoding='utf8')
        summary=dict(phase=self.phase,checks=self.counts,images={k:len(v) for k,v in self.frames.items()})
        if editor_only:
            summary['scope']='editor'
        else:
            summary.update(comboGapsSeconds=self.gaps,audioEvents=len(self.voices['events']),soundTypes=len(self.voices['counts']))
        summary['totalPIEChecks']=sum(self.counts.values())
        if not editor_only:
            summary['historical10to17AndKeyboard']=sum(self.counts[k] for k in REGRESSIONS)
        summary['frameCount']=sum(len(group) for group in self.frames.values())
        summary['logSHA256']={k:hashlib.sha256((self.out/(k+'.log')).read_bytes()).hexdigest() for k in self.logs}
        if hasattr(self,'colors'):summary['recoveryPixelsRGB']=self.colors
        (self.out/'Checks.json').write_text(json.dumps(summary,ensure_ascii=False,indent=2),encoding='utf8')
        manifest=[]
        for group in self.frames.values():
            for path in group:
                with path.open('rb') as stream:
                    checksum=hashlib.sha256(stream.read()).hexdigest()
                manifest.append(checksum+'  ../'+path.relative_to(self.out.parent).as_posix())
        (self.out/'Frames.sha256').write_text('\n'.join(manifest)+'\n',encoding='utf8')
        print(f'PHASE{self.phase} REPORT PASS',summary)

HEAD="""<!doctype html><html lang="zh-CN"><meta charset="utf-8"><meta name="viewport" content="width=device-width,initial-scale=1">
<title>PHASE_TITLE</title>
<style>
*{box-sizing:border-box}html{color-scheme:dark;scroll-behavior:smooth;background:#0a1520}
body{margin:0;color:#d5e5ec;font:16px/1.75 system-ui,"Microsoft YaHei",sans-serif}
main{width:min(1540px,93vw);margin:56px auto 110px}
h1,h2{font-weight:650;letter-spacing:.025em;line-height:1.25}
h1{font-size:clamp(28px,4vw,50px);color:#f7ede0;margin:18px 0 28px}
h2{font-size:24px;color:#edc382;margin:48px 0 16px}
small{color:#70d9cf;letter-spacing:.16em}strong{color:#fff4cf}
p{max-width:88ch}a{color:#9adbd7;text-decoration:none}a:hover{color:white}
section{display:grid;grid-template-columns:repeat(auto-fit,minmax(min(500px,100%),1fr));gap:26px 18px;margin:18px 0}
section a{display:block;font-size:15px;overflow-wrap:anywhere;min-width:0}img{display:block;width:100%;height:auto;border-radius:5px;margin-bottom:8px}
details{padding:12px 0;border-top:1px solid #293b49}summary{cursor:pointer}
nav{display:flex;gap:10px;flex-wrap:wrap}nav a{background:#163246;padding:6px 13px;border-radius:4px;font-size:14px}
table{width:100%;border-collapse:collapse}th,td{padding:9px;text-align:left;border-bottom:1px solid #344554}
th{color:#bceaea}header{border-top:2px solid #e8b864;padding-top:26px}
</style><main>"""

# Keep the release gallery fully offline. Links to the untouched PNGs still work without scripts.
VIEWER="""<style>
section a:focus-visible,button:focus-visible{outline:2px solid #72e3d3;outline-offset:4px}
section a:hover img{outline:1px solid #e6be86}
dialog{background:#09121c;border:1px solid #456478;padding:0;color:#fff;max-width:97vw;max-height:97dvh;margin:auto}
dialog::backdrop{background:#050b11ed}
dialog img{max-height:80dvh;width:min(94vw,1920px);object-fit:contain;background:#050b11}
dialog footer{padding:9px 14px 14px;display:flex;align-items:center;flex-wrap:wrap;gap:10px;font-size:14px}
dialog span{flex:1 0 min(320px,75vw);overflow-wrap:anywhere}
dialog button{cursor:pointer;background:#183246;color:white;border:1px solid #345369;padding:6px 10px;border-radius:5px}
dialog a{padding:4px}body:has(dialog[open]){overflow:hidden}
@media(max-width:680px){dialog img{max-height:62dvh}main{margin-top:20px}h2{font-size:21px}}
</style>
<dialog id="imageView" aria-label="实机原图"><img alt=""><footer>
<span aria-live="polite"></span><a target="_blank" rel="noopener">打开原图</a>
<button type="button" data-step="-1">← 上一张</button><button type="button" data-step="1">下一张 →</button>
<button type="button" data-close>关闭</button></footer></dialog>
<script>
(() => {
 const view=document.getElementById('imageView');
 if (!view.showModal) return;
 const links=[...document.querySelectorAll('main a[href$=".png"]')].filter(x=>x.querySelector('img'));
 let group=[],i=0;
 function render(step){
   i=(i+step+group.length)%group.length;
   const a=group[i], label=a.querySelector('img').alt;
   const img=view.querySelector('img');
   img.src=view.querySelector('a').href=a.href;
   img.alt=label;
   view.querySelector('span').textContent=(i+1)+' / '+group.length+'　'+label;
 }
 links.forEach(a=>a.addEventListener('click',e=>{
   if(e.metaKey||e.ctrlKey||e.shiftKey||e.altKey) return;
   e.preventDefault();
   const wrap=a.closest('details')||document.querySelector('main');
   group=links.filter(x=>wrap.contains(x)&&x.getClientRects().length);
   i=group.indexOf(a);
   render(0);
   view.showModal();
 }));
 view.addEventListener('click',e=>{
   if(e.target.hasAttribute('data-step')) render(Number(e.target.dataset.step));
   if(e.target===view||e.target.hasAttribute('data-close')) view.close();
 });
 view.addEventListener('keydown',e=>{
   if(e.key==='ArrowLeft'||e.key==='ArrowRight'){e.preventDefault();render(e.key==='ArrowLeft'?-1:1)}
 });
})();
</script>"""
