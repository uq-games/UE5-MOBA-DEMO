exec((folder/'Test3B.py').read_text(encoding='utf8'))
def vision(server,clients,pcs):
 yield 1.1
 b,r=pcs['Blue'],pcs['Red']
 blue,red=[next(h for h in units(server,H) if side(h)==s) for s in ('Blue','Red')]
 bush=next(x for x in units(server,cls('BushVolume')) if x.get_editor_property('bush_id')==1)
 bp=pos(bush)
 depth=bush.get_editor_property("region").get_scaled_box_extent().y
 homes=[pos(blue),pos(red)]
 def mark(x,y):return bp+u.Vector(x,y,0)
 def put(a,p):assert a.teleport(p,u.Rotator()),(str(a),str(p))
 def found(w,s):return [h for h in units(w,H) if side(h)==s]
 def seen():return len(found(r,'Blue'))==1
 def hidden():return len(units(r,H))==1 and not found(r,'Blue') and G.get_player_controller(r,0).get_controlled_pawn()==units(r,H)[0]
 def tagged(h,t='State.InBush'):return asc(h).has_matching_gameplay_tag(tag(t))
 def veil(h):return 'BushVeil' in h.get_editor_property('mesh').get_material(0).get_name()
 def accurate(h,auth):
  w=h.get_component_by_class(u.WidgetComponent).get_user_widget_object()
  bar=widget(w,u.ProgressBar,'HealthProgressBar') if w else None
  return bar and abs(bar.get_editor_property('percent')-hp(auth)/attr(auth,'MaxHealth'))<.005 and not h.is_dead() and bar.get_editor_property('fill_color_and_opacity').r>bar.get_editor_property('fill_color_and_opacity').g
 check('dedicated world and two owning clients',len(clients)==2 and len(units(server,H))==2 and all(not p.has_authority() for p in pcs.values()))
 check('outside vision: zero remote heroes each client',hidden() and len(units(b,H))==1 and not found(b,'Red'))
 check('scoreboard and both PlayerStates persist',all(len(units(w,cls('PlayerState')))==2 and widget(ui(w),u.TextBlock,'BlueScore') and widget(ui(w),u.TextBlock,'RedScore') for w in clients))
 check('both towers and cores persist',all(len(units(w,T))==2 and len(units(w,N))==2 for w in clients))
 def fog(w):return units(w,cls('FogOfWarActor'))[0].get_editor_property('vision_map')
 def sample(w,location):
  uv=units(w,cls('FogOfWarActor'))[0].world_uv(location)
  return u.RenderingLibrary.read_render_target_raw_pixel(w,fog(w),int(uv.x*512),int(uv.y*160)).r
 check('render targets isolated; server allocates none',fog(b)!=fog(r) and not fog(server))
 for s,p in pcs.items():
  q=[sample(p,pos(h)) for h in ([blue,red] if s=='Blue' else [red,blue])]
  q.extend(sample(p,pos(structs(server,T,team))) for team in ([s,'Red'] if s=='Blue' else [s,'Blue']))
  check(s+' fog: own hero and tower only',q[0]>.8 and q[1]<.1 and q[2]>.8 and q[3]<.1,q)
 probe=u.Vector(-430,0,90)
 dark=sample(b,probe)
 b.server_purchase_item('Item_IronSword')
 yield .35
 check('shop under fog, enemy inventory still visible',bag(blue)==bag(b) and len(bag(b))==1 and any(len(ps.get_component_by_class(cls('InventoryComponent')).get_editor_property('equipped_items'))==1 for ps in units(r,cls('PlayerState'))))
 while G.get_time_seconds(server)<12+state.get('battle',0) and sample(b,probe)<.75:yield .45
 bright=sample(b,probe)
 check('advancing minions lift fog',dark<.1 and bright>.7,(dark,bright))
 put(red,mark(240,-depth-90))
 put(blue,mark(0,-depth-40))
 yield .55
 check('visible outside grass',seen() and len(found(b,'Red'))==1 and not tagged(blue))
 dmg(red,blue,50)
 yield .3
 # Neither combatant is in a bush at the time of this hit.
 for i in range(3):
  put(blue,mark(0,0))
  yield .45
  check('bush hide '+str(i),tagged(blue) and hidden() and tagged(b.get_controlled_pawn()) and veil(b.get_controlled_pawn()),(len(units(r,H)),tagged(blue),veil(b.get_controlled_pawn())))
  if i==0:
   u.SystemLibrary.execute_console_command(b,'Shot SHOWUI filename=MobaBush.png -nosuffix',b)
   yield .2
  put(blue,mark(35,-depth-42))
  yield .52
  check('reentry '+str(i)+' health snapshot, color and collision',seen() and accurate(found(r,'Blue')[0],blue) and not tagged(blue) and not veil(b.get_controlled_pawn()) and found(r,'Blue')[0].get_actor_enable_collision(),(len(units(r,H)),hp(blue)))
 put(blue,mark(120,-depth+100) if globals().get('phase7') else bp)
 yield .4
 before=hp(red)
 aim(b,pos(red))
 started=G.get_time_seconds(server)
 press(b,'SkillE' if globals().get('selection') and not globals().get('phase7') else 'SkillQ')
 yield .1
 reveal=False
 hit=False
 latency=None
 for _ in range(38):
  reveal=reveal or tagged(blue,'State.Revealed')
  if seen() and latency is None:latency=G.get_time_seconds(server)
  hit=hit or bool(units(r,cls('DamageNumber')))
  if reveal and hit and hp(red)<before and seen():break
  yield .05
 check('reveal reaches red within 0.5s',latency is not None and latency-started<=.5,latency-started if latency else None)
 check(('E' if globals().get('selection') and not globals().get('phase7') else 'Q')+' commit and hit reveal caster, damage cue on victim',reveal and seen() and hp(red)<before and hit,(reveal,seen(),before,hp(red),hit))
 u.SystemLibrary.execute_console_command(b,'Shot SHOWUI filename=MobaReveal.png -nosuffix',b)
 yield 1
 check('still revealed at 1s',tagged(blue,'State.Revealed') and seen())
 yield 1.4
 check('2s reveal expires, channel closed',not tagged(blue,'State.Revealed') and hidden(),(tagged(blue,'State.Revealed'),len(units(r,H))))
 put(red,mark(300,0))
 put(blue,mark(-270,0))
 yield .45
 check('same bush mutual sight',seen() and len(found(b,'Red'))==1 and tagged(red) and tagged(blue))
 aim(r,pos(found(r,'Blue')[0]))
 yield .08
 press(r,'Move')
 yield .12
 move=r.get_editor_property('click_move')
 check('same bush right-click chase',move.is_chasing())
 put(red,mark(280,-410))
 yield .45
 check('target lost clears target, timer and path',hidden() and not move.is_chasing() and red.get_velocity().length()<10,(hidden(),move.is_chasing(),str(red.get_velocity())))
 # Verify visibility re-entry of a non-player ASC. Keep the lane pawn away from attack range.
 put(blue,homes[0])
 # Keep the observer clear of the nearer blue tower during the minion visibility probes.
 put(red,mark(355,-depth-48))
 while not any(side(m)=='Blue' and hp(m)>0 for m in units(server,M)):yield .3
 m=next(m for m in units(server,M) if side(m)=='Blue' and hp(m)>0)
 m.get_component_by_class(u.CharacterMovementComponent).disable_movement()
 def replicas(a,w):
  return [x for x in units(w,a.get_class()) if (pos(x)-pos(a)).length()<70 and x.get_team_tag().export_text()==a.get_team_tag().export_text()]
 put(m,bp)
 yield .6
 check('minion hidden in brush',tagged(m) and not replicas(m,r))
 for i in range(2):
  put(m,mark(120,-depth-50))
  yield .55
  copies=replicas(m,r)
  check('minion re-enters with mesh and bar '+str(i),len(copies)==1 and accurate(copies[0],m) and copies[0].get_editor_property('mesh').get_material(0)==m.get_editor_property('mesh').get_material(0),len(copies))
  put(m,bp)
  yield .4
 neutral=cls('NeutralCreepCharacter')
 # A dead viewer has no sight. Reset at the fountain between the lane and camp scenarios.
 put(red,homes[1])
 for _ in range(60):
  if not red.is_dead():break
  yield .1
 assert not red.is_dead()
 yield .5
 # Keep allied minion sight out of the crab test when waves meet near the compact arena's bushes.
 if globals().get('phase7'):
  for i,pawn in enumerate(units(server,M)):
   if side(pawn)=='Red' and not pawn.is_dead():
    pawn.get_component_by_class(u.CharacterMovementComponent).disable_movement()
    pawn.set_actor_location(u.Vector(2350+95*i,500,110),False,True)
  yield .35
 check('neutral culled for distant viewers',not units(b,neutral) and not units(r,neutral))
 for i in range(2):
  put(red,u.Vector(0,1080,95))
  yield .5
  local=units(r,neutral)
  check('only nearby crab visible, bar restored '+str(i),len(local)==1 and 'River' in local[0].get_name() and accurate(local[0],next(a for a in units(server,neutral) if 'River' in a.get_name())),(len(local),hp(red),str(pos(red)),[str(pos(c)) for c in units(server,neutral)]))
  put(red,homes[1])
  yield .45
  check('crab removed again '+str(i),not units(r,neutral),(str(pos(red)),[str(pos(c)) for c in units(r,neutral)]))
 # The actual four bushes are outside turret range. Move one only in the DS test world.
 tower=structs(server,T,'Red')
 location=pos(tower)+u.Vector(-530,170,10)
 put(blue,location)
 yield .55
 check('tower acquired visible enemy',tower.get_locked_target()==blue)
 bush.set_actor_location(location,False,True)
 yield .65
 check('turret drops bush target within next scan',tagged(blue) and tower.get_locked_target()!=blue and hidden(),(tagged(blue),str(tower.get_locked_target()),hidden()))
 bush.set_actor_location(bp,False,True)
 yield .5
 check('tower reacquires with vision',tower.get_locked_target()==blue)
 # Kill outside of red's vision and reintroduce the dead avatar before respawn.
 put(blue,u.Vector(-1300,-500,95))
 put(red,homes[1])
 yield .45
 check('red has no avatar reference before unseen death',hidden())
 dmg(red,blue,9999)
 yield .4
 put(red,u.Vector(-1300,-710,95))
 yield .55
 check('re-entering dead avatar takes the dead snapshot',seen() and found(r,'Blue')[0].is_dead())
 put(red,homes[0]+u.Vector(810,0,20))
 yield 5.2
 check('respawn re-enters alive with full health',seen() and accurate(found(r,'Blue')[0],blue) and hp(blue)==attr(blue,'MaxHealth'))
