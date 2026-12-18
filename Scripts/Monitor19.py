"""Record both players' rendered sockets independently from the editor-model readback."""
import json,math
stroke19,echo19,gear19=[cls(k) for k in ('SlashArc','Afterimage','GCN_Armament')]

def parts19(hero):
    cue,=[a for a in units(hero,gear19) if a.get_owner()==hero]
    return {str(k):c for c in cue.get_components_by_class(u.StaticMeshComponent)
            for k in prop(c,'component_tags')}

def server19(server,label):
    actors=G.get_all_actors_of_class(server,u.Actor)
    found=[c.get_path_name() for a in actors for kind in (u.WidgetComponent,u.AudioComponent,u.PoseableMeshComponent)
           for c in a.get_components_by_class(kind)]
    owned=[a for kind in [H,M,T,N,P] for a in units(server,kind)]
    for a in owned:
        for kind in (u.MaterialBillboardComponent,u.DecalComponent,u.ParticleSystemComponent):
            found.extend(c.get_path_name() for c in a.get_components_by_class(kind))
    for kind in (gear19,stroke19,echo19,volume_class,cls('DamageNumber'),cls('GoldenStaffActor')):
        found.extend(a.get_path_name() for a in units(server,kind))
    check('dedicated zero FX audio UI '+label,not found,found[:5])

def radial19(pt,center,axis):
    v=pt-center
    d=v.x*axis.x+v.y*axis.y+v.z*axis.z
    return math.sqrt(max(0,v.length()**2-d*d))

def palm19(hero,parts,report):
    grip=parts['HandGrip']
    mesh=prop(hero,'mesh')
    assert grip.get_attach_parent()==mesh and str(grip.get_attach_socket_name())=='hand_r'
    wrist=mesh.get_socket_location('hand_r')
    center=grip.get_world_location()
    axis=grip.get_up_vector()
    distance=(wrist-center).length()
    fingers=[radial19(mesh.get_socket_location(f+'_03_r'),center,axis)
        for f in ['index','middle','ring','pinky','thumb']]
    report['max_grip']=max(report['max_grip'],round(distance,4))
    report['max_finger']=max(report['max_finger'],round(max(fingers),4))
    report['min_finger']=min(report['min_finger'],round(min(fingers),4))
    report['frames']+=1
    assert distance<15 and all(.5<r<7 for r in fingers),(case,distance,fingers)
    return mesh

