def attr(a,n):
 g=u.GameplayAttribute()
 g.import_text(attribute.export_text().replace('Health',n))
 v=asc(a).get_gameplay_attribute_value(g)
 return v[0] if isinstance(v,tuple) else v
def setqa(a):
 c=asc(a)
 ge=u.load_class(None,'/Game/Blueprints/AbilitySystem/GE_QA_Shield.GE_QA_Shield_C')
 c.apply_gameplay_effect_spec_to_self(c.make_outgoing_spec(ge,1,c.make_effect_context()))
def inv(a):return a.get_editor_property('player_state').get_component_by_class(cls('InventoryComponent'))
def wallet(a):return inv(a).get_editor_property('wallet')
def gold(a):return wallet(a).get_editor_property('gold')
def xp(a):return wallet(a).get_editor_property('experience')
def level(a):return wallet(a).get_editor_property('level')
def bag(a):return list(inv(a).get_editor_property('equipped_items'))
def widget(w,typ,name):
 return next((x for x in u.ObjectIterator(typ) if x.get_name()==name and x.get_path_name().startswith(w.get_path_name()+'.')),None)
def approx(a,b):return abs(a-b)<.01
def economy(server,clients,pcs):
 yield .6
 pc=pcs['Blue']
 blue,red=[next(h for h in units(server,H) if side(h)==s) for s in ('Blue','Red')]
 start=pos(blue)
 other_start=pos(red)
 red.teleport(start+u.Vector(810,0,20),u.Rotator())
 yield .6
 check('500 gold, level one, empty bag',500<=gold(blue)<=509 and level(blue)==1 and not bag(blue),wallet(blue).export_text())
 hooks=[]
 def absorb(v,a,amount):hooks.append((v==blue,a==red,round(amount)))
 delegate=blue.get_attribute_set().get_editor_property('on_shield_absorbed_damage')
 delegate.add_callable(absorb)
 setqa(blue)
 check('Shield 100',attr(blue,'Shield')==100,attr(blue,'Shield'))
 hp0=hp(blue)
 factor=1+attr(blue,'Armor')*.01
 dmg(red,blue,60*factor)
 check('shield absorbs full hit',approx(attr(blue,'Shield'),40) and hp(blue)==hp0 and hooks==[(True,True,60)],hooks)
 yield .25
 for w in clients:
  h=next(h for h in units(w,H) if side(h)=='Blue')
  bar=widget(h.get_component_by_class(u.WidgetComponent).get_user_widget_object(),u.ProgressBar,'ShieldProgressBar')
  check('shield replicated and visible '+w.get_name(),approx(attr(h,'Shield'),40) and bar and bar.get_visibility()!=u.SlateVisibility.COLLAPSED and bar.get_editor_property('percent')>0)
 dmg(red,blue,70*factor)
 check('shield breaks, 30 HP lost once',attr(blue,'Shield')==0 and approx(hp(blue),hp0-30) and hooks==[(True,True,60),(True,True,40)],(hp0,hp(blue),hooks))
 delegate.remove_callable(absorb)
 red.teleport(other_start,u.Rotator())
 mp=attr(blue,'Mana')
 yield .75
 check('own fountain heals both',hp(blue)==hp0 and attr(blue,'Mana')>mp,(hp(blue),attr(blue,'Mana')))
 packcls=cls('HealPackActor')
 def pack(w):return min(units(w,packcls),key=lambda a:pos(a).x)
 def shown(w):
  p=pack(w)
  parts=p.get_editor_property('visuals')
  return p.get_editor_property('is_available'),[not a.get_editor_property('hidden') for a in parts if a]
 def visible(value):
  return all(ok==value and len(parts)>=3 and all(v==value for v in parts) for ok,parts in map(shown,clients))
 check('pack visible',visible(True),[shown(w) for w in clients])
 def usepack():
  blue.teleport(pos(pack(server))+u.Vector(0,0,30),u.Rotator())
  setqa(blue)
  dmg(red,blue,420*(1+attr(blue,'Armor')*.01))
  return hp(blue),attr(blue,'Mana')
 prior,mp=usepack()
 yield .45
 check('pickup restores 200 and 100; hidden on both',approx(hp(blue)-prior,200) and approx(attr(blue,'Mana')-mp,100) and visible(False),(hp(blue)-prior,attr(blue,'Mana')-mp,[shown(w) for w in clients]))
 blue.teleport(start,u.Rotator())
 press(pc,'Shop')
 yield .45
 shop=widget(ui(pc),u.CanvasPanel,'ShopPanel')
 check('B opens shop and six slots',shop and shop.get_visibility()!=u.SlateVisibility.COLLAPSED and all(widget(ui(pc),cls('ShopSlot'),'Slot'+str(i)) for i in range(6)))
 u.SystemLibrary.execute_console_command(pc,'Shot SHOWUI filename=MobaShop.png -nosuffix',pc)
 yield .3
 ad=attr(blue,'AttackDamage')
 g=gold(blue)
 pc.server_purchase_item('Item_IronSword')
 yield .35
 check('client RPC debits 300 and applies AD',gold(blue)-g in [-300,-297] and attr(blue,'AttackDamage')==ad+20 and len(bag(blue))==len(bag(pc))==1,(gold(blue),g,attr(blue,'AttackDamage'),bag(pc)))
 pc.server_purchase_item('Item_ShadowBlade')
 pc.server_purchase_item('Unknown')
 pc.server_sell_item(-1)
 yield .26
 check('insufficient gold, unknown id and invalid sale rejected',len(bag(blue))==1 and attr(blue,'AttackDamage')==ad+20 and gold(blue)<240)
 g=gold(blue)
 pc.server_sell_item(0)
 press(pc,'Shop')
 yield .34
 check('sale removes GE and refunds 70%',gold(blue)-g in [210,213] and not bag(blue) and attr(blue,'AttackDamage')==ad,(gold(blue)-g,bag(blue)))
 while G.get_time_seconds(server)<state.get('battle',0)+6:yield .2
 def lane(s):return [m for m in units(server,M) if side(m)==s and hp(m)>0]
 g=gold(blue)
 dmg(lane('Blue')[0],lane('Red')[0],9999)
 check('lane kill grants no player reward',gold(blue)==g and xp(blue)==0)
 for m in lane('Red'):
  melee='Melee' in m.get_class().get_name()
  g=gold(blue)
  exp=xp(blue)
  prev=level(blue)
  stats=[attr(blue,n) for n in ['MaxHealth','MaxMana','AttackDamage','AbilityPower','Armor']]
  dmg(blue,m,9999)
  check('last hit '+m.get_class().get_name(),gold(blue)-g==(45 if melee else 55) and xp(blue)-exp+(level(blue)-prev)*120==(60 if melee else 70),(gold(blue)-g,level(blue),xp(blue)))
 check('level increases all five stats',level(blue)==2 and all(attr(blue,n)>v for n,v in zip(['MaxHealth','MaxMana','AttackDamage','AbilityPower','Armor'],stats)))
 check('passive income applied',gold(blue)>510,gold(blue))
 neutral=cls('NeutralCreepCharacter')
 while G.get_time_seconds(server)<state.get('battle',0)+15.7:yield .25
 monsters=units(server,neutral)
 check('both camps spawn, lane ignores them',len(monsters)==2 and all(hp(a)==attr(a,'MaxHealth') for a in monsters) and all(abs(pos(m).y)<800 for m in units(server,M)),[str(pos(a)) for a in monsters])
 crab=next(a for a in monsters if 'River' in a.get_class().get_name())
 elite=next(a for a in monsters if 'Elite' in a.get_class().get_name())
 home=pos(crab)
 blue.teleport(home+u.Vector(0,-132,20),u.Rotator())
 prior=hp(blue)
 yield 1.65
 check('neutral passive before hit',prior==hp(blue) and (pos(crab)-home).length()<25)
 dmg(blue,crab,350)
 yield 1.62
 check('neutral retaliates',hp(blue)<prior,(prior,hp(blue)))
 blue.teleport(home+u.Vector(0,-1100,20),u.Rotator())
 far=0
 for _ in range(90):
  d=(pos(crab)-home).length()
  far=max(far,d)
  if far>750 and d<70 and hp(crab)==attr(crab,'MaxHealth'):break
  yield .12
 check('leash returns to anchor at full health',far>750 and d<70 and hp(crab)==attr(crab,'MaxHealth'),(far,d,hp(crab)))
 blue.teleport(home+u.Vector(0,-152,20),u.Rotator())
 yield .3
 def cue(w):
  return [a for a in units(w,cls('GCN_Neutral')) if not a.get_editor_property('hidden') and a.get_editor_property('aura').is_active()]
 if globals().get('fog'):
  red.teleport(home+u.Vector(220,-485,20),u.Rotator())
  yield .5
 for creep,bonus,exp,values in [(crab,80,90,{'MoveSpeed':45}),(elite,140,150,{'AttackDamage':20,'AbilityPower':35})]:
  old=level(blue)
  before=xp(blue)
  needed=wallet(blue).get_editor_property('next_level_exp')
  oldgold=gold(blue)
  prev={k:attr(blue,k) for k in values}
  dmg(blue,creep,9999)
  growth=level(blue)-old
  changes={k:round(attr(blue,k)-prev[k]-growth*{'AttackDamage':6,'AbilityPower':8}.get(k,0)) for k in prev}
  check('neutral rewards and stats '+str(bonus),gold(blue)-oldgold==bonus and xp(blue)-before+needed*growth==exp and changes==values,(gold(blue)-oldgold,changes,xp(blue)-before+needed*growth))
  yield .55
  check('neutral GameplayCue on both clients',all(cue(w) for w in clients),[len(cue(w)) for w in clients])
 u.SystemLibrary.execute_console_command(pc,'Shot SHOWUI filename=MobaBuff.png -nosuffix',pc)
 yield .4
 blue.teleport(start,u.Rotator())
 for _ in range(5):
  g=gold(blue)
  dmg(blue,red,99999)
  check('hero kill grants 300 gold',gold(blue)-g==300,gold(blue)-g)
  yield 5.55
  if gold(blue)>=2150:break
 ad=attr(blue,'AttackDamage')
 for _ in range(6):pc.server_purchase_item('Item_IronSword')
 yield .4
 check('six distinct handles add 120 AD',len(bag(blue))==6 and attr(blue,'AttackDamage')==ad+120,(bag(blue),gold(blue),ad,attr(blue,'AttackDamage')))
 g=gold(blue)
 pc.server_purchase_item('Item_ClothArmor')
 yield .3
 check('seventh rejected despite sufficient gold',g>=280 and gold(blue)-g in [0,3] and len(bag(blue))==6,g)
 pc.server_sell_item(2)
 yield .25
 check('selling one duplicate removes one GE',len(bag(blue))==5 and attr(blue,'AttackDamage')==ad+100)
 while G.get_time_seconds(server)<state.get('battle',0)+49:yield .5
 check('pack respawns after cooldown',visible(True),[shown(w) for w in clients])
 prior,mp=usepack()
 yield .5
 check('second pickup',approx(hp(blue)-prior,200) and visible(False))
 blue.teleport(start,u.Rotator())
 for _ in range(80):
  if len(units(server,neutral))==2 and not any(cue(w) for w in clients):break
  yield .5
 for w in clients:
  u.log('AURA after expiry '+str([(a.get_editor_property('hidden'),str(a.get_owner()),a.get_editor_property('aura').is_active(),str(a.get_attach_parent_actor())) for a in units(w,cls('GCN_Neutral'))]))
 check('camps respawn after 45s and effects expire',len(units(server,neutral))==2 and not any(cue(w) for w in clients) and attr(blue,'MoveSpeed')==attr(red,'MoveSpeed'),(len(units(server,neutral)),[len(cue(w)) for w in clients],attr(blue,'MoveSpeed')))
