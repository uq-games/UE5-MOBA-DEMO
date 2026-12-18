"""Keep camera decisions and cast points identical across all comparisons."""
import json, math

def camera19(pc,distance,portrait=False):
    arm=prop(pc.get_view_target(),'camera_boom')
    if 'boom19' not in state:
        base=prop(arm,'relative_rotation')
        state['boom19']=u.Rotator(roll=base.roll,yaw=base.yaw,pitch=base.pitch)
    arm.set_editor_property('target_offset',u.Vector(0,0,48 if portrait else 0))
    arm.set_relative_rotation(u.Rotator(pitch=-18,yaw=(-104 if case=='queen19' else -127),roll=0) if portrait else state['boom19'],False,True)
    zoom(pc,distance)

def start19(server,clients,pcs,distance,arm):
    x,z,b,r=yield from show9(server,clients,pcs,distance,arm)
    state['ready19']=True
    server19(server,case+' start')
    owner=b.get_controlled_pawn()
    check(case+' dedicated match and two clients',len(clients)==2 and x.has_authority() and not owner.has_authority())
    return x,z,b,r,owner

def vec19(p):return [round(q,3) for q in (p.x,p.y,p.z)]
def photo19(pc,title):
    pawn=pc.get_controlled_pawn()
    anim=anim12(pawn)
    m=anim.get_current_active_montage()
    arm=prop(pc.get_view_target(),'camera_boom')
    data=dict(title=title,at=round(now(state['server']),4),subject=vec19(pos(pawn)),
              distance=prop(arm,'target_arm_length'),boom=[round(getattr(prop(arm,'relative_rotation'),q),3) for q in ['pitch','yaw','roll']],
              camera=vec19(prop(pc,'player_camera_manager').get_camera_location()),
              montage=m.get_name() if m else '-',time=round(anim.montage_get_position(m),5) if m else 0)
    mesh=prop(pawn,'mesh')
    if case!='swing19':
        for bone in ('hand_r','hand_l','index_01_r','middle_01_r','pinky_01_r'):
            if mesh.does_socket_exist(bone):data[bone]=vec19(mesh.get_socket_location(bone)-pos(pawn))
        grip=parts19(pawn)['HandGrip']
        p=grip.get_world_location()
        data['staff']=vec19(p-pos(pawn))
        data['rootToHand']=round((p-mesh.get_socket_location('hand_r')).length(),3)
        data['axis']=vec19(grip.get_up_vector())
    data['arcs']=[str(prop(a,'tags')[0]) for a in units(pc,stroke19)]
    data['layers']={str(k):counts(pc,k) for a in units(pc,volume_class) for k in prop(a,'tags')}
    data['echoes']=len(units(pc,echo19))
    data['lod']=mesh.get_predicted_lod_level()
    u.log('P19 TRACE '+json.dumps(data,ensure_ascii=False))
    server19(state['server'],title)
    capture.photos[title]=data
    capture(pc,'P19'+(title if title.startswith('D_') else '_'+title))

def until19(predicate,limit,reason):
    yield from waitfor(predicate,limit)
    assert predicate(),(case,reason)
def face19(x,y,z,dist,dx=.8,dy=.6):
    goto(x,-dx*dist*.5,y-dy*dist*.5)
    goto(z,dx*dist*.5,y+dy*dist*.5)

def style19(own,melee):
    p=parts19(own)
    charge=p['HandGrip'].get_material(0).get_scalar_parameter_value('Charge')
    check('same staff and exclusive form '+str(melee),p['FateEdge'].is_visible()==melee and
          p['FocusCrystal'].is_visible()!=melee and p['StarDial'].is_visible()!=melee and
          charge==int(melee) and p['HandGrip']==state['shaft19'],charge)

def ember19(own,level):
    p=parts19(own)
    ends=[p[k] for k in ('EmberFront','EmberRear')]
    power=[c.get_material(0).get_scalar_parameter_value('Power') for c in ends]
    check('two ember sockets level '+str(level),all(c.is_visible()==(level>0) for c in ends)
          and power==[level,level],power)

def clearStage19(server):
    isolate_duel(server)
    for i,npc in enumerate(units(server,cls('NeutralCreepCharacter'))):
        npc.get_component_by_class(u.CharacterMovementComponent).disable_movement()
        goto(npc,-2820-180*i,15)

def flight19(label):
    state.setdefault('flights19',[]).append(label)

