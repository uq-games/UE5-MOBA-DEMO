"""Owning client input, live client transforms and authoritative contacts."""
exec((folder/'Moba13Spear.py').read_text(encoding='utf8'))
volume_class=cls('VolumeFX')
def volumes(w,key):
    return [a for a in units(w,volume_class) if a.actor_has_tag(key) and not prop(a,'hidden')]
def instances(w,key):
    return {str(t):c for a in volumes(w,key) for c in a.get_components_by_class(u.InstancedStaticMeshComponent)
            if c.is_visible() and c.get_instance_count() for t in prop(c,'component_tags')}
def counts(w,key):
    return {k:c.get_instance_count() for k,c in instances(w,key).items()}
def draft10(b,h):
    if case!='pole13':return
    yield from resize12(b)
    labels=[str(text12(b,n).get_text()) for n in ('SkillName0W','SkillHint0W','SkillName0E','SkillHint0E','HeroDetails')]
    check('new draft card and detail',all(k in ' '.join(labels) for k in ('冲霄撼岳','立棍跃砸','擎天金箍','震地击飞')) and
          all(k not in ' '.join(labels) for k in ('十方俱焚','化身追击')),labels)
    capture(b,6)
    yield .15

def attack13(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,380,1700)
    mov=b.get_component_by_class(cls('ClickMoveComponent'))
    def swinging():return prop(mov,'idle_attack_active')
    goto(x,-815,890)
    goto(z,-535,890)
    yield .5
    mov.set_editor_property('auto_attack',True)
    events(z,True)
    yield .9
    check('no ambush reveal',tagged(x,'State.InBush') and tagged(z,'State.InBush') and not swinging() and not events(z))
    mov.set_editor_property('auto_attack',False)
    goto(x,-640,365)
    goto(z,-150,365)
    yield .45
    own=b.get_controlled_pawn()
    yield from fire(b,'Move',u.Vector(-330,365,10),.16)
    check('ground move before acquisition',own.get_velocity().length()>150 and not swinging(),str(own.get_velocity()))
    mov.set_editor_property('auto_attack',True)
    yield from waitfor(lambda:own.get_velocity().length()<=85,1.5)
    start=now(b)
    aim(b,pos(z))
    yield from waitfor(swinging,.2)
    elapsed=now(b)-start
    check('stationary acquisition <=120ms',swinging() and elapsed<=.12 and own.get_velocity().length()<=85,elapsed)
    key11(b,'Q',True)
    yield .08
    check('preview preserves windup',swinging() and 'AimShape' in layers(b))
    yield from waitfor(lambda:bool(events(z)),.78)
    values('one ranged basic during preview',events(z),[55,25.8])
    check('preview has not cast Q',probe(x,'Q').y<=0)
    mov.set_editor_property('auto_attack',False)
    key11(b,'Q',False)
    yield 1.15
    check('Q accepted on release during attack recovery',probe(x,'Q').y>0 and tagged(z,'State.Mark.Hainuo'),events(z))
    isolate_duel(server)
    goto(x,-840,361)
    goto(z,70,361)
    yield .48
    events(z,True)
    goal=u.Vector(298,361,12)
    assert aim(b,goal)
    yield .12
    key11(b,'A',True)
    yield .09
    key11(b,'A',False)
    yield from waitfor(swinging,2.3)
    stop=pos(x)
    yield from waitfor(lambda:bool(events(z)),1.15)
    check('A moves then attacks',stop.x>-820 and stop.x<0 and bool(events(z)),(str(stop),events(z)))
    capture(b,1)
    goto(z,2200,425)
    yield from waitfor(lambda:pos(x).x>stop.x+120,2.1)
    check('A resumes original route after target leaves',pos(x).x>stop.x+120,(str(pos(x)),str(mov.projected_destination())))
    press(b,'StopMove')
    yield .25
    check('no dedicated visual actors',not units(server,volume_class))

