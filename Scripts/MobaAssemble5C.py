import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaHeroArt.py').read_text(encoding='utf8'))
exec((scripts/'MobaHeroes.py').read_text(encoding='utf8'))
hero='Milady'
folder='/Game/ParagonGadget/Characters/Heroes/Gadget/'
seqs=folder+'Animations/'
names=[n.split('.')[-1] for n in assets.list_assets(seqs,False) if 'Montage' not in n]
u.log('MIL available '+str([n for n in names if any(k in n.lower() for k in ['run','fire','attack','fwd','shot','ability','shoot'])]))
def available(*options):return next(n for n in options if n in names)
art=art_for(hero,folder+'Meshes/Gadget',seqs,dict(idle='Idle',run=available('Jog_Fwd','Run_Fwd','Jog_Fwd_CircleLeft'),attack=available('Primary_Attack_A','Attack_A','Fire','Cast'),q='Ability_Q',w='Cast',e='Ability_Reload',death='Death_Fwd'),dict(Attack=('attack',.7),Q=('q',.64),W=('w',.48),E=('e',.8),Death=('death',1.6)))
m=art[-1]
path=gas+hero+'/GE_Milady_'
sigil('Milady.Drone',96,(.12,.78,1),False)
sigil('Milady.UltMark',145,(1,.09,.27))
setup(load(gas+'GameplayCues/GCN_Milady_UltMark'),countdown_seconds=3)
impact('Milady.UltDetonate')
impact('Milady.Drop')
slow=timed(path+'Slow',1,'State.Debuff.MiladySlow',MoveSpeed=.75)
field=timed(path+'UltMark',3,'State.Mark.MiladyUlt','GameplayCue.Milady.UltMark')
rally=timed(path+'Rally',3,MoveSpeed=130)
stun=timed(path+'Stun',.75,'State.CrowdControl.Stun','GameplayCue.Status.Stun')
flight=timed(path+'Flight',0,cue='GameplayCue.Milady.Drone')
reward('Mech',10,8)
bot='/Game/Assets/HeroPrototypes/Milady/GroundRobot/OriginalFBX/Quaternius_GroundAttendant'
model=load(bot)
clips=[load(bot+'_Anim_RobotArmature_Robot_'+n) for n in ['Idle','Running','Punch','Death']]
assert all(a.get_editor_property('skeleton')==model.get_editor_property('skeleton') and a.get_play_length()>0 for a in clips)
b=bp(minions+'BP_Summon_MiladyMech','MobaMiladyMechCharacter')
skin(b,model,height=72)
comp(defaults(b),'mesh').set_relative_scale3d(u.Vector(.27,.27,.27))
mech=setup(b,unit_type_tag=tag('Unit.Summon.Mech'),default_attributes_effect=attrs('GE_MiladyMech_Default',dict(MaxHealth=240,Health=240,MoveSpeed=420,AttackDamage=35)),startup_abilities=[asset_class(gas+'GA_Minion_MeleeAttack')],idle_animation=clips[0],run_animation=clips[1],attack_animation=clips[2],death_animation=clips[3])
exec((scripts/'MobaMechMaterial.py').read_text(encoding='utf8'))
d=bp(combat+'BP_MiladyDrone','MobaMiladyDroneActor')
comp(defaults(d),'model').set_skeletal_mesh_asset(load(folder+'Meshes/gadget_bot'))
drone=setup(d,flight_effect=flight,slow=slow)
p=bp(combat+'BP_MiladyMissile','MobaProjectileBase')
vfx=comp(defaults(p),'trail')
vfx.set_template(load(fx+'Turret/P_SentryTurretProjectile'))
vfx.set_relative_scale3d(u.Vector(.5,.5,.5))
missile=setup(p,speed=1500)
damage=asset_class(gas+'GE_Damage_SetByCaller')
attack=setup(bp(gas+'Milady/GA_Milady_Attack','MobaGA_RangedProjectileAttack'),startup_input_tag=tag('Ability.Attack.Basic'),projectile_class=missile,attack_range=680,attack_montage=m['Attack'],strike_time=.21,damage_effect_class=damage,ability_power_scale=.3)
def ability(*args,**opts):return skill(hero,'MobaGA_Milady',m,*args,attack_damage_scale=0,**opts)
skills=[attack,
 ability('Q',.14,1050,'Line',width=320,cost=40,cd=6,base_damage=40,ability_power_scale=.34),
 ability('W',.17,750,'TargetLocationCircle',radius=180,cost=25,cd=.5,base_damage=65,ability_power_scale=.42),
 ability('E',.19,750,'SingleTarget',radius=80,cost=75,cd=18,base_damage=135,ability_power_scale=1,stun_effect=stun)]
ge=attrs('GE_Milady_DefaultAttributes',dict(MaxHealth=600,Health=600,MaxMana=480,Mana=480,MoveSpeed=435,Armor=15,AttackDamage=53,AbilityPower=40))
hero_def(hero,'MobaMilady',art,ge,skills,'米莱狄','法师  ·  机械军团',[('空中支援','飞行扫射，再按 Q 分裂并减速敌人'),('强制入侵','空投两只机械仆从，最多储存三次'),('浩劫磁场','标记敌人或建筑，指挥集火并在三秒后引爆')],damage_effect=damage,mech=mech,drone_class=drone,magnetic_field=field,rally=rally)
u.log('ASSEMBLY Phase5C ready')
