roster.update(rematch=('Milady','LiuEr'))
def chart(pc):return widget(ui(pc),cls('MinimapWidget'),'Minimap')
def markers(pc,kind='Unit.Hero'):
 return [m for m in chart(pc).get_editor_property('markers') if kind in m.get_editor_property('unit_type').export_text()]
def command(pc,name):u.SystemLibrary.execute_console_command(pc,'Moba'+name,pc)
def news(pc):return str(widget(ui(pc),u.TextBlock,'BattleNews').get_text())
def result(w):return str(G.get_game_state(w).get_editor_property('match_result').phase)
def sample6(w,p):
 fog=units(w,cls('FogOfWarActor'))[0]
 uv=fog.world_uv(p)
 return u.RenderingLibrary.read_render_target_raw_pixel(w,fog.get_editor_property('vision_map'),int(uv.x*512),int(uv.y*160)).r
def rematch(server,clients,pcs):
 b,r=pcs['Blue'],pcs['Red']
 blue,red=heroes(server)
 # The additional wave and several passive mechs can destroy the tower
 # before the siege section. Reserve HP for that test only, on the PIE server.
 if globals().get('phase7'):
  fixture=structs(server,T,'Red')
  qa(fixture,'MaxHealth',25000)
  qa(fixture,'Health',25000)
 yield .45
 for pc in (b,r):
  h=pc.get_controlled_pawn()
  uv=chart(pc).world_to_minimap_uv(pos(h),h.get_team_tag())
  check('own base lower left / no hidden enemy markers '+side(h),uv.x<.3 and uv.y>.7 and len(markers(pc))==1 and all(m.get_editor_property('friendly') for m in markers(pc,'Unit.')),(str(uv),len(markers(pc))))
  check('map pointer handled '+side(h),u.MobaAnimTools.click_map(chart(pc),chart(pc).world_to_minimap_uv(u.Vector(1330,-420,95),h.get_team_tag())))
 yield .25
 check('mirrored minimap pan both cameras',all((pos(p.get_view_target())-u.Vector(1330,-420,95)).length()<3 for p in (b,r)),[str(pos(p.get_view_target())) for p in (b,r)])
 for p in (b,r):press(p,'RecenterCamera')
 yield .34
 check('Space recenters both cameras',all((pos(p.get_view_target())-pos(p.get_controlled_pawn())).length()<4 for p in (b,r)))
 shot(b,'MobaMap')
 pack=min(units(server,cls('HealPackActor')),key=lambda a:pos(a).x)
 blue.teleport(pos(pack)+u.Vector(0,0,30),u.Rotator())
 dmg(red,blue,510)
 low=hp(blue)
 yield .46
 check('heal pack consumed',not pack.get_editor_property('is_available') and approx(hp(blue)-low,200),hp(blue)-low)
 old=gold(blue)
 command(b,'AddGold 3100')
 yield .4
 check('AddGold authoritative and owner only',3100<=gold(blue)-old<=3106 and abs(gold(b)-gold(blue))<=3 and gold(r)<550,(gold(blue),gold(b),gold(r)))
 for _ in range(6):b.server_purchase_item('Item_IronSword')
 yield .45
 check('six equipped server and client',len(bag(blue))==len(bag(b))==6,bag(blue))
 b.server_sell_item(2)
 yield .34
 check('sell one slot',len(bag(blue))==len(bag(b))==5)
 while G.get_time_seconds(server)<state['battle']+6.2:yield .12
 target=next(m for m in units(server,M) if side(m)=='Red')
 old=gold(blue)
 dmg(blue,target,9999)
 check('minion last hit',gold(blue)-old in [45,55] and xp(blue)>=60)
 count=len(units(server,M))
 command(b,'SpawnWave')
 yield 2.2
 check('extra wave on both teams, relevant units replicated',len(units(server,M))>=count+6 and all(len(units(pc,M))>=3 for pc in (b,r)),(count,[len(units(w,M)) for w in (server,b,r)]))
 while G.get_time_seconds(server)<state['battle']+15.5:yield .14
 creeps=units(server,cls('NeutralCreepCharacter'))
 check('two neutral camps in first round',len(creeps)==2)
 for mob in sorted(creeps,key=lambda a:'Elite' in a.get_class().get_name()):
  goto(blue,pos(mob).x-130,pos(mob).y)
  yield .35
  stat='AbilityPower' if 'Elite' in mob.get_class().get_name() else 'MoveSpeed'
  prior=attr(blue,stat)
  dmg(blue,mob,99999)
  yield .35
  check('camp gain '+stat,attr(blue,stat)-prior>30 and approx(attr(b.get_controlled_pawn(),stat),attr(blue,stat)),attr(blue,stat)-prior)
 check('elite banner both clients',all('魔眼' in news(p) for p in (b,r)),news(b))
 old=attr(blue,'MaxHealth')
 command(b,'SetLevel 15')
 yield .43
 check('SetLevel 15 and growth replicated',level(blue)==level(b)==15 and old<attr(blue,'MaxHealth')==attr(b.get_controlled_pawn(),'MaxHealth'),(level(blue),level(b)))
 command(b,'ToggleGod')
 yield .42
 before=hp(blue)
 dmg(red,blue,50000)
 check('god mode protects against lethal hit',hp(blue)==before and all(tagged(h,'State.Debug.God') for h in (blue,b.get_controlled_pawn())))
 command(b,'ToggleGod')
 yield .35
 dmg(red,blue,20)
 check('god mode off',hp(blue)<before and not tagged(blue,'State.Debug.God'))
 restorehero(blue)
 bush=next(a for a in units(server,cls('BushVolume')) if a.get_editor_property('bush_id')==1)
 bp=pos(bush)
 depth=bush.get_editor_property("region").get_scaled_box_extent().y
 goto(blue,bp.x,bp.y-depth-192)
 goto(red,bp.x,bp.y-depth-42)
 yield .64
 check('both heroes visible on map',len(markers(b))==len(markers(r))==2,[len(markers(pc)) for pc in (b,r)])
 dark=sample6(b,pos(structs(server,N,'Red')))
 red.teleport(bp,u.Rotator())
 yield .57
 check('bush cuts remote actor and map marker',tagged(red,'State.InBush') and len(units(b,H))==len(markers(b))==1,(len(units(b,H)),len(markers(b))))
 yield from fire(r,'SkillQ',blue,.52)
 check('LiuEr Q reveals on minimap',len(markers(b))==2 and tagged(red,'Cooldown.Skill.Q') and tagged(red,'State.Buff.LiuErEnhancedAttack'))
 goto(blue,-1100,480)
 goto(red,-820,480)
 yield .52
 yield from fire(r,'SkillW',around(red,410,0),.57)
 check('LiuEr vault replaces clone',pos(red).x>-620 and not any('Clone' in a.get_class().get_name() for a in units(server,cls('SummonCharacter'))),str(pos(red)))
 goto(red,-820,480)
 yield .47
 yield from fire(r,'SkillE',blue,.66)
 check('LiuEr ultimate',tagged(red,'State.Ability.LiuErUltChanneling') and tagged(red,'Cooldown.Skill.E'))
 yield 1.18
 yield from fire(b,'SkillQ',red,.45)
 check('Milady aircraft',len(drones(server))>0)
 yield .65
 dmg(blue,red,90000)
 yield .5
 check('first blood and K/D',all('第一滴血' in news(p) for p in (b,r)) and b.get_editor_property('player_state').get_kills()==1,news(b))
 shot(b,'MobaNews')
 restorehero(blue)
 tower=structs(server,T,'Red')
 core=structs(server,N,'Red')
 # The extra wave may occupy the centerline. Keep the same cast range
 # while trying adjacent clear positions on the approach arc.
 origin=pos(tower)
 for lateral in (-30,-210,210,-340,340):
  offset=(710**2+30**2-lateral**2)**.5
  if blue.teleport(u.Vector(origin.x-offset,origin.y+lateral,115),u.Rotator()):break
 else:raise AssertionError('No clear siege position on tower approach')
 yield .65
 before=hp(tower)
 yield from fire(b,'SkillW',around(tower,-385,0),.72)
 yield from fire(b,'SkillE',around(tower,0,0)+u.Vector(0,0,150),1.05)
 check('Milady mechs and E lock tower',ult(tower) and charges(blue)<3 and mechs(server) and tagged(blue,'Cooldown.Skill.E'))
 yield 1.28
 check('summons damage turret',hp(tower)<before and tagged(core,'State.Structure.Protected'),(before,hp(tower)))
 dmg(blue,tower,99000)
 yield .37
 check('tower announcement and core unlock',all('外塔' in news(p) for p in (b,r)) and not tagged(core,'State.Structure.Protected'),news(b))
 command(b,'ResetCooldowns')
 yield .47
 check('ResetCooldowns mana and charges',all(not tagged(h,'Cooldown.Skill.E') and charges(h)==3 and attr(h,'Mana')==attr(h,'MaxMana') for h in (blue,b.get_controlled_pawn())))
 goto(blue,pos(core).x-595,pos(core).y)
 yield .6
 bright=sample6(b,pos(core))
 check('fog and enemy nexus marker update',dark<.1 and bright>.8 and len(markers(b,'Nexus'))==2,(dark,bright,len(markers(b,'Nexus'))))
 yield from fire(b,'SkillE',pos(core)+u.Vector(0,0,120),.55)
 check('new cooldown before travel',tagged(blue,'Cooldown.Skill.E'))
 dmg(blue,core,99999)
 yield .77
 check('round one result and rematch button',all('ENDED' in result(p) and widget(ui(p),u.Button,'RematchButton').get_visibility()==u.SlateVisibility.VISIBLE for p in (b,r)))
 shot(b,'MobaRound1')
 yield .24
 press_button(b,'RematchButton')
 state['travel']=True
 yield from roundtwo()
