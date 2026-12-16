"""Phase 7 multiplayer tests. All casts use the owning client's Enhanced Input mapping."""
roster.update(energy=('LiuEr','Hainuo'),vault=('LiuEr','Milady'),rush=('LiuEr','LiuEr'),home=('LiuEr','Hainuo'),
              fate=('Hainuo','LiuEr'),forms=('Hainuo','LiuEr'),tower7=('Hainuo','Milady'),
              planes=('Milady','Hainuo'),army=('Milady','Hainuo'),field=('Milady','LiuEr'),rewards=('Milady','Hainuo'))
qa=u.MobaAnimTools.configure_probe
def events(a,reset=False):return list(u.MobaAnimTools.damage_probe(a,reset))
def probe(a,k):return u.MobaAnimTools.skill_probe(a,'Ability.'+('Attack.Basic' if k=='A' else 'Skill.'+k))
def now(s):return G.get_time_seconds(s)
def near(a,b,t=.04):return abs(a-b)<t
def values(name,actual,expected,t=.04):
 check(name,len(actual)==len(expected) and all(near(a,b,t) for a,b in zip(actual,expected)),(actual,expected))
def dist(a,b):return (pos(a)-pos(b)).length()
def prepare(server,pcs,d=190,y=480):
 x,z=heroes(server)
 b,r=pcs['Blue'],pcs['Red']
 goto(x,-d/2,y)
 goto(z,d/2,y)
 qa(x,'Crit',-1)
 qa(z,'Crit',-1)
 qa(z,'MaxHealth',9000)
 qa(z,'Health',9000)
 qa(z,'Armor',0)
 events(z,True)
 return x,z,b,r
def waitfor(fn,limit=1):
 w=state['server']
 start=now(w)
 while not fn() and now(w)<start+limit:yield .01
def clear(h,k):
 resetcd(h,k)
 qa(h,'Mana',attr(h,'MaxMana'))
 yield .3
def cast(pc,k,target,delay=.3):
 yield from fire(pc,'BasicAttack' if k=='A' else 'Skill'+k,target,delay)
def single_basic(pc,target,delay):
 # A is now a persistent order. Clear its destination during the first swing.
 # S leaves that swing intact. Keep observing for duplicate hits over the original interval.
 yield from cast(pc,'A',target,.09)
 press(pc,'StopMove')
 yield max(0,delay-.09)
def hold(pc,key,point,seconds):
 aim(pc,point)
 yield .12
 end=now(state['server'])+seconds
 while now(state['server'])<end:
  press(pc,key)
  yield 0
def energy(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,165)
 yield 1.22
 local=b.get_controlled_pawn()
 for actor in [x,local]:
  values('initial crit, crit damage, energy, cap '+actor.get_name(),[attr(actor,k) for k in ('CritChance','CritDamage','Energy','MaxEnergy')],[.2,1.5,0,60])
 check('five abilities and passive HUD',len(asc(local).get_all_abilities())==5 and '心能' in str(widget(ui(b),u.TextBlock,'PassiveLabel').get_text()))
 base=[probe(x,k).x for k in 'AQWE']
 qa(x,'Health',250)
 qa(x,'LifeSteal',.2)
 yield from cast(b,'A',z,.9)
 values('noncrit AA damage and +2 energy / lifesteal',events(z)+[attr(x,'Energy'),hp(x)],[60,2,262])
 qa(x,'Crit',1)
 qa(x,'Energy',59)
 events(z,True)
 yield from cast(b,'A',z,.9)
 values('forced crit 1.5x, cap and lifesteal',events(z)+[attr(x,'Energy'),hp(x)],[90,60,280])
 for actor in [x,local]:values('max range AA/Q/W/E '+actor.get_name(),[probe(actor,k).x for k in 'AQWE'],[v*1.25 for v in base])
 qa(x,'Energy',0)
 qa(x,'Health',160)
 events(z,True)
 yield from cast(b,'Q',z,.30)  # Q contacts at 0.15 s, then stuns for 0.5 s.
 values('Q crit, heal, lifesteal, mana, energy and cd',events(z)+[hp(x),attr(x,'Mana'),attr(x,'Energy'),probe(x,'Q').z],[241.5,160+81+48.3,255,15,7.5])
 check('Q contact stun and sunk',tagged(z,'State.CrowdControl.Stun') and tagged(z,'State.Debuff.LiuErSunk') and near(attr(z,'MoveSpeed'),445*.65),attr(z,'MoveSpeed'))
 shot(b,'Moba7Sunk')
 yield .50
 check('Q stun removed, sunk still active',not tagged(z,'State.CrowdControl.Stun') and tagged(z,'State.Debuff.LiuErSunk'))
 yield .52
 check('Q slow expired, combo ready',not tagged(z,'State.Debuff.LiuErSunk') and tagged(x,'State.Buff.LiuErEnhancedAttack'))
 start=pos(x)
 events(z,True)
 yield from cast(b,'A',z,.12)
 qa(x,'Crit',-1)
 yield .73
 values('first 3 share crit, last independent and +4',events(z)+[attr(x,'Energy')],[30,30,30,75,19])
 check('combo dash stops before collision',15<(pos(x)-start).length()<200 and dist(x,z)>60,(str(pos(x)),dist(x,z)))
 while now(server)<state['battle']+6:yield .15
 creep=next(a for a in units(server,M) if side(a)=='Red')
 goto(z,950,-430)
 goto(x,-130,480)
 yield from clear(x,'Q')
 qa(x,'LifeSteal',0)
 qa(x,'Health',200)
 goto(creep,80,480)
 qa(creep,'Armor',0)
 events(creep,True)
 yield .12
 yield from cast(b,'Q',creep,.28)
 values('Q minion heal exactly half',events(creep)+[hp(x)],[161,240.5])
