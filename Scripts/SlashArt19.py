"""Runtime-independent geometry in the UE asset registry. One continuous UV chart per stroke."""
fx19=base+'Presentation/SlashFX/'

def arc19(degrees):
    # Local forward at U=.5, a cambered cutting surface with a feather on either side.
    def sample(f,v):
        a=math.radians(degrees)*(f-.5)
        span=sin(f*pi)**.61
        radius=103.-49.*(1.-v)*(.09+.91*span)-12*(1.-f)**2
        height=(7.*sin(v*pi)-4.*(1-v))*span+4.*(f-.5)
        return polar19(a,radius,height),(0,0,1),(f,v)
    return Mesh19().grid(round(degrees*.68),15,sample)

def ribbon19(helix=False):
    mesh=Mesh19()
    for angle in [0,pi*.5]:
        def sample(f,v):
            a=angle+(f*tau*1.42 if helix else 0)
            rad=(13 if helix else 0)+(v-.5)*(13 if helix else 21)
            return (100*f,rad*cos(a),rad*sin(a)),(0,-sin(a),cos(a)),(f,v)
        mesh.grid(80,6,sample)
    return mesh

def disc19():
    return Mesh19().grid(1,1,lambda x,y:((x*2-1,y*2-1,0),(0,0,1),(x,y)))

def spark19():
    import random
    rng=random.Random(9356)
    mesh=Mesh19()
    # Three-dimensional fan of lancets. Strong forward bias in +X.
    for i in range(24):
        a=tau*i*.618
        c=rng.uniform(-.37,1.) if i<17 else rng.uniform(.5,1.)
        d=(c,sqrt(1.-c*c)*cos(a),sqrt(1.-c*c)*sin(a))
        e=norm19(cross19(d,(0,0,1)))
        b=norm19(cross19(d,e))
        radius=rng.uniform(29.,108.)
        cut=rng.uniform(.06,.54)
        for side in (e,b):
            def sample(f,v):
                p=add19(mul19(d,radius*lerp19(cut,1.,f)),mul19(side,(v-.5)*(12.-5*f)))
                return p,cross19(d,side),(f,v)
            mesh.grid(4,2,sample)
    return mesh

def slash_mat19():
    graph=Shader19(fx19+'M_MobaSlashArc','TRANSLUCENT')
    graph.pin('Clock','Time').scalar(Progress=.16,Opacity=1.,NoiseScale=1.,Rune=0.)
    graph.colors(CoreColor=(4.,2.5,1.12),MainColor=(2.,.18,.007),EdgeColor=(.24,.003,.011))
    return graph.luminous('Progressive cut / ink erosion / cutting edge',"""
float p=saturate(Progress);
float h=saturate((p+.122)*4.74);
float t=UV.x;
float v=UV.y;
float a=t*NoiseScale;
float u=Clock*2.1-7.*a;
float warp=.49*sin(u*3.+v*5.)+.19*sin(a*51.-Clock*10.+v*14.)+.15*sin(137.*a+9.*v);
float phase=a*52.-Clock*12.-9.*v+2.32*warp;
float fine=sin(phase*3.2+3.*warp)*.28+sin(phase-4.*warp)*.5+.22*sin(phase*5.71);
float lineY=.736+warp*.039;
float tail=saturate((t-.93*p*p+.20)/(.31+.75*p));
float pointMask=smoothstep(-.014,.20,h-t);
float width=saturate(pointMask*.96+.06)*(.56+.44*smoothstep(.02,.42,t));
float y=(v-lineY)/max(.03,width);
float dist=abs(y);
float aa=clamp(.45*fwidth(v),.004,.035);
float hot=1.-smoothstep(.011,.044+aa,dist);
float edge=1.-smoothstep(.078,.25+aa,dist);
float mass=1.-smoothstep(.065,.58,.79*dist+.045*warp);
float runnel=abs(y+.20-.033*sin(8.*a-.6*Clock)-.046*warp);
float vein=1.-smoothstep(.002,.018+aa,runnel);
float echo=1.-smoothstep(.003,.013+aa,abs(y-.131-.034*warp));
float scorch=smoothstep(.02,.36,dist);
float life=1.-smoothstep(.44,1.,p);
float ash=.55*warp+.45*fine;
float alive=smoothstep(.12,.31,tail+mass*.29+ash*(scorch*.5+p*.16)-p*.39);
float sparks=smoothstep(.52,.86,fine)*scorch*(1.-smoothstep(.25,.67,dist));
float glyph=(1.-smoothstep(.14,.26,abs(frac(36.*t)-.5)))*(1.-smoothstep(.035,.10,abs(y+.35)));
float mist=saturate(mass*(.77+.51*ash)+.30*edge);
float3 body=lerp(EdgeColor.rgb,MainColor.rgb,saturate(.28*mist+.72*edge+.18*ash));
float filament=saturate(vein*.85+echo*.69+glyph*Rune+.45*sparks);
float3 hue=lerp(body,lerp(MainColor.rgb,CoreColor.rgb,.65),filament);
hue=lerp(hue,CoreColor.rgb,hot);
float fade=smoothstep(0.,.063,t)*smoothstep(.0,.026,h-t)*smoothstep(0.,.105,v)*(1.-smoothstep(.89,1.,v));
float pigment=max(max(.98*hot,filament),max(edge*.79,mist*.95));
return float4(hue,Opacity*fade*alive*life*pigment);
""")

