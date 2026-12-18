"""End-to-end client input, replicated outcome and per-connection statistics at normal game speed."""
net20=u.MobaNetTools
def combat20(pc):return dict(net20.read_combat(pc).items())
def link20(pc):return {k:round(v,3) for k,v in net20.read_link(pc).items()}
def ps20(pc):return prop(pc,'player_state')
def stamp20():return round(now(state['server'])-state['start20'],4)
def log20(label,data):
    u.log('P20 '+case+' '+str(stamp20())+' '+label+' '+str(data))
    state['report20'][label]=data

def until20(label,fn,limit=2.5):
    start=stamp20()
    yield from waitfor(fn,limit)
    elapsed=round(1000*(stamp20()-start),1)
    check(label,fn(),'after '+str(elapsed)+' ms')
    assert fn(),(label,elapsed)
    return elapsed

def select_run(server,clients,pcs):
    worlds=[server,*clients]
    assert len(worlds)==3 and all(net20.emulate_weak_link(w) for w in worlds)
    assert all(G.get_global_time_dilation(w)==1 for w in worlds)
    state['start20']=now(server)
    data=state['report20']=dict(links={},maxSavedMoves=0)
    sources={**{team+'ToServer':pc for team,pc in pcs.items()},
             **{'ServerTo'+side(ps20(pc)):pc for pc in units(server,cls('PlayerController'))}}
    initial={key:link20(pc) for key,pc in sources.items()}
    check('native packet simulation on four outgoing connections',len(initial)==4 and all(
        [d[k] for k in ('lag','variance','loss','other')]==[90,15,2,0] for d in initial.values()),initial)
    rtt={k:[] for k in sources}
    next_read=1.8
    # Sample on the same PIE frame as the test. A delayed observation must not reschedule an input.
    for delay in play20(server,clients,pcs):
        end=now(server)+delay
        while True:
            yield 0
            if stamp20()>=next_read:
                for k,p in sources.items():
                    samples=link20(p)
                    if samples['rttMs']>0:rtt[k].append(samples['rttMs'])
                    assert samples['lag']==90 and samples['loss']==2 and samples['variance']==15
                next_read=stamp20()+1.
            for p in pcs.values():
                data['maxSavedMoves']=max(data['maxSavedMoves'],int(combat20(p).get('savedMoves',0)))
            if 'clock20' in state:
                clock=state['clock20']
                shown=str(clock['label'].get_text())
                if shown.isdigit() and clock['samples'][-1:]!=[int(shown)]:clock['samples'].append(int(shown))
                cd=u.MobaAnimTools.skill_probe(pcs['Blue'].get_controlled_pawn(),'Ability.Utility.Recovery')
                clock['maxRaw']=round(max(cd.y,clock['maxRaw']),5)
                clock['duration']=max(cd.z,clock['duration'])
            if now(server)>=end:break
    for k,p in sources.items():
        final=link20(p)
        change={name:int(final[name]-initial[k][name]) for name in (
            'outPackets','outLost','inPackets','inLost','outBytes','inBytes')}
        change.update(rttSamplesMs=rtt[k],lastRawMs=final['rawMs'],lastJitterMs=final['jitterMs'])
        data['links'][k]=change
    data['duration']=stamp20()
    check('all four connections exchange real gameplay traffic',all(
        d['outPackets']>0 and d['inPackets']>0 and d['rttSamplesMs'] and max(d['rttSamplesMs'])>145
        for d in data['links'].values()),data['links'])
    check('no saved move saturation',0<data['maxSavedMoves']<96,data['maxSavedMoves'])
    data['passed']=state['pass']
    if not hasattr(capture,'records'):capture.records={}
    capture.records[case]=data

