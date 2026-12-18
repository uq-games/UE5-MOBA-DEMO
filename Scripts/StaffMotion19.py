"""All shots share the same full grip from anticipation through recovery."""
import math
from math import cos, sin, pi

def movements19():
    # Per motion: original, contact channel and time, length, upper slot.
    return {
        'Hainuo':{
            'AttackA':('Primary_Attack_A_Medium','Attack',.24,.78,True),
            'AttackB':('Primary_Attack_C_Medium','Attack',.24,.78,True),
            'Close':('Cast','Attack',.24,.76,False),
            'CloseAlt':('RMB_Cast','Attack',.24,.76,False),
            'Spear':('PortalBlast_Start','Q',.26,.54,False),
            'Blade':('portal_blast_medium','Q',.26,.85,False),
            'Traverse':('Torn_Space','W',.15,.58,False),
            'Domain':('PortalBlast_Start','E',1.5,1.80,False),
            'Rewind':('UnderTow_Recall','','',.60,False)},
        'Milady':{
            **{'Attack'+k:('LMB_Fire_'+k+'_Slow_V1','Attack',.24,.78,True) for k in 'ABC'},
            'Launch':('Ability_Q','Q',.22,.78,True),
            'Signal':('LMB_Fire_B_Slow_V1','','',.44,True),
            'Deploy':('Cast','W',.22,.65,False),
            'Overload':('Cast','E',.26,.82,False)}}

def curve19(frames,t):
    if t<=frames[0][0]:return frames[0][1:]
    for a,b in zip(frames,frames[1:]):
        if t<=b[0]:
            f=(t-a[0])/(b[0]-a[0])
            f=f*f*(3-2*f)
            return [x+(y-x)*f for x,y in zip(a[1:],b[1:])]
    return frames[-1][1:]

def wrist19(hero,key,t,hit,length):
    rest,axis,roll=reference19(hero)
    neutral=(*rest,*axis,roll)
    if key in ('Close','CloseAlt','Blade'):
        d=-1 if key=='CloseAlt' else 1
        wide=key=='Blade'
        f=max(-1.,min(1.,(t-hit)/(.19 if wide else .16)))
        angle=d*(1.72 if wide else 1.42)*sin(f*pi*.5)
        x=sin(angle)
        # A high open guard, tangential cut and low follow-through. Keep the
        # rear end off the spine while the leading point crosses the target line.
        strike=(-15+21*x,29+16*cos(angle),-7-8*f,x,cos(angle),.14-.23*f, -18*d-47*math.sin(angle))
        if t<hit-.14:
            return curve19([(0,*neutral),(hit-.14,*strike)],t)
        if t>hit+.16:
            return curve19([(hit+.16,*strike),(length-.05,*neutral)],t)
        return strike
    if hero=='Hainuo':
        guarded=(-34,4,-15,-.38,-.12,1,-19)
        if key=='AttackB':guarded=(-29,6,9,-.48,.24,1,12)
        launch=(-9,50,2,.09,1,.26,2)
        if key=='Spear':launch=(-9,50,5,.14,1,.15,5)
        if key=='Domain':
            return curve19([(0,*neutral),(.27,-36,12,-24,-.74,.32,.82,-17),
                         (.84,-29,11,21,-.55,.18,1,2),(hit,-6,13,49,.04,.1,1,30),
                         (length,-22,26,7,-.2,.36,1,-4)],t)
        if key=='Rewind':
            # Carry the raised staff across the Domain blend. Dip outside the shoulder,
            # then lead the second lift with the wrist before lowering to a guard.
            return curve19([(0,-8,15,33,.04,.10,1,30),(.076,-23,15,18,-.03,.14,1,16),
                            (hit,-18,22,42,-.10,.28,.96,34),
                            (.38,-24,31,-13,-.40,.74,.66,-18),(length-.025,*neutral)],t)
        if key=='Traverse':
            # Over a shallow plateau, sample times on either side of the strike
            # otherwise give equal reach. Recoil into the dash before raising the guard.
            launch=(-30,34,9,-.74,.78,.33,-26)
            return curve19([(0,*neutral),(.43*hit,*guarded),(hit,*launch),
                      (hit+.088,-27,23,-2,-.55,.93,.41,-17),
                      (hit+.18,-23,24,-13,-.47,.94,.61,-18),(length-.025,*neutral)],t)
    else:
        side={'AttackA':-1,'AttackB':1,'AttackC':0,'Deploy':1,'Overload':-1,'Signal':1,'Launch':0}[key]
        guarded=(-23+7*side,19,7+side*11,-.32+.34*side,.31,1,-16*side)
        launch=(-8,52,2,.18,1,.12,-1)
        if key=='Launch':launch=(-9,51,8,.14,1,.30,14)
        if key=='Deploy':launch=(-8,48,16,.17,1,.49,13)
        if key=='Overload':launch=(-5,53,-2,.22,1,.025,-6)
        if key=='Signal':
            # The second command overlaps the launch's upper-body recovery. A short
            # wrist flick separates the first child volley from the return gesture.
            launch=(-12,50,-9,-.19,1,-.10,22)
            return curve19([(0,*neutral),(.032,*guarded),(hit,*launch),
                     (hit+.055,-24,29,-18,-.63,.84,.50,-14),(length-.03,*neutral)],t)
    return curve19([(0,*neutral),(.43*hit,*guarded),(hit,*launch),
                    (hit+(length-hit)*.42,-23,31,-13,-.47,.94,.61,-18),
                    (length-.025,*neutral)],t)

