"""Sample the rendered owner's current montage and sockets every PIE tick."""
scripts=folder
exec((folder/'Actions16.py').read_text(encoding='utf8'))

def swing16(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,170,1490)
    own=b.get_controlled_pawn()
    enemy_view=heroes(r)[0]
    anim=anim12(own)
    mesh=prop(own,'mesh')
    check('two clients one authority',len(clients)==2 and x.has_authority() and not own.has_authority())
    # Compare the initial render with the same swing after a full basic cycle.
    # Both contacts are saved. Keep the real input order and guard against extra hits.
    goto(x,-68,189)
    goto(z,68,291)
    yield .46
    events(z,True)
    for letter in 'ABC':
        yield from cast(b,'A',z,0)
        yield .09
        press(b,'StopMove')
        yield from waitfor(lambda:bool(events(z)),.5)
        if letter=='A':
            yield 0
            capture(b,'P16_FirstContact')
        yield .9
        check('initial swing '+letter,len(events(z))==1 and near(events(z)[0],60),events(z))
        events(z,True)
    results={}
    def playing(a,name):
        m=a.get_current_active_montage()
        return m if m and m.get_name()==name else None
    def inspect_staff():
        staff,=units(b,cls('GoldenStaffActor'))
        part,=staff.get_components_by_class(u.StaticMeshComponent)
        assert not units(server,cls('GoldenStaffActor'))
        assert prop(part,'static_mesh').get_name()=='SM_CinnabarStaff' and part.get_material(0).get_name()=='M_CinnabarStaff'
        assert not part.is_collision_enabled()
        return staff
    def location(bone):
        p=mesh.get_socket_transform(bone,u.RelativeTransformSpace.RTS_COMPONENT).translation
        return [p.x,p.y,p.z]
    for key,button,d,wind,follow in [
            ('AttackA','BasicAttack',170,.073,.374),('AttackB','BasicAttack',170,.102,.385),
            ('AttackC','BasicAttack',170,.114,.38),('Cleave','SkillQ',325,.085,.38),
            ('Leap','BasicAttack',420,.148,.505),('Advance','SkillW',430,.15,.575),
            ('Pillar','SkillE',320,.095,.575)]:
        cfg=actions16[key]
        name='AM12_LiuEr_'+key
        isolate_duel(server)
        # View the drop side-on. Keep the two silhouettes separated on the game camera.
        dx,dy=.8,.6
        zoom(b,1720 if key in ('Leap','Pillar') else 1490)
        goto(x,-d*dx/2,240-d*dy/2)
        goto(z,d*dx/2,240+d*dy/2)
        if key in ('Leap','Pillar'):qa(x,'Energy',60)
        yield .46
        if key=='Advance':
            yield from hold(b,button,around(x,260*dx,260*dy),.52)
            assert playing(anim,'AM12_LiuEr_Charge')
            pole=inspect_staff()
            cap=pos(pole)+u.Vector(0,0,644*pole.get_actor_scale3d().z)
            for foot in ('ball_l','ball_r'):
                delta=mesh.get_socket_location(foot)-cap
                assert abs(delta.z)<13 and norm11(delta)<19,delta
            capture(b,'P16_Charge')
        else:
            assert aim(b,pos(z))
            yield .12
        events(z,True)
        start=now(server)
        if key!='Advance':castat(b,button,z)
        shots=[('Windup',wind),('Impact',cfg['strike']+(.018 if key in ('Leap','Advance','Pillar') else .006)),('Follow',follow)]
        frames,ground=[],[]
        first=None
        moving=key in ('Leap','Advance')
        stopped=remote=False
        world_reach=0
        high=None
        while now(server)-start<1.12:
            yield 0
            elapsed=now(server)-start
            m=playing(anim,name)
            if moving and events(z) and len(ground)<10:
                ground.append([prop(anim12(a),'airborne') for a in (x,own,enemy_view)])
            remote=remote or bool(playing(anim12(enemy_view),name))
            if not m:continue
            if first is None:first=elapsed
            t=anim.montage_get_position(m)
            if not stopped and button=='BasicAttack' and t>.085:
                press(b,'StopMove')
                stopped=True
            f={bone:location(bone) for bone in tips16+['weapon_r','hand_r']}
            reach,v=max(((mesh.get_socket_location(v)-pos(own)).length(),v) for v in tips16)
            if reach>world_reach:
                world_reach=reach
                high=(v,t,f[v],str(mesh.get_socket_location(v)-pos(own)),str(mesh.get_world_location()-pos(own)),str(mesh.get_world_scale()))
            frames.append(dict(f,t=t))
            if shots and t>=shots[0][1]-.004 and (shots[0][0]!='Impact' or events(z)):
                phase,goal=shots.pop(0)
                capture(b,'P16_'+key+'_'+phase)
                u.log(f'P16 FRAME {key} {phase} target={goal:.4f} sample={t:.4f}')
        if key=='Pillar':
            giant=inspect_staff()
            check('giant rim at planted grip',135<norm11(pos(giant)-pos(own))<155 and not units(server,cls('GoldenStaffActor')))
        u.log('P16 MAX '+key+' '+str(high))
        check(key+' cloth simulation restored',not prop(mesh,'disable_cloth_simulation'))
        hits=events(z)
        u.log(f'P16 INPUT {key} first={first} frames={len(frames)} hits={hits} remaining={shots} remote={remote}')
        assert len(frames)>10 and not shots,(key,frames[:1])
        data=measure16(key,frames)
        data.update(first=first,frames=len(frames),world_reach=world_reach,ground=ground,
                    backsteps=sum(j['t']+.0001<i['t'] for i,j in zip(frames,frames[1:])))
        results[key]=data
        u.log('P16 LIVE '+key+' '+json.dumps(data))
        check(key+' single authoritative hit',len(hits)==1 and hits[0]>0,hits)
        check(key+' strike peak',data['error']<=.03 and data['excursion']>25,data)
        check(key+' bounded in mesh and world',max(data['reach'],world_reach)<data['limit'],world_reach)
        if moving:
            check(key+' grounded on all three for ten frames',len(ground)==10 and not any(map(any,ground)),ground)
            check(key+' replicated to simulated proxy',remote)
        if key=='Leap':
            check('predicted first frame and no restart',first<.06 and data['backsteps']==0,first)
    (path16/'Live16.json').write_text(json.dumps(results,indent=2))
