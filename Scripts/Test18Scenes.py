"""All inputs are sent by the owning viewport. Only the authority builds the starting fixtures."""
state18='State.Ability.Recovery'
cd18='Cooldown.Utility.Recovery'
items18=['Item_'+k for k in 'IronSword SpellBook ClothArmor SwiftBoots WarBoots ArcaneBoots GuardBoots'.split()]
sword18,book18,armor18,boots18,war18,arcane18,guard18=items18
def inventory18(a):return [str(n) for n in bag(a)]
def shop18(pc,i):return widget(ui(pc),u.UserWidget,'Buy'+str(i))
def label18(pc,i):return str(widget(shop18(pc,i),u.TextBlock,'ItemLabel').get_text())
def click18(pc,i):
    button=widget(shop18(pc,i),u.Button,'TradeButton')
    assert button.get_is_enabled(),(i,label18(pc,i),gold(pc),inventory18(pc))
    u.MobaAnimTools.click_widget(button)
def pace18(server,clients,rate=1.):
    for w in [server,*clients]:G.set_global_time_dilation(w,rate)
def pending18(a):return prop(a,'pending_heal_amount')
def craft18(server,clients,pcs):
    x,z=heroes(server)
    b,r=pcs['Blue'],pcs['Red']
    yield from resize12(b)
    assert tools17.setup_shop_probe(x,0)
    data=prop(G.get_game_state(server),'economy')
    ids=[str(prop(item,'item_id')) for item in prop(data,'catalog')]
    check('four legacy ids then three advanced boots',ids==items18,ids)
    ad,move,armor,maxhp=[attr(x,key) for key in ['AttackDamage','MoveSpeed','Armor','MaxHealth']]
    press_button(b,'ShopButton')
    yield .25
    check('shop only exposes seven live entries',all(visible11(shop18(b,i)) for i in range(7)) and not any(visible11(shop18(b,i)) for i in (7,8)))
    before=gold(x)
    b.server_purchase_item(war18)
    b.server_purchase_item('Item_Invalid')
    yield .25
    check('insufficient and unknown RPC denied',not bag(x) and gold(x)==before and not inv(b).can_purchase(war18))
    assert tools17.setup_shop_probe(x,3900)
    yield from waitfor(lambda:gold(b)==gold(x))
    click18(b,0)
    yield from waitfor(lambda:inventory18(b)==[sword18])
    check('single material costs 450, next recommended SwiftBoots',all(inv(a).effective_cost(war18)==450 for a in (x,b)) and '450' in label18(b,4) and str(text12(b,'NextItem').get_text())=='300',label18(b,4))
    click18(b,3)
    yield from waitfor(lambda:inventory18(b)==[sword18,boots18])
    yield .15
    check('two items on both sides and prices agree',len(bag(x))==2 and bag(x)==bag(b) and all(inv(a).effective_cost(war18)==150 for a in (x,b)) and '150' in label18(b,4) and str(text12(b,'NextItem').get_text())=='150',(label18(b,4),str(text12(b,'NextItem').get_text())))
    capture(b,6)
    old=gold(x)
    click18(b,4)
    yield from waitfor(lambda:inventory18(b)==[war18] and gold(b)==gold(x))
    yield .25
    check('buy slot consumes two, one equipped, charges exactly 150',old-gold(x)==150 and all(inventory18(a)==[war18] for a in (x,b)),(old,gold(x),bag(x)))
    for a in (x,b.get_controlled_pawn()):
        values('war boots only, no duplicate GE '+a.get_name(),[attr(a,'MoveSpeed')-move,attr(a,'AttackDamage')-ad],[70,35])
    capture(b,1)
    old=gold(x)
    b.server_sell_item(0)
    yield from waitfor(lambda:not bag(b) and gold(b)==gold(x))
    check('sell refunds 525 from full price, GE removed',gold(x)==old+525 and approx(attr(x,'AttackDamage'),ad) and approx(attr(x,'MoveSpeed'),move),gold(x)-old)
    for part in [sword18,boots18]+[sword18]*4:b.server_purchase_item(part)
    yield from waitfor(lambda:len(bag(b))==6)
    old=gold(x)
    b.server_purchase_item(armor18)
    yield .23
    check('full bag rejects seventh, duplicate swords credit once',len(bag(x))==6 and gold(x)==old and not inv(b).can_purchase(armor18) and inv(b).effective_cost(war18)==150 and inv(b).effective_cost(guard18)==430 and inv(b).can_purchase(guard18),(bag(x),gold(x)))
    click18(b,6)
    yield from waitfor(lambda:guard18 in inventory18(b))
    yield .25
    check('full bag upgrade in slot 1, only 430 paid',inventory18(x)==[sword18,guard18]+[sword18]*4 and bag(x)==bag(b) and old-gold(x)==430,(bag(x),old-gold(x)))
    values('guard stats and unrelated handles intact',[attr(x,'AttackDamage')-ad,attr(x,'MoveSpeed')-move,attr(x,'Armor')-armor,attr(x,'MaxHealth')-maxhp],[100,70,45,300])
    health_layers=[]
    for root,name in [(ui(b),'HealthBar'),(overhead(b.get_controlled_pawn()),'HealthProgressBar')]:
        health_layers.extend(prop(widget(root,u.ProgressBar,n),'percent') for n in (name,'DamageLagBar'))
    values('max HP increase is not damage on either bar',health_layers,[hp(x)/attr(x,'MaxHealth')]*4,.001)
    capture(b,7)
    old=gold(x)
    b.server_sell_item(1)
    yield from waitfor(lambda:len(bag(b))==5)
    check('guard full refund basis and correct remaining slots',gold(x)==old+511 and inventory18(x)==[sword18]*5 and approx(attr(x,'MaxHealth'),maxhp),gold(x)-old)
    # Two distinct ingredients from a full bag must free one slot and preserve the other four GEs.
    b.server_sell_item(3)
    b.server_purchase_item(boots18)
    b.server_purchase_item(armor18)
    yield from waitfor(lambda:inventory18(b)==[sword18]*4+[boots18,armor18])
    assert inventory18(b)==[sword18]*4+[boots18,armor18] and bag(b)==bag(x)
    old=gold(x)
    check('two guard ingredients in a full bag quote 150',inv(b).can_purchase(guard18) and inv(x).effective_cost(guard18)==inv(b).effective_cost(guard18)==150 and '150' in label18(b,6))
    click18(b,6)
    yield from waitfor(lambda:inventory18(b)==[sword18]*4+[guard18] and gold(b)==gold(x))
    check('two materials free one slot and restore first index',inventory18(x)==[sword18]*4+[guard18] and bag(b)==bag(x) and old-gold(x)==150,(bag(x),old-gold(x)))
    values('four remaining swords and no cloth GE',[attr(x,'AttackDamage')-ad,attr(x,'MoveSpeed')-move,attr(x,'Armor')-armor,attr(x,'MaxHealth')-maxhp],[80,70,45,300])
    assert tools17.setup_shop_probe(z,500)
    yield from waitfor(lambda:gold(r)==gold(z))
    base=[attr(z,k) for k in ('AbilityPower','MoveSpeed','MaxMana')]
    for _ in range(3):
        press_button(r,'QuickBuyButton')
        yield .25
    check('caster fast buy book boots craft',inventory18(z)==[arcane18] and bag(z)==bag(r),bag(z))
    values('arcane stats',[attr(z,k)-v for k,v in zip(('AbilityPower','MoveSpeed','MaxMana'),base)],[60,70,150])
    ds17(server)

