"""Gameplay assertions use authoritative units, screenshots and UMG use the owning viewport."""
tools17=u.MobaTreeTools
def valid17(a):
    return u.SystemLibrary.is_valid(a) and not a.is_dead()
def wave17(server,team):
    return [a for a in units(server,M) if side(a)==team and valid17(a)]
def ds17(server):
    for kind in [u.AudioComponent,u.WidgetComponent]:
        found=[c.get_path_name() for a in G.get_all_actors_of_class(server,u.Actor)
               for c in a.get_components_by_class(kind)]
        check('server zero '+kind.__name__,not found,found[:5])
def patience17(actor):
    return widget(overhead(actor),u.ProgressBar,'PatienceProgressBar')
def lane17(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,720,2410)
    b.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    for w in [server,*clients]:G.set_global_time_dilation(w,1.)
    goto(z,5240,0)
    goto(x,-370,510)
    qa(x,'MaxHealth',15000)
    qa(x,'Health',15000)
    tower,core=[structs(server,t,'Red') for t in [T,N]]
    def clash():
        blue,red=[wave17(server,t) for t in ['Blue','Red']]
        return min(len(red),len(blue))>=3 and any(abs(pos(a).x)<450 and a.get_controller().get_attack_count() for a in blue+red)
    yield from waitfor(clash,24)
    blue,red=[wave17(server,t) for t in ['Blue','Red']]
    check('two waves meet at midfield',clash(),[round(pos(a).x) for a in blue+red])
    assert blue and red
    for a in blue:
        qa(a,'MaxHealth',6000)
        qa(a,'Health',6000)
    yield from cast(b,'W',around(red[0],-60,100),.61)
    yield from waitfor(lambda:bool(mechs(server)),1.)
    bots=mechs(server)
    check('lane BT running on both waves and W summons',len(bots)>=1 and all(tools17.running_tree(a,'BT_MobaLaneMinion') for a in blue+red+bots))
    check('mech creep body',bots and all(tools17.live_body(a,True,False) for a in bots),len(bots))
    ds17(server)
    for a in red:
        if valid17(a): dmg(blue[0],a,50000)
    check('fallen wave nonblocking',all(a.is_dead() and tools17.live_body(a,True,True) for a in red))
    # No more relocation of any unit. Follow using the owner's movement input.
    cohort=[a for a in blue+bots if valid17(a)]
    start=now(server)
    samples={a.get_name():[(start,pos(a).x)] for a in cohort}
    def attack_counts():
        return {a.get_name():a.get_controller().get_attack_count() for a in cohort if valid17(a)}
    counts=attack_counts()
    approaching=[]
    target=tower
    hp0=hp(target)
    next_move=start
    cleared=None
    stalled=set()
    handoff={a.get_name():[] for a in bots}
    decisions={a.get_name():[] for a in bots}
    while now(server)-start<23:
        t=now(server)
        for a in cohort:
            if not valid17(a): continue
            history=samples[a.get_name()]
            px=pos(a).x
            locked=tagged(a,'State.Summon.Activating')
            if a in bots:
                bb=a.get_controller().get_component_by_class(u.BlackboardComponent)
                enemy=bb.get_value_as_object('CombatTarget')
                name=enemy.get_name() if enemy else '-'
                changes=decisions[a.get_name()]
                if not changes or changes[-1][-1]!=name:
                    changes.append((round(t-start,3),round(px),round(pos(a).y),name))
            if a in bots and t-start<1.6:
                dest=bb.get_value_as_vector('MoveDestination')
                handoff[a.get_name()].append((round(t-start,3),round(px),round(pos(a).y),round(a.get_velocity().x),
                                              int(locked),int(bb.get_value_as_bool('bBlocked')),
                                              round(dest.x) if abs(dest.x)<10000 else None))
            if px<pos(target).x-720 and not locked:
                if px<history[-1][1]-5:stalled.add((a.get_name(),'reversed',round(px)))
                if len(history)>=10 and px-history[-10][1]<20:stalled.add((a.get_name(),'stalled',round(px)))
            history.append((t,px))
        if t>=next_move:
            # Auto attacks are disabled. Follow just behind the cohort to keep both structures in frame.
            goal=min(pos(target).x-665,max(pos(a).x for a in blue if valid17(a))-180)
            if goal>pos(x).x+160 and aim(b,u.Vector(min(goal,pos(x).x+675),-350 if cleared else 260,5)):
                yield .05
                press(b,'Move')
            next_move=t+.6
        if hp(target)<hp0:
            # A timed-out mech can explode in the same server frame in which its pawn disappears.
            # Never pass on that damage alone. Require another HP loss and a living cohort member
            # in range with a new attack and the correct blackboard target.
            attackers=[]
            for a in cohort:
                if not valid17(a) or dist(a,target)>=730:continue
                ai=a.get_controller()
                board=ai.get_component_by_class(u.BlackboardComponent)
                if board.get_value_as_object('CombatTarget')==target and ai.get_attack_count()>counts[a.get_name()]:
                    attackers.append((a.get_name(),ai.get_attack_count(),round(dist(a,target))))
            expired=[(name,d) for a,name,d in approaching if not valid17(a)]
            if target==core and not attackers and expired:
                u.log('P17 EXPIRED MECH before living strike '+str((expired,hp0,hp(target))))
                hp0=hp(target)
                counts=attack_counts()
                approaching=[]
                yield .10
                continue
            u.log('P17 LIVING STRIKE '+target.get_name()+' '+str(attackers))
            check('real wave damage '+target.get_name(),bool(attackers),(hp0,hp(target)))
            if target==core:
                capture(b,2)
                break
            capture(b,1)
            yield .12
            dmg(x,tower,99999)
            cleared=now(server)
            target=core
            counts=attack_counts()
            hp0=hp(core)
        approaching=[(a,a.get_name(),round(dist(a,core))) for a in bots if valid17(a) and dist(a,core)<730]
        yield .10
    for name,h in decisions.items():
        u.log(f'P17 TARGET {name} '+str(h))
    for name,h in handoff.items():
        u.log(f'P17 HANDOFF {name} t,x,y,vx,activating,blocked,goalX '+str(h))
    for name,h in samples.items():
        u.log(f'P17 LANE {name} '+str([round(p) for _,p in h]))
    check('no stalls or retreats after wave clear',len(cohort)>=4 and not stalled and all(max(p for _,p in h)-h[0][1]>700 for h in samples.values()),sorted(stalled))
    check('tower then nexus',cleared and hp(core)<hp0 and len(wave17(server,'Blue'))>=1,(str(cleared),hp(tower),hp(core)))

