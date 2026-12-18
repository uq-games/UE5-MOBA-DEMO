"""Build the gameplay graphs and contact windows from unmodified Paragon sources."""
from pathlib import Path
import unreal as u
scripts = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
if not (scripts.parent/'Saved/Phase16_Verification/WukongAnimProfile.json').exists():
    exec((scripts/'Inspect16WukongAnims.py').read_text(encoding='utf8'),{})
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'Actions16.py').read_text(encoding='utf8'))
folders=dict(LiuEr='/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/',
             Hainuo='/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/',
             Milady='/Game/ParagonGadget/Characters/Heroes/Gadget/')
locomotion={
    'LiuEr':'Idle Jog_Fwd_Start Jog_Fwd Jog_Fwd_Stop Stun_Start Stun_Loop Jump_Apex Death',
    'Hainuo':'Idle Jog_Fwd_Start Jog_Fwd Jog_Fwd_Stop Stun_Start Stun_Loop Jump_Idle_Loop Death_Fwd TravelMode_Hover_Idle TravelMode_Hover_Fwd',
    'Milady':'Idle Jog_Fwd_Start Run_Fwd Jog_Fwd_Stop Stun_Start Stun_Loop Jump_Loop Gadget_Death_A'}
events={s:'Event.Combat.'+('BasicAttackHit' if s=='Attack' else 'Skill'+s+'Hit') for s in ('Attack','Q','W','E')}
def get(o,k):return o.get_editor_property(k)
def seq(name):
    if name.startswith('AS13_'):
        source=seq(name[5:])
        path=folder+name
        clip=load(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source.get_path_name().split('.')[0],path)
        assert u.MobaAnimTools.shape_pose(source,clip,h=='LiuEr')
        return save(clip)
    original=load(folders[h]+'Animations/'+name)
    if get(original,'additive_anim_type')==u.AdditiveAnimationType.AAT_NONE:return original
    # The raw tracks store the authored pose. Only change the interpretation on local copies.
    path=folder+'AS12_'+name
    clip=load(path) if assets.does_asset_exist(path) else assets.duplicate_asset(original.get_path_name().split('.')[0],path)
    clip.modify()
    clip.set_editor_properties(dict(additive_anim_type=u.AdditiveAnimationType.AAT_NONE,rate_scale=1.0))
    return save(clip)
def action(key,slot,contact,*parts,loop=False,upper=False):
    assert len(parts)==1, "An action must use exactly one continuous sequence"
    clips=[]
    times=[]
    for name,start,end,duration in parts:
        clip=timed16(key) if h=='LiuEr' and key in actions16 else seq(name)
        end=end or clip.get_play_length()
        assert 0<=start<end<=clip.get_play_length()+.001,(name,start,end,clip.get_play_length())
        assert (end-start)/duration<1.85,(h,key,name)
        clips.append(clip)
        times.extend((start,end,duration))
    f=u.AnimMontageFactory()
    f.set_editor_properties(dict(target_skeleton=get(clips[0],'skeleton'),source_animation=clips[0]))
    am=create(folder+'AM12_'+h+'_'+key,u.AnimMontage,f)
    blend=actions16[key]['blend'] if h=='LiuEr' and key in actions16 else ()
    assert u.MobaAnimTools.fit_action(am,clips,times,loop,upper,events.get(slot,'None'),contact,*blend),am
    u.log(f'P12 ACTION {h} {key} {am.get_play_length():.3f} {contact:.3f} upper={upper} {parts}')
    return save(am)
def bind(slot,clip,contact,**extra):
    b=load(gas+h+'/GA_'+h+'_'+slot)
    setup(b,attack_montage=clip,hit_event_tag=tag(events[slot]),strike_time=contact,**extra)
    assert get(defaults(b),'attack_montage')==clip and events[slot] in get(defaults(b),'hit_event_tag').export_text()
def staff_adjust(bp):
    if 'staff' not in dir(defaults(bp)):return  # Phase 19 owns the grip through its client cue.
    staff=comp(defaults(bp),'staff')
    staff.set_relative_location(u.Vector(4,-7,3),False,True)
    staff.set_relative_rotation(u.Rotator(pitch=9,yaw=-13,roll=82),False,True)
    # The prototype uses a material instance. Keep its shared master intact.
    # This small accessory is also used by the projectiles.
    source=get(staff,'static_mesh')
    subsystem=u.get_editor_subsystem(u.StaticMeshEditorSubsystem)
    settings=subsystem.get_nanite_settings(source)
    if get(settings,'enabled'):
        settings.set_editor_property('enabled',False)
        subsystem.set_nanite_settings(source,settings,True)
        save(source)
    assert not get(subsystem.get_nanite_settings(source),'enabled')
