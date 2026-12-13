"""Phase 7. Reuse existing art, map, character blueprints and HUD layout."""
import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaHeroes'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))
def effect(name,sec,states='',cue=None,**stats):
    path=gas+name.split('_')[0]+'/GE_'+name
    grants=states.split()
    timed(path,sec,grants[0] if grants else None,cue,**stats)
    obj=load(path)
    default=defaults(obj)
    if len(grants)>1:
        tc=next(c for c in default.get_editor_property('ge_components') if c.get_class().get_name()=='TargetTagsGameplayEffectComponent')
        tags=tc.get_editor_property('InheritableGrantedTagsContainer')
        tags.import_text('(Added=(GameplayTags=('+','.join('(TagName="'+t+'")' for t in grants)+')))')
        tc.modify()
        tc.set_editor_property('InheritableGrantedTagsContainer',tags)
    return save(obj).generated_class()
def ga(hero,slot,cd=0,step=0,cost=0,more=0,preview=None,**values):
    suffix=hero+'_'+slot
    if cd:
        values.update(cooldown_base=cd,cooldown_step=step,mana_base=cost,mana_per_rank=more,
                      cooldown_gameplay_effect_class=timed(gas+hero+'/GE_CD_'+suffix,cd,'Cooldown.Skill.'+slot),
                      cost_gameplay_effect_class=None)
    if preview:
        info=u.MobaAbilityPreviewInfo()
        info.import_text('(Shape=%s,Radius=%s,ForwardOffset=%s,Width=%s,CastRange=%s)'%preview)
        values.update(preview=info)
    return setup(load(gas+hero+'/GA_'+suffix),**values)
def update(hero,descriptions,ge=None):
    obj=load(heroes+'DA_Hero_'+hero)
    labels={}
    for slot,(name,desc) in zip('QWE',descriptions):
        label=u.MobaAbilityDisplayInfo()
        label.set_editor_properties(dict(name=name,description=desc))
        labels[tag('Ability.Skill.'+slot)]=label
    skills=[asset_class(gas+hero+'/GA_'+hero+'_'+k) for k in ('Attack','Q','W','E')]
    obj.modify()
    if ge:obj.set_editor_property('default_attributes_effect',ge)
    obj.set_editor_properties(dict(startup_abilities=skills+[recall],ability_display_map=labels))
    save(obj)
    u.log('ASSEMBLY configured '+hero+' Q W E T')
for name,radius,color in [('LiuEr.PoleVault',100,(1,.52,.06)),('LiuEr.CloudRecall',115,(.28,.88,1)),('LiuEr.UltClones',355,(1,.26,.08)),('Hainuo.Domain',420,(.18,.63,1))]:
    sigil(name,radius,color)
    setup(load(gas+'GameplayCues/GCN_'+name.replace('.','_')),lift_height=108 if name.endswith('PoleVault') else 0,
          countdown_seconds=1.5 if name.endswith('Domain') else 0)
for name in ('Milady.MechExplode','Hainuo.TurretRewind'):impact(name)
recall=setup(bp(gas+'GA_Recall','MobaGA_Recall'),startup_input_tag=tag('Ability.Utility.Recall'),
    recall_effect=timed(gas+'GE_Recalling',0,'State.Ability.Recalling','GameplayCue.Hainuo.Recall'),
    cloud_effect=effect('LiuEr_CloudRecall',0,'State.Ability.CloudRecall','GameplayCue.LiuEr.CloudRecall'))
