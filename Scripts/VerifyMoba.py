import unreal as u,time,traceback, math
G=u.GameplayStatics
L=u.get_editor_subsystem(u.LevelEditorSubsystem)
A=u.AbilitySystemLibrary
def cls(n): return u.load_class(None,'/Script/MobaDemo.Moba'+n)
H,M,T,N,S,P=[cls(n) for n in ('HeroCharacter','MinionCharacter','TurretActor','NexusActor','LaneSpawner','ProjectileBase')]
def units(w,c):
 return [a for a in G.get_all_actors_of_class(w,c) if c!=M or 'BP_Minion_' in a.get_class().get_name()]
def side(h):return 'Blue' if 'Blue' in h.get_team_tag().export_text() else 'Red'
def tag(n):
 t=u.GameplayTag()
 t.import_text('(TagName="'+n+'")')
 return t
def asc(a):return A.get_ability_system_component(a)
attribute=u.GameplayAttribute()
attribute.import_text('('+'AttributeName="Health",Attribute=/Script/MobaDemo.MobaAttributeSet:Health,AttributeOwner="/Script/CoreUObject.Class\'/Script/MobaDemo.MobaAttributeSet\'")')
def hp(a):
 v=asc(a).get_gameplay_attribute_value(attribute)
 return v[0] if isinstance(v,tuple) else v
def dmg(a,b,val):
 src=asc(a)
 spec=src.make_outgoing_spec(u.load_class(None,'/Game/Blueprints/AbilitySystem/GE_Damage_SetByCaller.GE_Damage_SetByCaller_C'),1,src.make_effect_context())
 spec=A.assign_tag_set_by_caller_magnitude(spec,tag('Data.Damage'),val)
 src.apply_gameplay_effect_spec_to_target(spec,asc(b))
def structs(w,c,s):return next(a for a in units(w,c) if s in a.get_class().get_name())
def pos(a):return a.get_actor_location()
def around(a,x,y):return pos(a)+u.Vector(x,y,0)
def proj(pc,pt):
 r=pc.project_world_location_to_screen(pt,True)
 return next((o for o in r if isinstance(o,u.Vector2D)),None) if isinstance(r,tuple) else r
def press(pc,name,value=None):
 sub=u.get_local_player_subsystem(ui(pc).get_owning_local_player(),u.EnhancedInputLocalPlayerSubsystem)
 sub.inject_input_vector_for_action(u.load_asset('/Game/Blueprints/Player/IA_'+name),value or u.Vector(1,0,0),[],[])
def aim(pc,location):
 pt=proj(pc,location)
 if not pt:return False
 pc.set_mouse_location(round(pt.x),round(pt.y))
 return True
def ui(w):
 return u.WidgetLibrary.get_all_widgets_of_class(w,cls('HUDWidget'),True)[0]
state={'start':time.monotonic(),'due':0,'pass':0,'fail':0}
def check(name,ok,detail=''):
 state['pass' if ok else 'fail']+=1
 u.log('MOBA3 CHECK '+('PASS ' if ok else 'FAIL ')+name+' '+str(detail))