def vault(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,290)
 yield .6
 start=pos(x)
 yield from hold(b,'SkillW',pos(z),.65)
 check('W charging on server and owner',all(tagged(a,'State.Ability.LiuErWCharging') for a in [x,b.get_controlled_pawn()]) and 5<attr(x,'Energy')<25,attr(x,'Energy'))
 shot(b,'Moba7Vault')
 end=probe(x,'W').y+now(server)
 press(b,'Move')
 press(b,'SkillW')
 yield .24
 check('right click cancels, no vault',not tagged(x,'State.Ability.LiuErWCharging') and (pos(x)-start).length()<10 and not events(z),str(pos(x)))
 check('W refund replicated to owner',near(probe(x,'W').y,probe(b.get_controlled_pawn(),'W').y,.22),(probe(x,'W').y,probe(b.get_controlled_pawn(),'W').y))
 values('W refund .20 of 8s and mana spent',[end-now(server)-probe(x,'W').y,attr(x,'Mana')],[1.6,255])
 yield from clear(x,'W')
 qa(x,'Energy',0)
 yield from hold(b,'SkillW',pos(z),1.72)
 # A fully charged leap can still be airborne when the last input arrives.
 yield from waitfor(lambda:bool(events(z)),.38)
 values('max W +30 then +15, 170+150%AD',events(z)+[attr(x,'Energy')],[260,45])
 check('vault displaced, stun and sunk',dist(x,z)<230 and tagged(z,'State.CrowdControl.Stun') and tagged(z,'State.Debuff.LiuErSunk'),(str(pos(x)),str(pos(z))))
 yield 1
 goto(x,-145,480)
 yield from clear(x,'W')
 events(z,True)
 yield from hold(b,'SkillW',pos(z),.36)
 # Release is followed by a 0.38 s montage contact and a possible network frame.
 yield from waitfor(lambda:bool(events(z)),.60)
 check('release executes early',events(z)==[260] and not tagged(x,'State.Ability.LiuErWCharging') and dist(x,z)<230,events(z))
def rush(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,210,480)
 yield .65
 air='State.CrowdControl.Airborne'
 for amount,radius in ((0,420),(30,500),(60,580)):
  for edge in (16,-16):
   goto(x,-260,480)
   goto(z,-260+radius+edge,480)
   qa(x,'Energy',amount)
   yield from clear(x,'E')
   events(z,True)
   start=pos(x)
   key=str((amount,edge))
   check('server and owning preview radius '+key,all(near(probe(a,'E').x,radius) for a in (x,b.get_controlled_pawn())),
         (str(probe(x,'E')),str(probe(b.get_controlled_pawn(),'E'))))
   yield from cast(b,'E',z,.04)
   yield from waitfor(lambda:probe(x,'E').y>0,.4)
   end=now(server)+probe(x,'E').y
   check('E commits 45s cooldown and 140 mana '+key,near(probe(x,'E').z,45) and attr(x,'Mana')==160,str(probe(x,'E')))
   yield from waitfor(lambda:bool(events(z)),.39)
   contact=now(server)
   yield .21
   check('no channel or ghost '+key,not any(tagged(a,k) for a in (x,b.get_controlled_pawn()) for k in
         ('State.Ability.LiuErUltChanneling','State.Combat.Untargetable')))
   check('E grounded and tier spent '+key,(pos(x)-start).length()<10 and attr(x,'Energy')==0,(str(pos(x)),attr(x,'Energy')))
   check('E cooldown replicated without channel refund '+key,all(near(probe(a,'E').y,end-now(server),.22) for a in (x,b.get_controlled_pawn())))
   if edge>0:
    check('E outside radius unaffected '+key,not events(z) and not tagged(z,air),events(z))
   else:
    values('single graded E '+key,events(z),[336*(1+amount/120)])
    check('E vertical launch, replicated CC '+key,pos(z).z>155 and tagged(z,air) and tagged(r.get_controlled_pawn(),air),str(pos(z)))
    # A follow-up cannot cancel an already resolved slam or refund its cooldown.
    castat(r,'SkillQ',x)
    yield .32
    check('airborne rejects input '+key,probe(z,'Q').y<=0 and tagged(z,air))
    yield from waitfor(lambda:not tagged(z,air),.7)
    values('E airborne 0.85 seconds '+key,[now(server)-contact],[.85],.09)
    yield .38
    check('airborne clears on both worlds '+key,not tagged(z,air) and not tagged(r.get_controlled_pawn(),air) and len(events(z))==1)
   yield .28