def ray_mat19():
    graph=Shader19(fx19+'M_MobaRay','TRANSLUCENT')
    graph.pin('Clock','Time').scalar(Progress=0.,Opacity=1.,Mode=0.,NoiseScale=1.)
    graph.colors(CoreColor=(3.,3.2,5.),MainColor=(.67,.055,2.33),EdgeColor=(.19,.006,.5))
    return graph.luminous('Light stream / laser / hot sparks',"""
float x=UV.x;
float v=abs(UV.y-.5)*2.;
float t=Clock*7.-x*18.*NoiseScale;
float a=sin(t+sin(t*1.6))*.5+.5;
float stroke=1.-smoothstep(.03,.163,v);
float softness=pow(saturate(1.-v),1.8);
float edge=1.-smoothstep(.04,.54,v);
float taper=smoothstep(.0,.035,x)*(1.-smoothstep(.965,1.,x));
if(Mode>.5){
    float k=Mode>1.5?x:sin(3.141593*x);
    float width=.16+.81*sqrt(max(k,0.));
    stroke=1.-smoothstep(.038,.164,v/max(width,.08));
    softness*=width;
    taper*=saturate(k*2.4);
}
float3 rgb=lerp(EdgeColor.rgb,MainColor.rgb,saturate(edge*.81+a*.23));
rgb=lerp(rgb,CoreColor.rgb*(.91+.21*a),stroke);
float fade=1.-smoothstep(.48,1.,Progress);
return float4(rgb,max(softness*.84,stroke)*fade*Opacity*taper);
""")

def glyph_mat19():
    graph=Shader19(fx19+'M_MobaAstrarium','TRANSLUCENT')
    graph.pin('Clock','Time').scalar(Progress=.08,Opacity=1.,Mode=0.,NoiseScale=1.)
    graph.colors(CoreColor=(2.5,2.,.81),MainColor=(.03,.92,2.7),EdgeColor=(.01,.10,.42))
    return graph.luminous('Clock / ground shock / etched fault lines',"""
float2 uv=UV*2.-1.;
float r=length(uv);
float a=atan2(uv.y,uv.x+.000001);
float t=Clock*.67;
float p=Progress;
float aa=clamp(.58*fwidth(r),.0015,.012);
float thin=1.-smoothstep(.002,.006+aa,abs(r-.926));
float track=1.-smoothstep(.003,.014+aa,abs(r-.851));
float bounds=1.-smoothstep(.949,.996,r);
float body=0., filigree=0., shadow=0.;
if(Mode<.5){
    // A gold minute hand and four swept quadrants inside a ring of index marks.
    float angle=(a+t)*.159154943;
    float index=abs(frac(60.*angle)-.5);
    float sector=abs(frac(12.*angle)-.5);
    float l=step(sector,.124);
    float tick=(1.-smoothstep(.045,.18,index))*smoothstep(.779-.069*l,.806-.069*l,r)*(1.-smoothstep(.843,.855,r));
    float scallop=abs(frac(4.*angle+.5)-.5);
    float inner=1.-smoothstep(.001,.009+aa,abs(r-.665-.029*sin(8.*a+8.*t)));
    float flare=1.-smoothstep(.006,.022,abs(.56-r)+.84*scallop);
    float hand=1.-smoothstep(.002,.011+aa,abs(sin(a+t))*r);
    float split=1.-smoothstep(.15,.32,scallop);
    float jewels=abs(r-.885)*1.1+sector*.54;
    filigree=saturate(thin*.86+tick+flare+(1.-smoothstep(.034,.048,jewels))+.61*hand*smoothstep(.15,.85,r));
    body=saturate(track+.82*inner*split+.46*exp(-41.*abs(r-.851)));
    shadow=.35*smoothstep(.58,.72,r)*(1.-smoothstep(.84,.95,r));
} else if(Mode<1.5){
    float swell=.24+.67*(1.-(1.-p)*(1.-p));
    float d=r-swell;
    float swirl=.02*sin(a*14.+r*20.-t*7.)+.026*sin(a*27.-r*13.);
    filigree=1.-smoothstep(.006,.024+aa,abs(d));
    body=1.-smoothstep(.01,.091,abs(d+.039+swirl));
    shadow=.69*exp(-12.*abs(d+.08));
} else if(Mode<2.5){
    float wave=.3*sin(a*4.+r*8.)+.055*sin(r*58.+a*8.)+.031*sin(r*136.-a*16.);
    float lineDist=abs(frac(a*1.909859+wave+.5)-.5)*r;
    float glyphDist=min(abs(r-.54-.024*cos(a*24.)),abs(r-.58));
    float cut=min(lineDist,glyphDist*.94);
    float fade=1.-smoothstep(.45+.34*abs(sin(a*5.)),.96,r);
    filigree=(1.-smoothstep(.0008,.006+aa,cut))*fade;
    body=(1.-smoothstep(.006,.031+aa,cut))*fade;
    shadow=(1.-smoothstep(.019,.081,cut))*fade;
} else {
    // Electromagnetic locks. Rotate three staggered groups at different speeds.
    float teeth=abs(frac((a-t)*1.909859)-.5);
    float gate=smoothstep(.05,.14,teeth);
    float shard=abs(frac((a+t)*.63661977)-.5);
    float chevron=abs(r-.61-shard*.31);
    float crossAxis=min(abs(uv.x),abs(uv.y));
    filigree=max(thin,1.-smoothstep(.009,.022+aa,chevron))*gate;
    body=max(track,1.-smoothstep(.043,.069,abs(r-.782)))*gate;
    body=max(body,(1.-smoothstep(.008,.021+aa,crossAxis))*smoothstep(.18,.64,r));
    shadow=1.-smoothstep(.0,.76,r);
}
float alpha=max(max(filigree,body),.78*shadow)*bounds;
float3 hue=lerp(EdgeColor.rgb,MainColor.rgb,body);
return float4(lerp(hue,CoreColor.rgb,filigree),alpha*Opacity*(1.-smoothstep(.54,1.,p)));
""")

