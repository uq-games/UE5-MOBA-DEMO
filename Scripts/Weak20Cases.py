"""Combat fixtures are set up on the dedicated server. Casts and transactions enter on real clients."""
def formation20(server,pc):
    command(pc,'SpawnWave')
    yield from until20('spawn actual lane units',lambda:min(len(wave17(server,t)) for t in ('Blue','Red'))>=3,4.)
    line=wave17(server,'Red')[:3]+wave17(server,'Blue')[:3]
    for a in line:
        a.get_component_by_class(u.CharacterMovementComponent).disable_movement()
        qa(a,'MaxHealth',4000)
        qa(a,'Health',4000)
    return line

def soldiers20(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,420,290)
    line=yield from formation20(server,b)
    for a,offset in zip(line,[75,175,260,340,120,300]):
        goto(a,-210+offset,290 if a in line[:3] else 354,78)
    qa(x,'Energy',60)
    qa(x,'MaxHealth',5000)
    qa(x,'Health',5000)
    yield .78
    check('six bodies between heroes',len(line)==6 and all(-210<pos(a).x<210 and
          tools17.live_body(a,True,False) for a in line) and tools17.body_sweep(x,around(x,570,0),False))
    # BodySweep physically moved the authority to its endpoint.
    goto(x,-210,290)
    yield .58
    check('all views aligned before vault',all(norm11(pos(heroes(w)[0])-pos(x))<6 for w in [b,r]))
    yield from hold(b,'SkillW',u.Vector(50,290,5),.52)
    ring=next(c for a in units(b,indicator) if a.get_owner()==b for c in a.get_components_by_class(u.StaticMeshComponent)
              if c.get_name()=='LandingRing')
    assert ring.is_visible()
    start=pos(x)
    goal=ring.get_world_location()
    check('owner landing preview beyond two soldiers',160<norm11(goal-start)<360,str(goal))
    path=[]
    fired=False
    begin=stamp20()
    while stamp20()-begin<2 and not any(near(v,260) for v in events(z)):
        yield 0
        path.append([round(pos(x).x,2),round(pos(x).z,2)])
        if not fired and pos(b.get_controlled_pawn()).z>180:
            fired=True
            capture(b,'P20_02_Vault')
    error=norm11(pos(x)-goal)
    log20('vault',dict(errorCm=round(error,2),hits=events(z),trajectoryXZ=path))
    check('vault over soldiers hits hero once at predicted ground',fired and max(p[1] for p in path)>195 and
          error<6 and sum(near(v,260) for v in events(z))==1,(error,events(z)))
    yield from until20('vault position converges',lambda:all(len(units(pc,H))==2 and
        norm11(pos(heroes(pc)[0])-pos(x))<8 for pc in [b,r]))
    # Test the targeted enhanced leap independently of ground-targeted W.
    goto(x,-210,290)
    yield .68
    check('enhancement available on authority and owner',all(tagged(a,'State.Buff.LiuErEnhancedAttack')
        for a in [x,b.get_controlled_pawn()]))
    events(z,True)
    yield from single_basic(b,z,.02)
    yield from until20('enhanced leap through lane reaches hero once',lambda:any(near(v,135) for v in events(z)))
    yield .52
    check('no second hero strike and no blocked dash',sum(near(v,135) for v in events(z))==1 and
          0<pos(x).x<210 and norm11(pos(x)-pos(b.get_controlled_pawn()))<8,(str(pos(x)),events(z)))

