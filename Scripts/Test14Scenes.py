"""Phase 14 live client input and authoritative damage / navigation probes."""
def edge14(pc):
    parts={p.get_name():p for a in units(pc,indicator) if a.get_owner()==pc
           for p in a.get_components_by_class(u.StaticMeshComponent) if p.is_visible()}
    shape=parts['AimShape']
    direction=shape.get_forward_vector()
    length=shape.get_world_scale().x*100
    bottom=shape.get_world_location()-direction*(length/2)
    ring=parts['LandingRing'].get_world_location()
    check('landing cross at near short edge',norm11(bottom-ring)<.5,(str(bottom),str(ring),length))
    return ring,direction

def combo14(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,430,1720)
    mov=b.get_component_by_class(cls('ClickMoveComponent'))
    yield from hold(b,'SkillW',around(x,285,0),.52)
    parts={p.get_name():p for a in units(b,indicator) if a.get_owner()==b
           for p in a.get_components_by_class(u.StaticMeshComponent) if p.is_visible()}
    check('W paired layers',all(n+s in parts for n in ('LandingRing','LandingPath','AimShape') for s in ('','_Outline')),list(parts))
    anchor,heading=edge14(b)
    check('victim ahead of strike origin',(pos(z).x-anchor.x)*heading.x+(pos(z).y-anchor.y)*heading.y>0)
    origin=pos(x)
    capture(b,1)
    mov.set_editor_property('auto_attack',True)
    events(z,True)
    yield .24
    stamps=[]
    for i,key in enumerate(('F','Q','F','E','F',None)):
        if key:
            # Aim away from the target for F, keeping the same ground direction for Q.
            assert aim(b,around(x,-240,0) if key=='F' else around(z,240,0))
            if key=='F':
                key11(b,'F',True)
                yield .026
                key11(b,'F',False)
            else:
                press(b,'Skill'+key)
        yield from waitfor(lambda:len(events(z))>i,.57)
        hits=events(z)
        stamps.append(now(server))
        u.log(f'P14 HIT {i+1} t={stamps[-1]:.3f} hp={hp(z)} x={pos(x)} damage={hits} buffered={key}')
        assert len(hits)==i+1,(i,hits,probe(x,'A'),probe(x,'Q'),probe(x,'E'))
        if i==0:
            error=((anchor.x-pos(x).x)**2+(anchor.y-pos(x).y)**2)**.5
            check('landing at contact within network quantization',error<5 and 170<(pos(x)-origin).length()<400,(error,str(anchor)))
        if i==4:capture(b,2)
        if i<5:yield (.207,.144,.212,.205,.212)[i]
    mov.set_editor_property('auto_attack',False)
    gaps=[round(j-i,3) for i,j in zip(stamps,stamps[1:])]
    check('six legal hits without idle gaps',max(gaps)<.50 and min(hits)>0 and hits[4]>200,gaps)
    values('vault three enhanced hits and slash',[hits[j] for j in (0,1,2,3,5)],[260,135,161,135,135])
    yield .6
    check('no unwanted seventh hit',len(events(z))==6)
    yield from clear(x,'Q')
    yield from cast(b,'Q',around(z,200,0),.08)
    yield from waitfor(lambda:len(events(z))==7)
    mov.set_editor_property('auto_attack',True)
    yield .36
    check('no automatic enhanced swing in protected window',tagged(x,'State.Buff.LiuErEnhancedAttack') and len(events(z))==7)
    yield from waitfor(lambda:len(events(z))>=8,1.)
    check('automatic attack resumes',len(events(z))==8 and near(events(z)[-1],135),events(z))

    mov.set_editor_property('auto_attack',False)
    yield .65
    for ox,oy,tx,ty in [(-2130,0,-1450,0),(-1720,470,-1720,-180)]:
        # Keep the static blocker probe separate from live moving blockers.
        isolate_duel(server)
        goto(x,ox,oy)
        yield from clear(x,'W')
        yield from hold(b,'SkillW',u.Vector(tx,ty,8),.4)
        ring,direction=edge14(b)
        yield .30
        yield from waitfor(lambda:tagged(x,'State.Buff.LiuErEnhancedAttack') and pos(x).z<110,.55)
        err=((pos(x).x-ring.x)**2+(pos(x).y-ring.y)**2)**.5
        radius=((pos(x).x+1720)**2+pos(x).y**2)**.5
        check('projected landing before turret blocker',err<5 and 125<radius<310 and
              tagged(x,'State.Buff.LiuErEnhancedAttack'),(str(ring),str(pos(x)),err))
        yield .45

    goto(x,-460,255)
    goto(z,-185,355)
    yield from clear(x,'W')
    events(z,True)
    yield from hold(b,'SkillW',u.Vector(40,255,8),.44)
    ring,heading=edge14(b)
    capture(b,'P14_01_LiuEr_W_Forward')
    delta=pos(z)-ring
    check('victim inside jump corridor behind landing',delta.x*heading.x+delta.y*heading.y<-50 and
          abs(delta.x*heading.y-delta.y*heading.x)<135,str(delta))
    yield .6
    check('no backswing damage',norm11(pos(x)-ring)<5 and not events(z),(str(pos(x)),events(z)))

