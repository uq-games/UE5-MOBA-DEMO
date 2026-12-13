import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaHeroArt.py').read_text(encoding='utf8'))
exec((scripts/'MobaHeroes.py').read_text(encoding='utf8'))
art=liuer_art()
mesh,abp,seq,m=art
hero='LiuEr'
path=gas+hero+'/GE_LiuEr_'
aura('LiuEr.Shield')
aura('LiuEr.Clone')
impact('LiuEr.Slam')
guard=timed(path+'Shield',3.5,'State.Buff.LiuErShieldReactive','GameplayCue.LiuEr.Shield',MoveSpeed=1.25)
counter=timed(path+'Counter',1,'State.Buff.LiuErCounter',MoveSpeed=90)
enhance=timed(path+'EnhancedAttack',4,'State.Buff.LiuErEnhancedAttack')
mark=timed(path+'Mark',5,'State.Mark.LiuEr')
clonefx=timed(path+'Clone',0,cue='GameplayCue.LiuEr.Clone')
reward('Clone',12,10)
ai=setup(bp(minions+'BP_CloneAI','MobaMinionAIController'),aggro_radius=500,leash_distance=500)
b=bp(minions+'BP_Summon_LiuErClone','MobaSummonCharacter')
skin(b,mesh,height=72)
clone=setup(b,ai_controller_class=ai,appearance_effect=clonefx,unit_type_tag=tag('Unit.Summon.Clone'),default_attributes_effect=attrs('GE_Clone_DefaultAttributes',dict(MaxHealth=310,Health=310,MoveSpeed=470,AttackDamage=40)),startup_abilities=[asset_class(gas+'GA_Minion_MeleeAttack')],idle_animation=seq['idle'],run_animation=seq['run'],attack_animation=seq['attack'],death_animation=seq['death'])
def ability(*args,**kw):return skill(hero,'MobaGA_LiuEr',m,*args,**kw)
skills=[ability('Attack',.24,155,heavy_montage=m['Heavy']),
        ability('Q',.05,0,cost=40,cd=8,guard_effect=guard,enhanced_effect=enhance,orient_to_aim_direction=False),
        ability('W',.12,480,'Line',width=90,cost=40,cd=5,clone_class=clone,enhanced_effect=enhance),
        ability('E',.39,540,'Circle',radius=320,offset=220,cost=60,cd=12,base_damage=85,attack_damage_scale=1.25,stun_effect=timed(path+'Stun',1,'State.CrowdControl.Stun','GameplayCue.Status.Stun'),mark_effect=mark,enhanced_effect=enhance)]
hero_def(hero,'MobaLiuErCharacter',art,asset_class(gas+'GE_HeroDefaultAttributes'),skills,'心魔六耳','近战  ·  突进战士',[
 ('妖气护身','获得护盾与加速，抵挡英雄伤害时再次加速'),
 ('真假心魔','向前突进，在起点留下一个战斗分身'),
 ('心魔降世','击飞并标记敌人，普攻引爆印记')],counter_effect=counter)
exec((scripts/'MobaRoster.py').read_text(encoding='utf8'))
u.log('ASSEMBLY Phase5A ready')