def home(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,260,500)
 yield .5
 recall='State.Ability.Recalling'
 cloud='State.Ability.CloudRecall'
 press(r,'Recall')
 press(b,'Recall')
 yield .45
 check('T recall both heroes',all(tagged(a,recall) for a in (x,z,b.get_controlled_pawn(),r.get_controlled_pawn())))
 press(b,'Recall')
 yield .26
 check('second T starts cloud flight',tagged(x,cloud) and pos(x).x<-240,str(pos(x)))
 shot(b,'Moba7Cloud')
 dmg(z,x,40)
 yield .25
 check('enemy damage interrupts cloud',not tagged(x,cloud) and pos(x).x>-2000,str(pos(x)))
 yield 3.45
 check('ordinary recall reaches red fountain',pos(z).x>5500 and not tagged(z,recall),str(pos(z)))
 goto(x,-3600,300)
 yield .4
 press(b,'Recall')
 yield .35
 press(b,'Recall')
 yield 2.85
 check('cloud reaches blue fountain before 4s',pos(x).x<-5500 and not tagged(x,cloud),str(pos(x)))
def fate(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,350)
 yield .65
 mark='State.Mark.Hainuo'
 yield from single_basic(b,z,.9)
 values('ranged AA physical + magic',events(z),[55,25.8])
 check('basic does not mark',not tagged(z,mark))
 events(z,True)
 yield from cast(b,'Q',z,.92)
 values('ranged Q hit and cd mana',events(z)+[probe(x,'Q').z,attr(x,'Mana')],[143.75,5,420])
 check('mark applied and replicated',all(tagged(v,mark) for v in [z,r.get_controlled_pawn()]))
 yield from clear(x,'Q')
 events(z,True)
 yield from cast(b,'Q',z,.15)
 end=probe(x,'Q').y+now(server)
 yield .22
 check('one extra staff on one marked target',sum('HainuoEcho' in p.get_class().get_name() for p in units(server,P))==1,[p.get_class().get_name() for p in units(server,P)])
 yield .68
 values('same cast damage 100% then 30%',events(z),[143.75,43.125])
 values('one marked target reduces by .2 once',[end-now(server)-probe(x,'Q').y],[.2],.06)
 yield 5.92
 check('mark still present before 7s',tagged(z,mark))
 yield .85
 check('mark expired after 7s',not tagged(z,mark))
def isolate_duel(server):
 # The shorter lane brings the first wave into range during long 1v1 measurements.
 # Keep its AI out of the damage probe. Dedicated wave/cap cases use the original live units.
 for i,unit in enumerate(units(server,M)):
  unit.get_component_by_class(u.CharacterMovementComponent).disable_movement()
  goto(unit,(-1 if side(unit)=='Blue' else 1)*(3300+120*i),-450)