def oceanShots19(server,clients,pcs):
    x,z,b,r,own=yield from start19(server,clients,pcs,755,1530)
    camera19(b,570,True)
    yield .55
    state['shaft19']=parts19(own)['HandGrip']
    style19(own,False)
    plate19(b,own,'01_RangedGrip')
    photo19(b,'01_RangedGrip')
    goto(z,1090,360)
    camera19(b,990)
    yield .28
    assert aim(b,around(x,390,130))
    yield .1
    press(b,'Move')
    yield from until19(lambda:prop(anim12(own),'run_pose'),.85,'hover')
    yield .17
    photo19(b,'02_Hover')
    press(b,'StopMove')
    yield .24
    face19(x,280,z,510)
    camera19(b,1320)
    yield .42
    yield from single_basic(b,z,.384)
    photo19(b,'03_RangedAttack')
    yield .73
    check('ranged attack connects',bool(events(z)),events(z))
    events(z,True)
    face19(x,290,z,800)
    camera19(b,1630)
    yield .5
    yield from cast(b,'Q',z,.27)
    def spears():return [p for p in units(b,P) if 'HainuoSpear' in p.get_class().get_name()]
    yield from until19(lambda:bool(spears()) and dist(spears()[0],own)>270,.35,'spear')
    photo19(b,'04_Spear')
    yield .78
    check('ranged Q marks',bool(events(z)) and tagged(z,'State.Mark.Hainuo'),events(z))
    isolate_duel(server)
    face19(x,325,z,415)
    camera19(b,1360)
    yield .54
    flight19('to foe')
    yield from cast(b,'W',z,.25)
    photo19(b,'05_Traverse')
    yield .11
    photo19(b,'D_Traverse')
    yield .52
    check('traverse changes form',form(x,True) and not prop(anim12(own),'ranged_form'))
    goto(x,-739,265)
    goto(z,10,360)
    camera19(b,558,True)
    yield .57
    style19(own,True)
    plate19(b,own,'06_MeleeGrip')
    photo19(b,'06_MeleeGrip')
    goto(x,206,368)
    goto(z,369.2,490.4)
    camera19(b,1510)
    yield .55
    events(z,True)
    yield from single_basic(b,z,.10)
    yield from until19(lambda:bool(events(z)),.54,'melee contact')
    yield .054
    photo19(b,'07_MeleeAttack')
    yield .74
    events(z,True)
    yield from clear(x,'Q')
    yield from cast(b,'Q',z,.15)
    yield from until19(lambda:bool(events(z)),.55,'blade')
    yield .088
    photo19(b,'08_Blade')
    yield .80
    camera19(b,2610)
    yield .24
    yield from cast(b,'E',z,.69)
    check('domain client only',bool(volumes(b,'Domain')) and not units(server,volume_class))
    photo19(b,'09_Domain')
    yield 1.65

    # The remaining strike variants must be played too. Keep extra views
    # outside the 24-shot camera comparison. The neutral patrol otherwise
    # enters the close-up and takes a second critical hit.
    clearStage19(server)
    goto(z,1290,510)
    goto(x,310,290)
    camera19(b,1230)
    yield .42
    if not form(x,True):
        face19(x,325,z,415)
        yield from clear(x,'W')
        flight19('after rewind')
        yield from cast(b,'W',z,.86)
        goto(z,1290,510)
        goto(x,310,290)
        yield .46
    style19(own,True)
    assert aim(b,around(x,365,56))
    yield .12
    press(b,'Move')
    yield from until19(lambda:prop(anim12(own),'run_pose'),.84,'melee run')
    yield .17
    photo19(b,'D_Run')
    press(b,'StopMove')
    yield .29
    isolate_duel(server)
    goto(x,338,385)
    goto(z,501,507)
    yield .58
    qa(x,'Crit',1.)
    events(z,True)
    yield from single_basic(b,z,.152)
    yield from until19(lambda:bool(events(z)),.55,'critical counter')
    yield .04
    photo19(b,'D_Critical')
    check('close critical',any(a.actor_has_tag('HeavyHit') for a in units(b,stroke19)),events(z))
    qa(x,'Crit',-1.)
    yield .94
    goto(z,1160,410)
    goto(x,-375,320)
    yield from clear(x,'W')
    yield .21
    flight19('away from foe')
    yield from cast(b,'W',around(x,-420,0),.86)
    style19(own,False)
    isolate_duel(server)
    goto(x,196,210)
    goto(z,620,528)
    yield .47
    events(z,True)
    yield from single_basic(b,z,.24)
    yield from until19(lambda:bool(events(z)),1.1,'second spear')
    yield .044
    photo19(b,'D_SpearHit')
    yield .87

