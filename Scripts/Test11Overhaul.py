"""Run using RunPhase.ps1 11 Overhaul Scripts/Test11Overhaul.py. All pictures are live game viewports."""
import unreal as u
from pathlib import Path
import time,traceback,shutil,struct
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/'Saved/Phase11_Verification'
out.mkdir(exist_ok=True)
names="""P11_01_ArchitectureAndMap
P11_02_ClickNearStructures
P11_03_RiverCrabPatrolAndMinimap
P11_04_Hainuo_Pierce_Logo_Domain
P11_05_Milady_QMergeFade_UltDrone
P11_06_LiuEr_Rect_WukongAA_GoldenStaffUlt
P11_07_UISchemeB_RadialAndLagBar""".split()
def prop(o,k):return o.get_editor_property(k)
requested={}
def capture(pc,index):
    name=names[index-1] if isinstance(index,int) else index
    path=folder.parent/'Saved/Screenshots/WindowsEditor'/(name+'.png')
    requested[name]=(path,path.stat().st_mtime_ns if path.exists() else None)
    assert u.MobaAnimTools.capture_game(pc,name),name
    u.log('PHASE11 SHOT '+name)

def inspect():
    parents=set()
    for hero in ('Hainuo','Milady','LiuEr'):
        for slot in ('Attack','Q','W','E'):
            stem='GA_'+hero+'_'+slot
            bp=u.load_asset('/Game/Blueprints/AbilitySystem/'+hero+'/'+stem)
            parent=getattr(u,'Moba'+stem)
            assert isinstance(u.get_default_object(bp.generated_class()),parent),stem
            parents.add(parent)
    assert len(parents)==12
    by={a.get_actor_label():a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()}
    for team,sign in [('Blue',-1),('Red',1)]:
        for name,x in [('PlayerStart_'+team,5500),('Pickup_'+team,2350),('CombatTurret_'+team,1720),('CombatNexus_'+team,3400)]:
            assert abs(by[name].get_actor_location().x-x*sign)<1,name
        for name,size in [('Outer_Turret',.62),('Crystal_Core',.95)]:
            assert abs(by[team+'_'+name].get_actor_scale3d().x-size)<.001
    u.log('PHASE11 verified twelve independent GAS parents, two spawns, pickups and four structures')
inspect()
cases={'map11':('Hainuo','Milady'),'sea11':('Hainuo','LiuEr'),
       'volt11':('Milady','Hainuo'),'sun11':('LiuEr','Hainuo')}
queue=list(cases)
result=dict(running=False,failures=[],start=time.monotonic())
def complete(failed):
    key=queue.pop(0)
    result['running']=False
    if failed:result['failures'].append(key)
def run_next(_):
    if result['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if result['failures'] or not queue or time.monotonic()-result['start']>900:
        u.unregister_slate_post_tick_callback(result['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        for name,(path,last) in requested.items():
            assert path.exists() and path.stat().st_mtime_ns!=last and path.stat().st_size>50000,name
            with path.open('rb') as f:w,h=struct.unpack('>II',f.read(24)[16:24])
            u.log(f'PHASE11 FRAME {name} {w}x{h}')
            assert (w,h)==(1920,1080),(name,w,h)
        assert not result['failures'] and not queue,result
        for name,(path,_) in requested.items():
            shutil.copy2(path,out/path.name)
        required=set(names)|{'P11_'+key for key in ('02_Behind','02_Protected','04_Pierce','04_Melee',
            '05_Single','05_Split','05_Merge','05_Fade','05_Activation','05_Heat','06_Rectangle',
            '06_Enhanced','06_Leap','07_Board','07_Shop')}
        assert required==requested.keys(),required.symmetric_difference(requested.keys())
        u.log('PHASE11 OVERHAUL PASS 7/7')
        return
    key=queue[0]
    result['running']=True
    u.log('CASE '+key)
    ctx=dict(stage='6',selection=True,phase7=True,folder=folder,case=key,completion=complete,prop=prop,
             capture=capture,solo9=False,showcase9=True)
    try:
        for file in ['VerifyMoba','Test8Scenes','Test9Actions','Test11Scenes']:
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