def run(server,clients,pcs):
 worlds=[server,*clients]
 hero={side(h):h for h in units(server,H)}
 blue,red=hero['Blue'],hero['Red']
 yield 1
 u.log('MOBA3 SUBSYS '+str([k for k in dir(u) if 'subsystem' in k.lower() and ('get_' in k or 'library' in k.lower())])+str([k for k in dir(pcs['Blue']) if 'local_player' in k or k=='player'])+str([k for k in dir(asc(blue)) if 'matching_gameplay' in k]))
 for s,p in pcs.items():
  home=pos(p.get_controlled_pawn())
  o=proj(p,home)
  e=proj(p,home+u.Vector(300 if s=='Blue' else -300,0,0))
  check(s+' home-to-enemy screen right/up',o and e and e.x>o.x and e.y<o.y,(str(o),str(e),str(p.get_editor_property('player_camera_manager').get_camera_rotation())))
  check(s+' local camera and HUD', 'CameraRig' in p.get_view_target().get_class().get_name() and ui(p).get_owning_player()==p)
 u.SystemLibrary.execute_console_command(pcs['Blue'], 'Shot SHOWUI filename=MobaSpawn.png -nosuffix',pcs['Blue'])
 tower=structs(server,T,'Red')
 core=structs(server,N,'Red')
 probe=asc(structs(server,T,'Blue'))
 ge=u.load_class(None,'/Game/Blueprints/AbilitySystem/GE_State_Protected.GE_State_Protected_C')
 handle=probe.apply_gameplay_effect_spec_to_self(probe.make_outgoing_spec(ge,1,probe.make_effect_context()))
 check('configured GE grants protection itself',probe.has_matching_gameplay_tag(tag('State.Structure.Protected')))
 probe.remove_active_gameplay_effect(handle)
 health=hp(core)
 dmg(blue,core,500)
 check('protected nexus rejects damage',health==4000 and hp(core)==health,hp(core))
 for s,pc in pcs.items():
  home=pos(pc.get_view_target())
  press(pc,'ToggleCameraLock')
  yield .09
  for _ in range(3):
   press(pc,'CameraPan',u.Vector(0,1,0))
   yield .06
  shift=pos(pc.get_view_target())-home
  check(s+' independent screen-forward pan',shift.x*(1 if s=='Blue' else -1)>1 and shift.y*(-1 if s=='Blue' else 1)>1,str(shift))
  press(pc,'RecenterCamera')
  yield .12
  check(s+' recenter returns to own pawn',(pos(pc.get_view_target())-pos(pc.get_controlled_pawn())).length()<40)
 yield 5
 first=units(server,M)
 check('both teams spawn two melee and one ranged',len(first)==6 and sum('Ranged' in a.get_class().get_name() for a in first)==2,[a.get_class().get_name() for a in first])
 if globals().get('fog'):
  check('own lane replicated, enemy wave culled at distance',all(len(units(p,M))==3 and all(side(m)==s for m in units(p,M)) for s,p in pcs.items()))
 else:check('two clients receive server minions',all(len(units(w,M))==len(first) and all(not a.has_authority() for a in units(w,M)) for w in clients))
 origins={a.get_name():pos(a).x for a in first}
 yield 3
 check('both teams advance on lane',all(any((pos(a).x-origins[a.get_name()])*(1 if s=='Blue' else -1)>200 for a in units(server,M) if a.get_name() in origins and side(a)==s) for s in ('Blue','Red')),[(side(a),round(pos(a).x)) for a in units(server,M)])
 seen=[set() for w in clients]
 hit=False
 for i in range(180):
  for w,flags in zip(clients,seen):
   ms=units(w,M)
   if any('Minion' in a.get_class().get_name() for a in units(w,P)):flags.add('projectile')
   for m in ms:
    if hp(m)<(300 if 'Ranged' in m.get_class().get_name() else 450): hit=True
    mesh=m.get_editor_property('mesh')
    if mesh.get_animation_mode()==u.AnimationMode.ANIMATION_SINGLE_NODE:
     node=mesh.get_anim_instance()
     clip=m.get_editor_property('attack_animation')
     if node and clip and hasattr(node,'get_length') and abs(node.get_length()-clip.get_play_length())<.001:flags.add('attack')
    if m.get_component_by_class(u.WidgetComponent).get_user_widget_object():flags.add('healthbar')
  if hit and all('projectile' in f and 'attack' in f for f in seen):break
  yield .15
 check('natural minion combat damages health',hit,[(side(a),round(pos(a).x),hp(a)) for a in units(server,M)])
 for i,f in enumerate(seen):check('client '+str(i+1)+' ranged projectile and health bar',{'projectile','healthbar','attack'}<=f,str(f))
 live=next((a for a in units(server,M) if side(a)=='Blue' and hp(a)>0),None)
 for s,pc in pcs.items():
  bars=[]
  for m in units(pc,M):
   w=m.get_component_by_class(u.WidgetComponent).get_user_widget_object()
   bar=next((bar for bar in u.ObjectIterator(u.ProgressBar) if bar.get_name()=='HealthProgressBar' and bar.get_path_name().startswith(w.get_path_name()+'.')),None) if w else None
   if bar:
    color=bar.get_editor_property('fill_color_and_opacity')
    bars.append((side(m)==s,color.g>color.r))
  check(s+' local friend/enemy bar colors',len(bars)>=2 and all(a==b for a,b in bars),bars)
 if live:
  matching=lambda w:[m for m in units(w,M) if side(m)==side(live) and m.get_class()==live.get_class()]
  refs=[min(matching(w),key=lambda a:(pos(a)-pos(live)).length()) for w in worlds]
  names=[a.get_name() for a in refs]
  dmg(red,live,9000)
  u.log('MOBA3 death server '+str((live.is_dead(),hp(live),live.get_life_span(),names)))
  yield 3.5
  left=[n in [a.get_name() for a in units(w,M)] for w,n in zip(worlds,names)]
  check('dead minion reclaimed',not any(left),left)
 mob=next((a for a in units(server,M) if side(a)=='Blue' and hp(a)>0),None)
 if mob:
  tp=pos(tower)
  def move(a,dx,dy):return a.teleport(u.Vector(tp.x+dx,tp.y+dy,pos(a).z),u.Rotator())
  move(mob,-450,0)
  yield .55
  def locked(w):return structs(w,T,'Red').get_editor_property('target_beam').is_visible()
  check('turret locks on minion, beam in both clients',all(locked(w) for w in clients))
  move(blue,-570,155)
  move(red,-550,-155)
  dmg(blue,red,10)
  yield .45
  def beam_end(w):
   b=structs(w,T,'Red').get_editor_property('target_beam')
   return b.get_world_location()+b.get_forward_vector()*(b.get_world_scale().x*50)
  check('turret retargets attacking hero on both clients',all((beam_end(w)-pos(next(h for h in units(w,H) if side(h)=='Blue'))).length()<100 for w in clients))
 red.teleport(u.Vector(0,650,pos(red).z),u.Rotator())
 def restore():
  if blue.is_dead():return
  a=asc(blue)
  ge=u.load_class(None,'/Game/Blueprints/AbilitySystem/GE_RespawnRestore.GE_RespawnRestore_C')
  a.apply_gameplay_effect_spec_to_self(a.make_outgoing_spec(ge,1,a.make_effect_context()))
 def diagnostics(pc,pt):
  ray=pc.get_hit_result_under_cursor_by_channel(u.TraceTypeQuery.TRACE_TYPE_QUERY1,False)
  return str((hp(blue),blue.is_dead(),str(pos(blue)),str(pt),str(ray)))
 restore()
 # Exercise the actual predicted area skill and click-to-attack from the blue viewport.
 pc=pcs['Blue']
 edge=pos(tower)
 def put(actor,x,y):
  return actor.teleport(u.Vector(edge.x+x,edge.y+y,pos(actor).z),u.Rotator())
 target=next((a for a in units(server,M) if side(a)=='Red' and hp(a)>200),None)
 if target:
  target.get_component_by_class(u.CharacterMovementComponent).disable_movement()
  put(blue,-430,0)
  put(target,-285,55)
  yield .65
  restore()
  prior=hp(target)
  towerhp=hp(tower)
  aim(pc,pos(target))
  press(pc,'SkillE' if globals().get('selection') else 'SkillQ')
  yield .10
  stun=False
  for i in range(26):
   stun=stun or asc(target).has_matching_gameplay_tag(tag('State.CrowdControl.Stun'))
   yield .06
  check(('E' if globals().get('selection') else 'Q')+' damages and stuns a minion',stun and hp(target)<prior,(prior,hp(target)))
  check(('E' if globals().get('selection') else 'Q')+' damages structure without stun',hp(tower)<towerhp and not asc(tower).has_matching_gameplay_tag(tag('State.CrowdControl.Stun')),(towerhp,hp(tower)))
  if u.SystemLibrary.is_valid(target) and hp(target)>0:
   if blue.is_dead():yield 5.6
   restore()
   put(target,-1160,410)
   target.force_net_update()
   put(blue,-1510,410)
   yield .4
   for _ in range(18):
    local=[m for m in units(pc,M) if side(m)=='Red' and m.get_class()==target.get_class()]
    if local and min((pos(m)-pos(target)).length() for m in local)<45:break
    yield .12
   prior=hp(target)
   replica=min(local,key=lambda m:(pos(m)-pos(target)).length())
   check('clicked minion is visible at server location',(pos(replica)-pos(target)).length()<45,str(pos(replica)))
   aimed=aim(pc,pos(replica))
   yield .08
   hit=pc.get_hit_result_under_cursor_for_objects([u.ObjectTypeQuery.OBJECT_TYPE_QUERY3],False)
   localtargets=[(pos(m)-pos(target)).length() for m in units(pc,M) if side(m)=='Red']
   u.log('MOBA3 MINION CLICK '+str((aimed,hit.export_text() if hit else None,str(pos(blue)),str(pos(target)),min(localtargets) if localtargets else None,blue.is_dead(),hp(blue),target.is_dead(),str(pc.get_mouse_position()),str(proj(pc,pos(target))))))
   press(pc,'Move')
   for i in range(8):
    yield .30
    anim=blue.get_editor_property('mesh').get_anim_instance().get_current_active_montage()
    u.log('MOBA3 MINION SAMPLE '+str((i,str(pos(blue)),anim.get_name() if anim else None,blue.is_dead(),hp(target) if u.SystemLibrary.is_valid(target) else None)))
   after=hp(target) if u.SystemLibrary.is_valid(target) else 0
   check('right click pursues and attacks minion',after<prior,(prior,after,blue.is_dead()))
  if blue.is_dead():
   yield 5.6
  restore()
  if u.SystemLibrary.is_valid(target) and hp(target)>0:put(target,-1320,470)
  if mob and u.SystemLibrary.is_valid(mob):mob.teleport(u.Vector(0,-380,pos(mob).z),u.Rotator())
  put(blue,-540,-60)
  yield .6
  restore()
  prior=hp(tower)
  aim(pc,pos(tower)+u.Vector(0,0,170))
  u.log('MOBA3 tower click '+diagnostics(pc,pos(tower)))
  press(pc,'Move')
  yield 2.5
  check('right click pursues and attacks tower edge',hp(tower)<prior,(prior,hp(tower),str(pos(blue))))
 dmg(blue,tower,90000)
 yield .55
 check('outer turret destroyed on all worlds',all(hp(structs(w,T,'Red'))==0 for w in worlds))
 dmg(blue,core,200)
 check('taking tower unlocks nexus',0<hp(core)<health,hp(core))
 # A controlled reset isolates approach to the unlocked core from tower fire.
 if blue.is_dead():yield 5.5
 restore()
 cp=pos(core)
 blue.teleport(u.Vector(cp.x-850,cp.y,pos(blue).z),u.Rotator())
 yield .65
 prior=hp(core)
 aim(pcs['Blue'],u.Vector(cp.x-330,cp.y,cp.z))
 u.log('MOBA3 core click '+diagnostics(pcs['Blue'],pos(core)))
 press(pcs['Blue'],'Move')
 yield 2.2
 check('right click pursues and attacks unlocked nexus edge',hp(core)<prior,(prior,hp(core),str(pos(blue))))
 dmg(blue,core,90000)
 yield .8
 for w in worlds:
  result=G.get_game_state(w).get_editor_property('match_result')
  check('replicated blue win '+w.get_name(),'ENDED' in str(result.phase).upper() and 'Blue' in result.winning_team_tag.export_text(),result.export_text())
 for s,p in pcs.items():
  hud=ui(p)
  # Widget library provides lookup for native BindWidget members through widget tree.
  win=next((w for w in u.ObjectIterator(u.TextBlock) if w.get_name()=='VictoryPanel' and w.get_path_name().startswith(hud.get_path_name()+'.')),None)
  lose=next((w for w in u.ObjectIterator(u.TextBlock) if w.get_name()=='DefeatPanel' and w.get_path_name().startswith(hud.get_path_name()+'.')),None)
  check(s+' result screen',win.get_visibility()==(u.SlateVisibility.HIT_TEST_INVISIBLE if s=='Blue' else u.SlateVisibility.COLLAPSED) and lose.get_visibility()==(u.SlateVisibility.HIT_TEST_INVISIBLE if s=='Red' else u.SlateVisibility.COLLAPSED),(str(win.get_visibility()),str(lose.get_visibility())))
 u.SystemLibrary.execute_console_command(pcs['Blue'], 'Shot SHOWUI filename=MobaEnd.png -nosuffix',pcs['Blue'])
 before={a.get_name() for a in units(server,M)}
 check('end state disables all heroes', all(asc(a).has_matching_gameplay_tag(tag('State.Match.Ended')) for w in worlds for a in units(w,H)))
 yield 31
 check('wave timer stopped after match',all(a.get_name() in before for a in units(server,M)))