def defense14(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,520,2010)
    yield from hold(b,'SkillQ',around(x,700,-140),.34)
    check('cobalt spear layers',{'AimShape','AimShape_Outline'}<=layers(b).keys())
    capture(b,'P14_01_Hainuo_Cobalt')
    yield .75
    crystals=[structs(server,N,k) for k in ('Red','Blue')]
    targets=[x,z]
    check('no server warning components',all(not prop(c,'target_beam') and not prop(c,'range_ring_decal') for c in crystals))
    for core,h in zip(crystals,targets):
        goto(h,pos(core).x,540)
        qa(h,'MaxHealth',9000)
        qa(h,'Health',9000)
        qa(h,'Armor',0)
        events(h,True)
    yield from waitfor(lambda:all(c.get_locked_target()==h for c,h in zip(crystals,targets)),1.)
    yield .13
    for i,(color,core,h,pc) in enumerate(zip(('Red','Blue'),crystals,targets,(b,r))):
        observer=structs(pc,N,color)
        beam=prop(observer,'target_beam')
        ring=prop(observer,'range_ring_decal')
        check(color+' shielded crystal locked and rendered',tagged(core,'State.Structure.Protected') and
              core.get_locked_target()==h and beam.is_visible() and ring.is_visible() and
              beam.get_editor_property('static_mesh') and beam.get_world_scale().x>1,str(beam))
        if not i:capture(b,3)
        else:
            yield from resize12(r)
            capture(r,'P14_03_Blue_Nexus')
    yield 2.16
    for c,h in zip(crystals,targets):
        check('two high damage projectile impacts',len(events(h))>=2 and min(events(h))>=140,events(h))
        before=hp(c)
        dmg(h,c,315)
        check('shield blocks damage',hp(c)==before)
    goto(x,-800,470)
    goto(z,800,470)
    command(b,'SpawnWave')
    yield 1.25
    for color,core in zip(('Blue','Red'),crystals):
        m=next(a for a in units(server,M) if side(a)==color and not a.is_dead())
        goto(m,pos(core).x,410)
        m.get_component_by_class(u.CharacterMovementComponent).disable_movement()
        before=hp(m)
        yield from waitfor(lambda:core.get_locked_target()==m,1.)
        locked=core.get_locked_target()==m
        yield from waitfor(lambda:hp(m)<before,1.6)
        check(color+' invading minion targeted and damaged',locked and hp(m)<before,(before,hp(m)))
    core=crystals[1]
    for world in [server,*clients]:G.set_global_time_dilation(world,1.)
    goto(x,pos(core).x,350)
    yield .4
    yield from cast(b,'W',around(x,260,0),.62)
    goto(x,pos(core).x,350)
    yield 5.35
    dmg(z,structs(server,T,'Blue'),99999)
    yield .38
    before=hp(core)
    dmg(z,core,700)
    wounded=hp(core)
    yield from cast(b,'E',core,1.99)
    check('domain excludes wounded nexus',probe(x,'E').y>0 and hp(core)==wounded<before,(before,wounded,hp(core)))