def play20(server,clients,pcs):
    b,r=pcs['Blue'],pcs['Red']
    worlds=[server,b,r]
    def pick(p):return str(prop(ps20(p),'selected_hero_id'))
    def locked(p):return prop(ps20(p),'hero_locked_in')
    def phase(w):return str(prop(G.get_game_state(w),'match_result').phase)
    choices=roster[case]
    yield .65
    check('both catalogs before spawn',not units(server,H) and all('HERO_SELECT' in phase(w) and
          len(prop(G.get_game_state(w),'hero_catalog'))==3 for w in worlds))
    for pc,hero in zip((b,r),choices):press_button(pc,'Hero'+str(['LiuEr','Hainuo','Milady'].index(hero)))
    selected=yield from until20('both choices acknowledged',lambda:(pick(b),pick(r))==choices)
    yield from until20('both lock buttons enabled',lambda:all(widget(ui(p),u.Button,'LockHeroButton').get_is_enabled()
        for p in (b,r)),.65)
    press_button(b,'LockHeroButton')
    first=yield from until20('one locked without early spawn',lambda:locked(b) and not units(server,H))
    press_button(r,'LockHeroButton')
    def ready():
        return locked(r) and len(units(server,H))==2 and all('IN_PROGRESS' in phase(w) for w in worlds) and all(
            pc.get_controlled_pawn() and pc.get_controlled_pawn().get_attribute_set() and
            len(asc(pc.get_controlled_pawn()).get_all_abilities())==6 for pc in (b,r))
    start=yield from until20('both acknowledged and possessed',ready,6.)
    state['battle']=now(server)
    log20('selectionMs',dict(choose=selected,blueLock=first,redLockToBattle=start))
    for p in (b,r):
        p.get_component_by_class(cls('ClickMoveComponent')).set_editor_property('auto_attack',False)
    yield .4
    check('authoritative and owning client load the chosen heroes',all(
        'BP_Hero_'+hero in actor.get_class().get_name() and asc(actor)==asc(ps20(actor))
        for hero,pc,sv in zip(choices,(b,r),heroes(server)) for actor in (pc.get_controlled_pawn(),sv)))
    yield from resize12(b)
    zoom(b,1720)
    yield from globals()[case](server,clients,pcs)
    server19(server,case)
    yield .6
    check('no stuck casting or pending input',all(
        not tagged(a,'State.Combat.Casting') and not combat20(p)['busy'] and not combat20(p)['buffered']
        for a in heroes(server) for p in (a.get_controller(),pcs[side(a)])))

def observed_exit20(step, t, occupied):
    # Q/E are activated on Completed, sometimes two or more frames after injection.
    # A long frame before the slot rises is not a dispatch. Never schedule the
    # next press until this specific request has entered and left the local slot.
    if occupied:
        if not step['queued']:
            step['bufferSeen']=t
        step['queued']=True
        return False
    if not step['queued'] or (step['key']=='F' and t<=step.get('release',t)):
        return False
    step['dispatchOrExpiry']=t
    return True

