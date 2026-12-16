"""Depth-tested plane and faint outline partners for every local aim layer."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
edit=u.MaterialEditingLibrary
folder=base+'Presentation/Indicators/'
start="""
// Local space of Engine Plane is [-50,50] cm. +X is always the cast direction.
float2 p=LocalPoint.xy*.02;
float2 halfSize=float2(LengthCm,WidthCm)*.5;
float2 cm=p*halfSize;
float r=length(cm), y=abs(cm.y), u=.5+.5*p.x;
float a=atan2(cm.y,cm.x+1.e-5);
// Distance derivatives keep the main stroke near two screen pixels at any zoom.
float d=halfSize.x-r;
float wash=0., ink=1.;
"""
shapes={
    'LandingRing':"""
float nearest=min(abs(cm.x),y);
float arms=min(2.6-nearest,22.-r);
d=max(min(d,r-halfSize.x+7.),max(arms,6.-r));
wash=.98;
""",
    'LandingPath':"""
d=1.9-y;
ink=step(.42,frac((cm.x+halfSize.x)/26.));
""",
    'OuterRange':"""
ink=lerp(.52,step(.35,frac(a*12.732395)),GoldGuide);
""",
    'SelfAoE':"wash=.21;",
    'TargetAoE':"wash=.22;",
    'LockReticle':"""
float axis=min(abs(cm.x),y);
float pixelRadius=max(.5,fwidth(r));
d=min(d,max(1.9*pixelRadius-abs(d-6.*pixelRadius),min(1.2*pixelRadius-axis,r-halfSize.x*.48)));
wash=.05;
""",
    'Tether':"d=2.-y; ink=.65;",
    'Rectangle':"""
d=min(halfSize.x-abs(cm.x),halfSize.y-y);
wash=.21+.025*step(u,Charge);
""",
    'LineArrow':"""
float tail=(1.-u)*LengthCm;
float w=min(RailWidth*.38,LengthCm*.074);
float head=min(.26*LengthCm,1.8*w);
float shaft=w-y;
float tip=tail*1.55*w/max(head,.01)-y;
d=min(LengthCm-tail,min(tip,max(shaft,head-tail)));
wash=.22;
"""}
main="""
float px=max(.35,fwidth(d));
float edge=1.-smoothstep(2.8,3.9,d/px);
float mask=smoothstep(-.45,.45,d/px);
float3 color=lerp(PrimaryColor.rgb,CoreColor.rgb,.24*edge*(1.-GoldGuide));
return float4(color,mask*lerp(wash,.99*ink,edge)*lerp(1.,.72,Echo));
"""
outline="""
float px=max(.35,fwidth(d));
float thin=1.-smoothstep(.28,.94,abs(d/px-.73));
return float4(PrimaryColor.rgb,.115*thin*ink);
"""
def material(kind,code,through):
    m=create(folder+'M12_'+kind+('_Outline' if through else ''),u.Material,u.MaterialFactoryNew())
    m.modify()
    edit.delete_all_material_expressions(m)
    m.set_editor_properties(dict(blend_mode=u.BlendMode.BLEND_TRANSLUCENT,shading_model=u.MaterialShadingModel.MSM_UNLIT,
                                 two_sided=True,disable_depth_test=through))
    def node(kind,x,y,**props):
        n=edit.create_material_expression(m,getattr(u,'MaterialExpression'+kind),x,y)
        if props:n.set_editor_properties(props)
        return n
    src=u.MaterialPositionTransformSource
    def space(key):return getattr(src,min((x for x in dir(src) if x==key or x.endswith('_'+key)),key=len))
    local=node('TransformPosition',-1100,-410,transform_source_type=space('WORLD'),transform_type=space('LOCAL'))
    assert edit.connect_material_expressions(node('WorldPosition',-1540,-410),'',local,'')
    args={'LocalPoint':local,'ClockTime':node('Time',-1100,-160)}
    for i,k in enumerate(('PrimaryColor','CoreColor')):
        args[k]=node('VectorParameter',-1100,80+i*250,parameter_name=k,default_value=u.LinearColor(.15,.78,1.,1.))
    for i,(k,v) in enumerate(dict(LengthCm=400.,WidthCm=200.,RailWidth=140.,GoldGuide=0.,Charge=-1.,Echo=0.).items()):
        args[k]=node('ScalarParameter',-1100,600+i*180,parameter_name=k,default_value=v)
    pins=[]
    for k in args:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',k)
        pins.append(pin)
    expr=node('Custom',-620,0,inputs=pins,code=start+code+(outline if through else main),
              description=kind,output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for k,n in args.items():assert edit.connect_material_expressions(n,'',expr,k)
    for i,name in enumerate(('EMISSIVE_COLOR','OPACITY')):
        mask=node('ComponentMask',-300,240*i,r=not i,g=not i,b=not i,a=bool(i))
        assert edit.connect_material_expressions(expr,'',mask,'')
        assert edit.connect_material_property(mask,'',getattr(u.MaterialProperty,'MP_'+name))
    edit.recompile_material(m)
    assert m.get_editor_property('disable_depth_test')==through
    return save(m)

bp_aim=load(base+'Presentation/BP_SkillIndicator')
pairs={}
props={}
for key,shader in shapes.items():
    primary,edge=(material(key,shader,d) for d in (False,True))
    pairs[primary]=edge
    props[key+'Material']=primary
guide=setup(bp_aim,plane_mesh=load('/Engine/BasicShapes/Plane'),outline_materials=pairs,**props)
for cue in ['LiuEr_Enhanced','Hainuo_Anchor']:
    setup(load(gas+'GameplayCues/GCN_'+cue),guide_class=guide)
assert len(defaults(bp_aim).get_editor_property('outline_materials'))==9
u.log('PHASE14 INDICATORS PASS 18/18')
