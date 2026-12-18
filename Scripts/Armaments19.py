"""Build the armaments in UE. All geometry is in skeleton-local centimetres."""
weapons19=base+'Presentation/Armaments/'

def enamel19(hero,name):
    queen=hero=='Milady'
    graph=Shader19(weapons19+'M_'+name,'OPAQUE',True)
    graph.pin('Clock','Time').scalar(Charge=0)
    zones=graph.fn('Turned gold / wirework / luminous facets',-1040,-210,"""
float z = (frac(UV.y)-.42)*320.;
float a = UV.x*6.2831853;
float band = floor(UV.y);
float m = 1.-step(.51,abs(band-1.));
float c = step(1.5,band);
float chain = abs(frac(z*.071+UV.x*2.)-.5);
float inset = 1.-smoothstep(.038,.087,chain);
float stud = abs(frac(3.*UV.x+.5)-.5)*9.5 + abs(frac(.055*z+.5)-.5)*6.;
float star = (1.-smoothstep(.04,.23,abs(stud-.86)))*smoothstep(15.,20.,abs(z));
float seam = 1.-smoothstep(.11,.29,abs(sin(3.*a+z*.034)));
float inlay = max(star,max(seam*.83,inset*.57));
float polish = .54+.28*cos(a*3.+z*.065)+.18*sin(z*.25-Clock*4.);
float flow = pow(saturate(.54+.46*sin(Clock*6.-z*.135+2.*a)),2.)*(.1+.9*Charge);
return float4(max(m,inlay*(1.-c)), c, polish, flow*max(c,inlay)*smoothstep(-28.,29.,z));
""",4,**graph.inputs)
    color='float3(.113,.005,.195)' if queen else 'float3(.008,.032,.098)'
    light='float3(.58,.086,1.)' if queen else 'float3(.02,.66,1.)'
    graph.put('BASE_COLOR',-510,f"""
float3 base=lerp({color},float3(.93,.48,.105),K.x);
return lerp(base,{light},K.y)*(.58+.42*K.z);
""",3,K=zones)
    graph.put('METALLIC',-265,'return lerp(.28,.84,K.x)*(1.-K.y);',K=zones)
    graph.put('ROUGHNESS',-55,'return .215+.11*K.z;',K=zones)
    graph.put('EMISSIVE_COLOR',194,f"""
float3 n=normalize(N);
float3 r=reflect(-normalize(V),n);
float rim=pow(1.-saturate(dot(n,V)),2.35);
float spec=pow(saturate(1.-abs(dot(r,normalize(float3(.58,.72,.35)))-.15)*1.6),5.);
float3 warm=float3(1.,.55,.148);
float3 azure={light};
float3 gilded=lerp({color}*(.44+spec*2.1)+rim*azure*.28,warm*(.22+.79*spec+.32*rim+.08*K.z),K.x);
float3 jewel=azure*(.55+K.z*.84+rim*.31)+float3(.76,.87,1.)*(spec*1.65+.23*rim);
return lerp(gilded,jewel,K.y)+K.w*float3(.18,1.1,2.)*1.47;
""",3,K=zones,N=graph.node('PixelNormalWS',-1050,165),V=graph.node('CameraVectorWS',-1050,345))
    return graph.finish()

def edge19():
    return Shader19(weapons19+'M_FateEdge','TRANSLUCENT').pin('Clock','Time').luminous('Aster edge / prismatic spine',"""
float z=UV.x;
float v=UV.y;
float l=abs(v-.34-.13*z);
float inner=1.-smoothstep(.004,.044,l);
float edge=1.-smoothstep(.021,.123,min(v,1.-v));
float phase=Clock*6.1-z*17.+v*4.;
float w=sin(phase+sin(phase*.81)*.36);
float bevel=smoothstep(.36,.39,v-.12*z);
float glint=pow(saturate(w),6.);
float3 cold=lerp(float3(.002,.091,.47),float3(.008,1.25,2.85),bevel);
float3 color=lerp(cold,float3(2.8,4.6,5.),edge)+.53*glint*float3(.43,1.,1.);
color=lerp(color,float3(2.3,1.41,.42),inner);
float opacity=smoothstep(.0,.22,z)*(.83+.17*max(inner,edge));
return float4(color,opacity);
""")

