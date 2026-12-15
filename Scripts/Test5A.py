exec((folder/'Test3B.py').read_text(encoding='utf8'))
def shot(pc,name):u.SystemLibrary.execute_console_command(pc,'Shot SHOWUI filename='+name+'.png -nosuffix',pc)
def tagged(a,t):return asc(a).has_matching_gameplay_tag(tag(t))
def press_button(pc,name):
 button=widget(ui(pc),u.Button,name)
 assert button and button.get_is_enabled(),(name,button)
 u.MobaAnimTools.click_widget(button)
def select_run(server,clients,pcs):
 yield .6
 gs=G.get_game_state(server)
 def ps(p):return p.get_editor_property('player_state')
 def pick(p):return str(ps(p).get_editor_property('selected_hero_id'))
 def empty():return not units(server,H) and not units(server,M) and not units(server,cls('NeutralCreepCharacter'))
 def phase(w):return str(G.get_game_state(w).get_editor_property('match_result').phase)
 check('selection UI both clients, no early spawn',empty() and all('HERO_SELECT' in phase(w) and widget(ui(w),u.CanvasPanel,'HeroSelectPanel').get_visibility()==u.SlateVisibility.VISIBLE for w in clients),phase(server))
 b,r=pcs['Blue'],pcs['Red']
 choices=globals().get('roster',{}).get(case,('LiuEr','LiuEr'))
 if case=='timeout':
  yield 24
  check('no wave, monster or income before timeout',empty() and gold(b)==500 and gold(r)==500)
  yield 5.7
 else:
  b.server_select_hero('INVALID')
  b.server_lock_in_hero()
  yield .18
  check('unknown id and empty lock refused',pick(b)=='None' and not ps(b).get_editor_property('hero_locked_in'),pick(b))
  for pc,hero in zip((b,r),choices):press_button(pc,'Hero'+str(['LiuEr','Hainuo','Milady'].index(hero)))
  yield .38
  check('both choices replicate', (pick(b),pick(r))==choices,(pick(b),pick(r)))
  if 'draft10' in globals():yield from draft10(b,choices[0])
  if case=='liuer':shot(b,'MobaSelection')
  yield .18
  press_button(b,'LockHeroButton')
  for _ in range(15):
   if ps(b).get_editor_property('hero_locked_in'):break
   yield .05
  check('one locked, selection remains',ps(b).get_editor_property('hero_locked_in') and empty())
  press_button(r,'LockHeroButton')
 for i in range(65):
  if len(units(server,H))==2 and all(pc.get_controlled_pawn() and pc.get_controlled_pawn().get_attribute_set() for pc in (b,r)):break
  yield .1
 # Keep single-cast damage/cooldown probes isolated from unsolicited hits.
 # auto12 verifies the unmodified default on both clients.
 if case!='auto12':
  for pc in (b,r):
   pc.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
 state['battle']=G.get_time_seconds(server)
 yield .3
 check('both locked, selected pawns at fountains',all('IN_PROGRESS' in phase(w) for w in [server,*clients]) and all(ps(pc).get_editor_property('hero_locked_in') and pick(pc)==h and 'BP_Hero_'+h in pc.get_controlled_pawn().get_class().get_name() and abs(pos(pc.get_controlled_pawn()).x-sign*5500)<45 for pc,h,sign in zip((b,r),choices,(-1,1))),[phase(server),str(pos(b.get_controlled_pawn())),str(pos(r.get_controlled_pawn()))])
 state['pre']=state['pass']
 if case=='timeout':return
 yield from (globals().get(case) or testcase)(server,clients,pcs)
exec((folder/'TestLiuEr.py').read_text(encoding='utf8'))
if globals().get('stage') in ('5B','5C','6'):
 exec((folder/'Test5B.py').read_text(encoding='utf8'))
