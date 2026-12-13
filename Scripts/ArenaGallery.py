# Execute in an editor session with the 1v1 map loaded. Only test worlds are repositioned.
from pathlib import Path
import unreal as u
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
def complete(failed):
 u.log('LOOK PIE complete '+str(not failed))
 if globals().get('studio'):return
 if failed:
  u.EditorPythonScripting.set_keep_python_script_alive(False)
  return
 exec((folder/'PIE6.py').read_text(encoding='utf8'),
      dict(review_cases=['duel','siege','hainuo','vision','swarm','lane']))
def gallery(server,clients,pcs):
 b,r=pcs['Blue'],pcs['Red']
 blue,red=heroes(server)
 def frame(name):
  u.SystemLibrary.execute_console_command(b,'Shot filename='+name+'.png -nosuffix',b)
 def logsize(h):
  pc=pcs[side(h)]
  mesh=h.get_editor_property('mesh')
  size=mesh.get_editor_property('relative_scale3d').z
  a=pos(h)-u.Vector(0,0,88)
  height=(proj(pc,a+u.Vector(0,0,180*size))-proj(pc,a)).length()
  rig=pc.get_view_target()
  u.log('LOOK METRICS '+side(h)+' '+str((size,round(height,1),rig.get_editor_property('camera_boom').get_editor_property('target_arm_length'),rig.get_editor_property('top_down_camera').get_editor_property('field_of_view'))))
  check('hero scale and grounded capsule '+side(h),1.25<size<1.5 and abs(mesh.get_editor_property('relative_location').z+88)<1 and h.get_editor_property('capsule_component').get_editor_property('capsule_radius')==34)
 yield .9
 for h in (blue,red):
  logsize(h)
  route=u.NavigationSystemV1.find_path_to_location_synchronously(server,pos(h),u.Vector(0,0,20))
  check(side(h)+' complete route to mid',route and route.is_valid() and not route.is_partial() and 5735<=route.get_path_length()<6150,route.get_path_length() if route else None)
 check('compressed bases and turrets',abs(pos(red).x-pos(blue).x-11470)<1 and abs(pos(structs(server,T,'Red')).x-1739)<1 and abs(pos(structs(server,N,'Blue')).x+3441)<1)
 for cue in ('Milady_Drop','Milady_UltDetonate','Hainuo_Shock','LiuEr_Slam'):
  bp=u.load_asset('/Game/Blueprints/AbilitySystem/GameplayCues/GCN_'+cue)
  impact=u.get_default_object(u.get_default_object(bp.generated_class()).get_editor_property('impact_actor_class'))
  particle=impact.get_editor_property('impact_particle_template')
  mat=impact.get_editor_property('ring_material')
  expected={'Milady_Drop':'M_VoltImpact','Milady_UltDetonate':'M_Detonate',
            'Hainuo_Shock':'M_TideImpact','LiuEr_Slam':'M_SunImpact'}
  check(cue+' impact binding',particle and mat.get_name()==expected[cue]
        and impact.get_editor_property('impact_ring').get_decal_material()==mat
        and (cue=='LiuEr_Slam' or cue in impact.get_name()),particle.get_name() if particle else '')
 indicator=u.get_default_object(u.load_asset('/Game/Blueprints/Presentation/BP_SkillIndicator').generated_class())
 check('preview decal is primed',indicator.get_editor_property('line_arrow_material').get_name()=='M_Indicator_LineArrow')
 frame('ArenaHome')
 yield .25
 shot(b,'ArenaFountain')
 yield .25
 goto(blue,-1080,290)
 goto(red,-680,220)
 yield 1.05
 frame('ArenaLane')
 yield .54
 shot(b,'ArenaHUD')
 yield .65
 goto(blue,-230,-10)
 goto(red,55,-50)
 yield .65
 frame('ArenaCenter')
 yield .53
 castat(b,'SkillE',red)
 start=G.get_time_seconds(server)
 while not tagged(red,'State.CrowdControl.Stun') and G.get_time_seconds(server)-start<1.2:
  yield .01
 check('hit and stun',tagged(red,'State.CrowdControl.Stun') and hp(red)<attr(red,'MaxHealth'))
 start=G.get_time_seconds(server)
 while not units(b,cls('SkillImpact')) and G.get_time_seconds(server)-start<.45:
  yield .01
 check('local impact present, no server visuals',len(units(b,cls('SkillImpact')))>0 and not units(server,cls('SkillImpact')))
 frame('ArenaBurst')
 yield .09
 shot(b,'ArenaSlam')
 yield .22
 frame('ArenaAfter')
 yield 1.05
 check('one-shot ring removed',not units(b,cls('SkillImpact')))
 goto(blue,899,35)
 goto(red,1419,-180)
 yield .72
 frame('ArenaTower')
 yield .6
 tower=structs(server,T,'Red')
 check('tower radius',abs(tower.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_radius()-230)<2)
 goto(blue,-765,621)
 goto(red,-195,810)
 yield .85
 frame('ArenaBrush')
 yield .65
 bush=next(a for a in units(server,cls('BushVolume')) if a.get_editor_property('bush_id')==1)
 blue.teleport(pos(bush),u.Rotator())
 yield .66
 frame('ArenaVeil')
 yield .4
 check('veil, actor channel closed',tagged(blue,'State.InBush') and len(units(r,H))==1)
 # Probe the newly added corners, then cross the near edge in both directions.
 bushes=sorted(units(server,cls('BushVolume')),key=lambda a:a.get_editor_property('bush_id'))
 check('four distinct bushes',[a.get_editor_property('bush_id') for a in bushes]==[1,2,3,4])
 for i,zone in enumerate(bushes,1):
  v=pos(zone)
  dx=1 if v.x>0 else -1
  dy=1 if v.y>0 else -1
  region=zone.get_editor_property('region').get_scaled_box_extent()
  check('brush extents '+str(i),abs(region.x-460)<1 and abs(region.y-270)<1 and abs(v.x-765*dx)<1 and abs(v.y-1070*dy)<1)
  goto(red,dx*435,dy*655)
  goto(blue,v.x+410*dx,v.y+211*dy)
  yield .55
  check('far corner concealed '+str(i),tagged(blue,'State.InBush') and len(units(r,H))==1 and (pos(blue)-pos(red)).length()<1100)
  goto(blue,v.x,v.y-312*dy)
  yield .6
  check('exit visible '+str(i),not tagged(blue,'State.InBush') and len(units(r,H))==2)
  goto(blue,v.x,v.y-231*dy)
  yield .55
  check('near edge concealed '+str(i),tagged(blue,'State.InBush') and len(units(r,H))==1)
  goto(red,v.x-245*dx,v.y-110*dy)
  yield .5
  check('inside together '+str(i),tagged(red,'State.InBush') and len(units(r,H))==len(units(b,H))==2)
  if i==1:
   frame('CompactTogether')
   yield .25
  path=u.NavigationSystemV1.find_path_to_location_synchronously(server,v,u.Vector(0,0,20))
  check('walkable from brush '+str(i),path and path.is_valid() and not path.is_partial())
u.log('CASE gallery')
# Wrap the regular two-player harness for a dedicated art review and leave the combat tests unchanged.
scope=dict(stage='6',selection=True,fog=True,folder=folder,case='gallery',completion=complete)
code=(folder/'VerifyMoba.py').read_text(encoding='utf8')
exec(compile(code,str(folder/'VerifyMoba.py'),'exec'),scope)
scope['roster']['gallery']=('LiuEr','Hainuo')
import types
scope['gallery']=types.FunctionType(gallery.__code__,scope)