def forms(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,270)
 mark='State.Mark.Hainuo'
 slow='State.Debuff.HainuoSlow'
 yield .66
 check('no initial anchor before ranged W',not x.get_editor_property('anchor'))
 origin=pos(x)
 qa(x,'Health',240)
 yield from cast(b,'W',z,.75)
 values('melee W grants 200 HP, no shield',[attr(x,'MaxHealth'),hp(x),attr(x,'Shield')],[800,440,0])
 check('melee, persistent last ranged anchor',form(x,True) and (pos(x.get_editor_property('anchor'))-origin).length()<20,str(origin))
 yield from clear(x,'W')
 yield from cast(b,'W',z,.76)
 values('repeat melee W half HP',[attr(x,'MaxHealth'),hp(x)],[800,540])
 goto(x,-90,480)
 goto(z,-260,480)
 yield .35
 yield from single_basic(b,around(x,200,0),.9)
 values('melee back target 360 physical + magic',events(z),[55,43.75])
 check('melee AA no mark',not tagged(z,mark))
 yield from cast(b,'Q',z,.68)
 check('melee Q marks and slows',tagged(z,mark) and tagged(z,slow) and near(attr(z,'MoveSpeed'),315),attr(z,'MoveSpeed'))
 yield 1.73
 check('two second slow expired',not tagged(z,slow))
 isolate_duel(server)
 for health in (600,5):
  yield from clear(x,'Q')
  qa(x,'Health',health)
  yield from cast(b,'Q',z,.9)
  values('marked heal at health '+str(health),[hp(x)-health],[52*(2-health/800)])
 check('anchor survives >8 seconds in melee',form(x,True) and x.get_editor_property('anchor') and (pos(x.get_editor_property('anchor'))-origin).length()<20)
 goto(x,120,480)
 goto(z,-40,480)
 yield .44
 qa(x,'Health',300)
 events(z,True)
 # Anchor the observations to the authoritative cast. A slow editor frame can
 # delay dispatch of the owning client's input past the next Slate tick.
 yield from cast(b,'E',z,0)
 yield from waitfor(lambda:probe(x,'E').y>0,.55)
 values('domain DR + heal',[attr(x,'DamageReduction'),hp(x),probe(x,'E').z],[.45,420,80])
 check('domain unstoppable rooted targetable',all(tagged(x,'State.CrowdControl.'+t) for t in ['Root','Unstoppable']) and not tagged(x,'State.Combat.Untargetable'))
 shot(b,'Moba7Domain')
 spot=pos(x)
 events(x,True)
 aim(b,around(x,250,0))
 press(b,'Move')
 yield from single_basic(r,x,.38)
 values('domain takes ordinary AA damage',events(x),[60*.55/1.15])
 yield from cast(r,'Q',x,0)
 yield from waitfor(lambda:len(events(x))>=2,.48)  # Sample after the 0.24 s Q contact.
 check('root stops move, blocks enemy stun',not tagged(x,'State.CrowdControl.Stun') and (pos(x)-spot).length()<10 and len(events(x))==2,events(x))
 values('domain mitigates basic and skill',events(x),[60*.55/1.15,161*.55/1.15])
 yield .04
 check('domain not yet detonated',not events(z))
 yield .76
 check('domain pulse marks and rewinds ranged',form(x,False) and tagged(z,mark) and (pos(x)-origin).length()<60 and len(events(z))==1,(events(z),str(pos(x)),str(origin)))
 goto(z,1400,480)
 goto(x,-350,510)
 yield from clear(x,'W')
 ranged_start=pos(x)
 yield from cast(b,'W',around(x,400,0),0)
 # Haste starts on the server at landing, after windup and traversal.
 haste='State.Buff.HainuoHaste'
 yield from waitfor(lambda:tagged(x,haste),.86)
 landed=now(server)
 anchor=x.get_editor_property('anchor')
 check('ranged W fixes anchor at start point',anchor and (pos(anchor)-ranged_start).length()<30 and dist(x,anchor)>250,(str(pos(x)),str(ranged_start)))
 values('same ranged W half haste',[attr(x,'MoveSpeed')],[445*1.2])
 yield from waitfor(lambda:not tagged(x,haste),2.16)
 elapsed=now(server)-landed
 check('two second ranged haste from landing',not tagged(x,haste) and 1.87<=elapsed<=2.16,elapsed)
 values('haste expired',[attr(x,'MoveSpeed')],[445])