def sea13(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,735,1850)
    command(b,'SpawnWave')
    yield from waitfor(lambda:any(side(a)=='Red' for a in units(server,M)),6)
    creep=next(a for a in units(server,M) if side(a)=='Red')
    creep.get_component_by_class(u.CharacterMovementComponent).disable_movement()
    goto(creep,-40,425)
    qa(creep,'MaxHealth',2600)
    qa(creep,'Health',2600)
    yield .48
    prior=(hp(creep),hp(z))
    dots={}
    for volley in range(2):
        if volley:yield from clear(x,'Q')
        yield from cast(b,'Q',z,0)
        end=now(server)+1.08
        previous={}
        snapped=False
        while now(server)<end:
            for p in units(b,P):
                typ=next((n for n in ('HainuoSpear','HainuoEcho') if n in p.get_class().get_name()),None)
                if not typ:continue
                body=prop(p,'body')
                point=body.get_world_location()
                if p in previous:
                    step=point-previous[p]
                    if step.length()>2:
                        dot=verify_flight(body,step)
                        dots.setdefault(typ,[]).append(dot)
                        if not volley and not snapped and point.x>135 and volumes(b,'Shards'):
                            capture(b,'P13_02_Pierce')
                            snapped=True
                previous[p]=point
            yield 0
        if not volley:
            check('two marked targets pierced with shard burst',snapped and all(hp(a)<last and tagged(a,'State.Mark.Hainuo')
                for a,last in zip((creep,z),prior)),(snapped,hp(creep),hp(z)))
    for typ in ('HainuoSpear','HainuoEcho'):
        samples=dots.get(typ,[])
        check(typ+' world long axis dot velocity',len(samples)>=2 and min(samples)>.98,(len(samples),min(samples or [0])))
    goto(creep,-800,0)
    yield .2
    yield from cast(b,'W',z,.8)
    anchor=units(server,cls('HainuoAnchor'))[0]
    check('anchor no vision and dual orbits',prop(anchor.get_component_by_class(cls('VisionComponent')),'vision_radius')==0 and
          {'Focus','StarRing','GoldRing'}<=counts(b,'Anchor').keys(),counts(b,'Anchor'))
    capture(b,'P13_02_Anchor')
    yield .3
    mesh=prop(b.get_controlled_pawn(),'mesh')
    base=prop(mesh,'relative_location').z
    yield from cast(b,'E',z,.62)
    dome=instances(b,'Domain')['Dome']
    bounds=prop(dome,'static_mesh').get_bounds()
    matrix=dome.get_instance_transform(0,True)
    size=matrix.scale3d
    check('full dome plus hover',abs(size.x*bounds.box_extent.x-680)<2 and size.z*bounds.box_extent.z>230 and
          prop(mesh,'relative_location').z>base+18,(str(size),prop(mesh,'relative_location').z-base))
    capture(b,2)
    light=instances(b,'Domain')['StaffLight']
    first=light.get_instance_transform(0,True).scale3d.z
    yield .38
    second=light.get_instance_transform(0,True).scale3d.z
    check('staff charge breath',abs(first-second)>.035,(first,second))
    yield .86
    check('rewind cleans dome and pose',not volumes(b,'Domain') and near(prop(mesh,'relative_location').z,base,2) and
          not units(server,volume_class))

