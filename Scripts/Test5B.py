roster=dict(hainuo=('Hainuo','LiuEr'),duel=('LiuEr','Hainuo'))
def goto(h,x,y,z=115):assert h.teleport(u.Vector(x,y,z),u.Rotator()),(x,y,z)
def castat(pc,k,target):
 assert aim(pc,pos(target) if isinstance(target,u.Actor) else target)
 press(pc,k)
def resetcd(h,key):
 t=u.GameplayTagContainer()
 t.import_text('(GameplayTags=((TagName="Cooldown.Skill.'+key+'")))')
 asc(h).remove_active_effects_with_granted_tags(t)
def restorehero(h):
 c=asc(h)
 ge=u.load_class(None,'/Game/Blueprints/AbilitySystem/GE_RespawnRestore.GE_RespawnRestore_C')
 c.apply_gameplay_effect_spec_to_self(c.make_outgoing_spec(ge,1,c.make_effect_context()))
def heroes(server):return [next(h for h in units(server,H) if side(h)==s) for s in ('Blue','Red')]
def form(h,close):return tagged(h,'State.Form.Melee')==close and tagged(h,'State.Form.Ranged')!=close
def hainuo(server,clients,pcs):
 b,r=pcs['Blue'],pcs['Red']
 blue,red=heroes(server)
 def marks(a):return tagged(a,'State.Mark.Hainuo')
 def bolts(kind):return [p for p in units(server,P) if 'Hainuo'+kind in p.get_class().get_name()]
 def anchors(w):return units(w,cls('HainuoAnchor'))
 yield .45
 local=b.get_controlled_pawn()
 gear=[c for a in units(b,cls('GCN_Armament')) if a.get_owner()==local
       for c in a.get_components_by_class(u.StaticMeshComponent) if str(c.get_attach_socket_name())=='hand_r']
 check('ranged spawn, six specs, client staff and ABP',form(blue,False) and len(asc(blue).get_all_abilities())==6 and
       not units(server,cls('GCN_Armament')) and len(gear)==1 and gear[0].get_editor_property('static_mesh').get_name()=='SM_FateStaff' and
       all('ABP_MobaHainuo' in h.get_editor_property('mesh').get_anim_instance().get_name() for h in (blue,local)))
 check('spawn anchor relevant only to owner side',len(anchors(server))==len(anchors(b))==1 and not anchors(r))
 goto(blue,-1300,460)
 goto(red,-460,460)
 yield .65
 before=hp(red)
 castat(b,'Move',red)
 seen=False
 for i in range(50):
  yield .05
  seen=seen or bool(bolts('Orb'))
  if marks(red):break
 dist=(pos(blue)-pos(red)).length()
 check('right-click stops at ranged distance, orb marks',seen and 500<dist<700 and hp(red)<before and marks(red),(seen,dist,hp(red)))
 yield .5
 shot(b,'HainuoRanged')
 initial=attr(blue,'MaxHealth')
 speed=attr(blue,'MoveSpeed')
 origin=pos(blue)
 castat(b,'SkillW',red)
 yield .99
 check('450 dash and melee stats',form(blue,True) and form(b.get_controlled_pawn(),True) and attr(blue,'MaxHealth')==initial+200 and attr(blue,'MoveSpeed')==speed+30 and attr(blue,'Shield')==80 and 395<(pos(blue)-origin).length()<452,(str(pos(blue)),str(origin),attr(blue,'MaxHealth'),attr(blue,'Shield')))
 dmg(red,blue,300)
 before=hp(red)
 low=hp(blue)
 aim(b,pos(red))
 yield .16
 castat(b,'SkillQ',red)
 yield .85
 check('melee Q sweeps and heals 80',hp(red)<before and marks(red) and abs(hp(blue)-low-80)<1,(hp(red),before,hp(blue),low,tagged(blue,'Cooldown.Skill.Q'),tagged(blue,'State.Combat.Casting')))
 shot(b,'HainuoMelee')
 goto(red,pos(blue).x+510,470)
 yield .45
 before=hp(red)
 castat(b,'Move',red)
 yield 1.65
 dist=(pos(blue)-pos(red)).length()
 check('melee chase closes to 260 edge and hits',dist<313 and hp(red)<before,(dist,before,hp(red)))
 resetcd(blue,'W')
 yield .34
 ratio=hp(blue)/attr(blue,'MaxHealth')
 castat(b,'SkillW',around(blue,-500,0))
 yield .75
 check('remote W restores ranged, ratio and haste',form(blue,False) and attr(blue,'MaxHealth')==initial and attr(blue,'MoveSpeed')>speed and abs(ratio-hp(blue)/initial)<.01,(attr(blue,'MoveSpeed'),ratio,hp(blue),str(pos(blue))))
 yield 1.65
 check('haste expires after 2s',attr(blue,'MoveSpeed')==speed)
 # Route an orb through actual input to mark a secondary target before firing the straight spear.
 restorehero(red)
 restorehero(blue)
 minion=next(a for a in units(server,M) if side(a)=='Red' and 'Melee' in a.get_class().get_name())
 # Isolate the second target. Teleporting restores walking on this pawn, so stop its lane AI as well.
 minion.get_controller().un_possess()
 minion.get_component_by_class(u.CharacterMovementComponent).disable_movement()
 goto(blue,-1270,362)
 goto(red,-800,362)
 goto(minion,-920,742)
 yield .6
 castat(b,'Move',minion)
 yield 1.15
 check('orb marks separate minion',marks(minion),hp(minion))
 before=hp(red)
 secondary=hp(minion)
 aim(b,pos(red))
 yield .16
 castat(b,'SkillQ',red)
 spear=echo=False
 for _ in range(28):
  yield .05
  if not spear and bolts('Spear'):u.log('AIM '+str((str(pos(blue)),str(pos(red)),str(pos(minion)),str(bolts('Spear')[0].get_actor_forward_vector()))))
  spear=spear or bool(bolts('Spear'))
  echo=echo or bool(bolts('Echo'))
 check('linear spear plus homing echo on other marked enemy',spear and echo and marks(red) and hp(red)<before and hp(minion)<secondary,(spear,echo,before,hp(red),secondary,hp(minion)))
 # Keep the next anchor clear of units and force a tower shot while returning.
 tower_x=pos(structs(server,T,"Red")).x
 goto(blue,tower_x-1590,-525)
 goto(red,tower_x-970,-525)
 restorehero(blue)
 dmg(red,blue,57.5)
 yield .45
 high=hp(blue)
 origin=pos(blue)
 castat(b,'SkillW',red)
 yield .66
 check('pre-dash anchor location and health',len(anchors(server))==1 and (pos(anchors(server)[0])-origin).length()<25 and approx(anchors(server)[0].get_editor_property('recorded_health'),high),(str(origin),[str(pos(a)) for a in anchors(server)],high))
 goto(red,origin.x+180,origin.y)
 goto(blue,tower_x-675,-80)
 dmg(red,blue,(hp(blue)+attr(blue,'Shield')-150)*(1+attr(blue,'Armor')*.01))
 tower=structs(server,T,'Red')
 def towerbolts():return [a for a in units(server,P) if a.get_owner()==tower]
 for _ in range(30):
  if towerbolts():break
  yield .03
 launched=bool(towerbolts())
 before=hp(red)
 low=hp(blue)
 castat(b,'SkillE',red)
 yield .23
 invuln='State.Combat.Untargetable'
 check('E channels when targeted by turret',launched and tagged(blue,invuln) and tagged(b.get_controlled_pawn(),invuln),(launched,low,hp(blue),tagged(blue,invuln)))
 shot(b,'HainuoRecall')
 dmg(red,blue,1000)
 yield .36
 check('in-flight shot and incoming GE denied',not towerbolts() and hp(blue)==low and tower.get_locked_target()!=blue,(low,hp(blue),tower.get_locked_target()))
 yield .64
 check('recall position, health, pulse, cleared anchor, cooldown',not tagged(blue,invuln) and (pos(blue)-origin).length()<40 and abs(hp(blue)-high)<1 and hp(red)<before and not anchors(server) and tagged(blue,'Cooldown.Skill.E'),(str(pos(blue)),hp(blue),high,hp(red),before,len(anchors(server))))
 shot(b,'HainuoReturn')
 yield .3
