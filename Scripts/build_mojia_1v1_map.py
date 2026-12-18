"""Rebuild the assembled L_Mojia1v1 in UE. Keep placed actor identities and references."""
from pathlib import Path
import math
import traceback
import unreal as u

scripts = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Scripts'
layout_only = True
exec((scripts / 'MobaArenaLook.py').read_text(encoding='utf8'))
world = u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world()
assert world.get_name() == 'L_Mojia1v1'
start = abs(by['PlayerStart_Blue'].get_actor_location().x)
assert min(abs(start-x) for x in (5735,5500)) < .5, start

def place_at(a, x, y, z, scale=None, rot=None):
    a.modify()
    a.set_actor_location_and_rotation(u.Vector(x,y,z),rot or a.get_actor_rotation(),False,True)
    if scale is not None:
        a.set_actor_scale3d(u.Vector(*scale))
    assert (a.get_actor_location()-u.Vector(x,y,z)).length()<.35, a.get_actor_label()

def resize():
    if abs(start-5500)<.5:
        return
    X,Y = 5500/5735, 950/1196
    for n,a in by.items():
        if n.startswith(('Bush_', 'Trigger_Bush_', 'Camp_', 'Sky', 'Sun_', 'Ambient_', 'Global_', 'MobaFog', 'Recast')):
            continue
        v,s,r = a.get_actor_location(),a.get_actor_scale3d(),a.get_actor_rotation()
        if not a.get_editor_property('root_component') or isinstance(a,u.WorldSettings):
            continue
        x,y,z = v.x*X,v.y*Y,v.z
        scale = None
        if n.startswith(('Deck_', 'Bridge_Chassis_', 'Bound_', 'Curb_', 'Tile_', 'NavMeshBounds')) or n.endswith(('_DaisSlab','_PlinthApron')):
            # Keep the ramp pitch and diagonal seams continuous under unequal XY ratios.
            yaw,pitch = math.radians(r.yaw),math.radians(r.pitch)
            k = math.hypot(X*math.cos(yaw),Y*math.sin(yaw))
            p = math.atan2(math.sin(pitch),k*math.cos(pitch))
            w = math.atan2(Y*math.sin(yaw),X*math.cos(yaw))
            along = math.hypot(k*math.cos(pitch),math.sin(pitch))
            if '_Chamfer_' in n:
                along *= 1+abs(X*X-Y*Y)/(X*X+Y*Y)
            if n.startswith('Deck_Bridge_'):
                x=math.copysign(6325*.74*X+s.z*50*math.sin(p),x)
                z=18-s.z*50*math.cos(p)
            r = u.Rotator(pitch=math.degrees(p),yaw=math.degrees(w),roll=r.roll)
            scale = s.x*along,s.y*X*Y/k,s.z
        elif '_Wall_' in n or '_Gate' in n or n.startswith('Center_'):
            scale = s.x*X,s.y*Y,s.z
        if n.startswith('NavMeshBounds'):scale=(63.,17.,s.z)
        place_at(a,x,y,z,scale,r)
        if isinstance(a,u.PointLight):
            light=a.get_component_by_class(u.PointLightComponent)
            light.modify()
            light.set_editor_property('attenuation_radius',light.get_editor_property('attenuation_radius')*.85)
    for i,(part,sx,sy) in enumerate([('TopBlue',-1,1),('TopRed',1,1),('BotBlue',-1,-1),('BotRed',1,-1)],1):
        x,y = 680*sx,890*sy
        for n,a in by.items():
            if not n.startswith('Bush_'+part+'_') and n not in ('Trigger_Bush_'+part,'Bush_'+str(i)):
                continue
            v,s=a.get_actor_location(),a.get_actor_scale3d()
            dx,dy = (v.x-765*sx)*.86,(v.y-1070*sy)*.82
            if n.startswith('Trigger_') or n=='Bush_'+str(i):
                place_at(a,x,y,90)
                box=a.get_component_by_class(u.BoxComponent)
                box.modify()
                box.set_box_extent(u.Vector(396,221,110))
            else:
                place_at(a,x+dx,y+dy,v.z,(s.x*.86,s.y*.82,s.z))

def configure_structure_visual(actor):
    for c in actor.get_components_by_class(u.PrimitiveComponent):
        c.modify()
        c.set_collision_response_to_channel(u.CollisionChannel.ECC_VISIBILITY,u.CollisionResponseType.ECR_IGNORE)