def cinder19():
    return Shader19(weapons19+'M_Cinder','TRANSLUCENT').pin('Clock','Time').scalar(Power=1).luminous('Coiling embers / hot filament',"""
float stratum=floor(UV.y);
float v=frac(UV.y)*2.-1.;
float x=UV.x;
float phase=x*13.-Clock*(4.5+Power)+stratum*2.39;
float noise=sin(phase)+.46*sin(2.74*phase+v)+.22*sin(phase*5.28+v*2.3);
float stretch=saturate(1.34-.78*x+.18*noise);
float d=abs(v+.17*noise);
float cloud=1.-smoothstep(.04,.91*stretch+.082,d);
float tip=smoothstep(.0,.42,x)*(1.-smoothstep(.60,.99,x));
float spine=(1.-smoothstep(.01,.11,abs(v-.38*noise)))*tip;
float path=sin(23.*x+stratum+Clock*9.)+.26*sin(x*61.-Clock*12.);
float wire=(1.-smoothstep(.012,.071,abs(v-.44*path)))*tip;
float h=saturate(Power-1.);
float full=saturate(Power-2.);
float3 color=lerp(float3(.164,.001,.014),float3(1.45,.046,.003),cloud);
color=lerp(color,float3(2.+1.8*h,.21+.67*h,.013+.13*h),cloud*cloud*tip);
color+=float3(2.4,.37+.61*h,.045)*spine;
color+=wire*lerp(float3(.67,0.,.024),float3(3.4,2.12,.463),full);
float thin=step(2.,stratum);
float alpha=cloud*tip*(.54+.34*h)+.82*spine+wire*.88;
return float4(color,saturate(alpha*lerp(1.,.34+.66*h,thin)));
""")


def art19(hero,name,crown):
    queen=hero=='Milady'
    m=Mesh19()
    r=get19(grip19(hero),'radius')
    foot=-46 if queen else -74
    neck=crown-(18 if queen else 26)
    m.lathe([(foot,0),(foot+4,2.18),(foot+9,1.69),(-14,r),(-12,r),(12,r),(neck-8,r+.24),
             (neck,2.7),(neck+6,2.32),(neck+7,0)])
    # Pointed metal heel, stacked lips and two fine collars framing a leather grip.
    m.lathe([(foot-3,.02),(foot+3,2.95),(foot+5,3.03),(foot+6,2.47),(foot+7,2.82),
             (foot+9,2.82),(foot+10,2.01),(foot+11,1.77)],1,10,True)
    for z in (foot+12,-12,11,neck-11,neck-7):
        m.lathe([(z,r),(z+.35,r+.55),(z+1.1,r+.55),(z+1.45,r)],1,20)
    m.lathe([(neck-5,1.89),(neck-2,3.24),(neck,3.83),(neck+.52,2.75),(neck+3,3.33),
             (neck+4.2,4.45),(neck+5,4.45),(neck+6,3.78),(neck+6.2,.02)],1,12,True)
    m.lathe([(neck+.14,2.74),(neck+.65,3.15),(neck+1.96,3.29),(neck+2.42,2.93)],2)
    for i in range(3):
        phi=tau*i/3
        for z0,z1 in [(foot+10,-14),(14,neck-3)]:
            m.wire(lambda t:polar19(phi+t*tau*1.27,lerp19(r+.04,r+.35,t),lerp19(z0,z1,t)),.119,1,32,5)
        m.wire(lambda t:polar19(phi+t*2.04,2.11+3.63*sin(pi*t),neck-10+16*t),lambda t:.18+.48*sin(t*pi),1,18)
    # Iris and asymmetric long prongs on an open crown. Every piece is solid geometry.
    for i in range(4):
        a=i*pi/2+pi*.25
        length=(23 if i%2 else 17) if queen else (30 if i%2 else 40)
        span=(7.35 if queen else 11.6)*(1 if i%2 else 1.16)
        def prong(t):
            return polar19(a+(.27 if queen else .99)*sin(t*pi),2.4+span*sin(t*pi*.78)**1.7,neck+3+t*length)
        m.wire(prong,lambda t:(1.04 if queen else 1.3)*(1.12-t**2.5)+.49*sin(t*3*pi)**2,1,26,8)
        m.wire(lambda t:polar19(a-.46+t*1.24,3.15+span*.57*sin(t*2.46),neck+3+t*length*.65),
               lambda t:.048+.62*sin(pi*t),2 if i%2 else 1,20,5)
    jewel=Mesh19()
    w=5.55 if queen else 7.24
    jewel.lathe([(-w*1.56,.015),(-w*.12,w*.99),(0,w),(w*.48,w*.87),
                 (1.69*w,.015)],2,6 if queen else 5,True)
    jewel.lathe([(-.53,w*.91),(0,w*1.03),(.63,w*.91)],1,6 if queen else 5,True)
    halo=Mesh19()
    for i,(r,tilt) in enumerate([(w*2.74,0),(w*2.45,.69)]):
        if queen:
            # Pointed, stepped coronet instead of a second celestial clock.
            def coronet(t):
                a=t*tau
                wave=(.5+.5*cos(6*a))**2
                return polar19(a,r*(.88+.09*wave),4.4*wave-4+i*6.1)
            halo.wire(coronet,.24 if i else .49,2 if i else 1,96)
        else:
            halo.wire(lambda t:(r*cos(t*tau),r*sin(t*tau)*cos(tilt),r*sin(t*tau)*sin(tilt)),
                      .249 if i else .32,1 if i else 2,64)
    for i in range(12):
        a=tau*i/12
        if queen and not i%2:
            halo.wire(lambda t:polar19(a,w*2.57-.62*sin(t*pi),.3+t*10),
                      lambda t:.12+1.15*sin(pi*t)**1.4,1,12,6)
        elif not queen:
            halo.wire(lambda t:polar19(a,w*2.74+(.62 if i%3 else 2.7)*t,0),lambda t:.36*(1.-t)+.04,1,2)
    for part,mesh in [('',m),('Jewel',jewel),('Orbit',halo)]:
        mesh.bake(weapons19+'SM_'+name+part,load(weapons19+'M_'+name))