for h,names in locomotion.items():
    folder=base+'Character/'+h+'/'
    hero=load(base+'Character/BP_Hero_'+h)
    abp=load(base+'Character/ABP_Moba'+h)
    poses=[seq(k) for k in names.split()]
    assert u.MobaAnimTools.build_hero_graph(abp,poses,h),h
    summary=u.MobaAnimTools.describe_hero_graph(abp)
    assert all(n in summary for n in 'Idle JogStart Run JogStop StunStart StunLoop Airborne Death DefaultSlot UpperBody LayeredBoneBlend Inertialization'.split()),summary
    u.log('P12 GRAPH '+h+' '+summary)
    save(abp)
    mesh=comp(defaults(hero),'mesh')
    sk=get(mesh,'skeletal_mesh_asset')
    u.log(f'P12 RIG {h} cloth={len(get(sk,"mesh_clothing_assets"))} post={get(sk,"post_process_anim_blueprint")}')
    mesh.set_editor_properties(dict(disable_cloth_simulation=False,disable_post_process_blueprint=False,cloth_blend_weight=1.))
    settings=dict(death_montage=None)
    if h=='LiuEr':
        def fit(key,slot):
            cfg=actions16[key]
            return action(key,slot,cfg['strike'],('AS16_'+key,0,None,cfg['duration']))
        aa=[fit('Attack'+letter,'Attack') for letter in 'ABC']
        heavy=fit('Leap','Attack')
        bind('Attack',aa[0],.24,attacks=aa,heavy_montage=heavy)
        def rectangle(length,width,offset):
            box=u.MobaAbilityPreviewInfo()
            box.import_text(f'(Shape=Line,CastRange={length},Width={width},ForwardOffset={offset},bRectangle=True)')
            return box
        bind('Q',fit('Cleave','Q'),.24,preview=rectangle(410,240,0))
        charge=action('Charge',None,0,('AS13_RMB_Evade_Pose_C',0,None,.74),loop=True)
        rush=fit('Advance','W')
        bind('W',charge,.38,stages=[rush],preview=rectangle(380,260,160))
        setup(load(gas+'GameplayCues/GCN_LiuEr_PoleVault'),support_class=asset_class(combat+'BP_LiuErGoldenStaff'),lift_height=138.)
        bind('E',fit('Pillar','E'),.34)
    elif h=='Hainuo':
        aa=[action('Attack'+letter,'Attack',.24,('Primary_Attack_'+letter+'_Medium',0,.95,.78),upper=True) for letter in 'AB']
        bind('Attack',aa[0],.24,attacks=aa,sweep=action('Close','Attack',.24,('Primary_Attack_C_Medium',.02,.94,.76)),
             stages=[action('CloseAlt','Attack',.24,('RMB_Cast',.08,1.08,.76))])
        bind('Q',action('Spear','Q',.26,('PortalBlast_Start',0,None,.54)),.26,
             sweep=action('Blade','Q',.26,('CosmicRift_Execute',0,None,.85)))
        bind('W',action('Traverse','W',.15,('Torn_Space',0,.90,.58)),.15)
        bind('E',action('Domain','E',1.50,('AS13_PortalBlast_Start',0,None,1.80)),1.50,
             stages=[action('Rewind',None,0,('UnderTow_Recall',.08,.91,.60))])
        setup(load(gas+'GameplayCues/GCN_Hainuo_Domain'),lift_height=34.)
        staff_adjust(hero)
    else:
        aa=[action('Attack'+letter,'Attack',.24,('LMB_Fire_'+letter+'_Slow_V1',0,None,.78),upper=True) for letter in 'ABC']
        bind('Attack',aa[0],.24,attacks=aa)
        bind('Q',action('Launch','Q',.22,('Ability_Q',0,None,.78),upper=True),.22,stop_movement_on_activate=False)
        settings['split_gesture']=action('Signal',None,0,('LMB_Fire_B_Slow_V1',.055,.535,.44),upper=True)
        bind('W',action('Deploy','W',.22,('Cast',.10,.96,.65)),.22)
        settings['overload_motion']=action('Overload','E',.26,('Cast',.025,1.08,.82))
        bind('E',settings['overload_motion'],.26)
    setup(hero,**settings)
    skeleton=get(sk,'skeleton')
    if h!='LiuEr':assert assets.save_loaded_asset(skeleton,True)
verify16()
u.log('PHASE12 ANIM PASS 3/3')