def press_d18(pc):
    key11(pc,'D',True)
    yield .082
    key11(pc,'D',False)
def restore_d18(actor):
    tags=u.GameplayTagContainer()
    tags.import_text('(GameplayTags=((TagName="'+cd18+'")))')
    asc(actor).remove_active_effects_with_granted_tags(tags)
def recovery18(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,365,1490)
    yield from resize12(r)
    zoom(r,1610)
    qa(z,'MaxHealth',1800)
    qa(z,'Health',1800)
    maximum=attr(x,'MaxHealth')
    mana=attr(x,'MaxMana')
    qa(x,'Health',maximum*.5)
    qa(x,'Mana',mana*.4)
    yield .5
    local,observer=b.get_controlled_pawn(),heroes(r)[0]
    def bars():
        for title,root,hpname in [('HUD',ui(b),'HealthBar'),('own',overhead(local),'HealthProgressBar'),('observer',overhead(observer),'HealthProgressBar')]:
            yield title,widget(root,u.ProgressBar,'PendingHealBar'),widget(root,u.ProgressBar,hpname)
    def clean():
        return all(pending18(a)==0 for a in (local,observer)) and all(bar.get_visibility()==u.SlateVisibility.COLLAPSED and prop(bar,'percent')==0 for _,bar,_ in bars())
    def verify_preview(stage):
        target=min(1,(hp(x)+pending18(x))/maximum)
        for title,bar,real in bars():
            predicted,current=[prop(w,'percent') for w in [bar,real]]
            check(title+' target line '+stage,bar.get_visibility()==u.SlateVisibility.HIT_TEST_INVISIBLE and visible11(real) and predicted>current and near(predicted,target,.001) and near(current,hp(x)/maximum,.001),(predicted,current,target))
    check('six GAS specs for both heroes, preview initially hidden',len(asc(local).get_all_abilities())==len(asc(r.get_controlled_pawn()).get_all_abilities())==6 and clean())
    yield from press_d18(b)
    yield from waitfor(lambda:pending18(local)>0 and pending18(observer)>0,.58)
    yield .10
    check('D grants state and cooldown on authority',tagged(x,state18) and tagged(x,cd18) and near(pending18(x),.28*maximum),pending18(x))
    check('D countdown on owning HUD',str(text12(b,'CDD').get_text()) in ('44','45') and visible11(image12(b,'SweepD')),str(text12(b,'CDD').get_text()))
    verify_preview('start')
    capture(b,2)
    capture(r,8)
    yield from waitfor(lambda:hp(x)>.51*maximum,1.3)
    yield .15
    values('first pulse 7% life 5% mana, 21% remains',[hp(x),attr(x,'Mana'),pending18(x)],[.57*maximum,.45*mana,.21*maximum])
    verify_preview('pulse 1')
    events(x,True)
    yield from single_basic(r,x,.28)
    yield from waitfor(lambda:bool(events(x)),1.25)
    check('first hero damage has synchronously cancelled D',len(events(x))==1 and events(x)[0]>0 and not tagged(x,state18) and pending18(x)==0 and tagged(x,cd18),events(x))
    last=hp(x),attr(x,'Mana')
    yield from waitfor(clean,.32)
    check('both views collapsed after interruption',clean(),[pending18(a) for a in (local,observer)])
    yield .48
    capture(b,3)
    yield from press_d18(b)
    yield 1.6
    check('no delayed pulse, cooldown refuses retrigger',last==(hp(x),attr(x,'Mana')) and not tagged(x,state18) and clean(),(last,hp(x),attr(x,'Mana')))
    pace18(server,clients)
    goto(z,5100,0)
    goto(x,-1400,475)
    yield .42
    restore_d18(x)
    qa(x,'Health',maximum*.36)
    qa(x,'Mana',mana*.25)
    yield .27
    assert aim(b,around(x,580,0))
    yield .09
    press(b,'Move')
    yield .16
    start=pos(x)
    yield from press_d18(b)
    yield .34
    check('D while moving keeps destination',tagged(x,state18) and (pos(x)-start).length()>80,(str(start),str(pos(x))))
    yield from waitfor(lambda:bool(wave17(server,'Red')),2)
    creep=wave17(server,'Red')[0]
    old=hp(x)
    dmg(creep,x,25)
    hit=old-hp(x)
    check('lane damage does not cancel healing',hit>0 and tagged(x,state18) and pending18(x)>0,hit)
    yield from waitfor(lambda:not tagged(x,state18),4.5)
    yield .18
    values('exactly four pulses then no preview',[hp(x),attr(x,'Mana'),pending18(x),pending18(local)],[.64*maximum-hit,.45*mana,0,0])
    for cls18 in [T,N]:
        restore_d18(x)
        yield .3
        yield from press_d18(b)
        yield from waitfor(lambda:tagged(x,state18),.4)
        old=hp(x)
        active=tagged(x,state18)
        dmg(structs(server,cls18,'Red'),x,18)
        check(cls18.get_name()+' hit clears D immediately',active and old>hp(x) and not tagged(x,state18) and pending18(x)==0)
    goto(z,-1250,505)
    yield .45
    yield from cast(r,'W',around(z,-120,65),.85)
    yield from waitfor(lambda:bool(mechs(server)),1.4)
    mech=mechs(server)[0]
    restore_d18(x)
    goto(x,-2125,580)
    yield .32
    yield from press_d18(b)
    yield from waitfor(lambda:tagged(x,state18),.4)
    active=tagged(x,state18)
    old=hp(x)
    dmg(mech,x,24)
    check('hostile summon hit clears D via reward owner',active and old>hp(x) and not tagged(x,state18) and pending18(x)==0)
    # Leave the deployed enemy mechs behind before the isolated, full-health mana probe.
    goto(x,-3860,340)
    goto(z,2590,435)  # Outside the enemy tower's range before the match-end isolation.
    yield .62
    # Use the real camp spawn and its own ASC, not a minion relabelled as neutral.
    neutrals=lambda:units(server,cls('NeutralCreepCharacter'))
    yield from waitfor(lambda:len(neutrals())==2,16.)
    assert len(neutrals())==2
    qa(x,'Health',maximum)
    qa(x,'Mana',mana*.25)
    restore_d18(x)
    yield .32
    yield from press_d18(b)
    yield 1.2
    check('full HP preview hidden, mana still restores',tagged(x,state18) and pending18(x)==0 and near(attr(x,'Mana'),mana*.30),(hp(x),attr(x,'Mana')))
    old=hp(x)
    dmg(neutrals()[0],x,40)
    yield .15
    check('neutral damage preserves D and restores preview after full HP',hp(x)<old and tagged(x,state18) and near(pending18(x),.21*maximum) and near(pending18(local),.21*maximum),(hp(x),pending18(x),pending18(local)))
    hostile=wave17(server,'Red')
    if not hostile:
        command(b,'SpawnWave')
        yield from waitfor(lambda:bool(wave17(server,'Red')),1.)
        hostile=wave17(server,'Red')
    dmg(hostile[0],x,99999)
    check('lethal minion hit stops on death',x.is_dead() and not tagged(x,state18) and pending18(x)==0)
    qa(z,'Health',attr(z,'MaxHealth')*.45)
    yield from press_d18(r)
    yield .3
    active=tagged(z,state18)
    check('active preview on red before match ends',active and pending18(z)>0,(pending18(z),hp(z)))
    dmg(z,structs(server,T,'Blue'),99999)
    dmg(z,structs(server,N,'Blue'),99999)
    check('match end clears active recovery',active and not tagged(z,state18) and pending18(z)==0 and 'ENDED' in result(server),(active,tagged(z,state18),pending18(z),result(server)))
    ds17(server)