def camp17(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,700,2010)
    b.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    for w in [server,*clients]:G.set_global_time_dilation(w,1.)
    goto(z,5260,0)
    goto(x,-260,425)
    neutral=cls('NeutralCreepCharacter')
    yield from waitfor(lambda:len(units(server,neutral))==2,22)
    all_creeps=units(server,neutral)
    crab=next(a for a in all_creeps if 'River' in a.get_name())
    home=prop(crab,'spawn_home')
    distance=lambda:norm11(pos(crab)-home)
    check('both camps have running neutral trees',len(all_creeps)==2 and all(tools17.running_tree(c,'BT_MobaNeutralCreep') for c in all_creeps))
    check('neutral matrix',all(tools17.live_body(c,True,False) for c in all_creeps))
    delta=[]
    start=now(server)
    # Pull on the lane-side return leg. On the opposite bank brush may make
    # the crab irrelevant to this client, so no live widget can be sampled.
    while now(server)-start<6.:
        delta.append(distance())
        if max(delta)>350 and 155<delta[-1]<240 and pos(crab).y<home.y:
            break
        yield .1
    check('bounded moving patrol',350<max(delta)<=520 and 155<delta[-1]<240 and pos(crab).y<home.y,
          [round(d) for d in delta])
    initial=pos(crab)
    def local():return next(a for a in units(b,neutral) if 'River' in a.get_name())
    bar=patience17(local())
    check('patience hidden before combat and on heroes',bar and not visible11(bar) and not visible11(patience17(b.get_controlled_pawn())))
    goto(x,initial.x+160,initial.y)
    yield .35
    dmg(x,crab,325)
    yield .3
    check('engaged at full patience away from spawn',norm11(initial-home)>80 and visible11(bar) and near(prop(bar,'percent'),1) and hp(crab)<attr(crab,'MaxHealth'),(str(initial),str(home),hp(crab)))
    # Pull along the bank, then keep the returning camp visible from the lane.
    goto(x,home.x+805,home.y-60)
    t0=now(server)
    samples=[]
    shot=False
    while now(server)-t0<4.2:
        yield .07
        bar=patience17(local())
        pct=prop(bar,'percent')
        samples.append((round(now(server)-t0,3),round(prop(crab,'patience'),3),round(pct,3),round(distance())))
        if .41<pct<.58 and not shot:
            check('amber bar visible while draining',visible11(bar) and prop(bar,'fill_color_and_opacity').g>.3)
            capture(b,3)
            shot=True
        if prop(crab,'returning_home') and prop(local(),'returning_home') and pct==0:break
    u.log('P17 PATIENCE '+str(samples))
    values17=[s[2] for s in samples]
    check('continuous replicated drain below half and zero',shot and len(set(values17))>=8 and
          all(j<=i for i,j in zip(values17,values17[1:])) and any(0<p<.5 for p in values17) and values17[-1]==0 and
          prop(crab,'returning_home') and prop(local(),'returning_home') and visible11(bar),values17)
    check('patience chase capped',520<max(s[3] for s in samples)<755 and prop(crab,'spawn_home')==home)
    low=hp(crab)
    old=distance()
    dmg(x,crab,120)
    check('incoming damage rejected during return',near(hp(crab),low))
    # Include the turn and acceleration before measuring return displacement.
    yield .60
    check('return resists new hit and heals',prop(crab,'returning_home') and hp(crab)>low+90 and distance()<old-80,(low,hp(crab),old,distance()))
    zoom(b,1450)
    goto(x,home.x+175,home.y+40)
    yield from waitfor(lambda:not prop(crab,'returning_home'),3.)
    yield .19
    bar=patience17(local())
    check('back at original spawn with full health and mana',distance()<70 and prop(crab,'spawn_home')==home and
          near(hp(crab),attr(crab,'MaxHealth')) and near(attr(crab,'Mana'),attr(crab,'MaxMana')) and
          not prop(crab,'returning_home') and not prop(crab,'show_patience') and prop(crab,'patience')==1 and
          bar.get_visibility()==u.SlateVisibility.COLLAPSED,(distance(),hp(crab),str(pos(crab)),str(home)))
    capture(b,4)
    yield .15


