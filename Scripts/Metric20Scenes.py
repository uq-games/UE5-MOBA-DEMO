"""Per-match generators. Hold other traffic stable only for the isolated relevancy fixture."""
from pathlib import Path
meter20=u.MobaMetricTools
wild20=cls('NeutralCreepCharacter')
output20=folder.parent/'Saved/Phase20_Verification'
def snap20(meter):
    return {str(k):round(float(v),4) for k,v in meter.population().items()}
def csv20(label,rows):
    name=case+'_'+label+'.csv'
    (output20/name).write_text('\n'.join(rows)+'\n',encoding='utf8')
    return name
def log20(name,value):
    u.log('P20 METRIC '+case+' '+name+' '+str(value))
def robust20(unit,maximum=150000):
    qa(unit,'MaxHealth',maximum)
    qa(unit,'Health',maximum)
def pool20(world):return [a for a in units(world,wild20) if valid17(a)]
def select_run(server,clients,pcs):
    b=pcs['Blue']
    yield .65
    press_button(b,'Hero2')
    yield .38
    if solo9:
        b.server_start_solo_bot_match(roster[case][1])
    else:
        press_button(pcs['Red'],'Hero1')
        yield .40
        for p in (b,pcs['Red']):press_button(p,'LockHeroButton')
    yield from waitfor(lambda:len(units(server,H))==2 and all(p.get_controlled_pawn() for p in pcs.values()),5.)
    check('dedicated PIE and real chosen heroes at normal speed',len(clients)==(1 if solo9 else 2) and
          all(G.get_global_time_dilation(w)==1 for w in [server,*clients]) and
          all(label in h.get_class().get_name() for label,h in zip(roster[case],heroes(server))),roster[case])
    for p in pcs.values():
        p.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    yield from resize12(b)
    zoom(b,2440)
    x,z=heroes(server)
    # Keep both heroes above the bot's 50% heal-pack branch for a fixed-load comparison.
    for a in (x,z):robust20(a,350000)
    yield from waitfor(lambda:min(len(wave17(server,t)) for t in ('Blue','Red'))>=3,14)
    wave=wave17(server,'Red')+wave17(server,'Blue')
    for a in wave:robust20(a)
    yield from waitfor(lambda:len(pool20(server))==2,18)
    check('first wave from each side and both actual camps',6<=len(wave)<=12 and all(valid17(a) for a in wave)
          and len(pool20(server))==2,(len(wave),len(pool20(server))))
    assert meter20.hold_waves(server,not solo9)
    if not solo9:
        data=yield from fog20(server,b,next(w for w in clients if G.get_player_controller(w,0)==b))
    else:
        data=yield from sustained20(server,b,clients[0],wave)
    ds17(server)
    data['passed']=state['pass']
    if not hasattr(capture,'records'):capture.records={}
    capture.records[case]=data

def fog20(server,b,client):
    x,z=heroes(server)
    observer=next(p for p in units(server,cls('PlayerController')) if p.get_controlled_pawn()==x)
    bush=next(a for a in units(server,cls('BushVolume')) if prop(a,'bush_id')==1)
    bp=pos(bush)
    depth=prop(bush,'region').get_scaled_box_extent().y
    cohort=[z]+wave17(server,'Red')[:3]+pool20(server)
    assert len(cohort)==6
    for i,a in enumerate(wave17(server,'Blue')):goto(a,-3440-i*130,-265)
    goto(x,bp.x,bp.y-depth-445)
    yield .65
    def read():
        d={str(k):int(v) for k,v in meter20.channels(observer,client,cohort).items()}
        assert len(d)==8,d
        return d
    def move(kind,step):
        for i,a in enumerate(cohort):
            baseX,baseY=dict(lit=(bp.x,bp.y-depth-127),brush=(bp.x,bp.y),far=(3420,200))[kind]
            offset=24*math.sin(.8*step+i)
            spot=u.Vector(baseX+(i-2.5)*107+offset,baseY+((i%2)*2-1)*45,116)
            if a==z:assert a.teleport(spot,u.Rotator())
            else:a.set_actor_location(spot,False,True)
            assert (pos(a)-spot).length()<20,(str(a),pos(a),spot)
    samples=[]
    rows=['trial,mode,step,seconds,frame,known,relevant,open,closing,replica,bytes,packets']
    # All six move together at 10 Hz. Alternate with brush and then distant controls.
    for trial,mode in enumerate(['lit','brush','lit','far','lit','brush','lit','far']):
        start=now(server)
        move(mode,0)
        expected=63 if mode=='lit' else 0
        def settled(d):
            return d['known']==63 and d['closing']==0 and all(d[key]==expected for key in ('relevant','open','replica'))
        yield from waitfor(lambda:settled(read()),1.5)
        initial=read()
        elapsed=round(1000*(now(server)-start),2)
        check('all six transition '+str(trial)+' '+mode,elapsed<=500 and settled(initial),(elapsed,initial))
        if trial in (0,1):
            yield .22
            capture(b,'P20_Fog_'+mode)
        yield .55
        t0=now(server)
        first=read()
        t=0
        bad=[]
        count=0
        while True:
            dt=now(server)-t0
            d=read()
            if not settled(d):bad.append(d)
            count+=1
            rows.append(','.join(map(str,[trial,mode,t,round(dt,6)]+[d[k] for k in
                         ('frame','known','relevant','open','closing','replica','bytes','packets')])))
            if dt>=3.:break
            if dt>=t*.10 and t<30:
                t+=1
                move(mode,t)
            yield 0
        check('every frame by NetGUID '+mode+' '+str(trial),not bad and count>60 and t==30,(count,t,bad[:2]))
        check('public scoreboard unaffected '+str(trial),len(units(client,cls('PlayerState')))==2 and len(units(client,T))==2)
        info=dict(mode=mode,transitionMs=elapsed,frames=count,duration=round(dt,6),bytes=d['bytes']-first['bytes'],
                  packets=d['packets']-first['packets'],steps=t)
        samples.append(info)
        log20('window',info)
    return dict(windows=samples,targets=[a.get_class().get_name() for a in cohort],raw=csv20('Channels',rows))

