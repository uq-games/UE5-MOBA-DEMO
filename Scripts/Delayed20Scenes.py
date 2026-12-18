"""Reproduce a delayed acknowledgement without making any input depend on the authority's hits."""
def lag20(p,ms):
    u.SystemLibrary.execute_console_command(p,f'Net PktLag={ms} PktLagVariance=0 PktLoss=0',p)
    read=link20(p)
    u.log('P20 DELAY LINK '+str((ms,read)))
    assert [read[k] for k in ('lag','variance','loss','other')]==[ms,0,0,0],read
    return read

def select_run(server,clients,pcs):
    state['start20']=now(server)
    data=state['report20']={}
    for p in [*pcs.values(),heroes_pc20(server)]:
        lag20(p,90)
    yield from play20(server,clients,pcs)
    data['passed']=state['pass']
    if not hasattr(capture,'records'):capture.records={}
    capture.records[case]=data

def heroes_pc20(server):
    return next(p for p in units(server,cls('PlayerController')) if side(ps20(p))=='Blue')

def delayed20(server,clients,pcs,force_saturation=False):
    x,z,b,r=prepare(server,pcs,215,420)
    yield 1.
    isolate_duel(server)
    owner=b.get_controlled_pawn()
    u.MobaMetricTools.action_starts(owner,True)
    assert aim(b,around(z,185,0))
    yield .12
    stepped=2400 if force_saturation else 1200 if case=='timeout20' else 485
    initial=lag20(b,stepped)
    serverLink=link20(x.get_controller())
    check('uplink only, calibrated RTT before Q',serverLink['lag']==90 and serverLink['loss']==0 and
          135<initial['rttMs']<400,initial['rttMs'])
    def t():return round(stamp20()-start,4)
    start=stamp20()
    press(b,'SkillQ')
    yield from until20('owner predicted Q',lambda:combat20(b)['busy'],.3)
    predicted=t()
    yield .155
    key11(b,'F',True)
    early=t()
    yield from until20('one F queued before Q contact',lambda:combat20(b)['buffered'],.21)
    queued=t()
    key11(b,'F',False)
    stopped=gone=enhanced=first=leap=None
    peakMoves=0
    while t()<(5.8 if force_saturation else 3.4):
        clock=t()
        local=combat20(b)
        peakMoves=max(peakMoves,int(local['savedMoves']))
        if gone==None and not local['buffered']:gone=clock
        if first==None and events(z):first=clock
        if leap==None and 'AM12_LiuEr_Leap' in local:leap=clock
        if enhanced==None and tagged(owner,'State.Buff.LiuErEnhancedAttack'):enhanced=clock
        if case=='abort20' and not stopped and clock>=.55:
            stopped=clock
            press(b,'StopMove')
        yield 0
    starts=dict(u.MobaMetricTools.action_starts(owner,False).items())
    log20('ack',dict(uplink=stepped,downlink=serverLink['lag'],initialRtt=initial['rttMs'],q=predicted,f=early,
                     queued=queued,firstHit=first,cleared=gone,enhanced=enhanced,leap=leap,stop=stopped,
                     starts=starts,hits=events(z)))
    check('real delayed Q contact and effect',first and first>.65 and enhanced and enhanced>first and
        starts.get('AM12_LiuEr_Cleave')==1,(first,enhanced))
    if case=='late20':
        check('dispatch survives the delayed effect',enhanced and gone and leap and
              enhanced<=gone and enhanced<=leap and abs(gone-leap)<.085 and
              starts.get('AM12_LiuEr_Leap')==1,(gone,leap,starts))
    else:
        check('no resurrected follow-up',gone and not leap and gone<first and 'AM12_LiuEr_Leap' not in starts,
              (gone,first,leap,starts))
        if stopped:
            check('stop wins while waiting on acknowledgement',gone and 0<gone-stopped<.15,(gone,stopped))
        else:
            check('confirmation wait stays bounded',gone and .36<gone-queued<1.15,(gone,queued))
    expected=[161,135] if case=='late20' else [161]
    values('delayed authoritative hits exactly once',events(z),expected)
    values('health converges after lag step',[hp(a) for a in (z,heroes(b)[1],r.get_controlled_pawn())],
           [9000-sum(expected)]*3)

    # A 1200 ms one-way step can exceed CharacterMovement's default 96-move history.
    # Keep prediction on, restore the original network and exercise a real ground order.
    slow=lag20(b,90)
    # Changing PktLag leaves the outbound FIFO and all previous send times intact.
    # Require actual received packets, low raw RTT and a normal prediction history.
    begin=stamp20()
    samples=[]
    while stamp20()-begin<5.:
        current=link20(b)
        saved=int(combat20(b)['savedMoves'])
        age=round(stamp20()-begin,4)
        if 120<current['rawMs']<400 and 0<saved<32:
            samples.append([age,current['rawMs'],saved,int(current['inPackets']-slow['inPackets'])])
            if samples[-1][0]-samples[0][0]>.21 and samples[-1][3]-samples[0][3]>=3:
                break
        else:
            samples=[]
        yield 0
    check('new replies at normal RTT and prediction history after FIFO drain',
          len(samples)>2 and samples[-1][0]-samples[0][0]>.21 and
          samples[-1][3]-samples[0][3]>=3 and slow['rawMs']>stepped-120,
          (slow['rawMs'],samples))
    log20('fresh',dict(oldRaw=slow['rawMs'],samples=samples))
    origin=pos(x)
    destination=u.Vector(-475,395,5)
    yield from fire(b,'Move',destination,.14)
    yield from until20('ground move reaches server after delay',lambda:norm11(pos(x)-origin)>210,3.2)
    def aligned():
        return (norm11(pos(x)-destination)<90 and x.get_velocity().length()<10 and
                max(norm11(pos(actor)-pos(x)) for actor in (owner,heroes(r)[0]))<8 and
                0<=combat20(b).get('savedMoves',-1)<32)
    # The simulated proxy may cross the server position on its way to a stop.
    # Track the whole approach and require all three velocities to be at rest
    # for at least a full 90 ms downlink before sampling the stationary window.
    stable_from=None
    approach=[]
    def settled():
        nonlocal stable_from
        witness=heroes(r)[0]
        velocities=[round(actor.get_velocity().length(),2) for actor in (x,owner,witness)]
        errors=[round(norm11(pos(actor)-pos(x)),3) for actor in (owner,witness)]
        if not approach or approach[-1][0]!=stamp20():
            approach.append([stamp20(),*velocities,*errors])
        if max(velocities)>=10 or not aligned():
            stable_from=None
        elif stable_from is None:
            stable_from=stamp20()
        return stable_from is not None and stamp20()-stable_from>=.12
    elapsed=yield from until20('both clients settle with normal move history',settled,3.5)
    end=stamp20()+.54
    hold=[]
    while stamp20()<end:
        hold.append([round(norm11(pos(actor)-pos(x)),3) for actor in (owner,heroes(r)[0])])
        yield 0
    moves=int(combat20(b).get('savedMoves',-1))
    attackStarts=dict(u.MobaMetricTools.action_starts(owner,False).items())
    check('no late strike and sustained convergence after settling',len(hold)>3 and
          max(max(frame) for frame in hold)<=8 and aligned() and events(z)==expected and
          attackStarts==starts and not combat20(b)['buffered'] and not combat20(b)['busy'])
    log20('restored',dict(approach=approach,stableFrom=stable_from,holdErrorsCm=hold,peakMoves=peakMoves,savedMoves=moves,settleMs=elapsed,
        travelCm=round(norm11(pos(x)-origin),2),goalErrorCm=round(norm11(pos(x)-destination),2),
        clientErrorsCm=[round(norm11(pos(actor)-pos(x)),3) for actor in (owner,heroes(r)[0])],
        strikes=events(z),starts=attackStarts))

late20=abort20=timeout20=delayed20
