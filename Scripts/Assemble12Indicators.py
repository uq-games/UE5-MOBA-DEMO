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
float tick=.5+.5*cos(12.*a+ClockTime*1.4);
float aa=max(1.,.6*length(fwidth(cm)));
float d=halfSize.x-r;
float mark=0.,wash=0.,hot=0.;
"""
shapes={
    'OuterRange':"""
mark=step(.96,tick)*.76*(1.-smoothstep(2.,5.+aa,abs(d-10.)));
wash=.025;
""",
    'SelfAoE':"""
d-=7.;
mark=.56*smoothstep(.86,.99,tick)*(1.-smoothstep(1.,6.+aa,abs(d-14.)));
wash=.12+.14*pow(saturate(r/halfSize.x),4.);
""",
    'TargetAoE':"""
mark=max(1.-smoothstep(1.,6.+aa,abs(r-15.)),step(.97,tick)*(1.-smoothstep(4.,22.,d)));
wash=.16+.17*pow(saturate(r/halfSize.x),4.);
""",
    'LockReticle':"""
float axis=min(abs(cm.x),y);
mark=max((1.-smoothstep(2.,5.+aa,axis))*smoothstep(.46,.75,r/halfSize.x),1.-smoothstep(1.,3.+aa,abs(r-8.)));
wash=.11;
hot=mark;
""",
    'Tether':"""
d=3.-y;
mark=.65*step(.57,frac(cm.x/39.-ClockTime*1.6));
""",
    'Rectangle':"""
d=min(halfSize.x-abs(cm.x),halfSize.y-y);
float front=abs(u-Charge)*LengthCm;
hot=step(0.,Charge)*(1.-smoothstep(2.,7.+aa,front));
float chevron=abs((.88-u)*LengthCm-y*.63);
mark=.85*(1.-smoothstep(2.,6.+aa,chevron));
wash=.16+.3*step(u,Charge);
""",
    'LineArrow':"""
float tail=(1.-u)*LengthCm;
float head=min(.28*LengthCm,RailWidth*.78);
float w=RailWidth*.5;
float split=max(0.,.5-abs(u-.5))*LengthCm*SplitSlope;
float bar=w-y;
float shaft=min(bar,tail-head);
float tip=min(head-tail,tail*RailWidth*.67/head-y);
d=max(shaft,tip);
float twin=abs(y-split);
if(SplitSlope>.01) {
    d=max(d,min(w*.52-twin,min(tail,LengthCm-tail)));
    mark=.93*(1.-smoothstep(1.5,4.+aa,twin));
}
mark=max(mark,(1.-smoothstep(1.,4.+aa,y))*.73);
mark=max(mark,step(.955,cos(25.1327*u))*step(w-14.,y)*step(head,tail));
hot=smoothstep(.76,.98,u);
wash=.15+.13*u;
"""}
main="""
float edge=1.-smoothstep(1.6,4.5+aa,abs(d-3.));
float core=max(edge,mark);
float mask=smoothstep(-aa,aa,d);
// An ink keyline inside the luminous rail keeps it readable over pale stone.
float ink=1.-smoothstep(1.5,3.8+aa,abs(d-8.));
float3 shade=pow(saturate(PrimaryColor.rgb),float3(2.1,1.65,1.3));
float3 color=lerp(shade*.43,shade*1.56,saturate(core+.4*hot));
color=lerp(color,CoreColor.rgb*1.58,.63*hot);
color=lerp(color,shade*.065,.9*ink*(1.-edge));
return float4(color,mask*saturate(1.45*wash+.9*core+.68*ink+hot)*lerp(1.,.7,Echo));
"""
outline="""
float thin=1.-smoothstep(.8,1.8+aa,abs(d-2.));
return float4(PrimaryColor.rgb*.78,.17*thin);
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
    for i,(k,v) in enumerate(dict(LengthCm=400.,WidthCm=200.,RailWidth=140.,SplitSlope=0.,Charge=-1.,Echo=0.).items()):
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
assert len(defaults(bp_aim).get_editor_property('outline_materials'))==7
u.log('PHASE12 INDICATORS PASS 14/14')