def board18(unit):
    return unit.get_controller().get_component_by_class(u.BlackboardComponent)
def solo18(server,clients,pcs):
    b=pcs['Blue']
    yield from resize12(b)
    yield .58
    press_button(b,'Hero0')
    yield .45
    b.server_start_solo_bot_match('Milady')
    yield from waitfor(lambda:len(units(server,H))==2,4)
    b.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    yield .72
    x,z=heroes(server)
    check('one owner and real server hero BT',len(clients)==1 and 'Milady' in z.get_class().get_name() and tools17.running_tree(z,'BT_MobaHeroBot'),str(z))
    board=board18(z)
    check('bot uses PlayerState ASC and first buys book',asc(z)==asc(prop(z,'player_state')) and inventory18(z)==[book18],bag(z))
    assert tools17.setup_shop_probe(z,300-gold(z))
    yield from waitfor(lambda:inventory18(z)==[book18,boots18])
    check('automatic second part',inventory18(z)==[book18,boots18] and gold(z)==0,bag(z))
    assert tools17.setup_shop_probe(z,150)
    yield from waitfor(lambda:inventory18(z)==[arcane18])
    check('bot crafts with exact change',inventory18(z)==[arcane18] and gold(z)==0,(bag(z),gold(z)))
    goto(x,-680,435)
    goto(z,235,435)
    zoom(b,2340)
    maximum=attr(z,'MaxHealth')
    qa(z,'Health',.58*maximum)
    yield from waitfor(lambda:tagged(z,state18),.9)
    yield .28
    check('safe low HP triggers D and sustain branch',tagged(z,state18) and pending18(z)>0 and board.get_value_as_bool('bNeedsSustain'),(hp(z),pending18(z),board.get_value_as_int('ActionMode')))
    capture(b,4)
    yield from waitfor(lambda:hp(z)>.6*maximum,1.32)
    check('hero bot really heals',hp(z)>.6*maximum,hp(z))
    pack=max(units(server,cls('HealPackActor')),key=lambda a:pos(a).x)
    pt=pos(pack)
    goto(z,pt.x-460,pt.y)
    qa(z,'Health',.25*maximum)
    yield from waitfor(lambda:board.get_value_as_object('HealPackActor')==pack,.78)
    check('chooses own pack when hurt',board.get_value_as_object('HealPackActor')==pack and prop(pack,'is_available'),str(pos(pack)))
    yield from waitfor(lambda:not prop(pack,'is_available'),2.6)
    check('travels to and consumes pack',not prop(pack,'is_available') and hp(z)>=.25*maximum+195,(str(pos(z)),hp(z)))
    yield from waitfor(lambda:not tagged(z,state18),3.)
    goto(x,4850,520)
    qa(x,'MaxHealth',4500)
    qa(x,'Health',4500)
    core=structs(server,N,'Blue')
    tower=structs(server,T,'Blue')
    for obj in [core,tower]:
        qa(z,'MaxHealth',10000)
        qa(z,'Health',10000)
        goto(z,pos(obj).x+580,pos(obj).y+150)
        start=dist(z,obj)
        yield from waitfor(lambda:board.get_value_as_bool('bEmergencyRetreat'),.65)
        emergency=board.get_value_as_bool('bEmergencyRetreat')
        goal=board.get_value_as_vector('MoveDestination')
        yield from waitfor(lambda:dist(z,obj)>920,1.85)
        check('uncovered retreat '+obj.get_name(),emergency and start<820 and dist(z,obj)>920 and goal.x>pos(obj).x+800,(start,dist(z,obj),str(goal)))
    qa(z,'MaxHealth',2100)
    qa(z,'Health',2100)
    goto(z,480,510)
    yield from waitfor(lambda:bool(wave17(server,'Blue')),5)
    creep=wave17(server,'Blue')[0]
    goto(creep,pos(z).x-305,pos(z).y)
    qa(creep,'Armor',0)
    qa(creep,'Health',15)
    old=gold(z)
    yield from waitfor(lambda:not valid17(creep),3.6)
    check('solo bot last hit rewarded',not valid17(creep) and gold(z)>=old+45,(old,gold(z)))
    goto(z,270,535)
    goto(x,25,535)
    zoom(b,2100)
    events(x,True)
    start=pos(z)
    yield from waitfor(lambda:bool(events(x)) and any(probe(z,k).y>0 for k in 'QWE'),3.)
    check('bot uses skills and damages visible player',bool(events(x)) and any(probe(z,k).y>0 for k in 'QWE'),(events(x),[probe(z,k).y for k in 'QWE']))
    yield from waitfor(lambda:len(drones(server))==2,1.5)
    check('bot commands second split',len(drones(server))==2,len(drones(server)))
    capture(b,9)
    yield from waitfor(lambda:pos(z).x-start.x>60,4.)
    check('ranged hero steps back while fighting',pos(z).x-start.x>60,(str(start),str(pos(z))))
    goto(x,-4850,375)
    goto(z,3760,290)
    qa(z,'Health',attr(z,'MaxHealth')*.26)
    channel='State.Ability.Recalling'
    yield from waitfor(lambda:tagged(z,channel),2.8)
    check('bot recalls safely when D and own pack are unavailable',tagged(z,channel) and tagged(z,cd18) and not prop(pack,'is_available') and pos(z).x<4750,(str(pos(z)),hp(z)))
    started=now(server)
    home=pos(max(units(server,u.PlayerStart),key=lambda a:pos(a).x))
    yield from waitfor(lambda:not tagged(z,channel),4.6)
    duration=now(server)-started
    error=math.hypot(pos(z).x-home.x,pos(z).y-home.y)
    check('bot completes real four second recall to fountain',not tagged(z,channel) and home.x>5000 and error<50 and 3.87<duration<4.15,(str(pos(z)),duration,error))
    ds17(server)