def pose19(clip,hero,key,hit,length):
    clock=u.MobaGripTools.track_clock(clip)
    count=clock.x-1
    assert count>0 and clock.z>0
    u.log(f'P19 CLOCK {hero} {key} {count+1} rate={clock.y}/{clock.z}')
    points=[wrist19(hero,key,i/150,hit or (.08 if key=='Signal' else .18),length)
            for i in range(count+1)]
    # The raw torso continues to move after the pointer extends. Isolate the wrist
    # from this translation over a short smooth window centred on the contact.
    if key=='Rewind':
        # The recall torso rises through the handoff. Keep the wrist's second apex
        # in component space, then fade the shoulder correction before recovery.
        for i,pt in enumerate(points):
            t=i/150
            if t>=.38:break
            shoulder=u.MobaGripTools.read_joints(clip,['upperarm_r'],t)[0].translation.z
            a=max(0.,min(1.,(.38-t)/.20))
            points[i]=[pt[0],pt[1],pt[2]+(138.5-shoulder)*a*a*(3.-2.*a),*pt[3:]]
    if key=='Traverse' or hero=='Milady':
        hit=hit or .08
        def shoulder(t):return u.MobaGripTools.read_joints(clip,['upperarm_r'],t)[0].translation.y
        pivot=shoulder(hit)
        for i,pt in enumerate(points):
            t=i/150
            a=max(0.,1-abs(t-hit)/.137)
            if a>0:
                offset=(pivot-shoulder(t))*(a*a*(3-2*a))
                points[i]=[pt[0],pt[1]+offset,*pt[2:]]
    assert u.MobaGripTools.bake_grip(clip,grip19(hero),[u.Vector(*p[:3]) for p in points],
            [u.Vector(*p[3:6]) for p in points],[p[6] for p in points],1.),key

# Source anchors are seconds, since Gideon's older clips use 27.6923 and 28.9286 Hz.
# Durations keep the original ability windows. An unsignalled return has no hit.
def timing19(hero,key,hit,length):
    frames={
        'Hainuo':{
            'AttackA':(.06,.141,.244,.385,.97,.038,.136),
            'AttackB':(.07,.143,.285,.39,.973,.04,.14),
            'Close':(.013,.082,.158,.35,.913,.038,.135),
            'CloseAlt':(.05,.267,.429,.519,1.22,.041,.137),
            'Spear':(.018,.124,.248,.328,.43,.036,.12),
            'Blade':(.025,.185,.319,.422,1.21,.04,.143),
            'Traverse':(.027,.126,.239,.49,.885,.038,.127),
            'Domain':(.0,.11,.225,.347,.433,.043,.147),
            'Rewind':(.123,.285,.395,.672,.91,.04,.135)},
        'Milady':{
            'AttackA':(.024,.115,.344,.467,.846,.039,.121),
            'AttackB':(.037,.133,.362,.505,.841,.041,.123),
            'AttackC':(.051,.152,.375,.494,.822,.042,.132),
            'Launch':(.016,.11,.255,.416,.907,.039,.134),
            'Signal':(.042,.073,.124,.238,.572,.038,.104),
            'Deploy':(.038,.10,.202,.529,1.026,.04,.13),
            'Overload':(.024,.108,.18,.47,1.08,.043,.137)}}
    start,rise,apex,settle,end,blend_in,blend_out=frames[hero][key]
    mark=hit or (.08 if key=='Signal' else .18)
    return [0,start,mark*.43,rise,mark,apex,mark+.37*(length-mark),settle,length,end],blend_in,blend_out

