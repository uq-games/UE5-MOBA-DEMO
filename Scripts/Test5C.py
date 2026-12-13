roster.update(drone=('Milady','LiuEr'),swarm=('Milady','Hainuo'),magnet=('Milady','Hainuo'),siege=('Milady','LiuEr'))
def mechs(w):return [a for a in units(w,cls('MiladyMechCharacter')) if not a.is_dead()]
def drones(w):return units(w,cls('MiladyDroneActor'))
def charges(a):return a.get_editor_property('charges').get_editor_property('state').get_editor_property('current')
def ult(a):return tagged(a,'State.Mark.MiladyUlt')
def fire(pc,key,target,delay):
 aim(pc,pos(target) if isinstance(target,u.Actor) else target)
 yield .12
 castat(pc,key,target)
 yield delay
def drone(server,clients,pcs):
 b=pcs['Blue']
 blue,red=heroes(server)
 goto(blue,-1100,580)
 goto(red,-815,580)
 yield .67
 check('Gadget staff-free custom animation blueprint',all('ABP_MobaMilady' in h.get_editor_property('mesh').get_anim_instance().get_name() for h in (blue,b.get_controlled_pawn())))
 before=hp(red)
 yield from fire(b,'Move',red,1.21)
 check('ranged right click missile',hp(red)<before,hp(red))
 before=hp(red)
 mp=attr(blue,'Mana')
 active='State.Ability.MiladyQActive'
 yield from fire(b,'SkillQ',red,.52)
 check('Q flies, hits and replicates',tagged(blue,active) and tagged(b.get_controlled_pawn(),active) and hp(red)<before and all(len(drones(w))==1 for w in [server,*clients]),(hp(red),before,[len(drones(w)) for w in [server,*clients]]))
 check('second cast HUD', '分裂' in str(widget(ui(b),u.TextBlock,'SlotQ').get_text()))
 first=hp(red)
 castat(b,'SkillQ',red)
 for _ in range(14):
  if len(drones(server))==2 and all(len(drones(w))==2 for w in clients) and tagged(red,'State.Debuff.MiladySlow'):break
  yield .025
 def yaws(w):return sorted(round(a.get_actor_rotation().yaw) for a in drones(w))
 check('split into +/-18 and no duplicate cost',yaws(server)==[-18,18] and not tagged(blue,active) and tagged(blue,'Cooldown.Skill.Q') and attr(blue,'Mana')==mp-40,(yaws(server),mp,attr(blue,'Mana'),tagged(blue,active)))
 check('child sweep slows target',tagged(red,'State.Debuff.MiladySlow') and attr(red,'MoveSpeed')==337.5,(attr(red,'MoveSpeed'),hp(red)))
 check('overlapping fragments reduce second hit by half',abs((first-hp(red))-67)<.1,(first,hp(red)))
 frames=[]
 for i in range(8):
  frames.append([len(drones(w)) for w in clients])
  yield .035
 shot(b,'MiladySplit')
 check('continuous dual drone replicas for eight samples',all(v==[2,2] for v in frames),frames)
 yield 1.1
 check('fragments and slow expire',all(not drones(w) for w in [server,*clients]) and attr(red,'MoveSpeed')==450)
 resetcd(blue,'Q')
 yield .36
 yield from fire(b,'SkillQ',red,.42)
 check('second launch active',tagged(blue,active))
 shot(b,'MiladyDrone')
 yield 1.69
 check('unsplit flight auto-clears',not tagged(blue,active) and all(not drones(w) for w in [server,*clients]))
