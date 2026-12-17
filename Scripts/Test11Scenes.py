"""Phase 11 live fixtures. All inputs run on the owning client. Damage checks use the server."""
def key11(pc,name,down):
    u.SystemLibrary.execute_console_command(pc,'Input.'+('+' if down else '-')+'key '+name,pc)

def overhead(a):
    return a.get_component_by_class(u.WidgetComponent).get_user_widget_object()

def visible11(obj):
    return obj and obj.get_visibility() not in (u.SlateVisibility.COLLAPSED,u.SlateVisibility.HIDDEN)

def scalar11(root,name,param):
    return widget(root,u.Image,name).get_dynamic_material().get_scalar_parameter_value(param)

def root11(a):
    v=pos(a)
    v.z=12
    return v

def norm11(v):
    return math.hypot(v.x,v.y)

def map11(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,480,2270)
    check('dedicated and two owners',x.has_authority() and len(clients)==2 and all(not p.has_authority() for p in (b,r)))
    goto(z,5250,0)
    tower=structs(server,T,'Blue')
    nexus=structs(server,N,'Red')
    for unit,coord,radius in [(tower,-1720,95),(nexus,3400,125)]:
        check('live compact '+str(coord),abs(pos(unit).x-coord)<1 and
              near(unit.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_radius(),radius))
    goto(x,-2200,-220)
    yield .64
    check('no DS overhead or presentation components',not any(
        a.get_components_by_class(t) for a in units(server,H)+units(server,T)+units(server,N)
        for t in (u.WidgetComponent,u.ParticleSystemComponent,u.AudioComponent,u.DecalComponent,u.MaterialBillboardComponent)))
    capture(b,1)
    yield .16
    click=b.get_component_by_class(cls('ClickMoveComponent'))
    for obj,dx,dy,ax,ay,shot11 in [(tower,0,0,490,360,2),(tower,-360,0,270,410,'P11_02_Behind'),
                                    (nexus,-145,0,-630,-280,'P11_02_Protected')]:
        p=root11(obj)
        goto(x,p.x+ax,p.y+ay)
        yield .52
        target=p+u.Vector(dx,dy,0)
        # In offscreen two-window PIE the viewport can lose its cursor when a world
        # widget appears. Verify the requested pixel BEFORE injecting exactly one click.
        assert aim(b,target)
        yield .1
        end=now(server)+1.
        mouse=None
        while now(server)<end:
            assert aim(b,target)
            yield .05
            mouse=b.get_mouse_position()
            screen=proj(b,target)
            if mouse and screen and b.deproject_mouse_position_to_world() and math.hypot(mouse[0]-screen.x,mouse[1]-screen.y)<4:
                break
        else:raise AssertionError(('cursor not positioned',shot11,mouse,screen))
        before=pos(x)
        if obj==nexus:
            check('enemy nexus still protected',all(tagged(structs(w,N,'Red'),'State.Structure.Protected') for w in [server,b,r]))
        u.log('PHASE11 click '+str(shot11)+' screen='+str(proj(b,target))+' hero='+str(pos(b.get_controlled_pawn())))
        if obj==nexus:
            for w in [server,b]:
                start=root11(x if w==server else b.get_controlled_pawn())
                dest=p+u.Vector(-235,0,0)
                path=u.NavigationSystemV1.find_path_to_location_synchronously(w,start,dest)
                check('nexus edge path '+str(w.get_name()),path and path.is_valid() and not path.is_partial())
        u.log('PHASE11 before press mouse='+str(mouse))
        key11(b,'RightMouseButton',True)
        yield .085
        key11(b,'RightMouseButton',False)
        goal=click.projected_destination()
        check('ground command without attack '+str(shot11),not click.is_chasing() and probe(x,'A').y<=0,
              (click.is_chasing(),str(probe(x,'A'))))
        check('ground projection '+str(shot11),norm11(goal-target)<285 and abs(goal.z)<100,(str(goal),str(target)))
        capture(b,shot11)
        yield .42
        check('authoritative movement '+str(shot11),norm11(pos(x)-before)>62 and
              norm11(goal-pos(x))<norm11(goal-before)-20,(str(before),str(pos(x))))
        key11(b,'S',True)
        yield .08
        key11(b,'S',False)
        yield .25
    goto(x,-670,370)
    for w in [server,*clients]:G.set_global_time_dilation(w,1.)
    def crabs():
        return [a for a in units(server,cls('NeutralCreepCharacter')) if 'River' in a.get_name()]
    yield from waitfor(lambda:bool(crabs()),20)
    isolate_duel(server)
    crab=crabs()[0]
    spawn=pos(crab)
    yield .82
    check('crab starts patrol',norm11(pos(crab)-spawn)>55,(str(spawn),str(pos(crab))))
    goto(x,-460,360)
    zoom(b,1760)
    yield .36
    yield from cast(b,'W',around(x,460,0),.65)
    def dots():return markers(b,'Unit.Neutral.Crab')
    yield from waitfor(lambda:bool(dots()))
    # The bounded patrol now reverses during the old fixed sample window.
    # Synchronize on real inward motion, then measure the same 0.67 s displacement.
    def inbound():
        d=pos(crab)-spawn
        v=crab.get_velocity()
        return d.x*v.x+d.y*v.y<0 and norm11(v)>100 and bool(dots())
    yield from waitfor(inbound,2.)
    assert inbound(), 'crab did not turn back toward its camp'
    yield .14
    before=prop(dots()[0],'uv')
    yield .67
    after=prop(dots()[0],'uv')
    check('live crab UV changes',math.hypot(after.x-before.x,after.y-before.y)>.003,(str(before),str(after)))
    check('four structure markers and own anchor',len(markers(b,'Unit.Structure.Tower'))==2 and
          len(markers(b,'Unit.Structure.Nexus'))==2 and prop(chart(b),'has_local_anchor') and not prop(chart(r),'has_local_anchor'))
    capture(b,3)
    yield .45