def monitor19(scene,server,clients,pcs):
    script=scene(server,clients,pcs)
    local,other=pcs['Blue'],pcs['Red']
    reports={k:dict(max_grip=0,max_finger=0,min_finger=100,frames=0) for k in ('owner','observer')}
    all_echoes={}
    bursts={}
    arc_names=set()
    live={}
    hits={}
    hidden=[]
    last_ds=-1.
    while True:
        try:delay=next(script)
        except StopIteration:break
        due=now(server)+delay
        while True:
            yield 0
            own=local.get_controlled_pawn()
            started=state.get('ready19',False)
            if started and own:
                if now(server)-last_ds>.32:
                    for kind in [stroke19,echo19,gear19,volume_class]:
                        assert not units(server,kind),kind
                    last_ds=now(server)
                for ghost in units(local,echo19):
                    assert ghost.get_owner()==own and not prop(ghost,'replicates')
                    sil=ghost.get_component_by_class(u.PoseableMeshComponent)
                    assert sil and not sil.is_collision_enabled()
                    bursts.setdefault(state['flights19'][-1],set()).add(ghost.get_name())
                    all_echoes[ghost.get_name()]=max(all_echoes.get(ghost.get_name(),0),ghost.get_game_time_since_creation())
                for a in units(local,stroke19):
                    name=str(prop(a,'tags')[0])
                    arc_names.add(name)
                    if name in ('Hit','HeavyHit'):
                        hits[name]=max(hits.get(name,0),round(a.get_actor_scale3d().x,3))
                if case!='swing19':
                    remote=next((h for h in units(other,H) if side(h)=='Blue'),None)
                    for h,role in [(own,'owner'),(remote,'observer')]:
                        if not h or prop(h,'hidden') or h.is_dead():continue
                        parts=parts19(h)
                        mesh=palm19(h,parts,reports[role])
                        if role!='owner':continue
                        anim=anim12(h)
                        am=anim.get_current_active_montage()
                        if not am or not am.get_name().startswith('AM12_'):continue
                        key=am.get_name()
                        clock=anim.montage_get_position(am)
                        if key not in live:live[key]=[[]]
                        seq=live[key]
                        if seq[-1] and clock+.04<seq[-1][-1][0]:seq.append([])
                        wrist=mesh.get_socket_transform('hand_r',u.RelativeTransformSpace.RTS_COMPONENT)
                        grip=parts['HandGrip']
                        reach=66 if case=='queen19' else 135
                        tip=grip.get_world_location()+grip.get_up_vector()*(reach*grip.get_world_scale().z)
                        comp=mesh.get_socket_transform('None',u.RelativeTransformSpace.RTS_WORLD).inverse_transform_location(tip)
                        seq[-1].append((clock,wrist.translation.y,wrist.translation.z,comp.y))
            if now(server)>=due:break

    server19(server,case+' end')
    peaks=[]
    for key,bouts in live.items():
        h,move=key.split('_')[1:3]
        goals=dict(AttackA=.24,AttackB=.24,AttackC=.24,CloseAlt=.24,Close=.24,Spear=.26,Blade=.26,
                   Domain=1.5,Rewind=.18,Traverse=.15,Launch=.22,Signal=.08,Overload=.26,Deploy=.22)
        if move not in goals:continue
        metric=3 if h=='Milady' or move in ('Close','CloseAlt','Blade') else 2 if move in ('Domain','Rewind') else 1
        for seq in bouts:
            goal=goals[move]
            if len(seq)<2:continue
            top=max(seq,key=lambda v:v[metric])
            record=dict(key=key,n=len(seq),start=round(seq[0][0],4),last=round(seq[-1][0],4),
                        at=round(top[0],5),goal=goal,peak=round(top[metric],2),ms=round(1000*abs(top[0]-goal),3))
            if move in ('Domain','Rewind'):
                # Keep the actual blend across the E handoff, including the incoming montage's first frame.
                window=[(round(t,5),round(z,3)) for t,_,z,_ in seq
                        if (move=='Domain' and t>=1.44) or (move=='Rewind' and t<=.225)]
                u.log('P19 TRANSITION '+key+' '+str(window))
            u.log('P19 LIVE '+str(record))
            peaks.append(record)
    expected={
        'swing19':'Forehand Backhand Rising Cleave Heat Leap Faults Vault Cross Corona Hit HeavyHit Shock',
        'ocean19':'CastStar Return Equinox Clockwise Chasing Hit HeavyHit Shock',
        'queen19':'Pulse Launch Lightning Discharge Hit'}
    check(case+' arc coverage',set(expected[case].split())<=arc_names,sorted(arc_names))
    check(case+' standard hit size',hits.get('Hit')==124.,hits)
    if case!='queen19':
        check(case+' enhanced or critical x1.45',hits.get('HeavyHit')==179.8,hits)
        flights=state['flights19']
        assert len(flights)==(2 if case=='swing19' else sum(p['key'].endswith('Traverse') for p in peaks))
        for label in flights:
            check(case+' '+label+' three fading poses',len(bursts.get(label,()))==3,bursts.get(label))
        check(case+' echoes retired',len(all_echoes)==3*len(flights) and max(all_echoes.values())<=.35
              and not units(local,echo19),all_echoes)
    if case!='swing19':
        for side19,grip in reports.items():
            check(case+' '+side19+' live grip <15 cm',grip['frames']>200 and 0<grip['max_grip']<15,grip)
        for p in peaks:
            check(p['key']+' peak <15 ms',p['ms']<15 and p['n']>=8 and p['start']<p['goal']<p['last'],p)
    result=dict(case=case,echoes={k:round(v,4) for k,v in all_echoes.items()},hits=hits,
                grip=reports,strokes=sorted(arc_names),peaks=peaks)
    capture.measured[case]=result
    u.log('P19 MEASURE '+json.dumps(result))
def ocean19(server,clients,pcs):yield from monitor19(oceanShots19,server,clients,pcs)
def swing19(server,clients,pcs):yield from monitor19(swingShots19,server,clients,pcs)
def queen19(server,clients,pcs):yield from monitor19(queenShots19,server,clients,pcs)
