"""Two real owners and an authoritative PIE world. No camera, attack or cue spoofing."""
def resize12(pc):
    for _ in range(4):
        u.MobaAnimTools.size_showcase(pc)
        yield 0
    u.SystemLibrary.execute_console_command(pc,'DisableAllScreenMessages',pc)
    yield .2

def image12(pc,n):
    return widget(ui(pc),u.Image,n)

def text12(pc,n):
    return widget(ui(pc),u.TextBlock,n)

def anim12(actor):
    return prop(actor,'mesh').get_anim_instance()

def draft10(b,hero):
    if case!='look12':return
    yield from resize12(b)
    check('selection artwork and enabled action',visible11(image12(b,'Celestial')) and
          widget(ui(b),u.Button,'LockHeroButton').get_is_enabled())
    capture(b,1)
    yield .15

def look12(server,clients,pcs):
    b,r=pcs['Blue'],pcs['Red']
    x,z=heroes(server)
    check('two clients one dedicated authority',x.has_authority() and len(clients)==2 and
          not units(server,indicator) and all(not p.has_authority() for p in (b,r)))
    for pc in (b,r):
        yield from resize12(pc)
        length=prop(prop(pc.get_view_target(),'camera_boom'),'target_arm_length')
        quick=widget(ui(pc),u.Button,'QuickBuyButton')
        slot=prop(quick,'slot')
        check('initial max zoom and left-mid quick buy '+side(pc.get_controlled_pawn()),
              near(length,2100) and abs(slot.get_position().y)<2 and slot.get_position().x<80 and
              near(prop(slot.get_anchors(),'minimum').y,.5) and visible11(quick) and visible11(image12(pc,'NextIcon')),length)
        team=pc.get_controlled_pawn().get_team_tag()
        sign=1 if pc==b else -1
        for wx,wy in [(-5500,0),(-3400,0),(-1720,0),(0,0),(1720,0),(3400,0),(5500,0),
                      (-680,890),(680,890),(-680,-890),(680,-890)]:
            uv=chart(pc).world_to_minimap_uv(u.Vector(wx,wy,0),team)
            check('terrain landmark '+str((wx,wy,sign)),near(uv.x,.5+sign*(wx+wy)/15700,.00001)
                  and near(uv.y,.5+sign*(wy-wx)/15700,.00001),str(uv))
        capture(pc,2 if pc==b else 'P12_02_Red')
        yield .16
    mov=b.get_component_by_class(cls('ClickMoveComponent'))
    cam=b.get_component_by_class(cls('CameraControlComponent'))
    rig=b.get_view_target()
    goto(x,-980,355)
    yield .52
    def pointer(action,wx):
        uv=chart(b).world_to_minimap_uv(u.Vector(wx,355,0),x.get_team_tag())
        assert u.MobaAnimTools.map_pointer(chart(b),uv,action),action
    pointer('Down',-420)
    yield .17
    pointer('Drag',170)
    yield .43
    check('drag pans without unlock',prop(cam,'minimap_peeking') and abs(pos(rig).x-170)<12,str(pos(rig)))
    before=pos(x)
    assert aim(b,u.Vector(-250,355,0))
    yield .1
    pointer('Move',170)
    yield .47
    goal=mov.projected_destination()
    check('right click during drag moves on server',prop(cam,'minimap_peeking') and
          norm11(pos(x)-before)>65 and norm11(pos(x)-goal)<norm11(before-goal),(str(pos(x)),str(goal)))
    capture(b,'P12_02_Drag')
    pointer('Release',170)
    yield .66
    check('automatic camera return',not prop(cam,'minimap_peeking') and norm11(pos(rig)-pos(b.get_controlled_pawn()))<68,
          str(pos(rig)))
    key11(b,'Y',True)
    yield .12
    key11(b,'Y',False)
    yield .16
    pointer('Down',920)
    yield .5
    pointer('Release',920)
    yield .4
    check('Y remains free on release',abs(pos(rig).x-920)<15,str(pos(rig)))
    press(b,'RecenterCamera')
    yield .3
    cost=int(str(text12(b,'NextItem').get_text()))
    start=gold(b)
    press_button(b,'QuickBuyButton')
    yield .45
    check('left-edge purchase confirmed by server',start-cost<=gold(b)<start-cost+15,(start,cost,gold(b)))

    # Sample the live art as well as the pre-spawn timer in the opening frames.
    goto(x,-460,360)
    yield from waitfor(lambda:bool(markers(b,'Unit.Neutral.Crab')),20)
    crabs=markers(b,'Unit.Neutral.Crab')
    check('live crab art after spawn',bool(crabs) and
          prop(chart(b),'crab_icon').get_name()=='T_MapIcon_Crab',str(len(crabs)))
    start_uv=prop(crabs[0],'uv')
    yield .84
    live=markers(b,'Unit.Neutral.Crab')
    assert live
    moved=prop(live[0],'uv')
    check('crab marker follows patrol',math.hypot(moved.x-start_uv.x,moved.y-start_uv.y)>.003,(str(start_uv),str(moved)))
    capture(b,'P12_02_Crab')
    yield .22