def logos11(b,close):
    hero=b.get_controlled_pawn()
    head=overhead(hero)
    check('both form logos '+str(close),visible11(widget(head,u.CanvasPanel,'FormBadgeContainer')) and
          not visible11(widget(head,u.TextBlock,'FormBadge')) and
          all(visible11(widget(w,u.Image,'FormLogo')) and scalar11(w,'FormLogo','Melee')==int(close) for w in (ui(b),head)))

def checkmark11(a,hero):
    w=overhead(a)
    panel=widget(w,u.CanvasPanel,'MarkBadgeContainer')
    name=widget(w,u.TextBlock,'HeroName')
    def top(obj):
        slot=prop(obj,'slot')
        return slot.get_position().y-slot.get_size().y*slot.get_alignment().y
    end=top(panel)+prop(prop(panel,'render_transform'),'translation').y+prop(panel,'slot').get_size().y
    nxt=top(name if hero else widget(w,u.ProgressBar,'HealthProgressBar'))
    check('mark above '+a.get_name(),visible11(panel) and visible11(name)==hero and end<=nxt+1 and
          scalar11(w,'MarkEmblem','RadialProgress')>0 and (not hero or str(name.get_text())!=''),(end,nxt))

def sea11(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,640,1740)
    logos11(b,False)
    command(b,'SpawnWave')
    yield from waitfor(lambda:any(side(a)=='Red' for a in units(server,M)),6)
    creep=next(a for a in units(server,M) if side(a)=='Red')
    creep.get_component_by_class(u.CharacterMovementComponent).disable_movement()
    goto(creep,60,425)
    qa(creep,'MaxHealth',2600)
    qa(creep,'Health',2600)
    yield .41
    prior=[hp(a) for a in (creep,z)]
    players=[next(a for a in units(b,M) if dist(a,creep)<36),heroes(b)[1]]
    def overlay(a):return prop(a,'mesh').get_overlay_material()
    original=list(map(overlay,players))
    flashes=set()
    order=[]
    yield from cast(b,'Q',z,0)
    stop=now(server)+1.04
    while now(server)<stop:
        for i,a in enumerate(players):
            if overlay(a)!=original[i]:flashes.add(i)
            if hp((creep,z)[i])<prior[i] and i not in order:order.append(i)
        yield 0
    check('both local hit flash pulses restored',flashes=={0,1} and list(map(overlay,players))==original and order==[0,1],(flashes,order))
    check('spear hit both in order',all(hp(a)<v and tagged(a,'State.Mark.Hainuo') for a,v in zip((creep,z),prior)),
          (prior,hp(creep),hp(z)))
    local=next(a for a in units(b,M) if dist(a,creep)<36)
    checkmark11(local,False)
    checkmark11(heroes(b)[1],True)
    capture(b,'P11_04_Pierce')
    goto(creep,-530,40)
    yield .27
    yield from cast(b,'W',z,.72)
    goto(z,490,485)
    yield .3
    logos11(b,True)
    anchor=units(server,cls('HainuoAnchor'))[0]
    check('anchor has zero sight',prop(anchor.get_component_by_class(cls('VisionComponent')),'vision_radius')==0 and
          prop(chart(b),'has_local_anchor') and not prop(chart(r),'has_local_anchor') and
          0<scalar11(ui(b),'AnchorDial','Fraction')<=1)
    capture(b,'P11_04_Melee')
    yield .24
    yield from cast(b,'E',z,.01)
    def waves():
        return [c.get_instance_transform(0,True).scale3d.x*prop(c,'static_mesh').get_bounds().box_extent.x
                for a in units(b,cls('VolumeFX')) if a.actor_has_tag('Domain')
                for c in a.get_components_by_class(u.InstancedStaticMeshComponent)
                if c.is_visible() and c.get_instance_count() and 'Dome' in prop(c,'static_mesh').get_name()]
    yield from waitfor(lambda:bool(waves()),.6)
    samples=[]
    end=now(server)+.42
    while now(server)<end:
        vals=waves()
        if vals:samples.append(min(vals))
        yield 0
    check('expanding domain wave to 680',len(samples)>3 and max(samples)-min(samples)>180 and
          abs(max(samples)-680)<2,(samples[:3],samples[-3:]))
    capture(b,4)
    yield .62

