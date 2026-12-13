"""Motion sampling is on the authoritative actor. Pictures are taken on the owning client."""
action=cls('ActionFX')
def show9(server,clients,pcs,distance,length):
    x,z,b,r=prepare(server,pcs,distance,425)
    for world in [server,*clients]:G.set_global_time_dilation(world,.32)
    zoom(b,length)
    for _ in range(3):
        u.MobaAnimTools.size_showcase(b)
        yield 0
    u.SystemLibrary.execute_console_command(b,'DisableAllScreenMessages',b)
    yield .58
    return x,z,b,r

def trajectory(x,b,duration,photo,arc=False):
    start=now(state['server'])
    path=[]
    filmed=False
    while now(state['server'])<start+duration:
        p=pos(x)
        path.append((round(p.x),round(p.y),round(p.z)))
        if not filmed and ((arc and p.z>268) or (not arc and abs(path[0][0]-p.x)>20)):
            capture(b,photo)
            filmed=True
        yield 0
    check('multi-frame '+str(photo),len({p[0] for p in path})>=4 and filmed,path[::max(1,len(path)//9)])
    if arc:check('sine arc and landing',max(p[2] for p in path)>260 and path[-1][2]<130)
def sun9(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,210,890)
    yield from cast(b,'Q',z,.1)
    check('no Q before contact',not events(z))
    yield .55
    check('Q at contact',len(events(z))==1 and tagged(x,'State.Buff.LiuErEnhancedAttack'))
    goto(z,pos(x).x+150,425)
    yield .26
    events(z,True)
    yield from cast(b,'A',z,.12)
    yield from trajectory(x,b,.58,3)
    check('enhanced four hits',len(events(z))==4,events(z))
    goto(x,-265,425)
    goto(z,270,425)
    zoom(b,1200)
    yield .36
    yield from hold(b,'SkillW',around(x,425,0),.82)
    anim=prop(b.get_controlled_pawn(),'mesh').get_anim_instance().get_current_active_montage()
    check('pole held past previous timeout',anim and 'Pole' in anim.get_name(),anim)
    press(b,'SkillW')
    capture(b,'PoleLoop')
    yield 0
    yield from trajectory(x,b,.55,4,True)
    yield .63
    goto(x,-155,425)
    goto(z,140,425)
    qa(x,'Energy',60)
    zoom(b,1290)
    yield .4
    yield from cast(b,'E',z,.21)
    check('transient skeletal clones',not prop(b.get_controlled_pawn(),'mesh').is_visible() and any(a.get_component_by_class(u.SkeletalMeshComponent) for a in units(b,action)))
    capture(b,5)
    yield .48
    check('body restored',prop(b.get_controlled_pawn(),'mesh').is_visible())
    yield from trajectory(x,b,.75,'FinalRush')
    yield .64
    press(b,'Recall')
    yield .47
    press(b,'Recall')
    yield .24
    check('cloud active',tagged(x,'State.Ability.CloudRecall') and active(b,'LiuEr_CloudRecall'))
    capture(b,6)
    yield .33

def sea9(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,640,1290)
    yield .7  # The server refreshes the ranged anchor every .5 s.
    anchors=active(b,'Hainuo_Anchor')
    rings=[c for a in anchors for c in a.get_components_by_class(u.StaticMeshComponent)]
    check('close anchor flattened',any(abs(prop(c,'relative_rotation').pitch)<1 and near(c.get_material(0).get_scalar_parameter_value('Opacity'),.3) for c in rings),[(str(prop(c,'relative_rotation')),str(prop(c,'relative_scale3d')),c.get_material(0).get_scalar_parameter_value('Opacity')) for c in rings])
    yield from cast(b,'Q',z,.42)
    check('real spear in flight',any('HainuoSpear' in a.get_class().get_name() and prop(prop(a,'body'),'static_mesh').get_name()=='Hainuo_PrototypeStaff' for a in units(b,P)))
    capture(b,7)
    yield .63
    yield from cast(b,'W',z,.01)
    yield from trajectory(x,b,.4,'PhaseStep')
    check('W reaches melee',form(x,True))
    yield from clear(x,'Q')
    zoom(b,960)
    yield from cast(b,'Q',z,.43)
    check('returning blade entity',bool(units(b,action)))
    capture(b,'ReturningBlade')
    yield .66
    zoom(b,1260)
    yield from cast(b,'E',z,.8)
    check('domain floating loop',tagged(x,'State.Ability.HainuoDomain'))
    capture(b,8)
    yield 1.2

def volt9(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,480,2390)
    bush=next(a for a in units(server,cls('BushVolume')) if prop(a,'bush_id')==1)
    pt=pos(bush)
    goto(x,pt.x-470,pt.y-330)
    goto(z,pt.x+310,pt.y+80)
    yield .46
    yield from hold(b,'SkillQ',pos(z),.41)
    check('18 degree fork',near(layers(b)['AimShape'].get_scalar_parameter_value('SplitSlope'),math.tan(math.radians(18)),.001))
    press(b,'SkillQ')
    capture(b,11)
    yield 2.0
    goto(x,-245,425)
    goto(z,153,690)
    zoom(b,1470)
    yield from clear(x,'Q')
    yield from cast(b,'Q',z,.70)
    yield from cast(b,'W',z,.255)
    yield from waitfor(lambda:len(mechs(b))==2 and units(b,action),.47)
    check('drone beam and activation',bool(drones(b)) and len(mechs(b))==2 and bool(units(b,action)),(len(drones(b)),len(mechs(b)),len(units(b,action))))
    # A mixed additive/absolute montage can inflate the skeleton while leaving the capsule intact.
    def pose_in_bounds():
        pawn=b.get_controlled_pawn()
        mesh=prop(pawn,'mesh')
        head=mesh.get_socket_location('head')
        return (head-pos(pawn)).length() < 235
    check('W model stays on the pawn',pose_in_bounds())
    capture(b,9)
    yield .69
    yield from cast(b,'E',z,.85)
    yield from waitfor(lambda:ult(z))
    check('marked and frenzied',ult(z) and any(tagged(a,'State.Buff.MechFrenzy') for a in mechs(server)))
    check('E model stays on the pawn',pose_in_bounds())
    capture(b,10)
    yield .34