def swingShots19(server,clients,pcs):
    x,z,b,r,own=yield from start19(server,clients,pcs,170,1430)
    for key,button,d,arm,late,shot in [
            ('AttackA','BasicAttack',170,1190,.035,'10_StaffA'),
            ('AttackB','BasicAttack',170,1190,.035,'11_StaffB'),
            ('AttackC','BasicAttack',170,1190,.035,'12_StaffC'),
            ('Cleave','SkillQ',325,1600,.087,'14_Cleave'),
            ('Leap','BasicAttack',420,1820,.046,'13_Leap'),
            ('Advance','SkillW',430,1940,.061,'16_Advance'),
            ('Pillar','SkillE',320,2110,.281,'17_Pillar')]:
        isolate_duel(server)
        camera19(b,arm)
        face19(x,240,z,d)
        if key in ('Leap','Pillar'):qa(x,'Energy',60)
        yield .46
        if key in ('Leap','Advance'):flight19(key)
        if key=='Advance':
            yield from hold(b,button,around(x,208,156),.52)
            photo19(b,'15_Charge')
        else:
            assert aim(b,pos(z))
            yield .12
        if key=='Leap':ember19(own,3)
        events(z,True)
        if key!='Advance':castat(b,button,z)
        if button=='BasicAttack':
            yield .095
            press(b,'StopMove')
        if key in ('Advance','Leap'):
            if key=='Leap':yield .092
            else:yield .19
            photo19(b,'D_'+key)
        yield from until19(lambda:bool(events(z)),.83,'impact '+key)
        yield late
        photo19(b,shot)
        yield .97
        check(key+' single contact',len(events(z))==1 and events(z)[0]>0,events(z))

    yield from until19(lambda:not tagged(x,'State.Buff.LiuErEnhancedAttack'),6.,'end buff')
    clearStage19(server)
    camera19(b,920)
    face19(x,325,z,520)
    yield .7
    for value in (0,30,60):
        qa(x,'Energy',value)
        yield .22
        ember19(own,value//30)
        photo19(b,'D_Heat'+str(value))
    yield .3

def queenShots19(server,clients,pcs):
    x,z,b,r,own=yield from start19(server,clients,pcs,510,1460)
    camera19(b,603,True)
    yield .47
    plate19(b,own,'18_Scepter')
    photo19(b,'18_Scepter')
    camera19(b,1270)
    face19(x,310,z,483)
    yield .47
    yield from single_basic(b,z,.307)
    photo19(b,'19_Pulse')
    yield .121
    photo19(b,'D_Pulse')
    yield .709
    check('pulse hits',bool(events(z)),events(z))
    events(z,True)
    camera19(b,1490)
    face19(x,270,z,530)
    yield .49
    yield from cast(b,'Q',around(x,704,528),.27)
    yield from until19(lambda:bool(drones(b)),.52,'launch')
    yield .22
    photo19(b,'20_Laser')
    yield from cast(b,'Q',around(x,704,528),.01)
    yield from until19(lambda:len(drones(server))==2,.46,'split')
    yield from until19(lambda:len(drones(b))==2,.32,'client split')
    yield .068
    photo19(b,'D_Split')
    camera19(b,2050)
    yield from until19(lambda:volumes(b,'Merge'),1.75,'merge')
    yield .093
    photo19(b,'D_Merge')
    yield .327
    isolate_duel(server)
    camera19(b,1710)
    yield from cast(b,'W',around(x,208,44),.03)
    yield from until19(lambda:volumes(b,'Drop'),.63,'drop')
    yield .175
    photo19(b,'21_Drop')
    yield .67
    isolate_duel(server)
    check('mechanical pair',len(mechs(server))==2)
    yield from cast(b,'E',z,.03)
    yield from until19(lambda:volumes(b,'Field'),1.2,'field')
    camera19(b,935)
    arm=prop(b.get_view_target(),'camera_boom')
    arm.set_editor_property('target_offset',u.Vector(255,190,24))
    arm.set_relative_rotation(u.Rotator(pitch=-27,yaw=-85,roll=0),False,True)
    yield .14
    check('magnetic lock',ult(z) and any(tagged(a,'State.Buff.MechFrenzy') for a in mechs(server)))
    photo19(b,'22_Frenzy')
    camera19(b,1650)
    yield .44
    yield from single_basic(b,z,1.18)
    photo19(b,'23_Field')
    yield from until19(lambda:volumes(b,'Implode'),2.14,'implode')
    yield .129
    photo19(b,'24_Implode')
    yield .31
    photo19(b,'D_Release')
    yield .63
    check('shock clears',not volumes(b,'Field') and not volumes(b,'Implode'))

    clearStage19(server)
    face19(x,310,z,490)
    camera19(b,1370)
    yield .54
    yield from single_basic(b,z,.346)
    photo19(b,'D_CommandC')
    yield .84