def tower7(server,clients,pcs):
 x,z=heroes(server)
 b,r=pcs['Blue'],pcs['Red']
 tower,core=structs(server,T,'Blue'),structs(server,N,'Blue')
 t=pos(tower)
 goto(x,t.x+245,t.y)
 yield from cast(b,'W',around(x,-450,0),.55)
 goto(x,t.x+245,t.y)
 yield 5.65
 full=hp(tower)
 dmg(z,tower,700)
 check('first tower wounded',0<hp(tower)<full)
 yield from cast(b,'E',tower,1.97)
 check('tower restored 5s snapshot',all(hp(structs(w,T,'Blue'))==full for w in [server,b,r]),hp(tower))
 goto(x,t.x+245,t.y)
 yield from clear(x,'W')
 yield from cast(b,'W',around(x,-450,0),.55)
 goto(x,t.x+245,t.y)
 yield 5.15
 yield from clear(x,'E')
 dmg(z,tower,99999)
 yield .38
 check('destroyed tower unlocks nexus',hp(tower)==0 and not tagged(core,'State.Structure.Protected'))
 dmg(z,core,420)
 prior=hp(core)
 yield from cast(b,'E',tower,1.91)
 check('destroyed tower revived and relocked nexus all worlds',all(hp(structs(w,T,'Blue'))==full and not tagged(structs(w,T,'Blue'),'State.Dead') and tagged(structs(w,N,'Blue'),'State.Structure.Protected') for w in [server,b,r]),hp(tower))
 check('tower collision restored',all(structs(w,T,'Blue').get_component_by_class(u.CapsuleComponent).get_collision_enabled()!=u.CollisionEnabled.NO_COLLISION for w in [server,b,r]))
 shot(b,'Moba7Rewind')
 goto(z,t.x+480,t.y+290)
 yield .62
 check('tower resumes scanning',tower.get_locked_target()==z,str(tower.get_locked_target()))
 goto(x,pos(core).x+290,pos(core).y)
 yield from clear(x,'W')
 yield from cast(b,'W',around(x,-450,0),.55)
 goto(x,pos(core).x+290,pos(core).y)
 yield from clear(x,'E')
 yield from cast(b,'E',core,1.96)
 check('nexus never rewound',hp(core)==prior and prior<4000,(hp(core),prior))
def planes(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,275,535)
 yield .66
 yield from cast(b,'Q',z,.28)
 yield from waitfor(lambda:len(events(z))==2,.48)
 # Stay on the lane side of the grass (at Y=1000, X=318 is hidden).
 # Move with the drone so all three 0.25s pulses have a victim in the 160cm scan.
 goto(z,pos(x).x+455,pos(x).y)
 yield from waitfor(lambda:len(events(z))>=3,.74)
 values('two strafes then homing missile',events(z),[72.8,72.8,145.6])
 check('Q missile projectile',any('MiladyMissile' in p.get_class().get_name() for p in units(server,P)))
 check('Q cost and cooldown',attr(x,'Mana')==420 and probe(x,'Q').z==8)
 yield 1.1
 for both in (True,False):
  goto(x,-410,505)
  goto(z,160,505 if both else 706)
  yield from clear(x,'Q')
  events(z,True)
  yield from cast(b,'Q',around(x,850,0),.43)
  yield from cast(b,'Q',around(x,850,0),.47)
  check('two split aircraft '+str(both),len(drones(server))==2,len(drones(server)))
  shot(b,'Moba7Split' if both else 'Moba7Wing')
  # Pulses are 250 ms apart. At 650 cm/s the second pulse may still be
  # short of the off-axis target. Sample the entire pass, including merge.
  yield from waitfor(lambda:not drones(server),1.25)
  check('split flight finished '+str(both),not drones(server))
  hits=events(z)
  check('full child damage '+str(both),len(hits)>=(2 if both else 1) and all(near(f,82.4) for f in hits),hits)
  check('only both apply 50 percent slow '+str(both),tagged(z,'State.Debuff.MiladySlow')==both and near(attr(z,'MoveSpeed'),222.5 if both else 445),attr(z,'MoveSpeed'))
  yield 1.95
  check('slow expires '+str(both),not tagged(z,'State.Debuff.MiladySlow'))
 goto(x,-410,505)
 goto(z,160,505)
 yield from clear(x,'Q')
 events(z,True)
 yield from cast(b,'Q',around(x,850,0),.06)
 yield from cast(b,'Q',around(x,850,0),.30)
 check('rapid Q-Q double-tap splits drone',len(drones(server))==2,len(drones(server)))
 yield 1.4
