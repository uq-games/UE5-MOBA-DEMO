"""Run using RunPhase.ps1 10 Test10 Scripts/Test10Marks.py. All pictures are live game viewports."""
import unreal as u
from pathlib import Path
import time,traceback,shutil,struct
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/'Saved/Phase10_Verification'
out.mkdir(exist_ok=True)
names="""P10_Hainuo_OverheadMark_And_AnchorGuide
P10_Hainuo_Domain_Unstoppable
P10_Milady_UltBeacon_HeroAndTower
P10_Milady_Mech_ActivatingAndFrenzy
P10_LiuEr_EnergyBar_And_StunStars""".split()
def prop(o,k):return o.get_editor_property(k)
requested={}
def capture(pc,index):
    name=names[index-1] if isinstance(index,int) else index
    path=folder.parent/'Saved/Screenshots/WindowsEditor'/(name+'.png')
    requested[name]=(path,path.stat().st_mtime_ns if path.exists() else None)
    assert u.MobaAnimTools.capture_game(pc,name),name
    u.log('PHASE10 SHOT '+name)

cases={'sea10':('Hainuo','LiuEr'),'volt10':('Milady','Hainuo'),'sun10':('LiuEr','Hainuo')}
queue=list(cases)
result=dict(running=False,failures=[],start=time.monotonic())
def complete(failed):
    key=queue.pop(0)
    result['running']=False
    if failed:result['failures'].append(key)
def run_next(_):
    if result['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if not queue or time.monotonic()-result['start']>900:
        u.unregister_slate_post_tick_callback(result['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        for name,(path,last) in requested.items():
            assert path.exists() and path.stat().st_mtime_ns!=last and path.stat().st_size>50000,name
            with path.open('rb') as f:w,h=struct.unpack('>II',f.read(24)[16:24])
            u.log(f'PHASE10 FRAME {name} {w}x{h}')
            assert (w,h)==(1920,1080),(name,w,h)
        for name,(path,_) in requested.items():
            shutil.copy2(path,out/path.name)
        assert not result['failures'] and not queue,result
        assert set(names)<=requested.keys(),set(names)-requested.keys()
        u.log('PHASE10 MARKS PASS 5/5')
        return
    key=queue[0]
    result['running']=True
    u.log('CASE '+key)
    ctx=dict(stage='6',selection=True,phase7=True,folder=folder,case=key,completion=complete,prop=prop,
             capture=capture,solo9=False,showcase9=True)
    try:
        for file in ['VerifyMoba','Test8Scenes','Test9Actions','Test10Scenes']:
            p=folder/(file+'.py')
            exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),ctx)
        ctx['roster'].update(cases)
    except Exception:
        u.log_error(traceback.format_exc())
        if 'done' in ctx:
            ctx['state']['error']=True
            ctx['done']()
        else:complete(True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
result['callback']=u.register_slate_post_tick_callback(run_next)