def combo20(server,clients,pcs,trial=0,lead=.24):
    x,z,b,r=prepare(server,pcs,430,425)
    yield .83
    isolate_duel(server)
    u.MobaMetricTools.action_starts(b.get_controlled_pawn(),True)
    yield from hold(b,'SkillW',around(x,285,0),.52)
    origin=pos(x)
    anchor,heading=edge14(b)
    events(z,True)
    start=stamp20()
    stamps=[]
    trace=[]
    inputs=[]
    # Key times are relative to *owner* release / dispatch of the last buffered action.
    # No retry, auto-attack or conditional injection upon server damage.
    keys='FQFEF'
    next_key=lead
    instances={}
    sent=0
    shotTaken=False
    pending=None
    last=None
    previous=peak_frame=0.
    transport=[]
    while stamp20()-start<6:
        t=round(stamp20()-start,4)
        peak_frame=max(peak_frame,t-previous)
        previous=t
        local=combat20(b)
        remote=combat20(x.get_controller())
        hits=events(z)
        for clip,ident in local.items():
            if clip.startswith('AM12_LiuEr_'):instances.setdefault(clip[11:],set()).add(int(ident))
        summary=[int(local['buffered']),int(local['busy']),int(remote['busy']),len(hits),
                 int(tagged(b.get_controlled_pawn(),'State.Buff.LiuErEnhancedAttack'))]
        if summary!=last:
            u.log('P20 COMBO '+str((t,summary,hits)))
            trace.append([t,*summary])
            up,down=link20(b),link20(x.get_controller())
            transport.append([t,up['rawMs'],down['rawMs'],int(up['outLost']),int(down['outLost'])])
            last=summary
        if len(hits)>len(stamps):
            stamps.append(t)
            if len(hits)==1:
                error=norm11(pos(x)-anchor)
                check('vault landed on owner preview',error<6 and 170<norm11(pos(x)-origin)<400,error)
        if not trial and len(hits)==5 and not shotTaken and (volumes(b,'Upheaval') or t-stamps[-1]>.25):
            capture(b,'P20_01_Combo')
            shotTaken=True
        if len(hits)>=6:break
        if pending is not None:
            step=inputs[-1]
            if step['key']=='F' and t-step['press']>=.025 and 'release' not in step:
                key11(b,'F',False)
                step['release']=t
            # 'local' was sampled before sending key-up. Allow Enhanced Input to process it in
            # a later frame even when a slow frame straddles the entire key-down interval.
            if observed_exit20(step,t,local['buffered']):
                next_key=t+(.207,.144,.212,.205,.212)[pending]
                pending=None
        elif sent<len(keys) and t>=next_key:
            assert not local['buffered'], (t,inputs)
            key=keys[sent]
            assert aim(b,around(x,-240,0) if key=='F' else around(z,240,0))
            if key=='F':key11(b,'F',True)
            else:press(b,'Skill'+key)
            inputs.append(dict(key=key,press=t,queued=False))
            u.log('P20 COMBO PRESS '+str(inputs[-1]))
            pending=sent
            sent+=1
        yield 0
    yield .9
    hits=events(z)
    gaps=[round(j-i,4) for i,j in zip(stamps,stamps[1:])]
    counts={k:len(v) for k,v in instances.items()}
    starts={k[11:]:v for k,v in u.MobaMetricTools.action_starts(b.get_controlled_pawn(),False).items()
            if k.startswith('AM12_LiuEr_')}
    log20('combo'+(str(trial) if trial else ''),dict(inputs=inputs,trace=trace,hits=hits,
          peakFrameMs=round(1000*peak_frame,2),ownerLink=transport,
          contactSeconds=stamps,gaps=gaps,animationInstances=counts,montageStarts=starts))
    check('native montage delegates confirm one real start per action',
          starts==dict(Charge=1,Advance=1,Leap=3,Cleave=1,Pillar=1),starts)
    check('one owner montage per swing, no prediction replay',
          counts.get('Charge',0)<=1 and {k:v for k,v in counts.items() if k!='Charge'}==
          dict(Advance=1,Leap=3,Cleave=1,Pillar=1),counts)
    values('2A1A3A exactly once, no spurious seventh hit',hits,[260,135,161,135,420,135])
    check('single early presses are buffered and resolve',len(inputs)==5 and all(s['queued'] for s in inputs)
          and len(stamps)==6 and max(gaps)<.95,gaps)
    values('same final victim HP on authority and both clients',
           [hp(a) for a in (z,heroes(b)[1],r.get_controlled_pawn())],[9000-1246]*3)

def repeat20(server,clients,pcs):
    x,z=heroes(server)
    for i,lead in enumerate((.18,.235,.195,.21,.255),1):
        isolate_duel(server)
        for key in 'QWE':resetcd(x,key)
        qa(x,'Energy',0)
        qa(x,'Mana',attr(x,'MaxMana'))
        yield .62
        yield from combo20(server,clients,pcs,i,lead)
        check('no stale casting after chain '+str(i),all(not combat20(p)['busy'] and
              not combat20(p)['buffered'] for p in [x.get_controller(),pcs['Blue']]))