def army(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,310)
 yield .61
 check('W three reserves',charges(x)==charges(b.get_controlled_pawn())==3)
 start=now(server)
 yield from cast(b,'W',z,.52)
 bots=mechs(server)
 check('W two inactive bots',len(bots)==2 and all(tagged(bot,'State.Summon.Activating') and not bot.get_controller().focus_enemy() for bot in bots),len(bots))
 values('W drop damage mana cd charges',events(z)+[attr(x,'Mana'),probe(x,'W').z,charges(x)],[108,455,3,2])
 statew=x.get_editor_property('charges').get_editor_property('state')
 check('W 16s replenishment',near(statew.get_editor_property('next_charge')-start,16.12,.22),statew.get_editor_property('next_charge')-start)
 for bot in bots:
  values('mech L1 AP40 stats',[attr(bot,n) for n in ['MaxHealth','AttackDamage','MoveSpeed']],[651.1,147.1,454])
 yield .45
 check('no attack in first second',len(events(z))==1,events(z))
 yield .84
 check('robots activate and attack',all(not tagged(bot,'State.Summon.Activating') for bot in bots) and len(events(z))>1,events(z))
 shot(b,'Moba7Army')
 events(z,True)
 dmg(z,bots[0],99999)
 yield .58
 check('enemy kill no explosion',not any(near(f,212) for f in events(z)) and len(mechs(server))==1,events(z))
 yield from waitfor(lambda:now(server)>start+7.75,7)
 events(z,True)
 yield .88
 check('natural expiry 8s exact explosion',sum(near(f,212) for f in events(z))==1 and not mechs(server),events(z))
 goto(z,115,480)
 for i in range(3):
  yield from clear(x,'W')
  qa(x,'ChargeScale',.05)
  if i==2:
   goto(oldest,0,480)
   events(z,True)
  yield from cast(b,'W',around(x,140,-180),.53)
  if i==0:oldest=mechs(server)[0]
  if i==1:
   yield from waitfor(lambda:charges(x)>0,8)
 check('eviction explodes only oldest at five',len(mechs(server))==5 and not u.SystemLibrary.is_valid(oldest) and any(near(f,212) for f in events(z)),(len(mechs(server)),events(z)))
def field(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,510,510)
 yield .67
 yield from cast(b,'W',around(x,30,50),.86)
 yield from cast(b,'E',z,.35)
 check('signal in flight before mark',any('SignalDevice' in a.get_class().get_name() for a in units(server,P)) and not ult(z))
 yield from waitfor(lambda:ult(z))
 markstart=now(server)
 bots=mechs(server)
 check('E mark stun 30% slow',ult(z) and tagged(z,'State.CrowdControl.Stun') and near(attr(z,'MoveSpeed'),315),attr(z,'MoveSpeed'))
 check('E frenzy 2x speed and focus',len(bots)==2 and all(near(attr(a,'MoveSpeed'),908) and tagged(a,'State.Buff.MechFrenzy') and a.get_controller().focus_enemy()==z for a in bots),[(attr(a,'MoveSpeed'),str(a.get_controller().focus_enemy())) for a in bots])
 shot(b,'Moba7Signal')
 for a in bots:dmg(z,a,99999)
 events(z,True)
 yield .6
 check('E stun active until .75 and one tick',tagged(z,'State.CrowdControl.Stun') and len(events(z))==1,events(z))
 yield .3
 check('E stun expired but still slowed',not tagged(z,'State.CrowdControl.Stun') and tagged(z,'State.Debuff.MiladyUltSlow'))
 dmg(structs(server,T,'Blue'),z,100)
 yield 1.95
 check('still marked just before 3s',ult(z))
 yield .37
 values('six ticks incl external damage and exact 25 percent burst',events(z),[81.6,100]+[81.6]*5+[(81.6*6+100)*.25],.06)
 check('mark and slow ended',not ult(z) and not tagged(z,'State.Debuff.MiladyUltSlow'))
 for lvl,ratio in [(8,.37),(12,.5)]:
  command(b,'SetLevel '+str(lvl))
  yield .54
  yield from clear(x,'E')
  events(z,True)
  yield from cast(b,'E',z,3.97)
  values('ranked E cooldown '+str(lvl),[probe(x,'E').z,probe(b.get_controlled_pawn(),'E').z],[30 if lvl==8 else 25]*2)
  raw=(120 if lvl==8 else 160)+.04*attr(x,'AbilityPower')
  values('E rank ratio '+str(lvl),events(z),[raw]*6+[raw*6*ratio],.09)
 yield from clear(x,'E')
 qa(z,'Health',50)
 yield from cast(b,'E',z,1.38)
 check('marked kill three bonus + passive',z.is_dead() and len(mechs(server))==4,len(mechs(server)))