le='LiuEr'
enhance=effect('LiuEr_EnhancedAttack',5,'State.Buff.LiuErEnhancedAttack')
stun=effect('LiuEr_Stun',.5,'State.CrowdControl.Stun','GameplayCue.Status.Stun')
sunk=effect('LiuEr_Sunk',1,'State.Debuff.LiuErSunk State.Debuff.Slow',MoveSpeed=.65)
combo=effect('LiuEr_Combo',0,'State.Ability.LiuErCombo')
charge=effect('LiuEr_WCharging',0,'State.Ability.LiuErWCharging','GameplayCue.LiuEr.PoleVault')
strikes=effect('LiuEr_UltUntargetable',0,'State.Ability.LiuErUltStrikes State.Combat.Untargetable','GameplayCue.LiuEr.UltClones')
channel=effect('LiuEr_UltChannel',0,'State.Ability.LiuErUltChanneling')
air=effect('LiuEr_Knockup',.5,'State.CrowdControl.Airborne')
ga(le,'Attack',sequence_effect=combo)
ga(le,'Q',7.5,.3,45,preview=('Circle',210,200,0,410),orient_to_aim_direction=True,base_damage=95,attack_damage_scale=1.1,stun_effect=stun,sunk_effect=sunk,enhanced_effect=enhance)
ga(le,'W',8,.3,45,preview=('TargetLocationCircle',220,0,0,480),sequence_effect=charge,stun_effect=stun,sunk_effect=sunk,enhanced_effect=enhance)
ga(le,'E',45,4.5,140,preview=('Circle',420,0,0,540),sequence_effect=strikes,channel_effect=channel,airborne_effect=air,stun_effect=None,enhanced_effect=enhance)
ge=attrs('GE_LiuEr_DefaultAttributes',dict(MaxHealth=600,Health=600,MaxMana=300,Mana=300,AttackDamage=60,Armor=20,MoveSpeed=450,CritChance=.2,CritDamage=1.5,MaxEnergy=60,Energy=0))
update(le,[('前尘断灭','向前劈击，视为普攻。晕眩并陷地，获得15心能，每命中一人回血，非英雄减半。'),
           ('冲霄撼岳','长按立棍蓄力获得至多30心能，松开突进劈击并晕眩、陷地，获得15心能。取消返还20%冷却。'),
           ('十方俱焚','化身四连击期间无法选中。蓄势后冲刺，消耗30心能增伤并击退，60心能额外击飞。蓄势打断返还30%冷却。')],ge)
hn='Hainuo'
mark=effect('Hainuo_Mark',7,'State.Mark.Hainuo','GameplayCue.Hainuo.Mark')
for name in ('Orb','Spear','Echo'):
    setup(load(combat+'BP_Hainuo'+name),mark_effect=None if name=='Orb' else mark,echo=None,echo_damage=asset_class(gas+'GE_Damage_SetByCaller'))
ga(hn,'Attack',ability_power_scale=0,mark_effect=None)
ga(hn,'Q',5,.2,30,5,extra_shot=asset_class(combat+'BP_HainuoEcho'),mark_effect=mark,
   slow=effect('Hainuo_MeleeSlow',2,'State.Debuff.HainuoSlow State.Debuff.Slow',MoveSpeed=.7))
ga(hn,'W',6,.2,40,5,full_melee=effect('Hainuo_WMeleeMaxHP',0,'State.Form.Melee','GameplayCue.Hainuo.FormMelee',MaxHealth=200),
   half_melee=effect('Hainuo_WHalfMelee',0,'State.Form.Melee','GameplayCue.Hainuo.FormMelee',MaxHealth=100),
   haste=effect('Hainuo_WRangedHaste',2,'State.Buff.HainuoHaste',MoveSpeed=1.4),
   half_haste=effect('Hainuo_WHalfHaste',2,'State.Buff.HainuoHaste',MoveSpeed=1.2))
ga(hn,'E',80,5,80,10,preview=('Circle',420,0,0,420),mark_effect=mark,
   recall=effect('Hainuo_Domain',1.5,'State.Ability.HainuoDomain State.CrowdControl.Unstoppable State.CrowdControl.Root','GameplayCue.Hainuo.Domain',DamageReduction=.45))