def dome19():
    def surface(f,v):
        s=sin(v*(pi*.49994))
        n=polar19(tau*f,cos(v*pi*.49994),s)
        return mul19(n,50.),n,(f,v)
    return Mesh19().grid(96,32,surface)

def glass19():
    graph=Shader19(fx19+'M_StarShell','TRANSLUCENT')
    graph.pin('Clock','Time').pin('N','PixelNormalWS').pin('V','CameraVectorWS')
    return graph.luminous('Prismatic rim and scattering',"""
float x=saturate(1.-abs(dot(normalize(N),normalize(V))));
float rim=pow(x,3.2);
float ring=pow(saturate(1.-abs(x-.73)*13.),2.);
float a=UV.x*6.2831853;
float h=sin(1.57079*UV.y);
float dust=pow(saturate(cos(a*32.+h*9.-Clock)*sin(h*105.+a*4.+Clock)),18.);
float stripe=exp(-114.*abs(h-.34-.06*cos(8.*a+Clock)));
float3 rgb=lerp(float3(.006,.23,.45),float3(.15,1.29,2.32),rim);
rgb+=float3(.84,1.6,1.67)*(ring+stripe*.7+2.*dust);
return float4(rgb,.018+.38*rim+.17*ring+.13*stripe+.47*dust);
""")