def rewards(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,250)
 yield 5.75
 opponents=[m for m in units(server,M) if side(m)=='Red']
 for i in range(2):
  goto(opponents[i],-80,730)
  dmg(x if i==0 else oldest,opponents[i],9999)
  yield .15
  check('minion kill summon '+str(i),len(mechs(server))==i+1,len(mechs(server)))
  oldest=mechs(server)[0]
 # The reward delegate precedes XP distribution. Test a deployment after leveling.
 prior_bots={bot.get_name() for bot in mechs(server)}
 check('second kill awards level 2',level(x)==2,level(x))
 yield from cast(b,'W',around(x,40,-170),.62)
 fresh=[bot for bot in mechs(server) if bot.get_name() not in prior_bots]
 check('two new bots after level up',len(fresh)==2,len(fresh))
 for newest in fresh:
  values('level scaled mech HP, attack, move',[attr(newest,n) for n in ('MaxHealth','AttackDamage','MoveSpeed')],[500+107.1*level(x)+1.1*attr(x,'AbilityPower'),120+17.1*level(x)+.25*attr(x,'AbilityPower'),450+.1*attr(x,'AbilityPower')])
 while now(server)<state['battle']+15.5:yield .2
 mob=units(server,cls('NeutralCreepCharacter'))[0]
 prior=len(mechs(server))
 dmg(x,mob,99999)
 check('neutral kill spawns mech',len(mechs(server))==prior+1,len(mechs(server)))
 tower=structs(server,T,'Red')
 goto(x,pos(tower).x-620,pos(tower).y)
 yield .64
 yield from cast(b,'E',around(tower,0,0)+u.Vector(0,0,150),1)
 check('E tower marked without CC',ult(tower) and not tagged(tower,'State.CrowdControl.Stun') and not tagged(tower,'State.Debuff.MiladyUltSlow'))
roster.update(caps=('Hainuo','LiuEr'))
def caps(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,250)
 yield 5.4
 command(b,'SpawnWave')
 yield 1.65
 crowd=[a for a in units(server,M) if side(a)=='Red'][:5]
 check('five minions for cap test',len(crowd)==5,len(crowd))
 goto(x,-160,480)
 goto(z,80,480)
 yield .5
 yield from cast(b,'W',z,.82)
 goto(x,-120,480)
 goto(z,110,480)
 for a,(dx,dy) in zip(crowd,[(-150,120),(0,170),(160,120),(100,-155),(-120,-155)]):
  a.get_component_by_class(u.CharacterMovementComponent).disable_movement()
  goto(a,-120+dx,480+dy)
  qa(a,'MaxHealth',2000)
  qa(a,'Health',2000)
 for a in crowd+[z]:
  c=asc(a)
  path='/Game/Blueprints/AbilitySystem/Hainuo/GE_Hainuo_Mark'
  c.apply_gameplay_effect_spec_to_self(c.make_outgoing_spec(u.load_class(None,path+'.GE_Hainuo_Mark_C'),1,c.make_effect_context()))
  events(a,True)
 # Immobilize the five fixtures until the healing frame. Their attacks
 # otherwise change the missing-health multiplier before the Q strike.
 for a in crowd:
  c=asc(a)
  ge=u.load_class(None,'/Game/Blueprints/AbilitySystem/Milady/GE_Milady_UltStun.GE_Milady_UltStun_C')
  c.apply_gameplay_effect_spec_to_self(c.make_outgoing_spec(ge,1,c.make_effect_context()))
 qa(x,'Health',400)
 events(x,True)
 # The owning client's key release crosses the network before the server commits Q.
 # Sample the authoritative cooldown before impact, never the input-to-server delay.
 yield from cast(b,'Q',z,0)
 yield from waitfor(lambda:probe(x,'Q').y>0,.55)
 before=probe(x,'Q')
 check('Q committed before marked hits',before.y>0 and near(before.z,5) and not events(z),str(before))
 end=now(server)+before.y
 yield .48
 hits=[len(events(a)) for a in crowd+[z]]
 check('six marked targets hit',hits==[1]*6,hits)
 values('max reduction one second',[end-now(server)-probe(x,'Q').y],[1],.06)
 values('max three heals',[hp(x)+sum(events(x))],[400+3*1.5*52],.1)
 # End the six-target fixture before moving the caster. Let the owner receive
 # the teleport and cooldown reset before issuing one W from the new location.
 isolate_duel(server)
 goto(z,1400,-460)
 goto(x,-330,520)
 yield from clear(x,'W')
 local=b.get_controlled_pawn()
 def ready():
  return dist(x,local)<35 and all(form(a,True) and probe(a,'W').y<=0 for a in (x,local))
 yield from waitfor(ready,.75)
 check('owner ready for W after marked cap',ready(),(str(pos(x)),str(pos(local)),str(probe(local,'W'))))
 yield from hold(b,'SkillW',around(x,440,0),.18)
 yield from waitfor(lambda:tagged(x,'State.Buff.HainuoHaste'),.8)
 check('melee to ranged full 40% haste',probe(x,'W').y>0 and tagged(x,'State.Buff.HainuoHaste') and
       form(x,False) and near(attr(x,'MoveSpeed'),623),(attr(x,'MoveSpeed'),str(probe(x,'W')),str(pos(x))))