def arc17(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,420,1570)
    b.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    command(b,'SpawnWave')
    yield from waitfor(lambda:min(len(wave17(server,t)) for t in ('Blue','Red'))>=3,4.)
    line=wave17(server,'Red')[:3]+wave17(server,'Blue')[:3]
    check('capsule matrix both teams',len(line)==6 and all(tools17.live_body(a,False,False) for a in (x,z,b.get_controlled_pawn())) and
          all(tools17.live_body(a,True,False) for a in line))
    # Fix the formation for repeatable contact with the path and the two landing points.
    for a,offset in zip(line,[75,175,260,340,120,300]):
        a.get_component_by_class(u.CharacterMovementComponent).disable_movement()
        qa(a,'MaxHealth',4000)
        qa(a,'Health',4000)
        goto(a,-210+offset,290 if a in line[:3] else 354,78)
    goto(x,-210,290)
    goto(z,210,290)
    yield .4
    check('walk through blue red and hero',tools17.body_sweep(x,around(x,570,0),False),str(pos(x)))
    goto(x,-210,290)
    qa(x,'Energy',60)
    yield .42
    yield from cast(b,'Q',around(x,-430,0),.65)
    check('Q grants the real enhanced attack',tagged(x,'State.Buff.LiuErEnhancedAttack'))
    for n,button,amount in [(5,'BasicAttack',135),(6,'SkillW',260)]:
        goto(x,-210,290)
        yield .32
        start=pos(x)
        if n==5:
            assert aim(b,pos(z))
            yield .12
            expected=pos(z)-u.Vector(z.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_radius()+38,0,0)
            castat(b,button,z)
        else:
            yield from hold(b,button,u.Vector(50,290,5),.52)
            # A capsule under the cursor can shorten the aim. Use the rendered near edge.
            ring=next(c for a in units(b,indicator) if a.get_owner()==b for c in a.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='LandingRing')
            assert ring.is_visible()
            expected=ring.get_world_location()
            check('landing ring in formation',160<norm11(expected-start)<360,str(expected))
        events(z,True)
        begin=now(server)
        path=[]
        stopped=False
        while now(server)-begin<.8:
            yield 0
            path.append(pos(x))
            if n==5 and not stopped and now(server)-begin>.12:
                press(b,'StopMove')
                stopped=True
            if any(near(v,amount) for v in events(z)):break
        hit=events(z)
        delta=pos(x)-start
        u.log(f'P17 ARC {button} '+str([(round(v.x),round(v.z)) for v in path]))
        check('continuous arc and landing '+button,max(a.z for a in path)>start.z+90 and
              len(set(round(a.x) for a in path))>=5 and norm11(pos(x)-expected)<20 and abs(delta.z)<20,
              (str(delta),str(start),str(expected)))
        check('single full damage '+button,sum(near(v,amount) for v in hit)==1,hit)
        yield .085
        capture(b,n)
        yield .94
    tower=structs(server,T,'Red')
    goto(x,pos(tower).x-335,pos(tower).y)
    yield .35
    check('physical tower block',tools17.body_sweep(x,around(x,570,0),True),str(pos(x)))
    goto(x,pos(tower).x-335,pos(tower).y)
    yield from clear(x,'W')
    start=pos(x)
    yield from hold(b,'SkillW',around(x,590,0),.51)
    yield .65
    check('W stops short of tower',start.x+35<pos(x).x<pos(tower).x-110,(str(start),str(pos(x)),str(pos(tower))))
    goto(x,680,250)
    yield .26
    check('bridge edge blocks hero',tools17.body_sweep(x,around(x,0,2200),True),str(pos(x)))
