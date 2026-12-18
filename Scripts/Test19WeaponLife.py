"""Check local-only armament lifetime across relevancy, death, avatar reuse and map travel."""
import unreal as u
from pathlib import Path
import shutil,struct,time,traceback

def held19(world, label, expected):
    # GameplayCueManager can pool the actor, but it must not keep a previous
    # avatar's parts, continue ticking, or leave a weapon on the ground.
    heroes19={side(hero):hero for hero in units(world,H)}
    equipped={}
    sleeping=0
    for cue in units(world,gear19):
        parts=list(cue.get_components_by_class(u.StaticMeshComponent))
        if not parts:
            assert not cue.is_actor_tick_enabled(),cue
            sleeping+=1
            continue
        carrier=cue.get_owner()
        assert carrier in heroes19.values() and not prop(cue,'replicates'),cue
        assert cue.is_actor_tick_enabled() and not any(p.is_collision_enabled() for p in parts)
        assert len(parts)==(4 if 'Hainuo' in carrier.get_class().get_name() else 3)
        grips=[p for p in parts if str(p.get_attach_socket_name())=='hand_r']
        assert len(grips)==1 and grips[0].get_attach_parent()==prop(carrier,'mesh')
        team=side(carrier)
        assert team not in equipped,('duplicate',team)
        equipped[team]=not prop(cue,'hidden')
    check(label+' weapons per hero',equipped==expected and set(heroes19)==set(expected),(equipped,sleeping))

def lifetime19(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,450,360)
    bush=next(v for v in units(server,cls('BushVolume')) if prop(v,'bush_id')==1)
    m=pos(bush)
    depth=prop(bush,'region').get_scaled_box_extent().y
    def put(hero,dx,dy):
        dest=m+u.Vector(dx,dy,0)
        assert hero.teleport(dest,u.Rotator()),str(dest)
    def pair():
        return len(units(b,H))==len(units(r,H))==2
    both=dict(Blue=True,Red=True)
    yield .57
    held19(b,'both at start',both)
    held19(r,'rival at start',both)
    server19(server,'both at start')
    for i in range(3):
        prefix='relevancy cycle '+str(i)
        isolate_duel(server)
        put(z,240,-depth-100)
        put(x,0,0)
        yield from waitfor(lambda:tagged(x,'State.InBush') and len(units(r,H))==1,1.7)
        yield .13
        check(prefix+' closes only enemy avatar',tagged(x,'State.InBush') and len(units(r,H))==1 and
              len(units(r,cls('PlayerState')))==2)
        held19(r,prefix+' no leaked parts',dict(Red=True))
        held19(b,prefix+' local unaffected',both)
        put(x,0,-depth-45)
        yield from waitfor(pair,1.7)
        yield .16
        held19(r,prefix+' respawned channel',both)
        held19(b,prefix+' local outside',both)
        server19(server,prefix)
    dmg(z,x,50000)
    yield .6
    check('fatal hit',x.is_dead() and b.get_controlled_pawn().is_dead())
    # A corpse no longer grants vision. A friendly minion might still see Red.
    dead_view=dict(Blue=False)
    if any(side(h)=='Red' for h in units(b,H)):dead_view['Red']=True
    held19(b,'dead owner',dead_view)
    held19(r,'dead observer',dict(Blue=False,Red=True))
    yield from waitfor(lambda:not x.is_dead(),14)
    check('hero respawned',not x.is_dead() and asc(x)==asc(prop(x,'player_state')) and hp(x)>0)
    isolate_duel(server)
    goto(x,-215,380)
    goto(z,215,380)
    yield from waitfor(pair,1.65)
    yield .38
    held19(b,'owner after respawn',both)
    held19(r,'rival after respawn',both)
    server19(server,'respawn')
    dmg(x,structs(server,T,'Red'),99999)
    yield .5
    dmg(x,structs(server,N,'Red'),99999)
    yield .99
    press_button(b,'RematchButton')
    state['travel']=True
    for _ in range(180):
        yield .15
        worlds=u.EditorLevelLibrary.get_pie_worlds(True)
        if len(worlds)==3 and all(G.get_game_state(w) and 'HERO_SELECT' in
                str(prop(G.get_game_state(w),'match_result').phase) for w in worlds):
            break
    else:raise AssertionError('no rematch draft')
    yield .56
    for i,w in enumerate(worlds):
        if G.get_game_state(w).has_authority():
            server19(w,'new draft')
        else:
            held19(w,'draft '+str(i),{})
            check('no combat leftovers in new match',not units(w,stroke19) and not units(w,echo19) and not units(w,volume_class))

def burst19(server,clients,pcs):
    # One replication interval. Keep the authority, combat execution, victim ASC,
    # real Hit cue and both views intact, without any synthetic client callbacks.
    x,z,b,r=prepare(server,pcs,450,360)
    for w in [server,*clients]:G.set_global_time_dilation(w,.45)
    zoom(b,1900)
    zoom(r,1900)
    yield from resize12(b)
    yield .45
    number=cls('DamageNumber')
    def snapshot(pc):
        red=next(h for h in units(pc,H) if side(h)=='Red')
        contacts=[a for a in units(pc,stroke19) if a.get_owner()==red and a.actor_has_tag('Hit')]
        return len(contacts),len(units(pc,number))
    # prepare() also produces a recovery number when it raises the target HP.
    u.log('P19 before burst '+str([snapshot(pc) for pc in [b,r]]))
    yield from waitfor(lambda:all(snapshot(pc)==(0,0) for pc in [b,r]),2.15)
    for pc in [b,r]:assert snapshot(pc)==(0,0),snapshot(pc)
    events(z,True)
    start=hp(z)
    limit=u.SystemLibrary.get_console_variable_int_value('net.MaxRPCPerNetUpdate')
    check('bounded cue capacity',limit==12,limit)
    hits=[21+i for i in range(12)]
    for value in hits:dmg(x,z,value)
    check('burst 12 individual health executions',events(z)==hits and near(hp(z),start-sum(hits)),events(z))
    yield .094
    counts=[snapshot(pc) for pc in (b,r)]
    u.log('P19 BURST hits='+str(len(events(z)))+' feedback='+str(counts))
    check('burst owner and victim each see 12 hits and 12 numbers',counts==[(12,12),(12,12)],counts)
    yield .068
    for pc,team in [(b,'Blue'),(r,'Red')]:
        labels=[]
        for actor in units(pc,number):
            root=actor.get_component_by_class(u.WidgetComponent)
            if root and root.is_visible() and root.get_user_widget_object():
                value=widget(root.get_user_widget_object(),u.TextBlock,'DamageText')
                labels.append(str(value.get_text()))
        check(team+' burst keeps separate values',sorted(labels)==list(map(str,hits)),labels)
    capture(b,'P19X_12Hits')
    server19(server,'simultaneous hits')
    yield 1.16
    check('burst visuals retired',not any(units(pc,stroke19) or units(pc,number) for pc in [b,r]))
    yield from edge19(server,x,z,b)

if globals().get('case') not in ('lifetime19','burst19'):
    folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
    exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
    out=evidence_dir(folder,19)/'Lifetime'
    cases={'lifetime19':('Hainuo','Milady'),'burst19':('Milady','Hainuo')}
    extra_scenes=['Test12Scenes','Test13Scenes','Monitor19','Plates19','Test19WeaponLife']
    def verify_frames(requested):
        assert set(requested)=={'P19X_12Hits','P19X_Score'}
        u.log('PHASE19 WEAPON LIFETIME PASS')
    exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