def swarm(server,clients,pcs):
 b=pcs['Blue']
 blue,red=heroes(server)
 b.server_purchase_item('Item_SpellBook')
 yield .43
 check('W starts at three, AP item purchased',charges(blue)==charges(b.get_controlled_pawn())==3 and attr(blue,'AbilityPower')==75)
 while G.get_time_seconds(server)<state['battle']+5.3:yield .2
 enemies=[a for a in units(server,M) if side(a)=='Red']
 goto(blue,-920,-750)
 goto(enemies[0],-1120,-750)
 dmg(blue,enemies[0],5000)
 yield .28
 oldest=mechs(server)[0]
 check('kill creates AP scaled mech',len(mechs(server))==1 and side(oldest)=='Blue' and approx(attr(oldest,'MaxHealth'),266.25) and approx(attr(oldest,'AttackDamage'),53.75) and attr(oldest,'MoveSpeed')==420,(hp(oldest),attr(oldest,'AttackDamage')))
 goto(enemies[1],-1050,-580)
 dmg(oldest,enemies[1],5000)
 yield .25
 check('mech kill also grants passive summon and owner credit',len(mechs(server))==2 and level(blue)==2,(len(mechs(server)),level(blue)))
 yield from fire(b,'SkillW',around(blue,20,-370),.79)
 check('two grounded robots from W',len(mechs(server))==4 and charges(blue)==2,(len(mechs(server)),charges(blue)))
 yield from fire(b,'SkillW',around(blue,80,-390),.79)
 text=str(widget(ui(b),u.TextBlock,'SlotW').get_text())
 check('sixth evicts oldest, one of three with next recharge HUD',len(mechs(server))==5 and not u.SystemLibrary.is_valid(oldest) and charges(blue)==1 and '1/3' in text and 's' in text,(len(mechs(server)),str(oldest),text))
 shot(b,'MiladySquad')
 goto(blue,-1650,-1380)
 yield .43
 prior=set(a.get_name() for a in mechs(server))
 yield from fire(b,'SkillW',around(blue,0,-1000),.6)
 new=[a for a in mechs(server) if a.get_name() not in prior]
 check('off bridge cursor projects two safe spawns',len(new)==2 and len(mechs(server))==5 and all(0<pos(a).z<240 and (pos(a)-pos(blue)).length()<880 and not a.get_component_by_class(u.CharacterMovementComponent).is_falling() for a in new),[(a.get_name(),str(pos(a))) for a in new])
 check('empty charges',charges(blue)==0)
 mana=attr(blue,'Mana')
 yield from fire(b,'SkillW',around(blue,0,320),.35)
 check('cannot overspend zero charges',mana==attr(blue,'Mana') and charges(blue)==0)
 # Keep this cohort out of lane combat so kills cannot replace expired robots.
 cohort=[a.get_name() for a in mechs(server)]
 for bot in mechs(server):
  if bot.get_controller():bot.get_controller().un_possess()
  goto(bot,-4300,-520+105*cohort.index(bot.get_name()))
 prev=xp(red)
 yield 2.1
 check('recharges first layer in background',charges(blue)==charges(b.get_controlled_pawn())==1,charges(blue))
 yield 6.25
 check('eight second expiry, no enemy bounty',not mechs(server) and xp(red)==prev,(cohort,[a.get_name() for a in mechs(server)],xp(red)))
 yield 4.4
 check('fully recharged',charges(blue)==charges(b.get_controlled_pawn())==3,charges(blue))
