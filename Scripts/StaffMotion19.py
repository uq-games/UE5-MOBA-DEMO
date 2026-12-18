"""All shots share the same full grip from anticipation through recovery."""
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
            'Blade':('portal_blast_medium','Q',.26,.86,False),
            'Traverse':('Torn_Space','W',.15,.58,False),
            'Domain':('PortalBlast_Start','E',1.5,1.80,False),
            'Rewind':('UnderTow_Recall','','',.60,False)},
        'Milady':{
            **{'Attack'+k:('LMB_Fire_'+k+'_Slow_V1','Attack',.24,.78,True) for k in 'ABC'},
            'Launch':('Ability_Q','Q',.22,.78,True),
            'Signal':('LMB_Fire_B_Slow_V1','','',.44,True),
            'Deploy':('Cast','W',.22,.66,False),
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
        if key=='Rewind':launch=(-23,34,19,-.47,.77,.66,34)
        if key=='Traverse':launch=(-30,34,9,-.74,.78,.33,-26)
    else:
        side={'AttackA':-1,'AttackB':1,'AttackC':0,'Deploy':1,'Overload':-1,'Signal':1,'Launch':0}[key]
        guarded=(-23+7*side,19,7+side*11,-.32+.34*side,.31,1,-16*side)
        launch=(-8,52,2,.18,1,.12,-1)
        if key=='Launch':launch=(-9,51,8,.14,1,.30,14)
        if key=='Deploy':launch=(-8,48,16,.17,1,.49,13)
        if key=='Overload':launch=(-5,53,-2,.22,1,.025,-6)
        if key=='Signal':launch=(-14,47,-11,-.24,1,-.16,24)
    return curve19([(0,*neutral),(.43*hit,*guarded),(hit,*launch),
                    (hit+(length-hit)*.42,-23,31,-13,-.47,.94,.61,-18),
                    (length-.025,*neutral)],t)

def pose19(clip,hero,key,hit,length):
    clock=u.MobaGripTools.track_clock(clip)
    count=clock.x-1
    assert count>0 and clock.z>0
    u.log(f'P19 CLOCK {hero} {key} {count+1} rate={clock.y}/{clock.z}')
    points=[wrist19(hero,key,length*i/count,hit or (.088 if key=='Signal' else .18),length)
            for i in range(count+1)]
    assert u.MobaGripTools.bake_grip(clip,grip19(hero),[u.Vector(*p[:3]) for p in points],
            [u.Vector(*p[3:6]) for p in points],[p[6] for p in points],1.),key

def actions19(read_only):
    for hero,actions in movements19().items():
        for key,(name,channel,hit,length,upper) in actions.items():
            src,clip=copy19(hero,name,key,read_only)
            am=load(folder19(hero)+'AM12_'+hero+'_'+key)
            event='None' if not channel else 'Event.Combat.'+('BasicAttackHit' if channel=='Attack' else 'Skill'+channel+'Hit')
            if not read_only:
                pose19(clip,hero,key,hit,length)
                save(clip)
                stop=min(.99,clip.get_play_length()) if key=='Rewind' else clip.get_play_length()
                assert u.MobaAnimTools.fit_action(am,[clip],[0.,stop,length],False,upper,event,hit or 0.,.04,.15)
                save(am)
            assert abs(am.get_play_length()-length)<.001
            u.log(f'P19 ACTION {hero} {key} {am.get_name()} {length} {hit} {upper}')
