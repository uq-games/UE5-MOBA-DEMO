"""Build Phase 9 sequences on the existing Paragon skeletons, without editing source clips."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
root=base+'Presentation/CombatFX/'
folders=dict(LiuEr='/Game/Assets/Heroes/ParagonSunWukong/Characters/Heroes/Wukong/',
             Hainuo='/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/',
             Milady='/Game/ParagonGadget/Characters/Heroes/Gadget/')
def seq(name):
    return load(folders[h]+'Animations/'+name)
def action(label,clips,seconds,loop=False):
    clips=[seq(n) for n in clips.split()]
    # An additive segment and an absolute Cast cannot share one montage slot.
    # Use full poses from the imported raw tracks, leaving Paragon clips untouched.
    if h=='Milady' and label in ('Drop','Signal'):
        original=clips[0]
        path=base+'Character/Milady/AS9_'+original.get_name()
        full=load(path) if assets.does_asset_exist(path) else assets.duplicate_asset(original.get_path_name().split('.')[0],path)
        assert full
        full.modify()
        full.set_editor_properties(dict(additive_anim_type=u.AdditiveAnimationType.AAT_NONE,rate_scale=1.0))
        clips[0]=save(full)
    assert len({a.get_editor_property('additive_anim_type') for a in clips})==1,label
    f=u.AnimMontageFactory()
    f.set_editor_properties(dict(target_skeleton=clips[0].get_editor_property('skeleton'),source_animation=clips[0]))
    am=create(base+'Character/'+h+'/AM9_'+h+'_'+label,u.AnimMontage,f)
    u.log('ACTION '+am.get_name()+' '+str([a.get_name() for a in clips]))
    assert u.MobaAnimTools.sequence_montage(am,clips,seconds,loop),label
    return save(am)
def bind(slot,am,**kw):
    setup(load(gas+h+'/GA_'+h+'_'+slot),attack_montage=am,**kw)
for h,pattern,keys,duration in [('LiuEr','Primary_Melee_%s_Slow','ABC',.67),('Hainuo','Primary_Attack_%s_Medium','AB',.69),('Milady','LMB_Fire_%s','ABC',.70)]:
    aa=[action('Attack'+i,pattern%i,[duration]) for i in keys]
    if h=='LiuEr':
        swings=[seq(pattern%i) for i in 'ABCD']
        bind('Attack',aa[0],attacks=aa,heavy_montage=action('Combo',' '.join(pattern%i for i in 'ABCD'),[.11,.11,.12,.14]))
        slam=action('Slam','Q_Slam',[.44])
        bind('Q',slam,strike_time=.15)
        bind('W',action('Pole','RMB_Targeting_Start RMB_Targeting_Loop',[.24,.64],True),stages=[action('Flip','Q_Flip_Fwd',[.24]),slam])
        bind('E',action('Strike','Primary_Melee_Air',[.46]),stages=[action('Coil','RMB_Targeting_Loop',[.45]),action('Push','RMB_Push',[.32])])
        setup(load(gas+'GA_Recall'),recall_clip=action('Return','Recall_GreatSageSkin',[4]),cloud_clip=action('Cloud','RMB_Evade_Start_Loop_CC',[.82],True))
    elif h=='Hainuo':
        bind('Attack',aa[0],attacks=aa,sweep=action('Close','Primary_Attack_C_Medium',[.69]))
        bind('Q',action('Staff','RMB_Cast',[.72]),sweep=action('Blade','CosmicRift_Execute',[.8]))
        bind('W',action('Dash','Torn_Space',[.32]))
        bind('E',action('Domain','Blackhole_Start BlackHole_Loop',[.38,.76],True),stages=[action('Return','UnderTow_Recall',[.48])])
    else:
        bind('Attack',aa[0],attacks=aa)
        bind('Q',action('Drone','Ability_Q',[.64]))
        bind('W',action('Drop','Throw_Ready Cast',[.13,.35]))
        bind('E',action('Signal','Ability_Q_Target Cast',[.17,.63]))
mat=create(root+'M_ActionGlow',u.Material,u.MaterialFactoryNew())
edit=u.MaterialEditingLibrary
mat.modify()
edit.delete_all_material_expressions(mat)
mat.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT,used_with_skeletal_mesh=True,used_with_clothing=True))
for kind,key,val,prop,y in [(u.MaterialExpressionVectorParameter,'Tint',u.LinearColor(.15,1.6,3,1),u.MaterialProperty.MP_EMISSIVE_COLOR,0),(u.MaterialExpressionScalarParameter,'Opacity',.82,u.MaterialProperty.MP_OPACITY,200)]:
    node=edit.create_material_expression(mat,kind,-450,y)
    node.set_editor_properties(dict(parameter_name=key,default_value=val))
    assert edit.connect_material_property(node,'',prop)
edit.recompile_material(mat)
save(mat)
palette=load(root+'DA_CombatEffects')
palette.set_editor_properties(dict(clone_swings=swings,beam_mesh=load('/Engine/BasicShapes/Sphere'),action_glow=mat))
styles=dict(palette.get_editor_property('styles').items())
for t,v in styles.items():
    if 'Milady.Drone' in t.export_text():v.set_editor_property('particle_scale',.73)
    if 'Milady.UltMark' in t.export_text():v.set_editor_property('particle_scale',.65)
palette.set_editor_property('styles',styles)
save(palette)
setup(load(gas+'GameplayCues/GCN_Milady_Activating'),lift_height=420)
staff=load('/Game/Assets/HeroPrototypes/Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff')
extent=staff.get_bounds().box_extent
u.log('STAFF BOUNDS '+str(extent))
length=max(extent.x,extent.y,extent.z)
rotation=u.Rotator(pitch=-90 if extent.z==length else 0,yaw=-90 if extent.y==length else 0,roll=0)
for key in ('HainuoSpear','HainuoEcho','MiladySignalDevice'):
    b=load(combat+'BP_'+key)
    body=comp(defaults(b),'body')
    if key.startswith('Hainuo'):
        body.set_static_mesh(staff)
        body.set_relative_rotation(rotation,False,True)
        body.set_relative_scale3d(u.Vector(*([99/length]*3)))
        for i in range(body.get_num_materials()):body.set_material(i,load(root+'M_StarCurrent'))
    else:
        body.set_static_mesh(load('/Engine/BasicShapes/Sphere'))
        body.set_relative_scale3d(u.Vector(.58,.47,.47))
        body.set_material(0,mat)
    save(b)
b=load(combat+'BP_MiladyDrone')
comp(defaults(b),'model').set_relative_scale3d(u.Vector(1.45,1.45,1.45))
save(b)
u.log('PHASE9A READY')