def magnet(server,clients,pcs):
 blue,red=heroes(server)
 b,r=pcs['Blue'],pcs['Red']
 r.server_purchase_item('Item_VitalCrystal')
 yield .44
 restorehero(red)
 goto(blue,-1220,550)
 goto(red,-680,550)
 yield .54
 before=hp(red)
 yield from fire(b,'SkillW',red,.7)
 check('W hits hero and calls two bots',hp(red)<before and len(mechs(server))==2,(hp(red),len(mechs(server))))
 yield from fire(b,'SkillE',red,.45)
 check('E stuns, marks, and bots focus hero',ult(red) and tagged(red,'State.CrowdControl.Stun') and all(a.get_controller().focus_enemy()==red for a in mechs(server)) and len(mechs(server))==2,(ult(red),tagged(red,'State.CrowdControl.Stun'),len(mechs(server))))
 shot(b,'MiladyMagnet')
 initial=blue.get_editor_property('accumulated_bonus_damage')
 dmg(mechs(server)[0],red,23)
 dmg(blue,red,23)
 check('owner and pet damage each count 35 percent after armor',abs(blue.get_editor_property('accumulated_bonus_damage')-initial-14)<.05,blue.get_editor_property('accumulated_bonus_damage'))
 yield .73
 check('stun ends while magnet remains',ult(red) and not tagged(red,'State.CrowdControl.Stun'))
 yield 1.6
 before=hp(red)
 bonus=blue.get_editor_property('accumulated_bonus_damage')
 yield .58
 check('hero detonation includes additional damage',not ult(red) and bonus>14 and before-hp(red)>=min(before,(175+bonus)/1.15)-.1,(before,hp(red),bonus))
 if red.is_dead():yield 5.65
 restorehero(red)
 resetcd(blue,'E')
 goto(blue,-1300,-640)
 goto(red,-920,-640)
 yield .5
 yield from fire(b,'SkillE',red,.5)
 check('second target marked',ult(red))
 dmg(blue,red,9999)
 yield .32
 check('early death cleans mark and creates three plus passive',not ult(red) and len(mechs(server))>=4,(len(mechs(server)),ult(red)))
 before=blue.get_editor_property('accumulated_bonus_damage')
 yield 3.24
 check('no second detonation after early death',before==blue.get_editor_property('accumulated_bonus_damage') and not ult(red))
def siege(server,clients,pcs):
 blue,red=heroes(server)
 b=pcs['Blue']
 tower=structs(server,T,'Red')
 nexus=structs(server,N,'Red')
 goto(blue,pos(nexus).x-595,pos(nexus).y)
 yield .7
 mp=attr(blue,'Mana')
 yield from fire(b,'SkillE',pos(nexus)+u.Vector(0,0,120),.85)
 check('protected core rejects lock with no debit',not ult(nexus) and tagged(nexus,'State.Structure.Protected') and mp==attr(blue,'Mana') and not tagged(blue,'Cooldown.Skill.E'))
 goto(blue,pos(tower).x-710,pos(tower).y-30)
 yield .55
 yield from fire(b,'SkillW',around(tower,-385,0),.72)
 yield from fire(b,'SkillE',around(tower,0,0)+u.Vector(0,0,150),.52)
 check('tower marked without stun; mech retarget',ult(tower) and not tagged(tower,'State.CrowdControl.Stun') and len(mechs(server))>=1 and all(a.get_controller().focus_enemy()==tower for a in mechs(server)),(ult(tower),len(mechs(server)),[str(a.get_controller().focus_enemy()) for a in mechs(server)]))
 shot(b,'MiladySiege')
 if blue.is_dead():raise RuntimeError('unexpected death')
 goto(blue,pos(tower).x-1060,0)
 yield 2.17
 before=hp(tower)
 bonus=blue.get_editor_property('accumulated_bonus_damage')
 yield .7
 check('tower takes accumulated detonation',not ult(tower) and bonus>0 and before-hp(tower)>135,(before,hp(tower),bonus))
 dmg(blue,tower,9000)
 resetcd(blue,'E')
 goto(blue,pos(nexus).x-595,pos(nexus).y)
 yield .65
 yield from fire(b,'SkillE',pos(nexus)+u.Vector(0,0,120),.56)
 check('unlocked nexus accepts lock without stun',ult(nexus) and not tagged(nexus,'State.CrowdControl.Stun'))
 dmg(blue,nexus,99999)
 yield .4
 check('match end clears summons, drone and magnet',not mechs(server) and not drones(server) and not ult(nexus) and tagged(blue,'State.Match.Ended'))
if globals().get('stage')=='6':
 exec((folder/'Test6.py').read_text(encoding='utf8'))