if solo9:select_run=solo18

def buildings18(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,390,2410)
    pace18(server,clients)
    goto(z,5230,260)
    yield from resize12(r)
    qa(x,'MaxHealth',3400)
    qa(x,'Health',3400)
    tower,core=[structs(server,t,'Red') for t in [T,N]]
    bar=structs(b,T,'Red').get_component_by_class(u.WidgetComponent)
    # Find a camera location where the actual projected component would intersect the score frame.
    point=pos(tower)
    goto(x,point.x-665,point.y+260)
    yield .46
    for _ in range(6):
        screen=proj(b,bar.get_world_location())
        u.log('P18 tower raw projection '+str(screen))
        if abs(screen.x-960)<338 and 18<screen.y<65:break
        eye=pos(x)
        # Top-down diagonal: calibrate two independent world directions from the live camera.
        src=bar.get_world_location()
        dx=proj(b,src+u.Vector(10,0,0))-screen
        dy=proj(b,src+u.Vector(0,10,0))-screen
        ex,ey=screen.x-1110,screen.y-43
        det=dx.x*dy.y-dx.y*dy.x
        goto(x,eye.x+10*(ex*dy.y-ey*dy.x)/det,eye.y+10*(ey*dx.x-ex*dx.y)/det)
        yield .4
    measures=u.MobaAnimTools.measure_widget
    strip=measures(widget(bar.get_user_widget_object(),u.ProgressBar,'HealthProgressBar'))
    top=measures(widget(ui(b),u.Image,'MatchPanel'))
    gap=strip.y-strip.w*.5-top.y-top.w*.5
    check('projected tower would collide, rendered strip clears score',screen.y<76 and screen.y>-32 and abs(screen.x-960)<370 and gap>=6 and strip.z>70,(str(screen),str(strip),str(top),gap))
    capture(b,5)
    dmg(x,tower,99999)
    # Isolate the structure case: enemy waves have higher attack priority than the crystal.
    yield from waitfor(lambda:len(wave17(server,'Red'))==3,7.)
    assert len(wave17(server,'Red'))==3
    for enemy in wave17(server,'Red'):
        dmg(structs(server,T,'Blue'),enemy,99999)
    yield .33
    check('no live defender masking the building fallback',not wave17(server,'Red') and hp(tower)<=0)
    goto(x,pos(core).x-375,pos(core).y+225)
    zoom(b,2290)
    # Use an actual drag on the opposing client's minimap. The crystal shell
    # can hide the attackers from the blue camera although it shows their damage.
    zoom(r,1850)
    peek=pos(core)+u.Vector(120,0,-pos(core).z)
    uv=chart(r).world_to_minimap_uv(peek,z.get_team_tag())
    assert u.MobaAnimTools.map_pointer(chart(r),uv,'Down')
    yield .56
    start=hp(core)
    yield from cast(b,'W',around(core,375,185),.28)
    yield from waitfor(lambda:bool(mechs(server)),1.4)
    deployed=[m for m in mechs(server) if pos(m).x>pos(core).x+80]
    check('real W drop behind crystal',len(deployed)>0,(str(pos(core)),[str(pos(m)) for m in mechs(server)]))
    def turns(m):return valid17(m) and board18(m) and board18(m).get_value_as_object('LaneGoalActor')==core
    yield from waitfor(lambda:any(turns(m) for m in deployed),1.7)
    check('blackboard chooses closest building behind',any(turns(m) for m in deployed))
    yield from waitfor(lambda:any(valid17(m) and m.get_controller().get_attack_count()>0 for m in deployed) and hp(core)<start,2.3)
    check('mechs turn around and land a basic on the crystal',hp(core)<start and any(valid17(m) and
          m.get_controller().get_attack_count()>0 and board18(m).get_value_as_object('CombatTarget')==core for m in deployed),
          (start,hp(core),[(str(pos(m)),str(board18(m).get_value_as_object('CombatTarget')),m.get_controller().get_attack_count()) for m in deployed if valid17(m)]))
    yield .18
    capture(b,10)
    check('defender sees mechs through minimap drag',norm11(pos(r.get_view_target())-peek)<25 and bool(mechs(r)),str(pos(r.get_view_target())))
    capture(r,13)
    assert u.MobaAnimTools.map_pointer(chart(r),uv,'Release')
    ds17(server)