def aim12(server,clients,pcs,h,index):
    x,z,b,r=yield from show9(server,clients,pcs,310,2100)
    goto(z,5200,0)
    parts=units(b,indicator)[0]
    local_parts=parts.get_components_by_class(u.StaticMeshComponent)
    landing={name+suffix for name in ('LandingPath','LandingRing') for suffix in ('','_Outline')}
    check('local mesh only '+h,len(local_parts)==24 and landing<={p.get_name() for p in local_parts} and
          not parts.get_components_by_class(u.DecalComponent) and not units(server,indicator))
    for structure,coord,frame in [(T,-1720,index),(N,-3400,'P12_03_Crystal_'+h)]:
        building=structs(b,structure,'Blue')
        for a in (building,b.get_controlled_pawn()):
            check('non-deck rejects decals '+a.get_name(),not any(prop(c,'receives_decals') for c in a.get_components_by_class(u.MeshComponent)))
        goto(x,coord-315,0)
        yield from clear(x,'Q')
        yield .21
        point=u.Vector(coord+440,0,4)
        yield from hold(b,'SkillQ',point,.33)
        activeparts={d.get_name():d for d in parts.get_components_by_class(u.StaticMeshComponent) if d.is_visible()}
        check('main and outline '+str(frame),{'AimShape','AimShape_Outline','OuterRange','OuterRange_Outline'}<=activeparts.keys(),
              str(list(activeparts)))
        for name in ('OuterRange','AimShape'):
            main,rim=activeparts[name],activeparts[name+'_Outline']
            p=main.get_world_location()
            rot=main.get_world_rotation()
            check('horizontal mesh '+h+' '+name,near(p.z,2.5,.25) and near(rot.pitch,0) and near(rot.roll,0)
                  and (p-rim.get_world_location()).length()<.01 and not prop(main,'cast_shadow') and
                  main.get_collision_enabled()==u.CollisionEnabled.NO_COLLISION and
                  prop(main,'static_mesh').get_name()=='Plane' and not prop(main,'receives_decals'),str(p))
        dim=activeparts['AimShape'].get_material(0)
        width=dim.get_scalar_parameter_value('WidthCm')
        length=dim.get_scalar_parameter_value('LengthCm')
        check('aim covers structure '+h,abs(activeparts['AimShape'].get_world_location().x-coord)<length/2 and
              near(activeparts['AimShape'].get_world_scale().x*100,length,.1) and
              near(activeparts['AimShape'].get_world_scale().y*100,width,.1),(width,length))
        capture(b,frame)
        yield 1.41
    isolate_duel(server)
    goto(x,-430,385)
    goto(z,-105,385)
    if h=='LiuEr':qa(x,'Energy',0)
    yield from clear(x,'Q')
    yield .35
    return x,z,b,r


