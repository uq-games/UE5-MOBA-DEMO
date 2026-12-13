"""Compile UV-based RGBA graphs for world billboards and screen-space UI."""
edit=u.MaterialEditingLibrary
def finish_material(mat,shader,params):
    def node(kind,x,y,**kw):
        n=edit.create_material_expression(mat,getattr(u,'MaterialExpression'+kind),x,y)
        if kw:n.set_editor_properties(kw)
        return n
    args={'Coord':node('TextureCoordinate',-1150,-450),'ClockTime':node('Time',-1150,-220)}
    for i,(key,val) in enumerate(params.items()):
        args[key]=node('ScalarParameter',-1150,i*190,parameter_name=key,default_value=val)
    slots=[]
    for name in args:
        pin=u.CustomInput()
        pin.set_editor_property('input_name',name)
        slots.append(pin)
    main=node('Custom',-740,0,description='Overhead Sigils',inputs=slots,code=shader,
              output_type=u.CustomMaterialOutputType.CMOT_FLOAT4)
    for name,source in args.items():
        assert edit.connect_material_expressions(source,'',main,name)
    for y,alpha,prop in [(0,False,'EMISSIVE_COLOR'),(260,True,'OPACITY')]:
        mask=node('ComponentMask',-350,y,r=not alpha,g=not alpha,b=not alpha,a=alpha)
        assert edit.connect_material_expressions(main,'',mask,'')
        assert edit.connect_material_property(mask,'',getattr(u.MaterialProperty,'MP_'+prop))
    edit.recompile_material(mat)
    save(mat)

def ui_graph(name,shader,**params):
    graph=create(ui+name,u.Material,u.MaterialFactoryNew())
    graph.modify()
    edit.delete_all_material_expressions(graph)
    graph.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_UI,blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    finish_material(graph,shader,params)
    return graph

emblem_code="""float2 p=Coord*2.-1.;
float3 gold=float3(2.7,1.42,.12), mint=float3(.025,1.48,2.4), snow=float3(2.5,2.3,1.7);
float3 night=float3(.009,.02,.072), berry=float3(2.46,.022,.49);
float tt=ClockTime;
float prog=saturate(RadialProgress);
float ink=0, a=0;
float3 col=night;

{
    bool bomb=EmblemKind>.5;
    float left=3.*prog;
    float flash=bomb && left<.8 ? .5+.5*cos(left*31.416):0.;
    float hit=pow(saturate(1.-frac((3.-left)*2.)),4.);
    float breath=.5+.5*cos(tt*8.);
    p/=bomb ? .91+.085*hit : .97+.023*breath;
    float r=length(p);
    float ang=atan2(p.x,-p.y+.00001);
    float sweep=frac(ang/6.2831853+1.);
    float aa=clamp(fwidth(r)*.57,.014,.075);
    float arc=1.-smoothstep(.038,.044+aa,abs(r-.82));
    float3 glow=bomb?lerp(float3(.69,.045,1.55),snow,flash):mint;
    float3 rim=bomb?lerp(berry,snow,flash):gold;
    float track=1.-smoothstep(.08,.1+aa,abs(r-.82));
    col=lerp(night,glow*.18,track);
    col=lerp(col,glow,arc*step(sweep,prog));
    a=max(.92*track,.88*(1.-smoothstep(.49,.61,r)));
    if (bomb)
    {
        float phase=ang+tt*4.;
        float cog=step(.05,cos(phase*8.));
        float ring=1.-smoothstep(.072,.092+aa,abs(r-.49-.068*cog));
        float sparks=step(.73,cos(phase*4.))*(1.-smoothstep(.09,.1+aa,abs(r-.63)));
        float shock=hit*(1.-smoothstep(.036,.06+aa,abs(r-.29-.43*hit)));
        ink=max(max(sparks,ring),shock);
        col=lerp(col,glow,ink);
        float core=1.-smoothstep(.19,.31+aa,r);
        col=lerp(col,lerp(rim,snow,saturate(1.-r*5.+hit*.51)),core);
        a=max(a,ink);
    }
    else
    {
        float2 q=abs(p);
        float gem=q.x*1.48+q.y;
        float edge=1.-smoothstep(.04,.065+aa,abs(gem-.59));
        float axis=1.-smoothstep(.0,.07+aa,min(q.x,q.y)+.16*r-.10);
        float face=1.-smoothstep(.4,.5+aa,gem);
        col=lerp(col,glow*(p.x>.0?.68:.35),face);
        col=lerp(col,rim,edge);
        col=lerp(col,snow,axis*(1.-smoothstep(.15,.75,r)));
        col*=1.+Echo*(.45+.36*breath);
        a=max(a,edge);
    }
}
return float4(col,saturate(a));"""
