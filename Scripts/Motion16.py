"""Component-space measurements shared by the editor scanner and the assembly gate."""
import math
bones16='pelvis weapon_B_r weapon_C_r weapon_D_r weapon_B_front_r hand_r hand_l root foot_l foot_r thigh_l thigh_r head weapon_r'.split()
tips16=bones16[1:5]
def sample16(clip,times):
    points=u.MobaAnimTools.sample_component_tracks(clip,bones16,times)
    n=len(bones16)
    assert len(points)==n*len(times),clip.get_path_name()
    def xyz(p):return [round(x,4) for x in (p.x,p.y,p.z)]
    return [dict(t=round(t,6),**{b:xyz(points[i*n+j]) for j,b in enumerate(bones16)}) for i,t in enumerate(times)]

def arc16(frames,tip):
    # Project onto three orthogonal planes. Integrate signed turns, excluding foreshortened directions.
    spans=[]
    for a,b in [(0,1),(0,2),(1,2)]:
        angles=[]
        for f in frames:
            x,y=[f[tip][k]-f['hand_r'][k] for k in (a,b)]
            if math.hypot(x,y)<15:continue
            angle=math.degrees(math.atan2(y,x))
            if angles:angle=angles[-1]+(angle-angles[-1]+180)%360-180
            angles.append(angle)
        spans.append(round(max(angles)-min(angles),2) if angles else 0)
    return spans

def profile16(frames):
    # In the unrotated Paragon mesh +Y faces down the lane. Rank terminal points
    # by extension/drop and velocity into contact, not speed on the return stroke.
    best=None
    for tip in tips16:
        for i in range(1,len(frames)):
            j=max(i-3,0)
            p=frames[i][tip]
            q=frames[j][tip]
            dt=frames[i]['t']-frames[j]['t']
            speed=math.dist(p,q)/dt
            score=p[1]-.62*p[2]+.06*speed+.42*(q[2]-p[2])
            if best is None or score>best[0]:best=(score,i,tip)
    _,hit,tip=best or (0,0,'weapon_D_r')
    apex=max(range(hit+1),key=lambda i:frames[i][tip][2]+.5*frames[i]['hand_r'][2])
    end=min(len(frames)-1,hit+12)
    for i in range(hit+3,end):
        if math.dist(frames[i-1][tip],frames[i+1][tip])<12:
            end=i
            break
    arcs=arc16(frames[max(0,hit-12):end+1],tip)
    return dict(max_reach_cm=round(max(math.hypot(*f[b]) for f in frames for b in tips16),3),
                apex_time=frames[apex]['t'],impact_time=frames[hit]['t'],tip=tip,
                swing_arc_deg=max(arcs),arc_xy_xz_yz=arcs,follow_through_end=frames[end]['t'])

def jog16(frames):
    # Hip line normal and foot travel during stance distinguish strafing from forward locomotion.
    hip=[sum(f['thigh_r'][i]-f['thigh_l'][i] for f in frames) for i in (0,1)]
    forward=[0.,0.]
    for a,b in zip(frames,frames[1:]):
        foot=min(['foot_l','foot_r'],key=lambda k:a[k][2]+b[k][2])
        for j in (0,1):forward[j]+=a[foot][j]-b[foot][j]
    return dict(stance_forward_xy=forward,stance_yaw_from_y=round(math.degrees(math.atan2(*forward)),2),
                hip_normal_xy=[-hip[1]/len(frames),hip[0]/len(frames)])