update(hn,[('命刃·追芒 / 旋击','远程对前方印记敌人追加神杖，重复命中造成30%伤害。近战环扫减速，命中印记回复生命。'),
           ('命途行游','位移后附近有敌方英雄则进入近战，增加生命上限并回复生命，否则进入远程并加速。同形态效果减半。'),
           ('命运回溯','展开领域，获得减伤、回复与霸体，期间无法移动。1.5秒后造成伤害并回到远程锚点，回溯领域内己方防御塔5秒。')])
ml='Milady'
missile=asset_class(combat+'BP_MiladyMissile')
setup(load(combat+'BP_MiladyDrone'),missile=missile,slow=effect('Milady_Slow50',1.5,'State.Debuff.MiladySlow State.Debuff.Slow',MoveSpeed=.5))
device=bp(combat+'BP_MiladySignalDevice','MobaSignalDevice')
trail=comp(defaults(device),'trail')
trail.set_template(comp(defaults(load(combat+'BP_MiladyMissile')),'trail').get_editor_property('template'))
trail.set_relative_scale3d(u.Vector(.76,.76,.76))
signal=setup(device,speed=1200,slow=effect('Milady_UltSlow30',3,'State.Debuff.MiladyUltSlow State.Debuff.Slow',MoveSpeed=.7),
             stun_effect=effect('Milady_UltStun',.75,'State.CrowdControl.Stun','GameplayCue.Status.Stun'),
             frenzy=effect('Milady_MechFrenzy',3,'State.Buff.MechFrenzy',MoveSpeed=2))
ga(ml,'Q',8,.4,60,base_damage=70,ability_power_scale=.07)
ga(ml,'W',3,0,25,base_damage=100,ability_power_scale=.2,activation_effect=timed(gas+'Milady/GE_Summon_Activating',1,'State.Summon.Activating'))
ga(ml,'E',35,5,100,signal=signal)
update(ml,[('空中力量','飞行器扫射两次后发射追踪导弹。再按分裂，两架子机同时命中才会减速50%。'),
           ('强制入侵','指定地点造成法术伤害，召唤两个机械仆从，1秒后激活。最多储备三次。'),
           ('浩劫磁场','发射信号装置标记目标，持续造成法伤，仆从狂暴集火。3秒后按总损血爆破，击杀额外召唤三个仆从。')])
act=create(player+'IA_Recall',u.InputAction,None)
act.set_editor_property('value_type',u.InputActionValueType.BOOLEAN)
save(act)
imc=load(player+'IMC_MobaDefault')
imc.unmap_key(act,key('T'))
imc.map_key(act,key('T'))
save(imc)
cfg=load(player+'DA_MobaInputConfig')
bindings=[v for v in cfg.get_editor_property('ability_bindings') if v.get_editor_property('input_action')!=act]
bind=u.MobaAbilityInputBinding()
bind.set_editor_properties(dict(input_action=act,input_tag=tag('Ability.Utility.Recall'),preview_on_hold_activate_on_release=False))
cfg.set_editor_property('ability_bindings',bindings+[bind])
save(cfg)
catalog=defaults(load(base+'Game/BP_MobaGameState')).get_editor_property('hero_catalog')
assert len(catalog)==3 and {str(c.get_editor_property('hero_id')) for c in catalog}=={le,hn,ml}
for entry in catalog:
    assert entry.get_editor_property('hero_pawn_class') and entry.get_editor_property('default_attributes_effect')
    skills=list(entry.get_editor_property('startup_abilities'))
    assert len(skills)==5 and all(skills) and recall in skills
    for skill_class in skills[:-1]:
        cdo=u.get_default_object(skill_class)
        assert cdo.get_editor_property('attack_montage') and cdo.get_editor_property('damage_effect_class')
assert any(w.widget and w.widget.get_name()=='PassiveLabel' for w in widgets.get_widgets(load(ui+'WBP_BattleHUD')).widgets)
u.log('ASSEMBLY COMPLETE HeroCatalog=3, 15 startup abilities, HUD PassiveLabel, preserved map')