def traffic14(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,750,2120)
    yield from hold(b,'SkillQ',around(x,780,-220),.34)
    check('cobalt single arrow',{'AimShape','AimShape_Outline'}<=layers(b).keys())
    capture(b,'P14_01_Milady_Cobalt')
    yield .8
    for world in [server,*clients]:G.set_global_time_dilation(world,1.)
    goto(z,5100,-460)
    goto(x,1160,520)
    qa(x,'MaxHealth',15000)
    qa(x,'Health',15000)
    yield .65
    def allies():
        return [a for a in units(server,M) if side(a)=='Blue' and not a.is_dead()]
    for _ in range(2):
        command(b,'SpawnWave')
        yield 1.65
    lane=allies()
    check('two complete friendly waves',len(lane)>=6,len(lane))
    # Keep the two formations alive long enough to sample the same five W
    # summons. A passive kill would evict the oldest unit at the summon cap.
    for a in units(server,M):
        qa(a,'MaxHealth',8000)
        qa(a,'Health',8000)
    tower=structs(server,T,'Red')
    for j in range(3):
        if j:yield from clear(x,'W')
        yield from cast(b,'W',around(tower,-40-j*90,45),.50)
    bots=mechs(server)
    check('five W mechs near blocker',len(bots)==5,len(bots))
    for a in bots:
        qa(a,'MaxHealth',4200)
        qa(a,'Health',4200)
    lane=allies()
    for i,a in enumerate(lane):
        # Start along the north curb. Keep the actual lane controller and RVO.
        goto(a,995-(i//4)*115,300+(i%4)*125)
        qa(a,'MaxHealth',4200)
        qa(a,'Health',4200)
    yield .28
    # Also verify drawn numbers against the score border in the crowded tower frame.
    measure=u.MobaAnimTools.measure_widget
    panel=measure(widget(ui(b),u.Image,'MatchPanel'))
    numbers=[]
    for number in units(b,cls('DamageNumber')):
        component=number.get_component_by_class(u.WidgetComponent)
        paint=component.get_user_widget_object()
        if not component.is_visible() or not paint:continue
        text=widget(paint,u.TextBlock,'DamageText')
        point=measure(text)
        if point.z>0 and point.w>0:
            numbers.append((str(text.get_text()),round(point.x-panel.x),round(point.y-panel.y)))
    u.log('P14 SCORE CLEARANCE '+str((str(panel),numbers)))
    assert panel.z>500 and numbers and all(abs(dx)>panel.z*.5+42 or dy>panel.w*.5+20 for _,dx,dy in numbers),numbers
    capture(b,4)
    yield from track14(server,lane+bots,3.45,'tower')
    dmg(x,tower,99999)
    yield .32
    goto(x,2720,360)
    for i,a in enumerate(lane):
        if u.SystemLibrary.is_valid(a) and not a.is_dead():goto(a,2630-(i//4)*115,-460+(i%4)*110)
    yield .33
    capture(b,'P14_04_Nexus_Approach')
    yield from track14(server,lane,3.5,'nexus')

def track14(server,actors,duration,label):
    samples={}
    progress={}
    failures=set()
    start=now(server)
    while now(server)-start<duration:
        for a in actors:
            if not u.SystemLibrary.is_valid(a) or a.is_dead() or tagged(a,'State.Summon.Activating'):continue
            ai=a.get_controller()
            if not ai:continue
            name=a.get_name()
            t=now(server)
            attacks=ai.get_attack_count()
            old,p,n=samples.setdefault(name,(t,pos(a),attacks))
            moved=((pos(a).x-p.x)**2+(pos(a).y-p.y)**2)**.5
            if moved>=20 or attacks>n:
                samples[name]=(t,pos(a),attacks)
                progress[name]=progress.get(name,0)+1
            elif ai.is_between_attacks():
                # An attack that really started contributes its authored cooldown.
                # Never count merely choosing a target as progress.
                samples[name]=(t,p,n)
            elif t-old>1.60:
                if name not in failures:
                    u.log(f'P14 STALL {label} {name} time={t:.2f} start={old:.2f} at={pos(a)} attacks={attacks} speed={a.get_velocity()}')
                failures.add(name)
        yield .10
    u.log(f'P14 TRAJECTORIES {label} {progress}')
    check(label+' no stalled units',len(samples)==len(actors)>=6 and not failures and samples.keys()==progress.keys(),
          (len(samples),len(progress),sorted(failures),samples.keys()-progress.keys()))
