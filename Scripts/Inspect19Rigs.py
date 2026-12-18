"""UE editor read-only profile of the two hand rigs and original motion library."""
from pathlib import Path
import json, math
import unreal as u

scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
dest=scripts.parent/'Saved/Phase19_Verification'
dest.mkdir(exist_ok=True,parents=True)
paths=dict(Hainuo='/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/',
           Milady='/Game/ParagonGadget/Characters/Heroes/Gadget/')
profiles={}
for name,root in paths.items():
    bones=['root','pelvis','spine_03','head']
    for side in ['r','l']:
        bones.extend([part+'_'+side for part in ['upperarm','lowerarm','hand']])
        bones.extend([f'{finger}_0{i}_{side}' for finger in 'index middle ring pinky thumb'.split() for i in [1,2,3]])
    if name=='Milady':bones.extend(['robo_arm_01','robo_arm_02','robo_arm_04','robo_arm_07'])
    clips={}
    for path in sorted(assets.list_assets(root+'Animations',recursive=True)):
        clip=assets.load_asset(path)
        if not isinstance(clip,u.AnimSequence):continue
        key=clip.get_name()
        if key in clips:key=path
        length=clip.get_play_length()
        times=[i/30 for i in range(math.ceil(length*30-.0001))]+[length]
        points=u.MobaAnimTools.sample_component_tracks(clip,bones,times)
        if len(points)!=len(bones)*len(times):
            missing=[k for k in bones if not u.MobaAnimTools.sample_component_tracks(clip,[k],[0.])]
            u.log('P19 OTHER RIG '+str((key,missing)))
            continue
        additive=clip.get_editor_property('additive_anim_type')
        clips[key]=dict(path=path,length=length,additive=additive!=u.AdditiveAnimationType.AAT_NONE,
                        root_motion=clip.get_editor_property('enable_root_motion'),frames=[
                        [[round(p.x,4),round(p.y,4),round(p.z,4)] for p in points[j:j+len(bones)]]
                        for j in range(0,len(points),len(bones))])
    u.log('P19 SCAN '+name+' '+str(len(clips))+' clips '+str(len(bones))+' bones')
    assert 'Idle' in clips and len(clips)>12,(name,len(clips))
    def pose(clip,t):
        transforms=u.MobaGripTools.read_joints(load(clips[clip]['path']),bones,t)
        assert len(transforms)==len(bones)
        def unpack(tr):
            v,q,s=tr.translation,tr.rotation,tr.scale3d
            return [v.x,v.y,v.z,q.x,q.y,q.z,q.w,s.x,s.y,s.z]
        return {bone:unpack(tr) for bone,tr in zip(bones,transforms)}
    profiles[name]=dict(clips=clips,bones=bones,ref=pose('Idle',-1),idle=pose('Idle',0))
    u.log('P19 HAND '+name+' '+str(profiles[name]['ref']['hand_r']))
for name in ['Hainuo','Milady','LiuEr']:
    hero=load(base+'Character/BP_Hero_'+name)
    mesh=defaults(hero).get_editor_property('mesh')
    u.log(f'P19 RIG {name} '+str([str(mesh.get_editor_property(k)) for k in ['relative_scale3d','relative_location','relative_rotation','anim_class','skeletal_mesh_asset']]))
    samples=['weapon_r','weapon_B_r','weapon_C_r','weapon_D_r','weapon_B_front_r'] if name=='LiuEr' else ['hand_r','index_03_r','middle_03_r','thumb_03_r']
    spans=list(u.MobaGripTools.skin_extents(mesh.get_editor_property('skeletal_mesh_asset'),samples))
    assert len(spans)==2*len(samples)
    u.log('P19 SKIN '+name+' '+str({k:[[round(q,3) for q in (v.x,v.y,v.z)] for v in spans[2*i:2*i+2]] for i,k in enumerate(samples)}))
    if name=='Hainuo' and 'staff' in dir(defaults(hero)):
        staff=defaults(hero).get_editor_property('staff')
        if staff:u.log('P19 STAFF '+str([str(staff.get_editor_property(k)) for k in ['relative_location','relative_rotation','relative_scale3d']]))
for path in ['/Game/Blueprints/Presentation','/Game/NiagaraExamples','/Game/VFXGenEngine']:
    if assets.does_directory_exist(path):
        u.log('P19 NIAGARA CANDIDATES '+str([n for n in assets.list_assets(path,recursive=True) if '/NS_' in n]))
(dest/'Rigs19.json').write_text(json.dumps(profiles,allow_nan=False,separators=(',',':')),encoding='utf8')
u.log('PHASE19 PROFILE PASS')