def volt11(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,525,1920)
    yield from cast(b,'Q',around(x,850,0),.27)
    yield from waitfor(lambda:len(drones(server))==len(drones(b))==1,.32)
    check('single plane in both worlds',len(drones(server))==len(drones(b))==1)
    capture(b,'P11_05_Single')
    yield from cast(b,'Q',around(x,850,0),.02)
    widths=[]
    fades=[]
    pictures=set()
    end=now(server)+1.85
    while now(server)<end:
        pair=drones(b)
        if len(pair)==2:
            width=dist(*pair)
            widths.append(width)
            fade=max(prop(d,'fade_alpha') for d in pair)
            fades.append(fade)
            stage=''
            if width>175 and 'Split' not in pictures:stage='Split'
            if 'Split' in pictures and 20<width<92 and 'Merge' not in pictures:stage='Merge'
            if 'Merge' in pictures and .15<fade<.52 and 'Fade' not in pictures:stage='Fade'
            if stage:
                capture(b,'P11_05_'+stage)
                pictures.add(stage)
        yield 0
    check('split parallel merge and fade',len(pictures)==3 and len([v for v in widths if v>176])>=3
          and min(widths[widths.index(max(widths)):])<8 and min(fades)<.05 and max(fades)>.99
          and not drones(server) and not drones(b),(pictures,widths[::8],fades[::8]))
    check('both fragments strafe',sum(near(v,82.4) for v in events(z))>=2,events(z))
    goto(z,pos(x).x+365,425)
    yield .33
    yield from cast(b,'W',around(x,60,-230),.5)
    bots=mechs(b)
    def minimal(a):
        w=overhead(a)
        return all(not visible11(widget(w,u.TextBlock,n)) for n in ['FrenzyBadge','StatusLabel','HeroName'])
    check('activation thin strip only',len(bots)==2 and all(minimal(a) and
          visible11(widget(overhead(a),u.ProgressBar,'LifeProgressBar')) for a in bots))
    check('mechanical charge lamps',1.9<=scalar11(ui(b),'ChargeLamps','Stock')<3)
    capture(b,'P11_05_Activation')
    yield .56
    events(z,True)
    yield from cast(b,'E',z,.1)
    yield from waitfor(lambda:ult(z))
    yield .2
    def beacon():
        return [c for a in units(b,sigil) if 'Milady_UltMark' in a.get_class().get_name()
                for c in a.get_components_by_class(u.SkeletalMeshComponent) if c.is_visible()]
    check('mark stun and single hovering drone',tagged(z,'State.CrowdControl.Stun') and len(beacon())==1,
          (ult(z),[a.get_name() for a in units(b,sigil)]))
    drone=beacon()[0]
    first=drone.get_world_location()
    initial=prop(drone,'relative_scale3d').x
    capture(b,5)
    # A rapidly spinning core can return to the same location by the final frame.
    # Check actual angular travel as well as the original translation and heat thresholds.
    facing=drone.get_forward_vector()
    path=[]
    def sample(seconds):
        until=now(server)+seconds
        while now(server)<until:
            path.append(((first-drone.get_world_location()).length(),(facing-drone.get_forward_vector()).length()))
            yield 0
    yield from sample(.25)
    yield from single_basic(b,z,.1)
    yield from sample(.81)
    final=prop(drone,'relative_scale3d').x
    travel=max(d for d,a in path)
    turn=max(a for d,a in path)
    check('drone orbits and heats up',first.z>pos(z).z+85 and travel>5 and turn>1 and len(path)>=5 and
          final>initial and len(events(z))>=2,(str(first),initial,final,len(path),travel,turn,events(z)))
    check('frenzy has no text',all(minimal(a) for a in mechs(b)))
    capture(b,'P11_05_Heat')
    yield from waitfor(lambda:not ult(z),3)
    hits=events(z)
    yield .18
    check('burst and cleanup',not ult(z) and not beacon() and len(hits)>3 and hits[-1]>90,hits)
    yield .2