def heal20(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,365,425)
    yield from resize12(r)
    zoom(r,1610)
    maximum=attr(x,'MaxHealth')
    mana=attr(x,'MaxMana')
    qa(x,'Health',.5*maximum)
    qa(x,'Mana',.4*mana)
    yield .72
    local,observer=b.get_controlled_pawn(),heroes(r)[0]
    bars=[(label,widget(root,u.ProgressBar,'PendingHealBar'),widget(root,u.ProgressBar,hpbar))
          for label,root,hpbar in [('HUD',ui(b),'HealthBar'),('own',overhead(local),'HealthProgressBar'),
                                  ('observer',overhead(observer),'HealthProgressBar')]]
    def clean():
        return all(pending18(a)==0 for a in (local,observer)) and all(
            bar.get_visibility()==u.SlateVisibility.COLLAPSED and prop(bar,'percent')==0 for _,bar,_ in bars)
    def visible():
        return all(pending18(a)>0 for a in (local,observer)) and all(
            bar.get_visibility()==u.SlateVisibility.HIT_TEST_INVISIBLE and visible11(real) and
            near(prop(bar,'percent'),.78,.001) and prop(bar,'percent')>prop(real,'percent') for _,bar,real in bars)
    check('no preview before D',clean())
    state['clock20']=dict(label=text12(b,'CDD'),samples=[],maxRaw=0.,duration=0.)
    begin=stamp20()
    yield from press_d18(b)
    yield from until20('three live preview bars show the 78% target',visible)
    preview=stamp20()-begin
    check('state, cooldown and exact pending amount',tagged(x,state18) and tagged(x,cd18) and
          near(pending18(x),.28*maximum),pending18(x))
    capture(b,'P20_03_HealOwner')
    capture(r,'P20_04_HealObserver')
    yield from until20('first pulse on server and both clients',lambda:all(near(hp(a),.57*maximum)
        for a in (x,local,observer)) and near(attr(x,'Mana'),.45*mana) and visible())
    events(x,True)
    yield from single_basic(r,x,.02)
    yield from until20('hostile owner attack lands',lambda:len(events(x))>0)
    check('D interrupted in damage callback',len(events(x))==1 and events(x)[0]>0 and
          not tagged(x,state18) and pending18(x)==0 and tagged(x,cd18),events(x))
    last=[hp(x),attr(x,'Mana')]
    cleared=yield from until20('both clients remove preview and receive hit',lambda:clean() and
          all(near(hp(a),last[0]) for a in (local,observer)),1.6)
    log20('recovery',dict(previewMs=round(preview*1000,1),bothClearedMs=cleared,damage=events(x)))
    yield .5
    capture(b,'P20_05_Interrupted')
    yield from press_d18(b)
    yield 2.5
    clock=state.pop('clock20')
    clock.pop('label')
    log20('cooldown',clock)
    check('D first visible frame and subsequent labels never exceed 45',clock['duration']==45 and
          len(clock['samples'])>=3 and clock['samples'][0] in (44,45) and max(clock['samples'])<=45,clock)
    check('no late pulse or duplicate D on cooldown',last==[hp(x),attr(x,'Mana')] and clean() and
          not tagged(x,state18) and tagged(x,cd18))

def shop20(server,clients,pcs):
    x,z=heroes(server)
    b,r=pcs['Blue'],pcs['Red']
    assert tools17.setup_shop_probe(x,5400) and tools17.setup_shop_probe(z,600)
    yield from until20('authoritative fixture wallets',lambda:gold(x)==gold(b) and gold(r)==gold(z))
    catalog=prop(prop(G.get_game_state(server),'economy'),'catalog')
    check('four base and three advanced recipes',[str(prop(i,'item_id')) for i in catalog]==items18)
    press_button(b,'ShopButton')
    yield .36
    initial=gold(b)
    operations=[]
    def buy(i,slots,price):
        start=gold(x)
        click18(b,i)
        ms=yield from until20('buy '+items18[i]+' once for '+str(price),
            lambda:inventory18(b)==inventory18(x)==slots and gold(x)==gold(b)==start-price)
        operations.append(dict(item=items18[i],cost=price,slots=len(slots),ms=ms,goldAfter=gold(b)))
    for i in [0,3,1,3,2,3]:
        yield from buy(i,inventory18(x)+[items18[i]],280 if i==2 else 300)
    base=[sword18,boots18,book18,boots18,armor18,boots18]
    check('full bag quotes 150 for each pair on server, owner and shop',inventory18(x)==base and all(
        inv(a).effective_cost(items18[i])==150 and '150' in label18(b,i) for i in [4,5,6] for a in [x,b]))
    capture(b,'P20_08_Recipes')
    b.server_purchase_item('Item_Invalid')
    b.server_purchase_item(armor18)
    yield from buy(4,[war18,*base[2:]],150)
    yield from buy(5,[war18,arcane18,*base[4:]],150)
    yield from buy(6,[war18,arcane18,guard18],150)
    check('rejected invalid/full RPC and exactly three discounts',gold(x)==initial-2230 and
          inventory18(x)==[war18,arcane18,guard18])
    yield .25
    capture(b,'P20_09_ThreeBoots')
    # Successful follow-up operations require CanTrade() and an unlocked bTrading.
    b.server_sell_item(2)
    b.server_purchase_item(boots18)
    yield from until20('transaction guard released after crafting and sell',lambda:gold(x)==gold(b)==initial-2230+511-300
        and inventory18(x)==inventory18(b)==[war18,arcane18,boots18])
    red=gold(z)
    for expected in ([book18],[book18,boots18],[arcane18]):
        press_button(r,'QuickBuyButton')
        yield from until20('red owner fast buy '+str(expected),lambda:inventory18(r)==inventory18(z)==expected)
    yield .85
    check('independent gold without retransmission charge',gold(r)==gold(z)==red-750 and
          gold(x)==gold(b)==initial-2019,(gold(r),gold(b)))
    log20('shop',dict(blue=operations,redPaid=red-gold(z)))

