"""Read-only scan of every source AnimSequence, never a derived montage or an AS16 copy."""
from pathlib import Path
import json,unreal as u
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
exec((root/'Scripts/Motion16.py').read_text(encoding='utf8'))
source='/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/Animations'
required=set('Primary_Melee_A_Slow Primary_Melee_B_Slow Primary_Melee_C_Slow Primary_Melee_D_Slow Primary_Melee_E_Slow Primary_Melee_Air Q_Slam Q_Flip_Fwd RMB_Hit RMB_Hit_Down RMB_Hit_Up RMB_Push RMB_Push_Down Bound Jump_Start LevelStart Emote_StaffSpin Cast Jog_Fwd Jog_Fwd_L_Combat Jog_Fwd_R_Combat'.split())
profiles={}
assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
for path in sorted(assets.list_assets(source,recursive=True)):
    clip=assets.load_asset(path)
    if not isinstance(clip,u.AnimSequence):continue
    key=clip.get_name()
    if key in profiles:key=path
    length=clip.get_play_length()
    times=[i/30 for i in range(math.ceil(length*30-.0001))]+[length]
    frames=sample16(clip,times)
    data=profile16(frames)
    additive=clip.get_editor_property('additive_anim_type')
    data.update(path=path,play_length=length,additive_type=str(additive),additive=additive!=u.AdditiveAnimationType.AAT_NONE,
                root_motion=clip.get_editor_property('enable_root_motion'),frames=frames)
    if key.startswith('Jog_Fwd'):data['jog']=jog16(frames)
    profiles[key]=data
out=root/'Saved/Phase16_Verification'
out.mkdir(parents=True,exist_ok=True)
(out/'WukongAnimProfile.json').write_text(json.dumps(dict(sample_hz=30,bones=bones16,clips=profiles),allow_nan=False),encoding='utf8')
assert not required-profiles.keys(),required-profiles.keys()
u.log(f'PHASE16 PROFILE PASS {len(profiles)} sequences')