def magic19():
    # Four swept bezier-like prism flanges with a shared spine and two short barbs.
    edge=Mesh19()
    for i,z0,z1,span,offset in [(0,41,135,21,16),(1,48,119,13,9),(2,64,109,9,14),(3,66,108,9,14)]:
        a=i*pi*.5 if i in (0,3) else (3-i)*pi*.5
        def body(t,v):
            bend=offset*t**3
            arch=sin(t*pi)**.84
            width=span*(.996-(1.-t)**3)*arch
            x=bend+width*((v-.08)*1.56)
            y=arch*(1.-abs(2.*v-1.))*3
            return (x*cos(a)-y*sin(a),x*sin(a)+y*cos(a),lerp19(z0,z1,t)),(-sin(a),cos(a),0),(t,v)
        edge.grid(42,8,body)
    edge.bake(weapons19+'SM_FateEdge',edge19())
    flame=Mesh19()
    for i in range(5):
        def tongue(t,v):
            a=i*tau/5+3.54*t+.35*sin(i+t*9.)+(v-.5)*1.65
            d=4.2+sin(t*pi)*(2.15+i*.66)+t*t*4
            return (d*cos(a),26-t*(48+3.55*i),d*sin(a)),(cos(a),0,sin(a)),(t,i+.001+.998*v)
        flame.grid(32,5,tongue)
    flame.bake(weapons19+'SM_Cinder',cinder19())

def equip19(read_only):
    for hero,cue,name,crown in [('Hainuo','Fate','FateStaff',97),('Milady','Scepter','MiladyScepter',66),('LiuEr','Cinder',None,0)]:
        path=gas+'GameplayCues/GCN_Weapon_'+cue
        b=load(base+'Character/BP_Hero_'+hero)
        g=load(path) if read_only else bp(path,'MobaGCN_Armament')
        tagname='GameplayCue.Weapon.'+cue
        equip=dict(gameplay_cue_tag=tag(tagname))
        def part(label):
            obj=load(weapons19+'SM_'+label)
            mat=load(weapons19+'M_'+(name if name and label.startswith(name) else label))
            assert obj.get_material(0)==mat
            assert u.get_editor_subsystem(u.StaticMeshEditorSubsystem).get_number_verts(obj,0)>48
            return obj
        if name:
            if not read_only:
                enamel19(hero,name)
                art19(hero,name,crown)
            equip.update(shaft=part(name),gem=part(name+'Jewel'),halo=part(name+'Orbit'),grip=grip19(hero),crown_height=crown)
            if hero=='Hainuo':equip['edge']=part('FateEdge')
            assert 'Charge' in [str(s) for s in u.MaterialEditingLibrary.get_scalar_parameter_names(equip['shaft'].get_material(0))]
        else:
            equip.update(edge=part('Cinder'),front_socket_offset=u.Vector(0,-111,0),rear_socket_offset=u.Vector(0,106,0))
        if not read_only:
            setup(g,**equip)
            setup(b,weapon_cue=tag(tagname))
        for k,v in equip.items():
            actual=get19(defaults(g),k)
            if k in ('gameplay_cue_tag','grip'):assert actual.export_text()==v.export_text(),(k,v,actual)
            else:assert actual==v,(k,v,actual)
        assert tagname in get19(defaults(b),'weapon_cue').export_text()
        u.log('P19 MOUNT '+str((hero,tagname,sorted(equip))))
