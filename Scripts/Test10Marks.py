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

def check_audio():
    reg=u.AssetRegistryHelpers.get_asset_registry()
    opt=u.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True)
    refs={}
    for item in reg.get_assets_by_path('/Game/Blueprints',True):
        package=str(item.package_name)
        for ref in reg.get_dependencies(package,opt) or []:
            path=str(ref)
            assert '/Audio/' not in path or 'Paragon' not in path,(package,path)
            if '/Presentation/SFX/S10_' in path:refs.setdefault(path,set()).add(package)
    assert len(refs)==29 and sum(map(len,refs.values()))==79,(len(refs),sum(map(len,refs.values())),refs)
    u.log('SFX ONLY 29 waves / 79 bindings without hero dialogue')
check_audio()
cases={'sea10':('Hainuo','LiuEr'),'volt10':('Milady','Hainuo'),'sun10':('LiuEr','Hainuo'),'board10':('Hainuo','Milady')}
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
        required=set(names)|{'Detail_'+key for key in ('EchoPreview','TowerBeacon','PreDetonation','MechActivation',
            'Scoreboard_And_Stats','Minimap_And_MagicDmg','Split','MiladyMagic','Recall_LiuEr','Recall_Hainuo_Milady',
            'Draft_Hainuo','Draft_LiuEr','Draft_Milady','Physical','Critical','Gold')}
        assert required<=requested.keys(),required-requested.keys()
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
