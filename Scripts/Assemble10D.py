"""Bind native four-second recalls and the robot activation pose."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
for hero,path in [('LiuEr',None),('Hainuo','/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Animations/Recall'),
                  ('Milady','/Game/ParagonGadget/Characters/Heroes/Gadget/Animations/Recall')]:
    folder=base+'Character/'+hero+'/'
    if not path:
        am=load(folder+'AM9_LiuEr_Return')
    else:
        clip=load(path)
        u.log('RECALL SOURCE '+hero+' '+str(clip.get_editor_property('additive_anim_type')))
        if clip.get_editor_property('additive_anim_type')!=u.AdditiveAnimationType.AAT_NONE:
            dest=folder+'AS10_Recall'
            clip=load(dest) if assets.does_asset_exist(dest) else assets.duplicate_asset(path,dest)
            clip.modify()
            clip.set_editor_properties(dict(additive_anim_type=u.AdditiveAnimationType.AAT_NONE,rate_scale=1.))
            save(clip)
        factory=u.AnimMontageFactory()
        factory.set_editor_properties(dict(target_skeleton=clip.get_editor_property('skeleton'),source_animation=clip))
        am=create(folder+'AM10_'+hero+'_Recall',u.AnimMontage,factory)
        assert u.MobaAnimTools.sequence_montage(am,[clip],[4.],True)
        save(am)
    assert abs(am.get_play_length()-4)<.01
    setup(load(base+'Character/BP_Hero_'+hero),recall_montage=am)
mech=load(minions+'BP_Summon_MiladyMech')
sit=load('/Game/Assets/HeroPrototypes/Milady/GroundRobot/OriginalFBX/Quaternius_GroundAttendant_Anim_RobotArmature_Robot_Sitting')
assert sit.get_editor_property('skeleton')==defaults(mech).get_editor_property('idle_animation').get_editor_property('skeleton')
setup(mech,activating_animation=sit)
# Recompile the blueprint against the new non-rendering root before saving it.
drone=load(combat+'BP_MiladyDrone')
u.BlueprintEditorLibrary.compile_blueprint(drone)
assert str(defaults(drone).get_editor_property('root_component').get_name())=='FlightRoot'
save(drone)
u.log('PHASE10D ASSEMBLED 3 recalls and robot activation')