def sustained20(server,b,client,wave):
    x,z=heroes(server)
    check('real hero BT controlling enemy',u.MobaTreeTools.running_tree(z,'BT_MobaHeroBot'))
    qa(x,'ChargeScale',.052)
    # Move both camps into view; leave their own controllers, leash and patrol logic intact.
    goto(x,-220,75)
    goto(z,275,125)
    for i,m in enumerate(wave):
        goto(m,(-1 if side(m)=='Blue' else 1)*(140+40*(i%3)),315-(i%3)*302)
    for i,c in enumerate(pool20(server)):
        robust20(c)
        assert meter20.position_camp(c,u.Vector(35,415 if i else -365,101))
    yield 1.3
    meters=dict(server=meter20.sample_world(server),client=meter20.sample_world(client))
    snapshots=[]
    pulses=[]
    def pop(reason):
        counts={side:snap20(m) for side,m in meters.items()}
        snapshots.append(dict(reason=reason,**counts))
        if reason!='fight' or len(snapshots)<=7:log20(reason,counts)
    def opposing():
        return all(valid17(a) for a in wave+[x,z]+pool20(server)) and len(pool20(server))==2
    def reinforce():
        for a in mechs(server):
            if attr(a,'MaxHealth')<10000:robust20(a)
    def act(key,target):
        if not aim(b,pos(target) if isinstance(target,u.Actor) else target):return
        yield .06
        press(b,'Skill'+key)
        yield .07
    pop('initial')
    for h in (x,z):events(h,True)
    full=0
    for period in range(12):
        start=now(server)
        w=now(server)
        next_pop=w+.35
        q=e=w+2.5
        hp_start=(hp(x),hp(z))
        peak=0
        if period==0:
            u.SystemLibrary.collect_garbage()
            yield .25
        while now(server)<start+9.:
            t=now(server)
            if t>=next_pop:
                pop('fight')
                next_pop+=1.
            reinforce()
            count=len(mechs(server))
            peak=max(peak,count)
            if count==5 and full==period and period<3:
                full+=1
                capture(b,'P20_'+case+'_'+str(period))
            if t>w and charges(x) and (count<5 or t-w>1.12):
                resetcd(x,'W')
                qa(x,'Mana',attr(x,'MaxMana'))
                yield .125
                yield from act('W',around(x,230,-65))
                w=now(server)+.87
            elif t>=e and count>=4:
                resetcd(x,'E')
                yield .13
                yield from act('E',z)
                e=now(server)+5.1
            elif t>=q and count>=4:
                resetcd(x,'Q')
                yield .13
                yield from act('Q',z)
                q=now(server)+2.47
            yield .085
        hits=[len(events(h)) for h in (x,z)]
        amount=[round(v-hp(h),2) for h,v in zip((x,z),hp_start)]
        info=dict(duration=round(now(server)-start,4),peak=peak,heroHits=hits,hpLoss=amount,
                  botRatio=round(hp(z)/attr(z,'MaxHealth'),4),distance=round(dist(x,z),2),
                  sustain=z.get_controller().get_component_by_class(u.BlackboardComponent).get_value_as_bool('bNeedsSustain'))
        pulses.append(info)
        log20('cycle',info)
        check('live fixed roster and two-way damage cycle '+str(period),opposing() and min(hits)>0 and peak==5
              and info['botRatio']>.50 and not info['sustain'],info)
        for h in (x,z):
            events(h,True)
            qa(h,'Mana',attr(h,'MaxMana'))
        u.SystemLibrary.collect_garbage()
        yield .3
        pop('postGC')
    yield 9.
    u.SystemLibrary.collect_garbage()
    yield .5
    pop('drained')
    rows={k:csv20(k,m.finish_sample()) for k,m in meters.items()}
    check('all temporary mech pawns expired',not mechs(server) and not mechs(client))
    for key in ('widgets','particles','lights','decals','cosmeticMesh','audio'):
        peak=max(s['server'][key] for s in snapshots)
        check('dedicated zero '+key+' across all population samples',peak==0,peak)
    check('client mixer active, server has no widgets or audio',any(s['client']['playing'] for s in snapshots)
          and not any(s['server']['widgets'] or s['server']['audio'] for s in snapshots))
    return dict(pair=roster[case],raw=rows,population=snapshots,cycles=pulses)
