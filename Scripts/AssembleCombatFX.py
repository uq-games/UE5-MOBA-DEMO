"""Phase 8B. Rebuild client presentation assets only. No map or Paragon package is saved."""
from pathlib import Path
import unreal as u

scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaHeroes','MobaFXMaterial','Moba8Assets','Moba8Patterns'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))

root=base+'Presentation/CombatFX/'
def flowing_core():
    obj=create(root+'M_StarCurrent',u.Material,u.MaterialFactoryNew())
    obj.modify()
    edit.delete_all_material_expressions(obj)
    obj.set_editor_properties(dict(shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True))
    shader=edit.create_material_expression(obj,u.MaterialExpressionCustom,-400,0)
    nodes={'UV':edit.create_material_expression(obj,u.MaterialExpressionTextureCoordinate,-700,0),
           'ClockTime':edit.create_material_expression(obj,u.MaterialExpressionTime,-700,240)}
    args=[]
    for key in nodes:
        item=u.CustomInput()
        item.set_editor_property('input_name',key)
        args.append(item)
    shader.set_editor_properties(dict(inputs=args,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,code="""
float wave=frac(UV.x*3.+UV.y*.6-ClockTime*.52);
float glint=smoothstep(.90,.99,wave);
return lerp(lerp(float3(.02,.07,.16),float3(.06,.62,.94),wave),float3(1,.82,.38),glint)*1.5;
"""))
    for k,n in nodes.items():assert edit.connect_material_expressions(n,'',shader,k)
    assert edit.connect_material_property(shader,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(obj)
    return save(obj)

domain_scale=.36
def update_domain():
    # Phase 9 overrides several Phase 8 styles. Keep those and the Phase 10 material bindings.
    palette=load(root+'DA_CombatEffects')
    styles=dict(palette.get_editor_property('styles').items())
    def unchanged():
        return {k.export_text():v.export_text() for k,v in palette.get_editor_property('styles').items()
                if 'Hainuo.Domain' not in k.export_text()}
    before=unchanged()
    domain,=[v for k,v in styles.items() if 'Hainuo.Domain' in k.export_text()]
    assert 'Gideon_Ultimate_Undertow' in domain.get_editor_property('loop_particle').get_name()
    palette.modify()
    domain.set_editor_property('particle_scale',domain_scale)
    palette.set_editor_property('styles',styles)
    assert unchanged()==before and len(before)==27
    save(palette)
    # The visible silver portal belongs to Gideon's skeletal animation, independently of Cascade.
    folder=base+'Character/Hainuo/'
    clips=[]
    for name in ('Blackhole_Start','BlackHole_Loop'):
        source=load('/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/Animations/'+name)
        path=folder+'AS10_'+name
        clip=load(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source.get_path_name().split('.')[0],path)
        assert clip and u.MobaAnimTools.fit_domain_ring(source,clip),name
        clips.append(save(clip))
    montage=load(folder+'AM9_Hainuo_Domain')
    assert u.MobaAnimTools.sequence_montage(montage,clips,[.38,.76],True)
    save(montage)
    u.log(f'PHASE10 DOMAIN ASSEMBLED scale={domain_scale} preserved={len(before)}')

if '-MobaDomainOnly' in u.SystemLibrary.get_command_line():
    update_domain()
else:
    core=flowing_core()
    mats={k:decal(root+'M_'+k,code,pal,fill,**({'Aspect':3} if k=='SunRush' else {}))
          for k,(code,pal,fill) in programs.items()}
    styles={}
    def style(key,mat,sec,scale,systems,radius=0,z=0,repeat=0,colors=None,exit_fx=None,ge=None):
        # A positive radius denotes a persistent, carrier-bound GCN.
        cue='GameplayCue.'+key
        suffix=key.replace('.','_')
        dark,primary,highlight=colors or programs[mat][1]
        parts=[particles[n] for n in systems.split()]
        item=u.MobaCueStyle()
        props=dict(ground=mats[mat],seconds=sec,particle_scale=scale,particle_offset=u.Vector(0,0,z),
                   repeat_interval=repeat,dark_rim_color=u.LinearColor(*dark,1),primary_color=u.LinearColor(*primary,1),
                   core_color=u.LinearColor(*highlight,1),exit_particle=particles.get(exit_fx))
        if radius:props.update(loop_particle=parts.pop(0))
        if parts:props.update(burst_particle=parts.pop(0),layers=parts)
        if key=='Hainuo.Anchor':props.update(accent_mesh=star_ring,accent_mesh_material=core)
        item.set_editor_properties(props)
        styles[tag(cue)]=item
        path=gas+'GameplayCues/GCN_'+suffix
        if radius:
            b=bp(path,'MobaGCN_Sigil')
            for name in ('inner','outer_ring'):
                comp(defaults(b),name).set_editor_property('decal_material',mats[mat])
            setup(b,gameplay_cue_tag=tag(cue),ring_material=mats[mat],radius=radius,double_ring=False,
                  color=u.LinearColor(*primary,1))
        else:
            b=bp(root+'BP_FX_'+suffix,'MobaSkillImpact')
            comp(defaults(b),'impact_ring').set_editor_property('decal_material',mats[mat])
            actor=setup(b,ring_material=mats[mat],impact_particle_template=props['burst_particle'])
            setup(bp(path,'MobaGCN_GroundImpact'),gameplay_cue_tag=tag(cue),impact_actor_class=actor)
        if ge:
            effect=load(gas+key.split('.')[0]+'/GE_'+ge)
            entry=u.GameplayEffectCue()
            entry.import_text(f'(GameplayCueTags=(GameplayTags=((TagName="{cue}"))))')
            others=[v for v in defaults(effect).get_editor_property('gameplay_cues') if cue not in v.export_text()]
            setup(effect,gameplay_cues=others+[entry])
        u.log('PHASE8 STYLE '+key)

    style('LiuEr.Strike','SunImpact',.28,.55,'Primary_ImpactFirey Primary_Trail',z=65)
    style('LiuEr.Finisher','SunRush',.39,.74,'Wukong_Impact_Empowered Primary_Trail',z=50)
    style('LiuEr.Enhanced','SunSigil',5,.4,'Toggle_Offense_LoopStaff',64,65,ge='LiuEr_EnhancedAttack')
    style('LiuEr.Cleave','Cleave',.59,.60,'Poke_OffensiveGroundInteraction Poke_StaffExtend_Offensive Poke_ImpactFirey',z=8)
    style('LiuEr.Sunk','SunSigil',1,.23,'Poke_OffensiveGroundInteraction',94,ge='LiuEr_Sunk')
    style('LiuEr.PoleVault','SunSigil',1.5,.66,'Toggle_StaffSwirls Toggle_Offense_BurstStaff',127,37)
    style('LiuEr.Slam','SunImpact',.56,.57,'DJO_StaffImpact DJO_Radius DJO_StaffResolve')
    style('LiuEr.UltClones','SunSigil',.6,.62,'ULT_CloneSpawn ULT_CloneDespawn',355,23,.15)
    style('LiuEr.Rush','SunRush',.54,.68,'StaffExtend_Shockwave DJO_WeaponFire',z=32,exit_fx='DJO_StaffImpact')
    style('LiuEr.CloudRecall','Cloud',0,.83,'DJE_CloudStep DJE_CloudSpawn DJE_CloudExtraFootFX DJE_CloudBurst',
          115,18,.36,exit_fx='DJE_CloudBurst')
    style('Hainuo.Mark','Fate',7,.44,'Gideon_Burden_DoT',93,62)
    style('Hainuo.Sweep','Sweep',.48,.67,'Gideon_RingLight',z=45)
    style('Hainuo.PortalIn','TideImpact',.45,.58,'Portal_Cast',z=36)
    style('Hainuo.PortalOut','TideImpact',.51,.51,'Portal_Entrance_Undertow',z=36)
    style('Hainuo.FormMelee','Fate',0,.27,'Gideon_RingLight',79,45,1.25,colors=tide)
    style('Hainuo.Anchor','Fate',0,.42,'Portal_Exit_Undertow',108,12,colors=tide)
    style('Hainuo.Recall','TideSigil',4,.36,'Portal_Cast',160,6)
    style('Hainuo.Domain','TideSigil',1.5,domain_scale,'Gideon_Ultimate_Undertow',420,52)
    style('Hainuo.Shock','TideImpact',.64,.53,'Gideon_MeteorBigImpact_Undertow')
    style('Hainuo.TurretRewind','TideImpact',1.04,.91,'Greystone_Novaborn_HToKill_Resurrect Gideon_Meteor_Portal_Undertow',z=35)
    style('Milady.Drone','VoltLock',0,.48,'PrimaryZap_Muzzle PrimaryZap_Projectile_Trail',96,0,.25,colors=violet)
    style('Milady.Slow','VoltLock',1.5,.3,'ElectroGate_Side',95,8,ge='Milady_Slow50')
    style('Milady.Drop','VoltImpact',.74,.61,'Turret_Activation',colors=violet)
    style('Milady.Activating','Charge',1,.25,'VisionBot_Lensflare',68,40,exit_fx='PrimaryZap_Muzzle',ge='Summon_Activating')
    style('Milady.Frenzy','VoltLock',3,.48,'SpeedBuffActivate_Feet',64,4,.42,ge='Milady_MechFrenzy')
    style('Milady.MechExplode','VoltImpact',.46,.56,'StickyBomb_Explosion_Unattached PrimaryZap_Projectile_Explode',colors=violet)
    style('Milady.UltMark','VoltSigil',3,.36,'Turret_DamageFX ElectroGate_Side',163,38,.5)
    style('Milady.UltDetonate','Detonate',.65,.67,'StickyBomb_Explosion_Unattached PrimaryZap_Projectile_Explode_Player')
    palette=data(root+'DA_CombatEffects','MobaCuePalette',styles=styles)
    assert defaults(load(base+'Game/BP_MobaGameState')).get_editor_property('combat_effects')==palette

    def flight(name,scale,trail,second=None,hit=None):
        b=load(combat+'BP_'+name)
        if name.startswith('Hainuo'):comp(defaults(b),'body').set_material(0,core)
        props=dict(trail_template=particles[trail] if isinstance(trail,str) else trail,trail_scale=scale,
                   secondary_trail=particles.get(second))
        if hit:props['impact_particles']=particles[hit]
        setup(b,**props)
    flight('HainuoOrb',.45,'Gideon_Primary_Projectile',hit='Gideon_Primary_HitCharacter')
    flight('HainuoSpear',.57,'Gideon_RMB_Proj_Undertow','Gideon_Meteor_Trail_Undertow','Gideon_Burden_HitCharacter')
    flight('HainuoEcho',.42,'Gideon_Meteor_Trail_Undertow','Gideon_RMB_Proj_Undertow','Gideon_Burden_HitCharacter')
    flight('MiladyMissile',.51,'Gadget_Bullet_Trail_Smoke_Spline','PrimaryZap_Projectile_Trail','PrimaryZap_Projectile_Explode_Player')
    flight('MiladySignalDevice',.65,'VisionBot_Lensflare','PrimaryZap_Projectile_Trail','PrimaryZap_Muzzle')
    # Preserve the pre-migration minion and tower templates and uniform scales.
    flight('Projectile_Minion',.34,'Gideon_Primary_Projectile')
    flight('Projectile_Turret',1.,load(fx+'Turret/P_SentryTurretProjectile'))
    for family in ('Sun','Tide','Volt'):
        old=root+'M_'+family+'Ribbon'
        if assets.does_asset_exist(old):
            refs=assets.find_package_referencers_for_asset(old,True)
            assert not refs,(old,refs)
            assert assets.delete_asset(old)
    u.log('PHASE8 READY '+str(len(styles))+' styles / '+str(len(particles))+' systems')