def verify_loadout():
 # Run in the fresh editor after assembly, before requesting the final rematch.
 root='/Game/Blueprints/'
 gas=root+'AbilitySystem/'
 def get(obj,key):
  v=obj.get_editor_property(key)
  assert v,(obj.get_name(),key)
  return v
 def default(path):
  n=path.split('/')[-1]
  typ=u.load_class(None,path+'.'+n+'_C')
  assert typ,path
  return u.get_default_object(typ)
 catalog=get(default(root+'Game/BP_MobaGameState'),'hero_catalog')
 assert len(catalog)==3
 slots={'LiuEr':['sequence_effect','stun_effect sunk_effect enhanced_effect','sequence_effect stun_effect sunk_effect','sequence_effect channel_effect airborne_effect'],
        'Hainuo':['shot','shot extra_shot mark_effect slow','full_melee half_melee haste half_haste','recall mark_effect'],
        'Milady':['projectile_class','','activation_effect','signal']}
 for entry in catalog:
  hero=str(get(entry,'hero_id'))
  get(entry,'hero_pawn_class')
  get(entry,'default_attributes_effect')
  kit=get(entry,'startup_abilities')
  assert len(kit)==5
  for typ,props in zip(kit,slots[hero]+['recall_effect cloud_effect']):
   obj=u.get_default_object(typ)
   for key in props.split():get(obj,key)
  for typ in kit[1:4]:
   obj=u.get_default_object(typ)
   for key in ['damage_effect_class','attack_montage','cooldown_gameplay_effect_class']:get(obj,key)
 for name in ['LiuEr_PoleVault','LiuEr_UltClones','LiuEr_CloudRecall','Hainuo_Domain','Hainuo_TurretRewind','Milady_MechExplode']:
  cue=default(gas+'GameplayCues/GCN_'+name)
  assert name.replace('_','.') in get(cue,'gameplay_cue_tag').export_text()
 for name,props in [('Drone','slow missile flight_effect'),('SignalDevice','slow stun_effect frenzy')]:
  obj=default(root+'Combat/BP_Milady'+name)
  for prop in props.split():get(obj,prop)
 u.log('PHASE7 RELOAD HeroCatalog 3 / startup 15 / GCN 6 / required references OK')
if case=='rematch':verify_loadout()
roster.update(tempo=('Milady','Hainuo'))
def tempo(server,clients,pcs):
 x,z,b,r=prepare(server,pcs,300)
 command(b,'SetLevel 15')
 yield .64
 check('level 15 applied',level(x)==15)
 start=now(server)
 yield from cast(b,'W',z,.54)
 bots=mechs(server)
 check('full-rank W drops two bots',len(bots)==2,len(bots))
 statew=x.get_editor_property('charges').get_editor_property('state')
 check('W rank six 12s recharge',near(statew.get_editor_property('next_charge')-start,12.12,.22),statew.get_editor_property('next_charge')-start)
 values('W rank six drop',events(z),[200+.2*attr(x,'AbilityPower')])
 dmg(z,bots[0],99999)
 bot=bots[1]
 attack=attr(bot,'AttackDamage')
 values('ranked bot ad',[attack],[120+17.1*15+.25*attr(x,'AbilityPower')])
 def sample(seconds):
  events(z,True)
  last=0
  stamps=[]
  cutoff=now(server)+seconds
  while now(server)<cutoff:
   count=sum(near(v,attack) for v in events(z))
   if count>last:
    stamps.append(now(server))
    last=count
   yield .01
  return [b-a for a,b in zip(stamps,stamps[1:])]
 baseline=yield from sample(2.73)
 yield from cast(b,'E',z,.72)
 check('frenzy applies to movement component',tagged(bot,'State.Buff.MechFrenzy') and near(bot.get_component_by_class(u.CharacterMovementComponent).get_editor_property('max_walk_speed'),2*(450+.1*attr(x,'AbilityPower'))))
 quick=yield from sample(2.34)
 # AI decisions run every .15s, so times are quantized to whole decisions.
 check('bot attacks twice as often',baseline and len(quick)>=2 and near(sum(baseline)/len(baseline),.86,.16) and near(sum(quick)/len(quick),.43,.13),(baseline,quick))
