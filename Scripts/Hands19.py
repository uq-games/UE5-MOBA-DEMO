"""Shared hand frame for character-local pose copies, montage fitting and the cue mount."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))

def get19(o,k):return o.get_editor_property(k)
def grip19(hero):
    center,axis,radius={
        'Hainuo':((-9.05,1.95,-1.50),(-.20,.07,1),1.60),
        'Milady':((-7.28,4.25,-1.05),(-.18,.12,1),1.36)}[hero]
    grip=u.MobaGrip()
    grip.set_editor_properties(dict(center=u.Vector(*center),axis=u.Vector(*axis),radius=radius))
    return grip

def folder19(hero):return base+'Character/'+hero+'/'
def copy19(hero,original,key,read_only):
    path=folder19(hero)+'AS19_'+key
    roots=dict(Hainuo='/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/',
               Milady='/Game/ParagonGadget/Characters/Heroes/Gadget/')
    src=roots[hero]+'Animations/'+original
    source=load(src)
    clip=load(path) if read_only or assets.does_asset_exist(path) else assets.duplicate_asset(src,path)
    assert clip and clip!=source and get19(source,'skeleton')==get19(clip,'skeleton')
    if not read_only:
        clip.modify()
        clip.set_editor_properties(dict(additive_anim_type=u.AdditiveAnimationType.AAT_NONE,rate_scale=1.0))
    assert get19(clip,'additive_anim_type')==u.AdditiveAnimationType.AAT_NONE
    return source,clip

def reference19(hero):
    if hero=='Hainuo':return (-18,25,-32),(-.16,.38,1),-4
    return (-17,29,-22),(-.19,.45,1),-4

def locomotion19(read_only=False):
    poses19={
        'Hainuo':'Idle Jog_Fwd_Start Jog_Fwd Jog_Fwd_Stop Stun_Start Stun_Loop Jump_Idle_Loop Death_Fwd TravelMode_Hover_Idle TravelMode_Hover_Fwd',
        'Milady':'Idle Jog_Fwd_Start Run_Fwd Jog_Fwd_Stop Stun_Start Stun_Loop Jump_Loop Gadget_Death_A'}
    for hero,names in poses19.items():
        abp=load(base+'Character/ABP_Moba'+hero)
        profiles=[]
        for name in names.split():
            source,clip=copy19(hero,name,name,read_only)
            if not read_only:
                goal,axis,roll=reference19(hero)
                if 'Hover_Idle' in name:goal,axis=(-22,30,-32),(-.07,.76,1)
                if 'Hover_Fwd' in name:goal,axis=(-24,15,-30),(-.33,.82,.72)
                if name in ('Jog_Fwd','Run_Fwd'):axis=(-.16,.69,.87)
                assert u.MobaGripTools.bake_grip(clip,grip19(hero),[u.Vector(*goal)],[u.Vector(*axis)],[roll],.85),name
                save(clip)
            sample=u.MobaGripTools.read_joints(clip,['hand_r','index_03_r','pinky_03_r','thumb_03_r'],clip.get_play_length()*.5)
            assert len(sample)==4 and abs(source.get_play_length()-clip.get_play_length())<.001
            profiles.append(clip)
            u.log(f'P19 POSE {hero} {clip.get_name()} {clip.get_play_length():.4f}')
        if not read_only:
            assert u.MobaAnimTools.build_hero_graph(abp,profiles,hero)
            save(abp)
        desc=u.MobaAnimTools.describe_hero_graph(abp)
        assert all(n in desc for n in 'Idle Run StunLoop Death DefaultSlot UpperBody LayeredBoneBlend Inertialization'.split()),desc
        u.log(f'P19 GRAPH {hero} {desc}')

if 'HandBake.log' in u.SystemLibrary.get_command_line():
    locomotion19()
    u.log('PHASE19 HAND PASS')