def roster18(server,clients,pcs):
    b=pcs['Blue']
    enemy=roster[case][1]
    yield from resize12(b)
    yield .62
    press_button(b,'Hero2')
    yield .45
    b.server_start_solo_bot_match(enemy)
    yield from waitfor(lambda:len(units(server,H))==2,4)
    b.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    yield .65
    x,z=heroes(server)
    check('BT owns '+enemy,len(clients)==1 and enemy in z.get_class().get_name() and tools17.running_tree(z,'BT_MobaHeroBot'))
    physical=enemy=='LiuEr'
    assert tools17.setup_shop_probe(z,450-gold(z))
    yield from waitfor(lambda:len(bag(z))==1 and gold(z)==0)
    check('craft '+enemy,inventory18(z)==[war18 if physical else arcane18],bag(z))
    qa(x,'MaxHealth',4500)
    qa(x,'Health',4500)
    qa(z,'Crit',-1.)
    # At W release the far end of the pole extends above the melee follow camera.
    zoom(b,2390 if physical else 1770)
    events(x,True)
    if physical:
        goto(x,-265,465)
        goto(z,265,465)
        qa(z,'Energy',30)
        yield from waitfor(lambda:tagged(z,'State.Ability.LiuErWCharging'),1.4)
        check('bot starts charged W',tagged(z,'State.Ability.LiuErWCharging'),str(pos(z)))
        yield from waitfor(lambda:pos(z).z>180,1.4)
        check('bot release becomes a real leap',pos(z).z>180 and not tagged(z,'State.Ability.LiuErWCharging'),str(pos(z)))
        yield .08
        capture(b,11)
        yield from waitfor(lambda:dist(z,x)<220 and bool(events(x)),.82)
        expected=(170+1.5*attr(z,'AttackDamage'))/(1+.01*attr(x,'Armor'))
        check('bot W hits and lands by the enemy',dist(z,x)<220 and bool(events(x)) and near(events(x)[0],expected),(events(x),expected))
        yield from waitfor(lambda:all(probe(z,k).y>0 for k in 'QE'),3.5)
        check('Q and E committed after vault',all(probe(z,k).y>0 for k in 'QE'),[probe(z,k).y for k in 'QWE'])
        yield from waitfor(lambda:len(events(x))>=3,1.35)
        check('W and follow-up strikes deal damage',len(events(x))>=3,events(x))
    else:
        goto(x,-90,460)
        goto(z,190,460)
        yield from waitfor(lambda:form(z,True),2.7)
        anchor=prop(z,'anchor')
        check('ranged Q then W to melee creates anchor',form(z,True) and anchor and probe(z,'Q').y>0 and bool(events(x)),events(x))
        assert anchor
        where=pos(anchor)
        # Deliberately leave the original anchor uncontested and keep the player near the melee body.
        goto(x,pos(z).x-225,pos(z).y)
        qa(z,'Health',.28*attr(z,'MaxHealth'))
        yield from waitfor(lambda:probe(z,'E').y>0,1.)
        check('low health E chooses safe anchor over pack',probe(z,'E').y>0 and tagged(z,'State.Ability.HainuoDomain'),(str(pos(z)),str(where)))
        yield .32
        # Use actual paint geometry, including mark/number render translations at the shot.
        anchor_mark=widget(overhead(b.get_controlled_pawn()),u.CanvasPanel,'MarkBadgeContainer')
        badge=u.MobaAnimTools.measure_widget(anchor_mark)
        labels=[]
        for number in units(b,cls('DamageNumber')):
            root=number.get_component_by_class(u.WidgetComponent).get_user_widget_object()
            if not root:continue
            text=widget(root,u.TextBlock,'DamageText')
            if not str(text.get_text()).startswith('+'):continue
            spot=u.MobaAnimTools.measure_widget(text)
            if spot.z>0:labels.append((round(spot.x-badge.x),round(spot.y-badge.y)))
        check('healing text clears the fate mark',visible11(anchor_mark) and badge.z>0 and bool(labels) and
              all(abs(dx)>54 or abs(dy)>36 for dx,dy in labels),(str(badge),labels))
        capture(b,12)
        yield from waitfor(lambda:form(z,False) and not prop(z,'anchor'),2.45)
        check('rewinds to saved position, restores ranged form',form(z,False) and not prop(z,'anchor') and (pos(z)-where).length()<65,(str(pos(z)),str(where)))
    ds17(server)

if case in ('liuer18','hainuo18'):select_run=roster18