def instance19(label,parent,mode,main,core,edge,amount):
    obj=create(fx19+label,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
    obj.modify()
    e=u.MaterialEditingLibrary
    e.set_material_instance_parent(obj,parent)
    for k,v in [('Mode',mode),('Opacity',amount),('Progress',.0)]:
        assert e.set_material_instance_scalar_parameter_value(obj,k,v)
    for k,v in zip(['MainColor','CoreColor','EdgeColor'],[main,core,edge]):
        assert e.set_material_instance_vector_parameter_value(obj,k,u.LinearColor(*v,1.))
    e.update_material_instance(obj)
    return save(obj)

def layer_mat19(name,code):
    return Shader19(fx19+'M_'+name,'TRANSLUCENT').pin('Clock','Time').pin('N','PixelNormalWS').pin('V','CameraVectorWS').luminous(name,code)

def volumes19():
    layer_mat19('PillarLight',"""
float arc=sin(UV.x*37.699+Clock*8.+UV.y*4.);
float cloud=sin(UV.x*138.23-Clock*4.7+UV.y*7.);
float bolt=smoothstep(.71,.98,.67*arc+.31*cloud);
float fade=pow(1.-UV.y,1.91);
return float4(lerp(float3(1.3,.22,.015),float3(3.,1.89,.19),bolt),fade*(.19+.71*bolt));
""")
    layer_mat19('Crimson',"""
float a=abs(dot(normalize(N),normalize(V)));
return float4(lerp(float3(2.3,.002,.021),float3(6.6,.085,.014),smoothstep(.58,.96,a)),.97);
""")
    layer_mat19('Ion',"""
float r=1.-saturate(abs(dot(normalize(N),normalize(V))));
float plasma=saturate(.34+.26*sin(40.*UV.x+Clock*9.+10.*UV.y));
float3 tone=lerp(float3(.29,.006,.8),float3(1.9,.68,2.8),r*r);
return float4(tone,.115+.36*r*r+.08*plasma);
""")
    layer_mat19('Void',"""
float r=1.-saturate(abs(dot(normalize(N),normalize(V))));
float stripe=sin(50.*UV.y-Clock*8.+UV.x*17.);
float3 tone=lerp(float3(.014,.002,.045),float3(.61,.008,1.63),r*r);
return float4(tone+.04*stripe*float3(.65,.01,1.),.63-.32*r);
""")

def slash_assets19(read_only):
    mat_names={'Slash':'M_MobaSlashArc','Laser':'M_MobaRay','Sundial':'M_MobaAstrarium','Dome':'M_StarShell'}
    mat_names.update({k:'M_'+k for k in ['PillarLight','Crimson','Ion','Void']})
    mesh_names={'Dome':'SM_HourglassDome','Crescent':'SM_SlashCrescent_160','Whirl':'SM_SlashRing_300','Skyfall':'SM_SlashVertical_180',
                'Ray':'SM_LaserBeam_Ribbon','Fan':'SM_LanceSparks','Array':'SM_Astrarium','Coil':'SM_StarHelix'}
    gold=(3.3,1.65,.22)
    pale=(2.5,2.9,3.7)
    blue=(.033,.76,2.35)
    violet=(.52,.035,1.84)
    shade=(.085,.002,.29)
    instances={
        'HelixFrost':('Laser',1,blue,pale,(.008,.13,.57),.97),
        'HelixGilt':('Laser',1,(1.52,.52,.023),gold,(.39,.067,.005),.95),
        'Corona':('Sundial',0,blue,(1.99,1.16,.27),(.006,.054,.27),.73),
        'Reticle':('Sundial',3,violet,gold,shade,1.),
        'Tail':('Laser',1,(1.2,.008,.39),(2.5,.1,.64),(.21,.004,.42),.88),
        'Ruby':('Laser',1,(2.6,.002,.013),(3.5,.07,.013),(.19,.0,.002),1.),
        'Vortex':('Sundial',0,(1.72,.21,.006),gold,(.21,.019,.002),.84)}
    if not read_only:
        volumes19()
        parent={'Slash':slash_mat19(),'Laser':ray_mat19(),'Sundial':glyph_mat19(),'Dome':glass19()}
        for key,(root,*params) in instances.items():
            instance19('MI_'+key,parent[root],*params)
        for k,g,shader in [('Dome',dome19(),'Dome'),('Crescent',arc19(160),'Slash'),('Whirl',arc19(318),'Slash'),('Skyfall',arc19(180),'Slash'),
                           ('Ray',ribbon19(),'Laser'),('Coil',ribbon19(True),'Laser'),('Array',disc19(),'Sundial'),
                           ('Fan',spark19(),'Laser')]:
            g.bake(fx19+mesh_names[k],parent[shader])
    palette=load(base+'Presentation/CombatFX/DA_CombatEffects')
    mat_names.update({k:'MI_'+k for k in instances})
    for field,names in [('volume_meshes',mesh_names),('volume_materials',mat_names)]:
        entries=dict(get19(palette,field).items())
        byname={str(k):v for k,v in entries.items()}
        for k,name in names.items():
            obj=load(fx19+name)
            if read_only:assert byname[k]==obj,(field,k)
            else:entries[u.Name(k)]=obj
            if field=='volume_meshes':
                count=u.get_editor_subsystem(u.StaticMeshEditorSubsystem).get_number_verts(obj,0)
                assert count>=dict(Dome=3000,Crescent=1500,Whirl=3000,Skyfall=1600,Ray=800,Coil=800,Array=4,Fan=400)[k],(name,count)
                u.log(f'P19 LOD {k} {count}')
        if not read_only:
            palette.modify()
            palette.set_editor_property(field,entries)
    shader=load(fx19+'M_MobaSlashArc')
    names={str(s) for t in ('scalar','vector') for s in getattr(u.MaterialEditingLibrary,'get_'+t+'_parameter_names')(shader)}
    assert set('Progress CoreColor MainColor EdgeColor Opacity NoiseScale Rune'.split())<=names,names
    if not read_only:save(palette)
    return palette