def mirror_run(server,clients,pcs):
 yield 1
 red=next(h for h in units(server,H) if side(h)=='Red')
 dmg(red,structs(server,T,'Blue'),90000)
 dmg(red,structs(server,N,'Blue'),90000)
 yield .8
 for s,pc in pcs.items():
  hud=ui(pc)
  label='VictoryPanel' if s=='Red' else 'DefeatPanel'
  panel=next(w for w in u.ObjectIterator(u.TextBlock) if w.get_name()==label and w.get_path_name().startswith(hud.get_path_name()+'.'))
  result=G.get_game_state(pc).get_editor_property('match_result')
  check(s+' HUD when red destroys blue core',panel.get_visibility()==u.SlateVisibility.HIT_TEST_INVISIBLE and 'Red' in result.winning_team_tag.export_text())
if globals().get('selection'):
 exec((folder/'Test5A.py').read_text(encoding='utf8'))
if globals().get('phase7'):
 exec((folder/'Test7.py').read_text(encoding='utf8'))
 if globals().get('review_fx'):
  exec((folder/'TestCombatFX.py').read_text(encoding='utf8'))
if case=='vision':
 exec((folder/'Test4.py').read_text(encoding='utf8'))
if case=='economy':
 exec((folder/'Test3B.py').read_text(encoding='utf8'))
