import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaHeroArt.py').read_text(encoding='utf8'))
exec((scripts/'MobaHeroes.py').read_text(encoding='utf8'))
folder='/Game/Assets/Heroes/ParagonGideon/Characters/Heroes/Gideon/'
hero='Hainuo'
rec=folder.replace('ParagonGideon','ParagonGideon_Recovered')
model=folder+'Meshes/Gideon'
if load(model).get_editor_property('skeleton')!=load(folder+'Animations/Idle').get_editor_property('skeleton'):
    model=rec+'Meshes/Gideon'
u.log('Hainuo mesh '+model)
art=art_for(hero,model,folder+'Animations/',dict(idle='Idle',run='Jog_Fwd',attack='Primary_Attack_A_Medium',cast='Cast',death='Death_Back',sweep='Primary_Attack_C_Medium',rift='Cosmic_Rift',recall='Recall',dash='Torn_Space'),dict(Attack=('attack',.69),Heavy=('sweep',.69),Q=('cast',.72),CloseQ=('rift',.8),W=('dash',.52),E=('recall',1.42),Death=('death',1.5)))
m=art[-1]
path=gas+hero+'/GE_Hainuo_'
for name,radius,color,double in [('Anchor',108,(.05,.74,1),True),('Recall',160,(.2,.55,1),True),('Mark',56,(1,.68,.14),False),('FormMelee',70,(.13,.67,1),False)]:
    sigil('Hainuo.'+name,radius,color,double)
impact('Hainuo.Shock')
beacon=timed(path+'Anchor',0,cue='GameplayCue.Hainuo.Anchor')
anchor=setup(bp(character+'BP_HainuoAnchor','MobaHainuoAnchor'),beacon_effect=beacon)
mark=timed(path+'Mark',5,'State.Mark.Hainuo','GameplayCue.Hainuo.Mark')
ranged=timed(path+'FormRanged',0,'State.Form.Ranged')
melee=timed(path+'FormMelee',0,'State.Form.Melee','GameplayCue.Hainuo.FormMelee',MaxHealth=200,Armor=30,MoveSpeed=30)
haste=timed(path+'Haste',2,MoveSpeed=1.25)
recall=timed(path+'Recall',1.5,'State.Combat.Untargetable','GameplayCue.Hainuo.Recall')
def bolt(name,speed,linear=False,**options):
    b=bp(combat+'BP_Hainuo'+name,'MobaHainuoBolt')
    obj=defaults(b)
    obj.set_editor_properties(dict(trail_template=load('/Game/Assets/Heroes/ParagonGideon/FX/Particles/Gideon/Abilities/Primary/FX/P_Gideon_Primary_Projectile'),
                                   trail_scale=.49 if linear else .45))
    body=comp(obj,'body')
    body.set_static_mesh(load('/Engine/BasicShapes/Sphere'))
    body.set_relative_scale3d(u.Vector(.88,.10,.10) if name!='Orb' else u.Vector(.21,.21,.21))
    body.set_material(0,load('/Game/Assets/Maps/MojiaSkybridge/M_BlueCrystalFlow') if assets.does_asset_exist('/Game/Assets/Maps/MojiaSkybridge/M_BlueCrystalFlow') else load('/Engine/BasicShapes/BasicShapeMaterial'))
    return setup(b,mark_effect=mark,mode=u.MobaProjectileMode.LINEAR_DIRECTION if linear else u.MobaProjectileMode.HOMING_TARGET,speed=speed,max_range=950 if linear else 1650,hit_radius=44 if linear else 18,**options)
orb=bolt('Orb',1280)
echo=bolt('Echo',1350)
spear=bolt('Spear',1450,True,echo=echo,echo_damage=asset_class(gas+'GE_Damage_SetByCaller'))
def ability(*args,**kw):return skill(hero,'MobaGA_Hainuo',m,*args,**kw)
skills=[ability('Attack',.24,650,shot=orb,sweep=m['Heavy'],mark_effect=mark,ability_power_scale=.28),
        ability('Q',.22,950,'Line',width=88,cost=35,cd=3,shot=spear,sweep=m['CloseQ'],mark_effect=mark,base_damage=100,attack_damage_scale=0,ability_power_scale=1.25),
        ability('W',.13,450,'Line',width=90,cost=35,cd=4,haste=haste),
        ability('E',1,380,'Circle',radius=380,cost=65,cd=25,recall=recall,base_damage=145,attack_damage_scale=0,ability_power_scale=1.1)]
staff=load('/Game/Assets/HeroPrototypes/Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff')
old_hero=defaults(bp(character+'BP_Hero_Hainuo','MobaHainuo'))
if 'staff' in dir(old_hero):comp(old_hero,'staff').set_static_mesh(staff)
ge=attrs('GE_Hainuo_DefaultAttributes',dict(MaxHealth=600,Health=600,MaxMana=450,Mana=450,MoveSpeed=445,Armor=15,AttackDamage=55,AbilityPower=35))
hero_def(hero,'MobaHainuo',art,ge,skills,'海诺','法师  ·  双形态',[('命刃追芒','远程飞矛追击印记，近战环扫回复生命'),('命途行游','突进后近敌切换近战，远离敌人获得加速'),('命运回溯','短暂无敌，返回锚点恢复生命并震击周围')],ranged=ranged,melee=melee,anchor_class=anchor)
u.log('ASSEMBLY Phase5B ready')