# Read the baked bones again from the editor model, never infer movement from notify metadata.
def measure19(hero,key,clip,mark,compressed=False):
    inspect=u.MobaGripTools.read_compressed if compressed else u.MobaGripTools.read_joints
    wrist='hand_r'
    peak='reach'
    if key in ('Domain','Rewind'):peak='lift'
    if key=='Traverse':peak='thrust'
    if key in ('Close','CloseAlt','Blade'):peak='swing'
    if hero=='Milady':peak='scepter'
    grip=grip19(hero)
    center=get19(grip,'center')
    axis=get19(grip,'axis')
    reach=66 if hero=='Milady' else 135
    keys=u.MobaGripTools.track_clock(clip)
    assert keys.y==150*keys.z
    samples=[]
    for i in range(keys.x):
        t=i/150
        hand,=inspect(clip,[wrist],t)
        palm=hand.transform_location(center)
        tip=hand.transform_location(center+axis*(reach/axis.length()))
        value={'reach':hand.translation.y,'lift':hand.translation.z,'thrust':hand.translation.y,
               'swing':tip.y,'scepter':tip.y}[peak]
        samples.append((t,value,(palm-hand.translation).length(),tip.y,hand.translation.y))
    top=max(samples,key=lambda x:x[1])
    delta=abs(top[0]-mark)*1000
    result=dict(criterion=peak,compressed=compressed,key_count=keys.x,at=round(top[0],6),goal=mark,error_ms=round(delta,3),
        amplitude=round(top[1]-min(q[1] for q in samples),3),peak_reach=round(top[1],3),
        max_grip=round(max(q[2] for q in samples),3))
    u.log(f'P19 APEX {hero} {key} {result}')
    return result

def actions19(read_only,compressed=False):
    results={}
    for hero,actions in movements19().items():
        for key,(name,channel,hit,length,upper) in actions.items():
            src,clip=copy19(hero,name,key,read_only)
            am=load(folder19(hero)+'AM12_'+hero+'_'+key)
            event='None' if not channel else 'Event.Combat.'+('BasicAttackHit' if channel=='Attack' else 'Skill'+channel+'Hit')
            # 850 and 650 ms end between two 150 Hz keys. Crop the surplus tail in the montage.
            knots,tin,tout=timing19(hero,key,hit,length+(.01 if key in ('Blade','Deploy') else 0.))
            if not read_only:
                assert u.MobaAnimTools.retarget_timing(src,clip,knots,0.),(hero,key)
                pose19(clip,hero,key,hit,length)
                save(clip)
                assert u.MobaAnimTools.fit_action(am,[clip],[0.,length,length],False,upper,event,hit or 0.,tin,tout)
                save(am)
            assert u.MobaGripTools.check_motion(am,clip,upper,event,hit or 0.,length,tin,tout),(hero,key)
            metrics=measure19(hero,key,clip,hit or (.08 if key=='Signal' else .18),compressed)
            assert metrics['error_ms']<15 and metrics['max_grip']<15 and metrics['amplitude']>30,metrics
            assert (.036 if hero=='Hainuo' else .038)<=tin<=.044
            metrics.update(contact=hit or None,blend_in=tin,blend_out=tout,duration=length)
            results[am.get_name()]=metrics
    # Both measurements use the component-space hand height, including the outgoing pose.
    assert results['AM12_Hainuo_Rewind']['peak_reach']>results['AM12_Hainuo_Domain']['peak_reach']+4
    return results