def tide20(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,515,450)
    local=b.get_controlled_pawn()
    for actor in (local,x):
        u.MobaMetricTools.action_starts(actor,True)
    line=yield from formation20(server,b)
    isolate_duel(server)
    for a,dx in zip(line[:2],[180,325]):
        goto(a,pos(x).x+dx,450,78)
        events(a,True)
    yield .79
    mark='State.Mark.Hainuo'
    actors=[*line[:2],z]
    yield from cast(b,'Q',around(z,202,0),0)
    yield from until20('Q pierces two soldiers then marks enemy hero',lambda:all(tagged(t,mark) and
          len(events(t))==1 for t in actors) and tagged(r.get_controlled_pawn(),mark))
    values('one ranged spear',events(z),[143.75])
    log20('pierceDamage',[events(t) for t in actors])
    isolate_duel(server)
    goto(x,-135,450)
    goto(z,135,450)
    yield .63
    origin=pos(x)
    yield from cast(b,'W',z,0)
    yield from until20('W switches all views and installs anchor for owner only',lambda:
        all(form(a,True) for a in (x,local,heroes(r)[0])) and prop(x,'anchor') and prop(local,'anchor')
        and not prop(heroes(r)[0],'anchor'))
    check('anchor at the last ranged origin',all(norm11(pos(prop(a,'anchor'))-origin)<15 for a in (x,local))
          and norm11(pos(x)-origin)>150,(str(origin),str(pos(x))))
    yield from clear(x,'Q')
    yield from until20('Q available on owner after cooldown reset',lambda:probe(local,'Q').y<=.001)
    events(z,True)
    yield from cast(b,'Q',z,0)
    yield from until20('melee Q damages once and slows',lambda:len(events(z))==1 and
        all(tagged(t,'State.Debuff.HainuoSlow') for t in [z,r.get_controlled_pawn()]))
    yield .35
    events(z,True)
    yield from cast(b,'E',z,0)
    yield from until20('domain state reaches both endpoints',lambda:all(tagged(t,'State.Ability.HainuoDomain')
        for t in (x,local,heroes(r)[0])))
    yield .29
    capture(b,'P20_06_Domain')
    yield from until20('E rewind lands once and clears anchor',lambda:len(events(z))==1 and all(
        form(t,False) and not prop(t,'anchor') and norm11(pos(t)-origin)<45 for t in (x,local,heroes(r)[0])),3.5)
    log20('rewind',dict(damage=events(z),positionErrorsCm=[round(norm11(pos(t)-origin),2) for t in (x,local,heroes(r)[0])]))
    # Check the five-second tower snapshot independently from picking the ranged anchor.
    tower=structs(server,T,'Blue')
    spot=pos(tower)
    goto(z,4450,0)
    goto(x,spot.x+245,spot.y)
    yield from clear(x,'W')
    yield from clear(x,'E')
    yield .47
    yield from cast(b,'W',around(x,-450,0),0)
    yield from until20('second anchor reaches owner',lambda:prop(x,'anchor') and prop(local,'anchor'))
    yield .69
    goto(x,spot.x+245,spot.y)
    full=hp(tower)
    yield 5.28
    dmg(z,tower,700)
    yield from until20('all see tower damaged',lambda:all(0<hp(structs(v,T,'Blue'))<full for v in (server,b,r)))
    yield from cast(b,'E',tower,0)
    yield from until20('tower and form rewound in all worlds',lambda:all(hp(structs(v,T,'Blue'))==full
        for v in (server,b,r)) and not prop(x,'anchor') and not prop(local,'anchor'),3.6)
    # End only after the follow-up stage has reached the owner. Native starts include instances
    # that were superseded within a single game tick and never appear in a polled montage.
    yield .54
    expected=dict(Spear=1,Traverse=2,Blade=1,Domain=2,Rewind=2)
    starts={}
    for side20,actor in [('owner',local),('authority',x)]:
        starts[side20]={k.removeprefix('AM12_Hainuo_'):v for k,v in u.MobaMetricTools.action_starts(actor,False).items()
                        if k.startswith('AM12_Hainuo_')}
        check('Hainuo stages start once per cast on '+side20,starts[side20]==expected,starts[side20])
    log20('actionStarts',starts)

