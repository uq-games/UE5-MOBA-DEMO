"""Author local meshes and bind palette entries via UE Geometry Script and material APIs."""
import math
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for mod in ('MobaEditor','Moba10Material'):
    exec((scripts/(mod+'.py')).read_text(encoding='utf8'))
root=base+'Presentation/CombatFX/'
palette=load(root+'DA_CombatEffects')
def lathe(key,profile,count):
    path=root+'SM13_'+key
    if assets.does_asset_exist(path):return load(path)
    vertices,uv,triangles=[],[],[]
    for j,(radius,height) in enumerate(profile):
        for i in range(count+1):
            a=math.tau*i/count
            vertices.append(u.Vector(radius*math.cos(a),radius*math.sin(a),height))
            uv.append(u.Vector2D(i/count,j/(len(profile)-1)))
            if not i or not j:continue
            a=len(vertices)-count-3
            b,c=a+1,a+count+1
            triangles.extend([u.IntVector(a,b,c),u.IntVector(b,c+1,c)])
    data=u.GeometryScriptSimpleMeshBuffers()
    data.set_editor_properties(dict(vertices=vertices,triangles=triangles,uv0=uv))
    mesh=u.DynamicMesh()
    u.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh,data)
    u.GeometryScript_Normals.set_per_face_normals(mesh)
    opts=u.GeometryScriptCreateNewStaticMeshAssetOptions()
    opts.set_editor_property('enable_collision',False)
    obj,result=u.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh,path,opts)
    assert obj,(path,result)
    return save(obj)

rocks='/Game/Assets/Maps/ParagonProps/Monolith/Rocks/Meshes/SM_RockNordic_'
meshes=dict(Bar=load('/Engine/BasicShapes/Cube'),Basalt=load(rocks+'01'),Granite=load(rocks+'02'),
    Gem=lathe('Shard',[(.1,-50),(23,6),(.1,50)],5),
    Column=lathe('Column',[(50,-50),(50,50)],24),
    Dome=lathe('Dome',[(50*math.cos(t),50*math.sin(t)) for t in [i*1.568/18 for i in range(19)]],64),
    Ring=lathe('Orbit',[(50+1.15*math.cos(i*math.tau/6),1.15*math.sin(i*math.tau/6)) for i in range(7)],64),
    Cloud=lathe('Mist',[(50*math.cos(t),50*math.sin(t)) for t in [(i-4)*1.568/4 for i in range(9)]],12))
for key,m in meshes.items():u.log('FX13 '+key+' '+str(m.get_bounds()))
def surface(name,code):
    m=create(root+'M13_'+name,u.Material,u.MaterialFactoryNew())
    m.modify()
    edit.delete_all_material_expressions(m)
    m.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,
        shading_model=u.MaterialShadingModel.MSM_UNLIT,used_with_instanced_static_meshes=True,two_sided=True))
    finish_material(m,code,{})
    return m
shaders=dict(Gold='return float4(3.6,1.72,.21,.9);',
    Ice='return float4(.12,1.72,3.5,.88);',
    Violet='return float4(1.52,.28,4.8,.81);',
    Ember='return float4(4.,.155,.018,.83);',
    Dust="""float swirl=sin(25.*Coord.x+ClockTime*8.+cos(Coord.y*16.));
    float v=saturate(.52+.34*swirl+.18*sin(37.*Coord.x-15.*Coord.y-ClockTime*9.));
    return float4(lerp(float3(.16,.078,.033),float3(.79,.54,.28),v),.14+.18*v);""",
    Crystal="""float stripe=frac(Coord.x*5.);
    float f=.32+.34*cos(floor(Coord.x*5.)*2.3+ClockTime*5.)+.34*stripe;
    return float4(lerp(float3(.04,.36,1.38),float3(1.9,3.2,4.),f),.92);""",
    Dome="""float h=Coord.y;
    float a=Coord.x*6.283185;
    float rim=exp2(-h*73.)+.7*exp2(-abs(h-.038)*136.);
    float sky=pow(saturate(1.-h),2.8);
    float bands=pow(saturate(.5+.5*cos(20.*a+ClockTime*1.7+4.*h)),6.);
    float sweep=pow(saturate(.5+.5*cos(a-ClockTime*3.5+h*2.)),13.);
    float orbitArc=exp2(-abs(h-.115-.083*sin(a*3.+ClockTime*3.))*235.);
    float ticks=step(.984,cos(a*60.))*step(h,.098)*step(.05,h);
    float glow=rim+.44*orbitArc+.46*ticks+.25*sweep;
    float3 col=lerp(float3(.045,.49,.91),float3(.33,1.21,1.76),sky)+glow*float3(.8,1.38,1.63);
    return float4(col,saturate(.055+.168*sky+.10*bands*sky+.5*glow));""",
    Beam="""float s=pow(.5+.5*cos(62.83185*Coord.x+ClockTime*4.),8.);
    float band=pow(.5+.5*sin(Coord.y*17.+ClockTime*27.),9.);
    return float4(.67+s,.21+.53*band,2.6+s,(.17+.49*s+.22*band)*(1.-smoothstep(.48,1.,Coord.y)));""",
    Void="""float band=pow(.5+.5*sin(Coord.y*25.+ClockTime*36.),7.);
    return float4(1.17+band,.13+band,3.36,.09+.34*band);""")
mats={k:surface(k,v) for k,v in shaders.items()}
# Preserve the imported material chain. A regular mesh material may fall back to the
# engine grid on ISM draws even when it looks correct in the static mesh editor.
def instanced_copy(source):
    path=root+'Rock13_'+source.get_name()
    if assets.does_asset_exist(path):return load(path)
    obj=assets.duplicate_asset(source.get_path_name().split('.')[0],path)
    assert obj,path
    obj.modify()
    if isinstance(obj,u.Material):
        obj.set_editor_property('used_with_instanced_static_meshes',True)
        edit.recompile_material(obj)
    else:
        assert isinstance(obj,u.MaterialInstanceConstant),obj
        edit.set_material_instance_parent(obj,instanced_copy(source.get_editor_property('parent')))
        edit.update_material_instance(obj)
    return save(obj)
for kind in ('Basalt','Granite'):
    mats[kind]=instanced_copy(meshes[kind].get_material(0))
    u.log('PHASE13 ROCK ISM '+mats[kind].get_name())
palette.modify()
palette.set_editor_properties(dict(volume_meshes=meshes,volume_materials=mats))
styles=dict(palette.get_editor_property('styles').items())
for key,v in styles.items():
    if any(('GameplayCue.'+n+'"') in key.export_text() for n in
           ('Hainuo.Anchor','LiuEr.PoleVault','Milady.Drone','Milady.UltMark','Hainuo.Domain')):
        v.set_editor_properties(dict(accent_mesh=None,accent_mesh_material=None,loop_particle=None,
            burst_particle=None,layers=[],repeat_interval=0.))
palette.set_editor_property('styles',styles)
save(palette)
hit=tag('GameplayCue.Hainuo.Shards')
setup(bp(gas+'GameplayCues/GCN_Hainuo_Shards','MobaGCN_GroundImpact'),gameplay_cue_tag=hit,
      impact_actor_class=asset_class(base+'Presentation/BP_SkillImpact'))
for key in ('HainuoSpear','HainuoEcho'):
    shot=load(combat+'BP_'+key)
    body=comp(defaults(shot),'body')
    for i in range(body.get_num_materials()):body.set_material(i,mats['Gold'])
    setup(shot,impact_cue_tag=hit,trail_scale=.17)
u.log('PHASE13 FX PASS')