def pole13(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,300,1700)
    own=b.get_controlled_pawn()
    mesh=prop(own,'mesh')
    base=prop(mesh,'relative_location').z
    for i,name in enumerate(('AD','AP','Armor','MoveSpeed','Crit')):
        obj=image12(b,'Sigil'+str(i))
        icon=u.WidgetLibrary.get_brush_resource(prop(obj,'brush'))
        check('attribute '+name,visible11(obj) and icon.get_name()=='T_StatIcon_'+name,icon.get_name())
    for k,d in [('W',97),('W',335),('Q',120)]:
        goto(x,-435,355)
        # Put the near victim on the camera-far side. Otherwise its capsule
        # intercepts the cursor ray and legitimately shortens the landing.
        goto(z,-435+d,247 if d==97 else 370)
        qa(x,'Energy',0)
        yield from clear(x,k)
        events(z,True)
        yield from hold(b,'Skill'+k,u.Vector(-215,355,8) if k=='W' else around(x,580,0),.56)
        aimshape=next(c for a in units(b,indicator) if a.get_owner()==b
                      for c in a.get_components_by_class(u.StaticMeshComponent) if c.get_name()=='AimShape')
        middle=norm11(aimshape.get_world_location()-pos(own))
        length=prop(aimshape,'relative_scale3d').x*100
        start=middle-length/2
        offset=0
        if k=='W':
            ring=next(c for c in aimshape.get_owner().get_components_by_class(u.StaticMeshComponent)
                      if c.get_name()=='LandingRing')
            offset=norm11(ring.get_world_location()-pos(own))
            check('W displaced to edge of forward strike',ring.is_visible() and offset>=160,(start,offset))
            along=pos(z)-ring.get_world_location()
            axis=aimshape.get_forward_vector()
            depth=along.x*axis.x+along.y*axis.y
            side_dist=abs(along.x*axis.y-along.y*axis.x)
            check('W target correctly placed relative to landing',side_dist<135 and
                  ((depth<0) if d==97 else (0<depth<length)),(depth,side_dist))
        check('live '+k+' footprint',abs(start-offset)<3 and aimshape.is_visible(),(start,length))
        if k=='W':
            staff=units(b,cls('GoldenStaffActor'))[0]
            height=pos(staff).z+staff.get_actor_scale3d().z*644
            feet=[mesh.get_socket_location(n) for n in ('ball_l','ball_r')]
            errors=[(abs(pt.z-height),norm11(pt-pos(staff))) for pt in feet]
            check('foot sockets touch pole cap',height>200 and all(h<13 and r<19 for h,r in errors) and
                  not units(server,cls('GoldenStaffActor')),(height,errors))
            if d==335:capture(b,3)
        yield .55
        check('server '+k+' contact distance '+str(d),len(events(z))==int(d!=97),events(z))
        if d==335:
            check('vault stun and slow',tagged(z,'State.CrowdControl.Stun') and tagged(z,'State.Debuff.LiuErSunk'))
            capture(b,'P13_04_W_Ridge')
        if k=='Q':capture(b,'P13_04_Q_Ridge')
        ridge=counts(b,'Ridge')
        check('eight ridge rocks '+k,ridge.get('Basalt',0)+ridge.get('Granite',0)==8,ridge)
        yield .85
        check('support removed, lift restored',not units(b,cls('GoldenStaffActor')) and near(prop(mesh,'relative_location').z,base,2))
    capture(b,'P13_06_LeapGuide_Stats')
    yield .25
    goto(z,-110,355)
    yield .25
    yield from cast(b,'E',z,.62)
    rocks=counts(b,'Upheaval')
    check('14 pillars, 24 shards, dust, no server FX',rocks.get('Basalt')==rocks.get('Granite')==7 and
          rocks.get('Debris')==24 and rocks.get('Dust')==26 and not units(server,volume_class),rocks)
    # Capture after the front of the dust wave clears the stone silhouettes.
    yield .21
    capture(b,4)
    yield 1.74
    check('rocks retire',not volumes(b,'Upheaval'))

def volt13(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,520,1730)
    yield from hold(b,'SkillQ',around(x,880,0),.37)
    check('main and faint arrow',{'AimShape','AimShape_Outline'}<=layers(b).keys())
    capture(b,5)
    yield .43
    check('two ion jets',counts(b,'Jets').get('Exhaust')==2,counts(b,'Jets'))
    yield from cast(b,'Q',around(x,880,0),.01)
    yield from waitfor(lambda:volumes(b,'Merge'),1.8)
    check('convergence discharge',len(volumes(b,'Merge'))==1)
    yield .51
    yield from cast(b,'W',around(x,160,-175),0)
    yield from waitfor(lambda:volumes(b,'Drop'),.62)
    yield .12
    check('vertical beam',counts(b,'Drop').get('Column')==1,counts(b,'Drop'))
    capture(b,'P13_05_Airdrop')
    yield .88
    yield from cast(b,'E',z,.02)
    yield from waitfor(lambda:volumes(b,'Field'),1.2)
    yield .35
    rings=counts(b,'Field')
    check('three rings and live arcs',rings.get('GoldRing')==1 and rings.get('IonRing')==2 and
          rings.get('Violet',0)>=16,rings)
    capture(b,'P13_05_Field')
    yield .24
    yield from cast(b,'A',z,.48)
    yield from waitfor(lambda:volumes(b,'Implode'),3.1)
    yield .09
    check('spherical implosion',counts(b,'Implode').get('Singularity')==1 and not units(server,volume_class),counts(b,'Implode'))
    capture(b,'P13_05_Implosion')
    yield .85
    check('field and its pulse retire',not volumes(b,'Field') and not volumes(b,'Implode'))
