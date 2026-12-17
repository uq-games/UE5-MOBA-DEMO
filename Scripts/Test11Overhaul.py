"""Run using RunPhase.ps1 11 Overhaul Scripts/Test11Overhaul.py. All pictures are live game viewports."""
import unreal as u
from pathlib import Path
import time,traceback,shutil,struct
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/('Saved/Phase12_Regression11' if 'Phase12_Verification' in u.SystemLibrary.get_command_line() else 'Saved/Phase11_Verification')
if 'Phase13_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase13_Regression11'
if 'Phase14_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase14_Regression11'
if 'Phase15_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase15_Regression11'
if 'Phase16_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase16_Regression11'
if 'Phase17_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase17_Regression11'
out.mkdir(exist_ok=True)
names="""P11_01_ArchitectureAndMap
P11_02_ClickNearStructures
P11_03_RiverCrabPatrolAndMinimap
P11_04_Hainuo_Pierce_Logo_Domain
P11_05_Milady_QMergeFade_UltDrone
P11_06_LiuEr_Rect_WukongAA_GoldenStaffUlt
P11_07_UISchemeB_RadialAndLagBar""".split()
def prop(o,k):return o.get_editor_property(k)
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
extra_scenes=[]
def verify_frames(requested):
    required=set(names)|{'P11_'+key for key in ('02_Behind','02_Protected','04_Pierce','04_Melee',
        '05_Single','05_Split','05_Merge','05_Fade','05_Activation','05_Heat','06_Rectangle',
        '06_Enhanced','06_Leap','07_Board','07_Shop')}
    assert required==requested.keys(),required.symmetric_difference(requested.keys())
    u.log('PHASE11 OVERHAUL PASS 7/7')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
