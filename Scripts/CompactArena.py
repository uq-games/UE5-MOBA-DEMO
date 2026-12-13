"""Run in UE 5.9 on L_Mojia1v1 after the art pass. Rebuilds navigation, then saves the level."""
import math
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
layout_only=True
exec((scripts/'MobaArenaLook.py').read_text(encoding='utf8'))
world=u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
X,Y=.74,.92
def move(a,x,y,z,pitch=0,yaw=0,roll=0):
    a.modify()
    a.set_actor_location_and_rotation(u.Vector(x,y,z),u.Rotator(pitch=pitch,yaw=yaw,roll=roll),False,True)
    assert (a.get_actor_location()-u.Vector(x,y,z)).length()<.2,a.get_actor_label()

def resize_bridge():
    # Do not compound transforms when regenerating the grass or the floor material.
    start=abs(by['PlayerStart_Blue'].get_actor_location().x)
    if abs(start-7750*X)<.1:
        assert abs(by['CombatNexus_Red'].get_actor_location().x-4650*X)<.1
        return
    assert abs(start-7750)<.1
    jobs=[]
    for n,a in by.items():
        if n.startswith(('Bush_','Trigger_Bush_','Camp_','Center_','Sky','Sun_','Ambient_','Global_','Chasm_','Vista_','MobaFog','Recast','NavMeshBounds')):continue
        loc=a.get_actor_location()
        r=a.get_actor_rotation()
        sc=a.get_actor_scale3d()
        x,y,z=loc.x*X,loc.y*Y,loc.z
        p,w,t=r.pitch,r.yaw,r.roll
        scale=None
        if '_Chamfer_' in n:
            # Align the exposed edge of each diamond with the corresponding diagonal wall.
            slope=(1 if 'LaneCrystal' in n else -1)*(1 if x*y>0 else -1)
            w=math.degrees(math.atan2(Y*slope,X))
            k=math.hypot(X,Y)/math.sqrt(2)
            scale=u.Vector(sc.x*k*(1+abs(Y*Y-X*X)/(Y*Y+X*X)),sc.y*X*Y/k,sc.z)
        elif n.startswith(('Deck_','Bridge_Chassis_','Bound_','Curb_','Tile_')) or n.endswith(('_DaisSlab','_PlinthApron')):
            angle=math.radians(w)
            k=math.hypot(math.cos(angle)*X,math.sin(angle)*Y)
            w=math.degrees(math.atan2(math.sin(angle)*Y,math.cos(angle)*X))
            along=k
            if abs(p)>.01:
                a0=math.radians(p)
                along=math.hypot(k*math.cos(a0),math.sin(a0))
                p=math.degrees(math.atan2(math.sin(a0),k*math.cos(a0)))
                if n.startswith('Deck_Bridge_'):
                    x=math.copysign(6325*X+sc.z*50*math.sin(math.radians(p)),x)
                    z=18-sc.z*50*math.cos(math.radians(p))
            scale=u.Vector(sc.x*along,sc.y*X*Y/k,sc.z)
        elif '_Wall_' in n or '_Gate' in n:
            scale=u.Vector(sc.x*X,sc.y*Y,sc.z)
        jobs.append((a,x,y,z,p,w,t,scale))
    for a,x,y,z,p,w,t,scale in jobs:
        move(a,x,y,z,p,w,t)
        if scale is not None:a.set_actor_scale3d(scale)
    u.log('COMPACT bridge changed '+str(len(jobs)))

def grass():
    for i,(key,sx,sy) in enumerate([('TopBlue',-1,1),('TopRed',1,1),('BotBlue',-1,-1),('BotRed',1,-1)],1):
        x,y=765*sx,1070*sy
        name='Bush_'+key
        for n in ('Bush_'+str(i),'Trigger_'+name):
            a=by[n]
            move(a,x,y,90)
            c=a.get_component_by_class(u.BoxComponent)
            c.modify()
            c.set_box_extent(u.Vector(460,270,110))
        pad=by[name+'_BasePad']
        move(pad,x,y,.45)
        pad.set_actor_scale3d(u.Vector(1.84,1.08,1))
        c=pad.get_component_by_class(u.StaticMeshComponent)
        c.modify()
        c.set_material(0,load(base+'Presentation/M_ArenaStone'))
        for end,sign in [('L',-1),('R',1)]:
            trim=by[name+'_Trim_'+end]
            move(trim,x+sign*466,y,0,yaw=90)
            trim.set_actor_scale3d(u.Vector(4.35,.82,.76))
        # Three staggered rows of shrubs with a herbaceous fringe. Retain the existing
        # no-collision templates, and keep each added clump uniquely addressable.
        shrubs=[0,1,2,3,4,5,6,7,8,9,16,17,18,19,20,21,22,23]
        for j,index in enumerate(shrubs+[10,11,12,13,14,15]):
            label=name+f'_Foliage_{index:02d}'
            a=by.get(label)
            if not a:
                a=actors.duplicate_actor(by[name+f'_Foliage_{(index-16):02d}'])
                a.set_actor_label(label)
                by[label]=a
            if j<18:
                row,col=divmod(j,6)
                dx=(col-2.5)*145+12*math.sin(3*j+1)
                dy=(row-1)*167+17*math.cos(2*j+1)
                size=2.04+.15*math.sin(j*7)
                height=2.38+.24*math.cos(j*4)
            else:
                dx,dy=[(-391,48),(-196,198),(220,-201),(399,-42),(-234,-203),(255,201)][j-18]
                size=1.45 if index<14 else 2.2
                height=size*1.2
            move(a,x+sx*dx,y+sy*dy,2,yaw=(137*j+37*i)%360)
            a.set_actor_scale3d(u.Vector(size,size,height))
            assert a.get_component_by_class(u.StaticMeshComponent).get_collision_enabled()==u.CollisionEnabled.NO_COLLISION
        u.log('COMPACT grass '+key+' '+str((x,y)))
def finish():
    assert level.save_current_level()
    u.log('COMPACT SAVED')
resize_bridge()
# The visible chassis sits 3 cm beneath the ramp, clear of the tile faces.
for side,sign in [('Blue',-1),('Red',1)]:
    chassis=by['Bridge_Chassis_'+side+'Gap']
    angle=math.atan2(36,1150*X)
    move(chassis,sign*(6325*X+163*math.sin(angle)),0,18-163*math.cos(angle),
         math.degrees(angle),180 if sign<0 else 0)
grass()
fog=by['MobaFog']
fog.modify()
bounds=dict(world_min=u.Vector2D(-6500,-2100),world_max=u.Vector2D(6500,2100))
fog.set_editor_properties(bounds)
setup(load(ui+'WBP_Minimap'),**bounds)
avenue()
u.SystemLibrary.execute_console_command(world,'RebuildNavigation')
u.log('COMPACT nav requested')
if not globals().get('defer_save'):
    finish()

