import unreal as u, sys
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
phase='Phase3B'
items=base+'Items/'
def data(path,name,**values):
    f=u.DataAssetFactory()
    f.set_editor_property('data_asset_class',cls(name))
    obj=create(path,cls(name),f)
    obj.modify()
    obj.set_editor_properties(values)
    return save(obj)
def modifiers(values):
    out=[]
    for name,value in values.items():
        prop='/Script/MobaDemo.MobaAttributeSet'
        op='MultiplyAdditive' if name=='MoveSpeed' and value<2 else 'AddBase'
        m=u.GameplayModifierInfo()
        m.import_text(f"""(Attribute=(AttributeName="{name}",Attribute={prop}:{name},AttributeOwner="/Script/CoreUObject.Class'{prop}'"),ModifierOp={op},ModifierMagnitude=(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value={value})))""")
        out.append(m)
    return out
def infinite(path,**values):
    return setup(bp(path,u.GameplayEffect),duration_policy=u.GameplayEffectDurationType.INFINITE,modifiers=modifiers(values))
catalog=[]
for keyname,label,cost,summary,stats in [
 ('IronSword','铁剑',300,'攻击 +20',dict(AttackDamage=20)),
 ('ShadowBlade','影刃',900,'攻击 +55   移速 +5%',dict(AttackDamage=55,MoveSpeed=1.05)),
 ('SpellBook','秘典',300,'法强 +35',dict(AbilityPower=35)),
 ('ArcaneStaff','奥术杖',950,'法强 +95   法力 +200',dict(AbilityPower=95,MaxMana=200)),
 ('ClothArmor','布甲',280,'护甲 +25',dict(Armor=25)),
 ('VitalCrystal','红晶',320,'生命 +250',dict(MaxHealth=250)),
 ('TitanPlate','泰坦甲',950,'生命 +450   护甲 +60',dict(MaxHealth=450,Armor=60)),
 ('SwiftBoots','疾行靴',350,'移速 +45',dict(MoveSpeed=45)),
 ('ManaPendant','蓝坠',600,'法力 +300   法强 +30',dict(MaxMana=300,AbilityPower=30))]:
    ge=infinite(items+'GE_'+keyname,**stats)
    catalog.append(data(items+'Item_'+keyname,'MobaItemDefinition',item_id='Item_'+keyname,display_name=label,cost=cost,stat_summary=summary,description=label+'  '+summary,item_effect_class=ge))
rewards={}
for name,g,x in [('Minion.Melee',45,60),('Minion.Ranged',55,70),('Neutral.Crab',80,90),('Neutral.Elite',140,150),('Structure.Tower',250,200),('Hero',300,220)]:
    val=u.MobaReward()
    val.import_text(f'(Gold={g},Experience={x})')
    rewards[tag('Unit.'+name)]=val
rules=data(items+'DA_Economy','MobaEconomyConfig',catalog=catalog,rewards=rewards,growth_effect=infinite(gas+'GE_LevelUp',MaxHealth=90,MaxMana=40,AttackDamage=6,AbilityPower=8,Armor=3))
setup(load(base+'Game/BP_MobaGameState'),economy=rules)
attrs('GE_QA_Shield',dict(Shield=100,Mana=10))
u.log('ASSEMBLY economy saved')

b=bp(gas+'GameplayCues/GCN_Buff_Neutral','MobaGCN_Neutral')
comp(defaults(b),'aura').set_template(load('/Game/Assets/Heroes/ParagonSparrow/FX/Particles/Sparrow/Abilities/Ultimate/FX/P_SparrowBuff'))
setup(b,gameplay_cue_tag=tag('GameplayCue.Buff.Neutral'))
setup(bp(gas+'GameplayCues/GCN_Pickup_Heal','MobaGCN_GroundImpact'),gameplay_cue_tag=tag('GameplayCue.Pickup.Heal'),impact_actor_class=asset_class(base+'Presentation/BP_SkillImpact'))
regen=bp(gas+'GE_RiverMana',u.GameplayEffect)
obj=defaults(regen)
duration=obj.get_editor_property('duration_magnitude')
duration.import_text('(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value=45))')
period=obj.get_editor_property('period')
period.set_editor_property('value',1.)
mana=setup(regen,duration_policy=u.GameplayEffectDurationType.HAS_DURATION,duration_magnitude=duration,period=period,modifiers=modifiers(dict(Mana=4)))
creeps=[]
for name,model,unit,hp,ad,buff in [('RiverCrab','TurtleShell','Crab',680,44,dict(MoveSpeed=45)),('Elite','Beholder','Elite',1150,73,dict(AttackDamage=20,AbilityPower=35))]:
    folder='/Game/Assets/Minions/MonsterForSurvivalGame/'
    mesh=load(folder+'Mesh/PBR/'+model+'_SK')
    clips=[load(folder+'Animation/PBR/'+model+'/'+model+'_'+clip+'_ANIM') for clip in ['IdleNormal','Run','Attack01','Die']]
    assert all(c.get_editor_property('skeleton')==mesh.get_editor_property('skeleton') and c.get_play_length()>0 for c in clips)
    b=bp(minions+'BP_Neutral_'+name,'MobaNeutralCreepCharacter')
    obj=defaults(b)
    comp(obj,'mesh').set_skeletal_mesh_asset(mesh)
    comp(obj,'overhead_health_bar_component').set_editor_property('widget_class',asset_class(ui+'WBP_OverheadHealthBar'))
    ge=attrs('GE_'+name+'_DefaultAttributes',dict(MaxHealth=hp,Health=hp,AttackDamage=ad,Armor=10,MoveSpeed=380))
    bonus=setup(bp(gas+'GE_Buff_'+name,'MobaNeutralBuff'),modifiers=modifiers(buff))
    creeps.append(setup(b,unit_type_tag=tag('Unit.Neutral.'+unit),default_attributes_effect=ge,startup_abilities=[asset_class(gas+'GA_Minion_MeleeAttack')],kill_buff_effect_class=bonus,mana_regen_effect_class=mana if unit=='Crab' else None,idle_animation=clips[0],run_animation=clips[1],attack_animation=clips[2],death_animation=clips[3]))
u.log('ASSEMBLY creeps saved')
heal=save(bp(gas+'GE_Recovery','MobaRecoveryEffect')).generated_class()
pack=setup(bp(base+'Game/BP_HealPack','MobaHealPackActor'),heal_effect_class=heal)
by={a.get_actor_label():a for a in actors.get_all_level_actors()}
for i,side in enumerate(['Blue','Red']):
    anchor=by['PlayerStart_'+side]
    fountain=place('Regen_'+side,cls('MobaFountainRegenVolume'),anchor.get_actor_location(),u.Rotator())
    fountain.set_editor_properties(dict(team_tag=tag('Team.'+side),heal_effect_class=heal))
    pos=by['Trigger_HealPack_'+side].get_actor_location()
    pickup=place('Pickup_'+side,pack,pos,u.Rotator())
    pickup.set_editor_property('visuals',[a for n,a in by.items() if side+'_HealPack_' in n and any(t in n for t in ['Core','Jade','FX','Light'])])
    camp=place('Camp_'+['North','South'][i],cls('MobaNeutralCampSpawner'),u.Vector(0,1370*(1-2*i),80),u.Rotator())
    camp.set_editor_property('creep_class',creeps[i])
assert level.save_current_level()
u.log('ASSEMBLY map saved')
exec((scripts/'MobaShop.py').read_text(encoding='utf8'))
u.log('ASSEMBLY 3B COMPLETE')