def swarm20(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,570,505)
    local=b.get_controlled_pawn()
    yield .78
    yield from cast(b,'Q',around(x,850,0),.43)
    yield from cast(b,'Q',around(x,850,0),0)
    yield from until20('two split aircraft on server',lambda:len(drones(server))==2)
    yield from until20('two replicated aircraft on both clients',lambda:all(len(drones(p))==2 for p in (b,r)))
    yield from until20('split aircraft retire on both clients',lambda:all(not drones(p) for p in (server,b,r)),2.65)
    hits=events(z)
    check('two wing hits and a single mana cost',len(hits)>=2 and all(near(v,82.4) for v in hits)
          and near(attr(x,'Mana'),420),(hits,attr(x,'Mana')))
    log20('wingDamage',hits)
    isolate_duel(server)
    events(z,True)
    yield from cast(b,'W',around(x,30,50),0)
    yield from until20('two mechs and only one W charge spent',lambda:all(len(mechs(w))==2
        for w in (server,b,r)) and charges(x)==charges(local)==2)
    yield from cast(b,'E',z,0)
    yield from until20('E marks victim and both bots focus',lambda:ult(z) and ult(r.get_controlled_pawn()) and
          len(mechs(server))==2 and all(tagged(a,'State.Buff.MechFrenzy') and a.get_controller().focus_enemy()==z
          for a in mechs(server)))
    yield from until20('owner receives frenzy on deployed bots',lambda:len(volumes(b,'Frenzy'))==2)
    yield .13
    capture(b,'P20_07_Frenzy')
    # Keep the actual mech attacks in the mark's accumulation. Stop the bots only after detonation.
    yield from until20('server E detonates after six ticks',lambda:not ult(z) and len(events(z))>=7,4.65)
    damage=events(z)
    ticks=[i for i,v in enumerate(damage) if near(v,81.6)]
    assert len(ticks)==6 and len(damage)>7,(ticks,damage)
    idx=ticks[-1]+1
    values('six ticks plus mechs and exact 25 percent burst',[damage[idx]],[sum(damage[:idx])*.25],.09)
    log20('fieldDamage',damage)
    for robot in mechs(server):dmg(z,robot,99999)
    yield from until20('final damage and clean state reach clients',lambda:not ult(r.get_controlled_pawn()) and
          not any(mechs(w) for w in (server,b,r)) and near(hp(z),hp(r.get_controlled_pawn())),2.)
    yield .48
    check('no leaked drones or mark state',not any(mechs(w) or drones(w) for w in (server,b,r)) and
          not tagged(z,'State.Debuff.MiladyUltSlow') and not tagged(local,'State.Ability.MiladyQActive'))

