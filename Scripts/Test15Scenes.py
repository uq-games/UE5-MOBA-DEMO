"""Use actual two-client actions. Only the synchronized five-hit stress burst uses the editor probe."""
audio=u.MobaAudioTools
def server_silent(h):
    count=audio.world_components(h)
    check('dedicated server has zero audio components',count==0,count)

def pole15(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,430,1720)
    yield from hold(b,'SkillW',around(x,285,0),.52)
    check('held on staff',tagged(x,'State.Ability.LiuErWCharging'))
    mesh=prop(b.get_controlled_pawn(),'mesh')
    check('held pose uses skinned cape',prop(mesh,'cloth_blend_weight')==0)
    capture(b,1)
    server_silent(x)
    yield .54
    check('dismount restores simulated cloth',prop(mesh,'cloth_blend_weight')==1)
    # Exercise the persistent order through one follow-up swing. Stop before
    # the next swing can claim the input window used to measure the E cue.
    yield from cast(b,'A',z,0)
    yield from waitfor(lambda:len(events(z))>=3,1.1)
    press(b,'StopMove')
    yield .16
    yield from cast(b,'E',z,.88)
    hits=events(z)
    check('vault enhanced attack and pillar',len(hits)==4 and near(hits[0],260) and
          near(hits[1],135) and near(hits[2],60) and hits[3]>300,hits)
    b.server_purchase_item('Item_IronSword')
    yield .36
    goto(x,-815,890)
    yield .55
    check('entered bush',tagged(x,'State.InBush'))
    goto(x,-640,365)
    yield .55
    check('left bush',not tagged(x,'State.InBush'))
    server_silent(x)
    qa(x,'MaxHealth',9000)
    qa(x,'Health',9000)
    for kind in [T,N]:
        building=structs(server,kind,'Red')
        goto(x,pos(building).x,530)
        yield from waitfor(lambda:building.get_locked_target()==x,1.6)
        check('structure locked hero',building.get_locked_target()==x,building)
        yield .88
        server_silent(x)

def spear15(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,735,1850)
    command(b,'SpawnWave')
    yield from waitfor(lambda:any(side(a)=='Red' for a in units(server,M)),6)
    creep=next(a for a in units(server,M) if side(a)=='Red')
    creep.get_component_by_class(u.CharacterMovementComponent).disable_movement()
    goto(creep,-40,425)
    qa(creep,'MaxHealth',2600)
    qa(creep,'Health',2600)
    yield .48
    for volley in range(2):
        if volley:yield from clear(x,'Q')
        prior=(hp(creep),hp(z))
        yield from cast(b,'Q',z,1.08)
        check('spear penetrated two targets',hp(creep)<prior[0] and hp(z)<prior[1],prior)
        server_silent(x)

    goto(creep,-800,0)
    yield .2
    yield from cast(b,'W',z,.82)
    check('form switched with active anchor',tagged(x,'State.Form.Melee') and bool(volumes(b,'Anchor')))
    yield from cast(b,'A',z,.69)
    yield from cast(b,'E',z,.7)
    check('dome bed active',audio.active_voices(b,'Stardust')==1)
    yield 1.27
    check('dome bed retired',audio.active_voices(b,'Stardust')==0)
    server_silent(x)

def volt15(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,520,1730)
    yield from hold(b,'SkillQ',around(x,880,0),.37)
    yield .43
    yield from cast(b,'Q',around(x,880,0),.01)
    yield from waitfor(lambda:volumes(b,'Merge'),1.8)
    check('drone split and merge',len(volumes(b,'Merge'))==1)
    yield .51
    # Use the three stocked W casts before spending any charges on other events.
    goto(z,4100,-480)
    for j in range(3):
        yield from clear(x,'W')
        yield from cast(b,'W',around(x,-90-j*105,40),.61)
    yield .46
    bots=mechs(b)
    check('five replicated live mechs',len(bots)==5,len(bots))
    submitted=audio.swarm_volley(bots)
    active=audio.active_voices(b,'MechHit')
    check('five submissions limited by shared swarm concurrency',submitted==5 and 0<active<=3,(submitted,active))
    yield .3
    check('swarm voices retired',audio.active_voices(b,'MechHit')==0)
    server_silent(x)
    goto(z,pos(x).x+520,425)
    yield .44
    yield from cast(b,'E',z,.02)
    yield from waitfor(lambda:volumes(b,'Field'),1.2)
    yield .27
    check('charge attached to beacon',audio.active_voices(b,'Charge')==1)
    server_silent(x)
    yield from cast(b,'A',z,.48)
    yield from waitfor(lambda:volumes(b,'Implode'),3.1)
    check('field imploded',bool(volumes(b,'Implode')))
    yield .48
    check('charge retired',audio.active_voices(b,'Charge')==0)
    server_silent(x)