def roundtwo():
 for _ in range(320):
  yield .14
  ws=[w for w in u.EditorLevelLibrary.get_pie_worlds(True) if w]
  if len(ws)!=3 or not all(G.get_game_state(w) and 'HERO_SELECT' in result(w) for w in ws):continue
  server=next(w for w in ws if G.get_game_state(w).has_authority())
  clients=[w for w in ws if w!=server]
  pcs={}
  for w in clients:
   p=G.get_player_controller(w,0)
   ps=p.get_editor_property('player_state') if p else None
   if ps and 'Team.' in ps.get_team_tag().export_text():pcs[side(ps)]=p
  if len(pcs)==2:break
 else:raise RuntimeError('round two did not reconnect')
 yield .64
 b,r=pcs['Blue'],pcs['Red']
 check('same PIE fresh selection on three worlds',all('HERO_SELECT' in result(w) and not units(w,H) for w in ws) and all(len(u.WidgetLibrary.get_all_widgets_of_class(p,cls('HUDWidget'),True))==1 for p in (b,r)))
 check('both wallets, levels, XP and gear fresh',all(gold(p)==500 and level(p)==1 and xp(p)==0 and not bag(p) for p in (b,r)))
 check('K/D, respawn, selection clean',all(ps.get_kills()==ps.get_deaths()==ps.get_respawn_end_time()==0 and not ps.get_editor_property('hero_locked_in') for ps in units(server,cls('PlayerState'))))
 check('turrets restored and nexus locked',all(len(units(w,T))==len(units(w,N))==2 and all(hp(a)==attr(a,'MaxHealth')>0 for a in units(w,T)+units(w,N)) and all(tagged(a,'State.Structure.Protected') for a in units(w,N)) for w in ws))
 yield 3.3
 check('no stranded timers, units, drops or summons',not any(units(server,c) for c in (M,P,cls('SummonCharacter'),cls('NeutralCreepCharacter'))) and all(p.get_editor_property('is_available') for p in units(server,cls('HealPackActor'))) and gold(b)==gold(r)==500)
 press_button(b,'Hero0')
 press_button(r,'Hero1')
 yield .52
 shot(b,'MobaRepick')
 press_button(b,'LockHeroButton')
 press_button(r,'LockHeroButton')
 yield 1.2
 blue,red=heroes(server)
 check('Hainuo vs LiuEr round two',all('IN_PROGRESS' in result(w) for w in ws) and 'Hainuo' in red.get_class().get_name() and 'LiuEr' in blue.get_class().get_name())
 check('fresh abilities, mana and no cooldowns',all(len(asc(h).get_all_abilities())==5 and attr(h,'Mana')==attr(h,'MaxMana') and all(not tagged(h,'Cooldown.Skill.'+k) for k in 'QWE') for h in (blue,red,b.get_controlled_pawn(),r.get_controlled_pawn())))
 yield 5
 check('one initial wave, one income timer',len(units(server,M))==6 and not units(server,cls('NeutralCreepCharacter')) and 515<=gold(blue)<=521,(len(units(server,M)),gold(blue)))
 goto(blue,-990,440)
 goto(red,-480,440)
 yield .66
 yield from fire(r,'SkillQ',blue,1.19)
 check('second round combat live',hp(blue)<attr(blue,'MaxHealth') and tagged(red,'Cooldown.Skill.Q'))
 shot(b,'MobaRound2')
 while G.get_time_seconds(server)<23 and len(units(server,cls('NeutralCreepCharacter')))<2:yield .15
 check('two new camp spawns',len(units(server,cls('NeutralCreepCharacter')))==2)
 yield from mirror_run(server,clients,pcs)