def expire20(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,430,425)
    yield .7
    # More than .22 s before the predicted .38 s contact. This key must NOT be held for the RTT.
    yield from hold(b,'SkillW',around(x,285,0),.52)
    release=stamp20()
    yield .026
    key11(b,'F',True)
    yield from until20('early F initially occupies the slot',lambda:combat20(b)['buffered'],.22)
    queued=stamp20()
    key11(b,'F',False)
    yield from until20('too-early F expires before W hits',lambda:not combat20(b)['buffered'],.35)
    elapsed=round(stamp20()-queued,4)
    log20('expiry',dict(queuedAt=round(queued-release,4),visibleSeconds=elapsed))
    check('expiry remains bounded independently of RTT',.14<=elapsed<=.31 and not events(z),elapsed)
    yield 1.1
    values('no delayed F after expiration',events(z),[260])
    events(z,True)
    isolate_duel(server)
    goto(x,-215,425)
    goto(z,215,425)
    yield from clear(x,'W')
    yield .5
    yield from hold(b,'SkillW',around(x,285,0),.52)
    yield .25
    key11(b,'F',True)
    yield from until20('in-window F queued',lambda:combat20(b)['buffered'],.25)
    key11(b,'F',False)
    press(b,'StopMove')
    yield from until20('explicit stop cancels queued strike',lambda:not combat20(b)['buffered'],.17)
    yield 1.2
    values('stop keeps committed landing but cancels follow-up',events(z),[260])
    # Force the owner into a non-playing state *before* the server's stage confirmation.
    # This reproduces the stale confirmation branch without modifying any authoritative action.
    owner=b.get_controlled_pawn()
    anim=prop(owner,'mesh').get_anim_instance()
    u.MobaMetricTools.action_starts(owner,True)
    events(z,True)
    assert tagged(owner,'State.Buff.LiuErEnhancedAttack') and aim(b,around(z,125,0))
    key11(b,'F',True)
    yield from until20('predicted heavy attack starts locally',lambda:'AM12_LiuEr_Leap' in combat20(b),.3)
    key11(b,'F',False)
    clip=anim.get_current_active_montage()
    check('probe interrupts only local playback before server hit',
          clip and clip.get_name()=='AM12_LiuEr_Leap' and not events(z))
    anim.montage_stop(0.,clip)
    yield 0
    check('owner stopped the predicted instance','AM12_LiuEr_Leap' not in combat20(b))
    yield 1.1
    started=dict(u.MobaMetricTools.action_starts(owner,False).items())
    log20('lateAck',dict(starts=started,hits=events(z)))
    check('late ACK does not restart a superseded montage',started.get('AM12_LiuEr_Leap')==1,started)
    values('owner interruption cannot undo authoritative hit',events(z),[135])

def stock20(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,535,490)
    local=b.get_controlled_pawn()
    command(b,'SetLevel 15')
    yield from until20('max rank W fixture and wallet',lambda:level(x)==level(b)==15 and len(units(r,H))==2)
    yield .45
    rival=heroes(r)[0]
    def stock(a):return prop(a,'charges')
    def period(a):return prop(stock(a),'period')
    def deadline(a):return prop(prop(stock(a),'state'),'next_charge')
    begin=now(server)
    yield from cast(b,'W',around(x,55,60),0)
    yield from until20('one charge decremented on server and owner only',lambda:
        charges(x)==charges(local)==2 and deadline(x)==deadline(local)>0)
    yield .48
    remaining=deadline(local)-G.get_game_state(b).get_server_world_time_seconds()
    lamps=scalar11(ui(b),'ChargeLamps','Stock')
    log20('stock',dict(periods=[period(a) for a in [x,local,rival]],left=round(remaining,4),
          stock=round(lamps,4),rivalCount=charges(rival),rivalTime=deadline(rival)))
    check('rank six period 12 seconds, observer receives no charge fields',
          period(x)==period(local)==12 and period(rival)==16 and charges(rival)==3 and deadline(rival)==0)
    check('live charge lamps use rank-specific interval',near(lamps,2+1-remaining/12,.025),(lamps,remaining))
    isolate_duel(server)
    goto(z,4520,0)
    yield from until20('12s replenishment visible on server and owner',lambda:charges(x)==charges(local)==3 and
          deadline(x)==deadline(local)==0,14.)
    yield from until20('owner lamps return to full after replenish',lambda:near(scalar11(ui(b),'ChargeLamps','Stock'),3,.002))
    check('rank six charge refilled without a second cast',12<=now(server)-begin<14.,now(server)-begin)