def sun11(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,300,1740)
    for k in 'QW':
        for inside in (False,True):
            goto(x,-270,355)
            goto(z,22,355+(78 if inside else 249))
            qa(x,'Energy',0)
            yield from clear(x,k)
            events(z,True)
            # With the forward W strike, land before the width probes.
            point=around(x,185 if k=='W' else 620,0)
            point.z=12
            yield from hold(b,'Skill'+k,point,.27)
            if k=='Q' and not inside:capture(b,'P11_06_Rectangle')
            yield .73
            check('rectangle '+k+' '+str(inside),len(events(z))==int(inside) and probe(x,k).y>0,
                  (events(z),str(pos(x)),str(pos(z))))
            yield .43
    # The first wave can reach the dummy during the slam. Park the wave before
    # measuring the single-target attack and E, without filtering any hit events.
    isolate_duel(server)
    goto(x,-260,425)
    goto(z,160,425)
    qa(x,'Energy',60)
    yield .48
    own=b.get_controlled_pawn()
    head=overhead(own)
    heart=widget(head,u.Image,'HeartGauge')
    check('40 percent energy and charged HUD',visible11(widget(head,u.CanvasPanel,'EnergyContainer')) and
          near(prop(heart,'slot').get_size().x/prop(widget(head,u.ProgressBar,'HealthProgressBar'),'slot').get_size().x,.4,.0001)
          and all(near(scalar11(w,'HeartGauge','Power'),1) and scalar11(w,'HeartGauge','Ready')==1 for w in (ui(b),head)))
    check('targeting ring',tagged(x,'State.Buff.LiuErEnhancedAttack') and active(b,'LiuEr_Enhanced') and not active(server,'LiuEr_Enhanced'))
    capture(b,'P11_06_Enhanced')
    yield .18
    events(z,True)
    start=pos(x)
    yield from cast(b,'A',z,0)
    end=now(server)+.76
    high=0
    while now(server)<end:
        if pos(x).z>185 and high<=185:
            press(b,'StopMove')
            capture(b,'P11_06_Leap')
        high=max(high,pos(x).z)
        yield 0
    check('arc approach and single enhanced hit',high>200 and norm11(pos(x)-start)>190 and dist(x,z)<200
          and len(events(z))==1 and events(z)[0]>=135 and not tagged(x,'State.Buff.LiuErEnhancedAttack'),
          (high,str(pos(x)),events(z)))
    goto(x,-853,-475)
    goto(z,-438,-475)
    qa(x,'Energy',60)
    yield .41
    events(z,True)
    start=pos(x)
    yield from cast(b,'E',z,.05)
    yield from waitfor(lambda:tagged(z,'State.CrowdControl.Airborne'),.7)
    yield .23
    staff=cls('GoldenStaffActor')
    check('stationary staff launches enemy',norm11(pos(x)-start)<5 and hp(z)>0 and len(events(z))==1 and near(events(z)[0],504) and
          tagged(z,'State.CrowdControl.Airborne') and pos(z).z>160 and len(units(b,staff))==1 and not units(server,staff),
          (str(pos(z)),events(z),len(units(b,staff))))
    capture(b,6)
    yield 1.9
    check('staff cleaned up',not units(b,staff) and not tagged(z,'State.CrowdControl.Airborne'))
    qa(x,'Health',attr(x,'MaxHealth'))
    yield from clear(x,'Q')
    yield from cast(b,'Q',z,2.17)
    hud=ui(b)
    health=widget(hud,u.ProgressBar,'HealthBar')
    lag=widget(hud,u.ProgressBar,'DamageLagBar')
    def fill(o):return prop(o,'percent')
    dmg(z,x,245)
    yield from waitfor(lambda:fill(health)<fill(lag)-.15,.5)
    sweep=scalar11(hud,'SweepQ','Remaining')
    check('lag and radial',fill(lag)-fill(health)>.15 and .2<sweep<.95 and
          str(widget(hud,u.TextBlock,'CDQ').get_text()).isdigit(),(fill(health),fill(lag),sweep))
    check('top left chart and no prose',prop(chart(b),'slot').get_position().y<200 and
          all(not visible11(widget(hud,u.TextBlock,n)) for n in ('PassiveLabel','StatsBar','StatsLine','MPQ','StockQ','HPValue','BattleNews')))
    yield .095
    capture(b,7)
    yield .6
    check('lag catches up',near(fill(health),fill(lag),.01))
    key11(b,'Tab',True)
    yield .23
    check('Tab opens panel',visible11(widget(hud,u.CanvasPanel,'ScoreboardPanel')))
    capture(b,'P11_07_Board')
    yield .22
    key11(b,'Tab',False)
    yield .17
    press_button(b,'ShopButton')
    yield .2
    check('purse opens shop',visible11(widget(hud,u.CanvasPanel,'ShopPanel')))
    capture(b,'P11_07_Shop')
    yield .28
