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
float ice=step(1.5,Rune);
float minute=step(.5,Rune)*(1.-ice);
float flame=1.-minute-ice;
float lineY=.758+warp*(.009+.016*flame);
float tail=saturate((t-.93*p*p+.20)/(.31+.75*p));
float pointMask=smoothstep(-.014,.187,h-t);
float swell=smoothstep(.02,.67,t);
float width=(.35+.69*swell)*saturate(pointMask*.97+.06)*(1.-.42*minute);
float y=(v-lineY)/max(.04,width);
float dist=abs(y);
float aa=clamp(.46*fwidth(v),.004,.047);
float hot=1.-smoothstep(.012,.04+aa,dist);
float edge=1.-smoothstep(.057,.24+aa,dist);
float ash=.61*warp+.39*fine;
float life=1.-smoothstep(.38,1.,p);
float lick=abs(y+.298-.12*sin(a*21.-Clock*12.+warp)-warp*.123);
float flare=(1.-smoothstep(.004,.017+aa,lick))*smoothstep(-.24,.53,fine);
float strand=abs(y-.123-.034*cos(8.*a-.6*Clock)+.03*warp);
float glint=(1.-smoothstep(.004,.015+aa,strand))*smoothstep(-.36,.37,ash);
float scorch=smoothstep(.054,.29,dist);
float sparks=smoothstep(.51,.79,fine)*scorch*(1.-smoothstep(.3,.71,dist));
float glyph=(1.-smoothstep(.081,.163,abs(frac(36.*t)-.5)))*(1.-smoothstep(.062,.14,abs(y+.44)));
float3 base=lerp(EdgeColor.rgb,MainColor.rgb,saturate(.08+.81*edge+.17*ash));
float filaments=saturate(glyph*minute+glint*.74+flare*.76+sparks*.85);
float3 color=lerp(base,lerp(MainColor.rgb,CoreColor.rgb,.59),filaments);
color=lerp(color,CoreColor.rgb,hot);
float recess=saturate(-y*.92);
float ink=1.-smoothstep(.015,.53+flame*.16,dist-ash*(.12+.16*recess));
float fade=smoothstep(.0,.06,t)*smoothstep(.001,.027,h-t)*smoothstep(.0,.084,v)*(1.-smoothstep(.87,1.,v));
float pigment=max(hot,max(filaments,max(edge*.78,ink*(.58+.23*ash+.12*flame))));
float dissolve=smoothstep(.12,.33,tail+ink*.24+ash*(scorch*.61+p*.19)-p*.41);
return float4(color,Opacity*fade*dissolve*life*pigment);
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
float3 rgb=lerp(EdgeColor.rgb,MainColor.rgb,saturate(edge*.77+a*.18));
rgb=lerp(rgb,CoreColor.rgb*(.91+.21*a),stroke);
float fade=1.-smoothstep(.48,1.,Progress);
if(Mode>2.5){
    float core=saturate(.4*edge+.77*stroke);
    float cap=exp(-25.*abs(x-.93))*(1.-smoothstep(.14,.84,v));
    rgb=lerp(EdgeColor.rgb,MainColor.rgb,.23+.61*softness);
    rgb=lerp(rgb,CoreColor.rgb,saturate(core+cap));
    taper=smoothstep(0.,.01,x)*(1.-smoothstep(.973,1.,x));
    softness=saturate(softness+.23*edge+cap);
}
return float4(rgb,max(softness*.97,stroke)*fade*Opacity*taper);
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
    float swell=.28+.64*(1.-(1.-p)*(1.-p));
    float d=r-swell;
    float swirl=.02*sin(a*14.+r*20.-t*7.)+.026*sin(a*27.-r*13.);
    filigree=1.-smoothstep(.003,.013+aa,abs(d));
    body=(1.-smoothstep(.003,.073,abs(d+.03+swirl)))*(.43+.21*sin(a*23.+t*9.));
    shadow=.51*exp(-11.*abs(d+.05));
} else if(Mode<2.5){
    float wave=.3*sin(a*4.+r*8.)+.055*sin(r*58.+a*8.)+.031*sin(r*136.-a*16.);
    float lineDist=abs(frac(a*1.909859+wave+.5)-.5)*r;
    float glyphDist=min(abs(r-.54-.024*cos(a*24.)),abs(r-.58));
    float branch=abs(frac((a+.2*sin(11.*a+r*5.))*3.81972+.15*wave+.5)-.5)*r;
    float cut=min(lineDist,glyphDist*.93);
    float forks=(1.-smoothstep(.001,.012+aa,branch))*smoothstep(.38,.6,r)*(1.-smoothstep(.74,.92,r));
    float fade=1.-smoothstep(.45+.34*abs(sin(a*5.)),.96,r);
    filigree=(1.-smoothstep(.0008,.006+aa,cut))*fade;
    body=max(.74*forks,(1.-smoothstep(.006,.03+aa,cut))*fade);
    shadow=(1.-smoothstep(.019,.081,cut))*fade;
} else if(Mode>3.5){
    // Swirling cinders draw inwards at the foot of the pole.
    float turn=a+1.31*Clock+3.34*r;
    float lead=.5+.5*cos(turn*3.+.24*sin(6.*turn));
    float stroke=pow(saturate(lead),13.)*smoothstep(.07,.23,r)*(1.-smoothstep(.54,.87,r));
    float scallop=abs(frac(turn*.63662)-.5);
    float jewel=1.-smoothstep(.015,.051,scallop*.88+abs(r-.904));
    filigree=max(max(jewel,thin*.76),stroke);
    body=max(.78*track,stroke+.56*pow(saturate(lead),5.)*smoothstep(.05,.3,r)*(1.-smoothstep(.78,.92,r)));
    shadow=.7*(1.-smoothstep(.73,.97,r))*(1.-stroke);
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
    shadow=1.-smoothstep(.42,.87,r);
    filigree=max(filigree,(1.-smoothstep(.008,.023+aa,abs(r-.34)))*gate);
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
return float4(rgb,.018+.38*rim+.17*ring+.13*stripe+.29*dust);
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
float fade=pow(saturate(1.-UV.y),1.21);
return float4(lerp(float3(1.3,.22,.015),float3(3.,1.89,.19),bolt),fade*(.26+.77*bolt));
""")
    layer_mat19('Crimson',"""
float a=abs(dot(normalize(N),normalize(V)));
float3 crimson=lerp(float3(.29,.001,.009),float3(3.9,.021,.004),smoothstep(.28,.66,a));
return float4(lerp(crimson,float3(5.,1.12,.25),smoothstep(.77,.98,a)),.97);
""")
    layer_mat19('Ion',"""
float r=1.-saturate(abs(dot(normalize(N),normalize(V))));
float plasma=saturate(.34+.26*sin(40.*UV.x+Clock*9.+10.*UV.y));
float filaments=pow(saturate(.5+.49*sin(UV.y*39.+cos(6.283185*10.*UV.x+Clock*4.)*1.78-Clock*9.)),10.);
float3 tone=lerp(float3(.12,.001,.38),float3(1.48,.39,2.83),r*r);
return float4(tone+float3(.38,.081,.68)*filaments,.057+.53*r*r+.076*plasma+.11*filaments);
""")
    layer_mat19('Void',"""
float r=1.-saturate(abs(dot(normalize(N),normalize(V))));
float stripe=sin(50.*UV.y-Clock*8.+UV.x*17.);
float3 tone=lerp(float3(.014,.002,.045),float3(.61,.008,1.63),r*r);
return float4(tone+.04*stripe*float3(.65,.01,1.),.8-.24*r);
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
        'HelixFrost':('Laser',1,(.0,.51,2.13),(.32,2.05,2.66),(.001,.038,.24),.99),
        'HelixGilt':('Laser',1,(1.52,.28,.006),gold,(.23,.013,.005),.86),
        'Corona':('Sundial',0,blue,(1.99,1.16,.27),(.006,.054,.27),.63),
        'Reticle':('Sundial',3,violet,gold,shade,1.),
        'Tail':('Laser',1,(1.2,.008,.39),(2.5,.1,.64),(.21,.004,.42),.88),
        'Ruby':('Laser',1,(2.6,.002,.013),(3.5,.07,.013),(.19,.0,.002),1.),
        'Magnet':('Laser',0,(.32,.008,1.94),(.96,.68,2.43),(.031,.002,.105),.97),
        'Surge':('Laser',1,(1.09,.031,1.9),gold,(.14,.006,.61),.98),
        'Vortex':('Sundial',4,(1.37,.17,.004),gold,(.16,.009,.004),.92)}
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