def monkey12(server,clients,pcs):
    x,z,b,r=yield from aim12(server,clients,pcs,'LiuEr',4)
    zoom(b,1500)
    own=b.get_controlled_pawn()
    mesh=prop(own,'mesh')
    tips=['weapon_B_r','weapon_C_r','weapon_D_r','weapon_B_front_r']
    assert all(mesh.does_socket_exist(t) for t in tips)
    def reach():
        return max((mesh.get_socket_location(t)-pos(own)).length() for t in tips)
    for k in 'QW':
        goto(x,-430,385)
        goto(z,-105,385)
        yield from clear(x,k)
        events(z,True)
        yield from hold(b,'Skill'+k,u.Vector(-215,385,8) if k=='W' else around(x,600,0),.39)
        if k=='W':
            mat=layers(b)['AimShape']
            check('live charge fill',0<mat.get_scalar_parameter_value('Charge')<=1)
        elapsed=now(server)
        sampled=[]
        snapped=False
        while now(server)<elapsed+1.05:
            sampled.append(reach())
            if not snapped and now(server)-elapsed>=(.19 if k=='Q' else .27):
                capture(b,'P12_04_LiuEr_'+k)
                snapped=True
            yield 0
        check('bounded staff through '+k,snapped and len(sampled)>6 and max(sampled)<400,(len(sampled),max(sampled)))
        check('contact '+k+' exactly once',len(events(z))==1,events(z))
        yield .54
    goto(x,-300,-395)
    goto(z,120,-395)
    qa(x,'Energy',60)
    yield .61
    events(z,True)
    start=pos(x)
    yield from cast(b,'A',z,0)
    peak=0
    jumped=False
    extent=[]
    end=now(server)+.83
    while now(server)<end:
        extent.append(reach())
        if pos(own).z>198 and not jumped:
            jumped=True
            press(b,'StopMove')  # Clear the continuing A order, not the running leap.
            yield .044
            capture(b,'P12_04_LiuEr_Leap')
        peak=max(peak,pos(x).z)
        yield 0
    check('bounded staff through leap',jumped and len(extent)>6 and max(extent)<400,(len(extent),max(extent)))
    check('enhanced leap single impact and landing',peak>210 and norm11(pos(x)-start)>190 and
          len(events(z))==1 and events(z)[0]>=135,(peak,events(z)))
    goto(x,-850,-440)
    goto(z,-430,-440)
    zoom(b,1950)
    qa(x,'Energy',60)
    yield .49
    events(z,True)
    yield from cast(b,'E',z,0)
    air=False
    offsets=[]
    rig=b.get_view_target()
    end=now(server)+1.05
    while now(server)<end:
        delta=prop(rig,'impact_offset')
        fov=prop(rig,'impact_fov')
        if abs(fov)>.01:
            offsets.append((norm11(delta),fov,delta.z))
        if tagged(z,'State.CrowdControl.Airborne') and pos(z).z>160 and prop(anim12(heroes(b)[1]),'airborne') and not air:
            capture(b,6)
            air=True
        yield 0
    check('live airborne graph and hit',air and len(events(z))==1 and near(events(z)[0],504),events(z))
    check('XY and FOV pulse then reset',len(offsets)>2 and max(q[0] for q in offsets)>16
          and min(q[1] for q in offsets)<-1.1 and all(q[2]==0 for q in offsets) and
          prop(rig,'impact_offset').length()<.01 and prop(rig,'impact_fov')==0,offsets[:4])
    # Sample the hit from the victim window as well.
    yield from resize12(r)
    yield from clear(x,'E')
    goto(x,-800,395)
    goto(z,-470,395)
    qa(x,'Energy',60)
    yield .36
    yield from cast(b,'E',z,0)
    yield from waitfor(lambda:prop(anim12(r.get_controlled_pawn()),'airborne'),.97)
    yield .15
    check('victim airborne in second viewport',prop(anim12(r.get_controlled_pawn()),'airborne'))
    capture(r,'P12_04_LiuEr_Airborne')
    yield .25

