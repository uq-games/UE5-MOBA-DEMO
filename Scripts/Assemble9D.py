"""Client sound slots and final local warning/FX materials. Save only arena foliage flags."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaFXMaterial','Moba8Assets'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))
def sound(path):
    assert assets.does_asset_exist(path),path
    cue=load(path)
    assert isinstance(cue,u.SoundBase),path
    u.log('AUDIO VERIFIED '+path)
    return cue
def paragon(name):
    pack=name.split('_')[0]
    return sound('/Game/Assets/Heroes/Paragon'+('SunWukong' if pack=='Wukong' else pack)+'/Audio/Cues/'+name)
for root in ['/Game/ParagonGadget/Audio','/Game/Assets/Heroes/ParagonGreystone/Audio','/Game/Assets/Heroes/ParagonSparrow/Audio']:
    u.log('AUDIO LIBRARY '+root+' '+str(len(assets.list_assets(root,True)) if assets.does_directory_exist(root) else 0))
number=asset_class(base+'Presentation/BP_DamageNumber')
laser=sound('/Engine/VREditor/Sounds/UI/Laser_Push')
for hero,pack in [('LiuEr','Wukong'),('Hainuo','Gideon'),('Milady','Sparrow')]:
    crit=paragon(pack+'_Ability_ScoredCrit')
    swing=paragon(pack+'_Effort_Swing')
    setup(load(base+'Character/BP_Hero_'+hero),death_sound=paragon(pack+'_Death'),recovery_number=number)
    for slot,keyname in [('Attack','LMB'),('Q','Q'),('W','RMB'),('E','E')]:
        cast=paragon(pack+'_Ability_'+keyname+'_Engage') if hero!='Milady' or slot!='E' else paragon('Gideon_Ability_E_Engage')
        impact=paragon(pack+'_Ability_Ultimate_Self') if slot=='E' else (laser if hero=='Milady' else swing)
        setup(load(gas+hero+'/GA_'+hero+'_'+slot),activation_sound=cast,impact_sound=impact,crit_sound=crit)
setup(load(gas+'GameplayCues/GCN_Combat_Hit'),hit_sound=laser)
setup(load(player+'BP_PlayerController'),level_sound=paragon('Greystone_Level_Up'),shop_sound=paragon('Greystone_Level_BoughtItem'),
      reward_number=number,level_burst=particles['Greystone_Novaborn_HToKill_Resurrect'])
ring=decal(base+'Presentation/M_Turret_RangeRing',"""
float dist=abs(r-.989);
rim=0;
ink=lerp(.39,1.,Danger)*(1.-smoothstep(.002+Danger*.005,.004+Danger*.006+aa,dist));
gold=Danger*step(.82,cos(32.*a))*(1.-smoothstep(.002,.005+aa,abs(r-.965)));
wash=Fill*lerp(.28,1.,Danger)*r*r;
""",fill=.036,Danger=0)
red=create(base+'Presentation/M_Turret_Lock',u.Material,u.MaterialFactoryNew())
red.modify()
edit.delete_all_material_expressions(red)
red.set_editor_property('shading_model',u.MaterialShadingModel.MSM_UNLIT)
tint=edit.create_material_expression(red,u.MaterialExpressionVectorParameter,-340,0)
tint.set_editor_properties(dict(parameter_name='Tint',default_value=u.LinearColor(4,.018,.035,1)))
assert edit.connect_material_property(tint,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
edit.recompile_material(red)
save(red)
for side in ['Blue','Red']:
    for kind in ['Turret','Nexus']:
        opts=dict(destruction_sound=paragon('Greystone_Effort_Ability_Ultimate_Death'))
        if kind=='Turret':opts.update(range_ring_material=ring)
        bp9=load(structures+'BP_'+kind+'_'+side)
        if kind=='Turret':comp(defaults(bp9),'target_beam').set_material(0,red)
        setup(bp9,**opts)
root=base+'Presentation/CombatFX/'
star=load(root+'M_StarCurrent')
star.modify()
star.set_editor_property('blend_mode',u.BlendMode.BLEND_TRANSLUCENT)
if 'Opacity' not in [str(n) for n in edit.get_scalar_parameter_names(star)]:
    opacity=edit.create_material_expression(star,u.MaterialExpressionScalarParameter,-360,360)
    opacity.set_editor_properties(dict(parameter_name='Opacity',default_value=1.0))
    assert edit.connect_material_property(opacity,'',u.MaterialProperty.MP_OPACITY)
edit.recompile_material(star)
save(star)
palette=load(root+'DA_CombatEffects')
styles=dict(palette.get_editor_property('styles').items())
for key9,v in styles.items():
    if 'Milady.Drone' in key9.export_text():v.set_editor_property('particle_scale',.73)
    if 'Milady.UltMark' in key9.export_text():v.set_editor_property('particle_scale',.65)
    if 'LiuEr.CloudRecall' in key9.export_text():
        v.set_editor_properties(dict(particle_scale=.48,dark_rim_color=u.LinearColor(.015,.12,.17,1),
            primary_color=u.LinearColor(.52,.94,1,1),core_color=u.LinearColor(1,.95,.73,1),repeat_interval=.47))
palette.set_editor_property('styles',styles)
save(palette)
exec((scripts/'Assemble8Indicators.py').read_text(encoding='utf8'))
assert 'L_Mojia1v1' in u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_name()
plants=[c for a in actors.get_all_level_actors() if '_Foliage_' in a.get_actor_label() and a.get_actor_label().startswith('Bush_') for c in a.get_components_by_class(u.StaticMeshComponent)]
assert len(plants)>=96,len(plants)
for c in plants:
    c.get_owner().modify()
    c.modify()
    c.set_editor_property('receives_decals',False)
assert level.save_current_level()
u.log('PHASE9D READY foliage='+str(len(plants)))