def duel(server,clients,pcs):
 b,r=pcs['Blue'],pcs['Red']
 blue,red=heroes(server)
 goto(blue,-800,575)
 goto(red,-450,575)
 yield .65
 for pc in (b,r):
  check('duel roster overhead and skill HUD '+side(pc.get_controlled_pawn()),len(units(pc,H))==2 and all(h.get_component_by_class(u.WidgetComponent).get_user_widget_object() for h in units(pc,H)) and all(str(widget(ui(pc),u.TextBlock,'Slot'+s).get_text()) for s in 'QWE'))
 castat(b,'SkillE',red)
 yield .29
 castat(r,'SkillQ',blue)
 # Sample the launch interval. The first frame after the impact can precede CharacterMovement's launch.
 start=G.get_time_seconds(server)
 launched=False
 peak=pos(red).z
 saw_spear=False
 saw_commit=False
 while G.get_time_seconds(server)-start<.58:
  yield .01
  saw_spear |= any('HainuoSpear' in p.get_class().get_name() for p in units(server,P))
  saw_commit |= tagged(red,'Cooldown.Skill.Q')
  peak=max(peak,pos(red).z)
  if tagged(red,'State.CrowdControl.Stun') and tagged(red,'Cooldown.Skill.Q') and not tagged(red,'State.Combat.Casting') and not tagged(red,'State.Combat.Untargetable') and pos(red).z>105:
   launched=True
 check('LiuEr slam interrupts Hainuo cast before release',launched and not saw_spear and saw_commit,(peak,launched,saw_spear,saw_commit))
 shot(b,'HainuoDuel')
 yield 1.14
 origin=pos(red)
 castat(r,'SkillW',around(red,500,0))
 yield .83
 check('red escapes in ranged form',form(red,False) and (pos(red)-origin).length()>400 and attr(red,'MoveSpeed')>445,(str(origin),str(pos(red))))
 bush=next(a for a in units(server,cls('BushVolume')) if a.get_editor_property('bush_id')==1)
 bp=pos(bush)
 goto(blue,bp.x,bp.y-370)
 goto(red,bp.x,bp.y)
 resetcd(red,'Q')
 yield .55
 check('bush drops Hainuo only for opponent',len(units(b,H))==1 and len(units(r,H))==2 and tagged(red,'State.InBush'))
 castat(r,'SkillQ',blue)
 yield .6
 anchor=cls('HainuoAnchor')
 check('cast reveals hero but not private bush anchor',len(units(b,H))==2 and len(units(r,anchor))==1 and not units(b,anchor),(len(units(b,H)),len(units(r,anchor)),len(units(b,anchor))))
 yield 2.1
 check('Hainuo leaves client again',len(units(b,H))==1 and not units(b,anchor))
 goto(blue,bp.x+180,bp.y)
 yield .45
 check('same brush hero and anchor re-entry',len(units(b,H))==2 and len(units(b,anchor))==1)
 shot(b,'HainuoBush')
 yield .3

if globals().get('stage') in ('5C','6'):
 exec((folder/'Test5C.py').read_text(encoding='utf8'))