def sea12(server,clients,pcs):
    x,z,b,r=yield from aim12(server,clients,pcs,'Hainuo',3)
    own=b.get_controlled_pawn()
    mesh=prop(own,'mesh')
    anim=anim12(own)
    zoom(b,1430)
    goto(x,-780,365)
    goto(z,150,365)
    yield .56
    assert aim(b,u.Vector(-215,365,5))
    yield .1
    press(b,'Move')
    yield from waitfor(lambda:prop(anim,'run_pose'),.75)
    check('ranged hovering locomotion',prop(anim,'ranged_form') and prop(anim,'run_pose'))
    capture(b,'P12_04_Hainuo_Hover')
    key11(b,'S',True)
    yield .11
    key11(b,'S',False)
    yield .4
    goto(x,-425,390)
    goto(z,-135,390)
    yield .48
    yield from cast(b,'W',z,.24)
    capture(b,'P12_04_Hainuo_Dash')
    yield .61
    check('melee form and cloth after travel',not prop(anim,'ranged_form') and form(x,True) and
          not prop(mesh,'disable_cloth_simulation') and near(prop(mesh,'cloth_blend_weight'),1))
    assert aim(b,around(own,-520,35))
    yield .12
    press(b,'Move')
    yield from waitfor(lambda:prop(anim,'run_pose'),.85)
    check('grounded melee locomotion',prop(anim,'run_pose') and not prop(anim,'airborne'))
    capture(b,'P12_04_Hainuo_Ground')
    yield .24

def volt12(server,clients,pcs):
    x,z,b,r=yield from aim12(server,clients,pcs,'Milady',5)
    zoom(b,1590)
    anim=anim12(b.get_controlled_pawn())
    before=prop(anim,'arm_motion').pitch
    yield from cast(b,'Q',around(x,720,0),.24)
    capture(b,'P12_04_Milady_Q')
    yield from waitfor(lambda:len(drones(server))==1,.53)
    check('dynamic arm and missile',len(drones(server))==1 and abs(prop(anim,'arm_motion').pitch-before)>2)
    yield .96
    goto(z,-130,385)
    yield .27
    yield from cast(b,'W',z,.39)
    capture(b,'P12_04_Milady_W')
    yield .78
    check('single cast deploy',len(mechs(server))>=1)
    yield from cast(b,'E',z,.36)
    capture(b,'P12_04_Milady_E')
    yield .35
    check('overload contact',ult(z))
    yield .21

def auto12(server,clients,pcs):
    b,r=pcs['Blue'],pcs['Red']
    yield from resize12(b)
    check('default auto attack enabled',all(prop(pc.get_component_by_class(cls('ClickMoveComponent')),'auto_attack') for pc in (b,r)))
    x,z=heroes(server)
    qa(z,'MaxHealth',9000)
    qa(z,'Health',9000)
    # Both units are visible to one another inside the very same bush.
    goto(x,-815,890)
    goto(z,-535,890)
    yield .69
    isolate_duel(server)
    bush='State.InBush'
    check('same bush both clients and server',all(tagged(hero,bush) for hero in (x,z,b.get_controlled_pawn(),r.get_controlled_pawn())))
    events(z,True)
    yield 1.58
    check('no auto damage in bush',not events(z) and probe(x,'A').y<=0 and tagged(x,bush),events(z))
    capture(b,'P12_05_Bush')
    goto(x,-535,354)
    goto(z,-180,354)
    events(z,True)
    yield from waitfor(lambda:bool(events(z)),2.1)
    check('idle hero automatically damages visible enemy on server',not tagged(x,bush) and events(z) and hp(z)<9000,events(z))
    capture(b,'P12_05_Attack')
    yield .21
    dmg(z,x,50000)
    yield .58
    user=b.get_controlled_pawn()
    overhead=user.get_component_by_class(u.WidgetComponent)
    check('death hides overhead and plays death pose',x.is_dead() and not overhead.is_visible() and prop(anim12(user),'dead'))
    def countdown():
        return [str(text12(b,n).get_text()) for n in ('RespawnCountdown','PortraitSeconds')]
    seconds=countdown()
    check('matching banner and portrait timers',seconds[0].isdigit() and int(seconds[0])>0 and seconds[0]==seconds[1]
          and visible11(image12(b,'DeathBanner')) and prop(image12(b,'HeroPortrait'),'color_and_opacity').r<.3,seconds)
    capture(b,7)
    yield 1.09
    check('both counters decreasing',len(set(countdown()))==1 and countdown()[0]!=seconds[0],countdown())
    yield from waitfor(lambda:not x.is_dead(),14)
    yield .72
    check('revived overhead, face and clean HUD',not x.is_dead() and overhead.is_visible() and
          prop(image12(b,'HeroPortrait'),'color_and_opacity').r>.98 and
          not visible11(image12(b,'DeathBanner')) and not visible11(text12(b,'PortraitSeconds')))
    capture(b,'P12_05_Revived')
    yield .18
