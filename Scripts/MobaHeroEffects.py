heroes=base+'Heroes/'
def timed(path,seconds,granted=None,cue=None,**stats):
    obj=bp(path,u.GameplayEffect)
    p=defaults(obj)
    p.modify()
    duration=p.get_editor_property('duration_magnitude')
    duration.import_text(f'(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value={seconds}))')
    p.set_editor_properties(dict(duration_policy=u.GameplayEffectDurationType.HAS_DURATION if seconds else u.GameplayEffectDurationType.INFINITE,duration_magnitude=duration,modifiers=modifiers(stats)))
    if granted:
        comps=p.get_editor_property('ge_components')
        tc=next((x for x in comps if x.get_class().get_name()=='TargetTagsGameplayEffectComponent'),None)
        if not tc:
            tc=u.new_object(u.load_class(None,'/Script/GameplayAbilities.TargetTagsGameplayEffectComponent'),outer=p)
            p.set_editor_property('ge_components',list(comps)+[tc])
        tags=tc.get_editor_property('InheritableGrantedTagsContainer')
        tags.import_text(f'(Added=(GameplayTags=((TagName="{granted}"))))')
        tc.set_editor_property('InheritableGrantedTagsContainer',tags)
    if cue:
        c=u.GameplayEffectCue()
        c.import_text(f'(GameplayCueTags=(GameplayTags=((TagName="{cue}"))))')
        p.set_editor_property('gameplay_cues',[c])
    return save(obj).generated_class()
def aura(effect):
    b=bp(gas+'GameplayCues/GCN_'+effect.replace('.','_'),'MobaGCN_Neutral')
    comp(defaults(b),'aura').set_template(load('/Game/Assets/Heroes/ParagonSparrow/FX/Particles/Sparrow/Abilities/Ultimate/FX/P_SparrowBuff'))
    return setup(b,gameplay_cue_tag=tag('GameplayCue.'+effect))
def impact(effect):
    return setup(bp(gas+'GameplayCues/GCN_'+effect.replace('.','_'),'MobaGCN_GroundImpact'),gameplay_cue_tag=tag('GameplayCue.'+effect),impact_actor_class=asset_class(base+'Presentation/BP_SkillImpact'))
def skill(hero,parent,montages,slot,strike,rng,shape='None',radius=0,offset=0,width=0,cost=0,cd=0,**opts):
    suffix=hero+'_'+slot
    preview=u.MobaAbilityPreviewInfo()
    preview.import_text(f'(Shape={shape},Radius={radius},ForwardOffset={offset},Width={width},CastRange={rng})')
    if cost:
        opts['cost_gameplay_effect_class']=setup(bp(gas+hero+'/GE_Cost_'+suffix,u.GameplayEffect),modifiers=modifiers(dict(Mana=-cost)))
    if cd:
        opts['cooldown_gameplay_effect_class']=timed(gas+hero+'/GE_CD_'+suffix,cd,'Cooldown.Skill.'+slot)
    return setup(bp(gas+hero+'/GA_'+suffix,parent),startup_input_tag=tag('Ability.Attack.Basic' if slot=='Attack' else 'Ability.Skill.'+slot),
        attack_montage=montages[slot],damage_effect_class=asset_class(gas+'GE_Damage_SetByCaller'),preview=preview,strike_time=strike,**opts)
def skin(b,model,abp=None,height=88):
    obj=defaults(b)
    obj.modify()
    c=comp(obj,'mesh')
    c.set_skeletal_mesh_asset(model)
    c.set_editor_properties(dict(relative_location=u.Vector(0,0,-height),relative_rotation=u.Rotator(0,0,-90)))
    if abp:
        c.set_editor_property('anim_class',abp)
    comp(obj,'overhead_health_bar_component').set_editor_property('widget_class',asset_class(ui+'WBP_OverheadHealthBar'))
def hero_def(hero,parent,art,ge,skills,display,title,info,**props):
    model,abp,seq,m=art
    b=bp(character+'BP_Hero_'+hero,parent)
    skin(b,model,abp)
    pawn=setup(b,death_montage=m['Death'],death_effect_class=asset_class(gas+'GE_State_Dead'),respawn_restore_effect_class=asset_class(gas+'GE_RespawnRestore'),**props)
    labels={}
    for slot,(name,desc) in zip('QWE',info):
        label=u.MobaAbilityDisplayInfo()
        label.set_editor_properties(dict(name=name,description=desc))
        labels[tag('Ability.Skill.'+slot)]=label
    definition=data(heroes+'DA_Hero_'+hero,'MobaHeroDefinition',hero_id=hero,display_name=display,role_title=title,hero_pawn_class=pawn,default_attributes_effect=ge,startup_abilities=skills,ability_display_map=labels)
    gs=load(base+'Game/BP_MobaGameState')
    all_heroes=list(defaults(gs).get_editor_property('hero_catalog'))
    if definition not in all_heroes:all_heroes.append(definition)
    setup(gs,hero_catalog=all_heroes)
    u.log('ASSEMBLY '+hero+' catalog '+str(len(all_heroes)))
def reward(unit,gold,xp):
    rules=load(base+'Items/DA_Economy')
    rewards=rules.get_editor_property('rewards')
    val=u.MobaReward()
    val.import_text(f'(Gold={gold},Experience={xp})')
    rewards[tag('Unit.Summon.'+unit)]=val
    rules.set_editor_property('rewards',rewards)
    save(rules)

def sigil(effect,radius,color,double=True):
    ring=defaults(load(base+'Presentation/BP_SkillIndicator')).get_editor_property('SelfAoEMaterial')
    return setup(bp(gas+'GameplayCues/GCN_'+effect.replace('.','_'),'MobaGCN_Sigil'),gameplay_cue_tag=tag('GameplayCue.'+effect),ring_material=ring,radius=radius,color=u.LinearColor(*color,1),double_ring=double)