def structures11():
    sizes={'Outer_Turret':.62,'Turret_Base':.48,'Turret_Ring':.60,'Crystal_Core':.95,'Crystal_Base':.76,
           'Turret_NavBlocker':(2.1,2.1,4.2),'Crystal_NavBlocker':(3.,3.,5.2)}
    for side,sign in [('Blue',-1),('Red',1)]:
        for n,a in by.items():
            if side not in n:
                continue
            part=n.removeprefix(side+'_')
            v=a.get_actor_location()
            z=v.z
            if part.startswith(('Turret_', 'Outer_Turret')) or n=='CombatTurret_'+side:
                x=1720
            elif part.startswith('Crystal_') or n=='CombatNexus_'+side:
                x=3400
            elif 'HealPack_' in n or n=='Pickup_'+side:
                x=2350
            else:
                continue
            sc=sizes.get(part)
            if isinstance(sc,float):
                sc=(sc,)*3
            if part in ('Turret_Base','Turret_Ring','Crystal_Base'): z={'Turret_Base':-30,'Turret_Ring':-40,'Crystal_Base':-42}[part]
            if part=='Crystal_Core':
                # Keep decorative physics off the melee contact ring. CombatNexus and NavBlocker own collision.
                mesh=a.get_component_by_class(u.SkeletalMeshComponent)
                mesh.modify()
                mesh.set_collision_profile_name('NoCollision')
                mesh.set_collision_enabled(u.CollisionEnabled.NO_COLLISION)
            if part.endswith('NavBlocker'):
                z=sc[2]*50-5
            if part=='Crystal_FX':
                z,sc=270,(.79,)*3
            if part=='Turret_Glow':z=395
            if part=='Crystal_Glow':z=585
            if n.startswith('Combat'):
                tower=x==1720
                z=175 if tower else 195
                bar=a.get_component_by_class(u.WidgetComponent)
                bar.modify()
                bar.set_editor_property('relative_location',u.Vector(0,0,295 if tower else 360))
                capsule=a.get_component_by_class(u.CapsuleComponent)
                capsule.modify()
                capsule.set_capsule_size(95 if tower else 125,z,False)
            place_at(a,sign*x,v.y,z,sc)
        for key in sizes:
            assert side+'_'+key in by, key
    for n,a in by.items():
        if n.startswith('Deck_'):
            tags=list(a.get_editor_property('tags'))
            if 'MobaWalkable' not in map(str,tags):
                a.modify()
                a.set_editor_property('tags',tags+[u.Name('MobaWalkable')])
        elif isinstance(a,(u.StaticMeshActor,u.SkeletalMeshActor)) or n.startswith('Combat'):
            configure_structure_visual(a)
    for key,y in [('North',680),('South',-965)]:
        place_at(by['Camp_'+key],0,y,80)
    bounds=dict(world_min=u.Vector2D(-6200,-1650), world_max=u.Vector2D(6200,1650))
    by['MobaFog'].modify()
    by['MobaFog'].set_editor_properties(bounds)
    setup(load(ui+'WBP_Minimap'),**bounds)

resize()
structures11()
avenue()
# The stacked red gateway cuts across the spawn point in the rotated team camera.
# Scale the two sections together about the foot of the lower arch.
for suffix,z,sz in [('A',6.,1.10),('B',745.,1.05)]:
    gate=by['Red_Spire_Gate_'+suffix]
    v,s=gate.get_actor_location(),gate.get_actor_scale3d()
    place_at(gate,v.x,v.y,6.+(z-6.)*.29,(s.x,s.y,sz*.29))
    origin,extent=gate.get_actor_bounds(False)
    u.log(f'P12 red gate {suffix} max Z {origin.z+extent.z:.1f}')
# Tile and medallion meshes are the visible skin of the walkable Deck.
for name,actor in by.items():
    floor=name.startswith(('Deck_', 'Tile_')) or name in ('Center_Arena_Medallion','Center_Arena_OuterDisc')
    for part in actor.get_components_by_class(u.PrimitiveComponent):
        if part.get_editor_property('receives_decals') != floor:
            actor.modify()
            part.modify()
            part.set_editor_property('receives_decals',floor)
        assert part.get_editor_property('receives_decals')==floor
nav=u.NavigationSystemV1
frames=0
requested=0
def tick11(_):
    global frames,requested
    frames+=1
    try:
        if frames>1200:
            raise RuntimeError('navigation rebuild timed out')
        if frames<110 or frames%10 or nav.is_navigation_being_built_or_locked(world):
            return
        if not requested:
            requested=frames
            u.SystemLibrary.execute_console_command(world,'RebuildNavigation')
            return
        if frames-requested<100:return
        probes=[(-5500,0,60),(5500,0,60),(-1720,230,15),(3400,-265,15),(0,680,15),(0,-680,15)]
        for center in (-3400,-1720,1720,3400):
            for sign in (-1,1):
                for offset in (255,340,425,510):
                    probes.append((center,sign*offset,15))
                probes.append((center+sign*295,0,15))
        for x,y,z in probes:
            path=nav.find_path_to_location_synchronously(world,u.Vector(x,y,z),u.Vector(0,0,12))
            assert path and path.is_valid() and not path.is_partial(), (x,y,z)
        assert level.save_current_level()
        u.log('PHASE11 MAP PASS 6/6')
        u.log(f'PHASE14 NAV PASS {len(probes)}/46')
    except Exception:
        u.log_error(traceback.format_exc())
    u.unregister_slate_post_tick_callback(handle11)
    u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
handle11=u.register_slate_post_tick_callback(tick11)