testcase={'lane':run,'mirror':mirror_run,'vision':globals().get('vision')}.get(case,globals().get('economy'))
def done():
 u.unregister_slate_post_tick_callback(state['handle'])
 L.editor_request_end_play()
 completion(state.get('error', False) or state['fail']>0)
def tick(_):
 try:
  if time.monotonic()-state['start']>340:raise RuntimeError('PIE timeout')
  if 'script' not in state:
   ws=[w for w in u.EditorLevelLibrary.get_pie_worlds(True) if w]
   count=1 if globals().get('solo9') else 2
   if len(ws)!=count+1:return
   sv=next((w for w in ws if G.get_game_state(w) and G.get_game_state(w).has_authority()),None)
   if not sv:return
   clients=[w for w in ws if w!=sv]
   pcs={}
   for w in clients:
    p=G.get_player_controller(w,0)
    h=(p.get_editor_property('player_state') if globals().get('selection') else p.get_controlled_pawn()) if p else None
    if not h or (not globals().get('selection') and not h.get_attribute_set()) or 'Team.' not in h.get_team_tag().export_text():return
    pcs[side(h)]=p
   if len(pcs)!=count:return
   state.update(script=(select_run if globals().get('selection') else testcase)(sv,clients,pcs),server=sv)
  now=time.monotonic() if state.get('travel') else G.get_time_seconds(state['server'])
  if now>=state['due']:state['due']=now+next(state['script'])
 except StopIteration:
  if case=='lane' and state['pass']-state.get('pre',0)<36:check('all lane scenarios executed',False)
  u.log('MOBA3 PIE FINISHED '+str((state['pass'],state['fail'])))
  done()
 except Exception:
  u.log_error('MOBA3 PIE ERROR '+traceback.format_exc())
  state['error']=True
  done()
u.EditorPythonScripting.set_keep_python_script_alive(True)
settings=L.get_play_settings()
settings.set_editor_properties(dict(play_net_mode=u.PlayNetMode.PIE_CLIENT,play_number_of_clients=1 if globals().get('solo9') else 2,run_under_one_process=True))
# GetPlaySettings returns a new transient copy. Configure only the copy used for this PIE world.
if globals().get('audio_per_player'):
 settings.set_editor_properties(dict(enable_game_sound=True,create_audio_device_for_every_player=True))
if globals().get('showcase9'):u.MobaAnimTools.play_showcase(settings)
else:L.editor_request_begin_play_with_settings(settings)
state['handle']=u.register_slate_post_tick_callback(tick)
