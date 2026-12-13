import unreal as u
from pathlib import Path
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
phase='Phase4'
vision=base+'Vision/'
edit=u.MaterialEditingLibrary
def mat(name):
    m=create(vision+name,u.Material,u.MaterialFactoryNew())
    m.modify()
    edit.delete_all_material_expressions(m)
    return m
def node(kind,x,y,**props):
    v=edit.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
    v.set_editor_properties(props)
    return v
def link(src,dst,attr='',output=''):
    assert edit.connect_material_expressions(src,output,dst,attr),attr
def out(src,prop):
    assert edit.connect_material_property(src,'',getattr(u.MaterialProperty,'MP_'+prop))
def finish(m):
    edit.recompile_material(m)
    save(m)
m=mat('M_BushVeil')
m.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT,used_with_skeletal_mesh=True))
rim=node('Fresnel',-790,-100,exponent=2.5,base_reflect_fraction=.18)
tint=node('Constant3Vector',-790,120,constant=u.LinearColor(.17,1.1,.9,1))
mul=node('Multiply',-420,0)
link(rim,mul,'A')
link(tint,mul,'B')
out(mul,'EMISSIVE_COLOR')
out(node('Constant',-420,240,r=.49),'OPACITY')
finish(m)
veil=m
m=mat('PP_MobaFogOfWar')
m.set_editor_property('material_domain',u.MaterialDomain.MD_POST_PROCESS)
world=node('WorldPosition',-1600,0)
origin=node('VectorParameter',-1600,220,parameter_name='Origin',default_value=u.LinearColor(-8500,-2600,0,1))
extent=node('VectorParameter',-1240,340,parameter_name='Extent',default_value=u.LinearColor(17000,5200,1,1))
diff=node('Subtract',-1270,0)
link(world,diff,'A')
link(origin,diff,'B')
div=node('Divide',-1080,0)
link(diff,div,'A')
link(extent,div,'B')
uv=node('ComponentMask',-890,0,r=True,g=True,b=False,a=False)
link(div,uv)
sat=node('Saturate',-740,0)
link(uv,sat)
mask=node('TextureSampleParameter2D',-570,0,parameter_name='VisionMap',texture=load('/Engine/EngineResources/WhiteSquareTexture'),sampler_source=u.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
link(sat,mask,'UVs')
scene=node('SceneTexture',-540,-280,scene_texture_id=u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
col=node('ComponentMask',-290,-240,r=True,g=True,b=True,a=False)
link(scene,col)
v=node('LinearInterpolate',-280,150,const_a=.36,const_b=1.)
link(mask,v,'Alpha','R')
mul=node('Multiply',-80,0)
link(col,mul,'A')
link(v,mul,'B')
out(mul,'EMISSIVE_COLOR')
finish(m)
u.log('ASSEMBLY fog shader')
reveal=bp(gas+'GE_State_Revealed',u.GameplayEffect)
p=defaults(reveal)
p.modify()
duration=p.get_editor_property('duration_magnitude')
duration.import_text('(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value=2))')
p.set_editor_properties(dict(duration_policy=u.GameplayEffectDurationType.HAS_DURATION,duration_magnitude=duration))
comps=p.get_editor_property('ge_components')
tc=next((x for x in comps if x.get_class().get_name()=='TargetTagsGameplayEffectComponent'),None)
if not tc:
    tc=u.new_object(u.load_class(None,'/Script/GameplayAbilities.TargetTagsGameplayEffectComponent'),outer=p)
    p.set_editor_property('ge_components',list(comps)+[tc])
tags=tc.get_editor_property('InheritableGrantedTagsContainer')
tags.import_text('(Added=(GameplayTags=((TagName="State.Revealed"))))')
tc.set_editor_property('InheritableGrantedTagsContainer',tags)
save(reveal)
setup(load(base+'Game/BP_MobaGameState'),reveal_effect=reveal.generated_class(),bush_material=veil)
by={a.get_actor_label():a for a in actors.get_all_level_actors()}
for i,label in enumerate(['TopBlue','TopRed','BotBlue','BotRed'],1):
    trigger=by['Trigger_Bush_'+label]
    ext=trigger.get_component_by_class(u.BoxComponent).get_scaled_box_extent()
    bush=place('Bush_'+str(i),cls('MobaBushVolume'),trigger.get_actor_location(),trigger.get_actor_rotation())
    bush.set_editor_property('bush_id',i)
    comp(bush,'region').set_box_extent(ext)
    u.log('ASSEMBLY bush '+str(i)+' '+str(ext))
fog=place('MobaFog',cls('MobaFogOfWarActor'),u.Vector(),u.Rotator())
fog.set_editor_property('fog_material',m)
assert level.save_current_level()
u.log('ASSEMBLY 4 COMPLETE')
