"""Apply the arena art pass to MobaDemo in UE 5.9 Editor. L_Mojia1v1 must be open, outside PIE."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
assert not u.EditorLevelLibrary.get_pie_worlds(True)
assert u.get_editor_subsystem(u.UnrealEditorSubsystem).get_editor_world().get_name()=='L_Mojia1v1'
by={a.get_actor_label():a for a in actors.get_all_level_actors()}
def framing():
    b=load(base+'Camera/BP_MobaCameraRig')
    rig=defaults(b)
    rig.modify()
    boom=comp(rig,'camera_boom')
    boom.set_editor_properties(dict(target_arm_length=1770.,relative_rotation=u.Rotator(pitch=-51.0,yaw=-45.,roll=0.)))
    comp(rig,'top_down_camera').set_editor_property('field_of_view',67.)
    setup(b,min_zoom_length=1150.,max_zoom_length=2530.,zoom_step=140.)
    for path,size,bar in [('Character/BP_Hero_LiuEr',1.33,237),('Character/BP_Hero_Milady',1.39,243),('Character/BP_Hero_Hainuo',1.32,239),('Minions/BP_Summon_LiuErClone',1.33,237)]:
        b=load(base+path)
        obj=defaults(b)
        obj.modify()
        # Leave the networked root and capsule alone. The skeletal mesh origin is already at the feet.
        comp(obj,'mesh').set_editor_property('relative_scale3d',u.Vector(size,size,size))
        comp(obj,'overhead_health_bar_component').set_editor_property('relative_location',u.Vector(0,0,bar))
        save(b)
    for side in ['Blue','Red']:
        tower=by[side+'_Outer_Turret']
        tower.modify()
        tower.set_actor_scale3d(u.Vector(.9,.9,.73))
        bar=by['CombatTurret_'+side].get_component_by_class(u.WidgetComponent)
        bar.modify()
        bar.set_editor_property('relative_location',u.Vector(0,0,405))

def daylight():
    sun=by['Sun_DirectionalLight']
    sun.modify()
    sun.set_actor_rotation(u.Rotator(pitch=-61,yaw=-24,roll=0),False)
    sun.light_component.modify()
    sun.light_component.set_intensity(3.55)
    sun.light_component.set_editor_property('temperature',6250.)
    sky=by['Ambient_SkyLight'].light_component
    sky.modify()
    sky.set_intensity(2.65)
    sky.set_light_color(u.LinearColor(.84,.96,1.,1.))
    for name,a in by.items():
        if not isinstance(a,u.PointLight):continue
        for key,power in [('HealPack_Light',65),('Fountain_Glow',260),('Crystal_Glow',385),('Bridge_Glow',170),('Turret_Glow',215),('Light_Lane',165)]:
            if key in name:
                a.light_component.modify()
                a.light_component.set_intensity(power)
                break
    pp=by['Global_PostProcessVolume']
    pp.modify()
    settings=pp.get_editor_property('settings')
    for key,value in dict(auto_exposure_min_brightness=.85,auto_exposure_max_brightness=.85,auto_exposure_bias=.08,
                          bloom_intensity=.25,vignette_intensity=.055,motion_blur_amount=0.,
                          color_saturation=u.Vector4(1.04,1.07,1.08,1.08),
                          color_gamma=u.Vector4(1.03,1.055,1.07,1.0),
                          color_gain=u.Vector4(.995,1.025,1.035,1.0)).items():
        settings.set_editor_property('override_'+key,True)
        settings.set_editor_property(key,value)
    pp.set_editor_property('settings',settings)
# Rebuild a project-owned decal with the same Tint/Strength interface as SkillIndicator and SkillImpact.
def glyph(name,kind):
    edit=u.MaterialEditingLibrary
    m=create(base+'Presentation/'+name,u.Material,u.MaterialFactoryNew())
    m.modify()
    edit.delete_all_material_expressions(m)
    m.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_DEFERRED_DECAL,blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    def node(k,x,y,**kwargs):
        obj=edit.create_material_expression(m,getattr(u,'MaterialExpression'+k),x,y)
        obj.set_editor_properties(kwargs)
        return obj
    def link(a,b,key='',src=''):
        assert edit.connect_material_expressions(a,src,b,key),key
    def output(a,key,src=''):
        assert edit.connect_material_property(a,src,getattr(u.MaterialProperty,'MP_'+key)),key
    uv=node('TextureCoordinate',-1450,-190)
    clock=node('Time',-1450,20)
    strength=node('ScalarParameter',-1450,260,parameter_name='Strength',default_value=1.)
    tint=node('VectorParameter',-800,-340,parameter_name='Tint',default_value=u.LinearColor(.03,.72,1.,1))
    custom=node('Custom',-1060,30)
    inp=[]
    for key in ('LocalUV','Seconds','Power'):
        entry=u.CustomInput()
        entry.set_editor_property('input_name',key)
        inp.append(entry)
    # Ground footprint remains at the authored outer radius. All decorative marks stay inside it.
    code="""
float2 p=(LocalUV*2.0-1.0)/0.805;
float r=length(p);
float a=atan2(p.y,p.x+0.00001);
float aa=clamp(fwidth(r)*0.8,0.002,0.03);
float rim=1-smoothstep(0.013,0.013+aa,abs(r-0.985));
float dash=smoothstep(-0.25,0.05,cos(12*a+Seconds*0.85));
float key=1-smoothstep(0.04,0.055+aa,abs(r-0.923)+abs(sin(4*a))*0.22);
float hairline=1-smoothstep(0.006,0.006+aa,abs(r-0.885));
float fill=(1-smoothstep(0.96,1.0,r))*pow(saturate(r),3);
float glow=exp2(-abs(r-0.945)*19);
float mask;
"""
    if kind=='aim':
        code+="""
mask=(rim*0.95+0.72*key+hairline*0.65*dash+0.29*glow+0.21*fill+0.07*(1-smoothstep(.96,1,r)))*saturate(Power*1.35);
"""
    elif kind=='mark':
        code+="""
float arc=smoothstep(-0.4,0.15,cos(4*a-Seconds*2));
float core=1-smoothstep(0.027,0.027+aa,abs(r-0.922));
mask=(core*arc+0.8*rim+glow*0.32+0.6*key)*saturate(Power);
"""
    else:
        code+="""
float age=1-sqrt(saturate(Power));
float radial=abs(r-lerp(0.14,0.94,1-pow(1-age,3)));
float wave=exp2(-radial*25)*0.9;
float rays=pow(saturate(cos(a*13+r*2)),18)*smoothstep(.25,.77,r);
mask=(wave+0.84*rim+key*0.94+hairline*dash+0.35*glow+0.35*rays)*saturate(Power*2.0)*(1-smoothstep(1,1+aa,r));
"""
    custom.set_editor_properties(dict(inputs=inp,output_type=u.CustomMaterialOutputType.CMOT_FLOAT1,description='Jade radial field',code=code+'return saturate(mask);'))
    for child,key in zip((uv,clock,strength),('LocalUV','Seconds','Power')):link(child,custom,key)
    light=node('Multiply',-410,-240,const_b={'aim':1.85,'mark':1.26,'strike':2.4}[kind])
    link(tint,light,'A')
    output(tint,'BASE_COLOR')
    output(light,'EMISSIVE_COLOR')
    output(custom,'OPACITY')
    edit.recompile_material(m)
    save(m)
    return m
def effects():
    aim=glyph('M_JadeAim','aim')
    strike=glyph('M_JadeImpact','strike')
    mark=glyph('M_JadeMark','mark')
    setup(load(base+'Presentation/BP_SkillIndicator'),ring_material=aim,ready_tint=u.LinearColor(.02,.69,1.,1.),strength=.82)
    setup(load(base+'Presentation/BP_SkillImpact'),ring_material=strike,ring_duration=.53,particle_reference_radius=350.,
          friendly_tint=u.LinearColor(.02,.78,1.,1),hostile_tint=u.LinearColor(1.,.14,.045,1.))
    for name in ['Hainuo_Anchor','Hainuo_FormMelee','Hainuo_Mark','Hainuo_Recall','Milady_Drone','Milady_UltMark']:
        b=load(gas+'GameplayCues/GCN_'+name)
        if defaults(b).get_editor_property('ring_material'):setup(b,ring_material=mark)

def mist():
    # The per-client render target and relevancy mask are retained. Only presentation changes.
    vision=base+'Vision/'
    edit=u.MaterialEditingLibrary
    m=load(vision+'PP_MobaFogOfWar')
    m.modify()
    edit.delete_all_material_expressions(m)
    def node(k,x,y,**kwargs):
        obj=edit.create_material_expression(m,getattr(u,'MaterialExpression'+k),x,y)
        obj.set_editor_properties(kwargs)
        return obj
    def link(a,b,key='',src=''):
        assert edit.connect_material_expressions(a,src,b,key),key
    world=node('WorldPosition',-1800,0)
    origin=node('VectorParameter',-1800,220,parameter_name='Origin',default_value=u.LinearColor(-8500,-2600,0,1))
    extent=node('VectorParameter',-1410,340,parameter_name='Extent',default_value=u.LinearColor(17000,5200,1,1))
    diff=node('Subtract',-1470,0)
    link(world,diff,'A')
    link(origin,diff,'B')
    div=node('Divide',-1280,0)
    link(diff,div,'A')
    link(extent,div,'B')
    uv=node('ComponentMask',-1090,0,r=True,g=True,b=False,a=False)
    link(div,uv)
    sat=node('Saturate',-940,0)
    link(uv,sat)
    mask=node('TextureSampleParameter2D',-770,0,parameter_name='VisionMap',texture=load('/Engine/EngineResources/WhiteSquareTexture'),sampler_source=u.SamplerSourceMode.SSM_CLAMP_WORLD_GROUP_SETTINGS)
    link(sat,mask,'UVs')
    scene=node('SceneTexture',-1230,-540,scene_texture_id=u.SceneTextureId.PPI_POST_PROCESS_INPUT0)
    col=node('ComponentMask',-955,-480,r=True,g=True,b=True,a=False)
    link(scene,col)
    dim=node('Multiply',-725,-515)
    gain=node('Constant3Vector',-967,-320,constant=u.LinearColor(.565,.642,.716,1))
    link(col,dim,'A')
    link(gain,dim,'B')
    lift=node('Add',-446,-442)
    link(dim,lift,'A')
    link(node('Constant3Vector',-645,-299,constant=u.LinearColor(.032,.061,.098,1)),lift,'B')
    mix=node('LinearInterpolate',-227,-120)
    link(lift,mix,'A')
    link(col,mix,'B')
    link(mask,mix,'Alpha','R')
    assert edit.connect_material_property(mix,'',u.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(m)
    save(m)

# World-aligned paving joins the independent lane meshes without changing their collision or UVs.
def avenue():
    edit=u.MaterialEditingLibrary
    m=create(base+'Presentation/M_ArenaStone',u.Material,u.MaterialFactoryNew())
    m.modify()
    edit.delete_all_material_expressions(m)
    def node(k,x,y,**kwargs):
        obj=edit.create_material_expression(m,getattr(u,'MaterialExpression'+k),x,y)
        obj.set_editor_properties(kwargs)
        return obj
    def link(a,b,key='',src=''):
        assert edit.connect_material_expressions(a,src,b,key),key
    w=node('WorldPosition',-1450,-200)
    xy=node('ComponentMask',-1250,-200,r=True,g=True,b=False,a=False)
    link(w,xy)
    def tex(name,scale,y):
        coord=node('Multiply',-1020,y,const_b=1./scale)
        link(xy,coord,'A')
        sample=node('TextureSample',-795,y,texture=load('/Game/Assets/Maps/ParagonProps/Agora/Props/Textures/'+name))
        link(coord,sample,'UVs')
        return sample
    stone=tex('T_CliffRockTile_03_D',715.,60)
    moss=tex('T_LandscapeMoss_D',410.,380)
    work=node('Custom',-400,-160)
    pins=[]
    for key in ('PointXY','RockRGB','MossRGB'):
        p=u.CustomInput()
        p.set_editor_property('input_name',key)
        pins.append(p)
    code="""
float2 pos=PointXY;
float x=abs(pos.x), y=abs(pos.y);
float r=length(pos), theta=atan2(pos.y,pos.x+0.001);
float grain=saturate(dot(RockRGB,float3(.58,1.27,.35)));
float moss=saturate(dot(MossRGB,float3(.87,2.9,.45)));
float2 course=pos/float2(315,202)+float2(0.5,0.5);
course.x+=floor(course.y)*0.5;
float2 brick=floor(course);
float rnd=frac(sin(dot(brick,float2(12.173,78.291)))*29375.);
float2 gap=(.5-abs(frac(course)-.5))*float2(315,202);
float seam=min(gap.x,gap.y);
float edge=max(1.3,fwidth(pos.x)*.7);
float bevel=smoothstep(.7,2.5+edge,seam+grain*1.7);
float borders=1-smoothstep(3.,6.+edge,seam);
float3 ivory=float3(.286,.36,.34);
float3 jade=float3(.073,.236,.215);
float3 brass=float3(.71,.46,.157);
float3 blue=float3(.09,.38,.50), red=float3(.58,.20,.115);
float3 faction=pos.x<0?blue:red;
float road=565.+max(0.,1.-x/1150.)*128.+130.*smoothstep(3100.,3700.,x);
float side=y-road;
float shoulder=smoothstep(-14.,32.,side);
float3 tile=lerp(ivory,float3(.207,.312,.312),shoulder);
tile+=float3(.04,.024,.007)*(1.-saturate(y/600.));
tile*=.704+.17*rnd+.41*grain;
tile*=.55+.45*bevel+.18*borders*bevel;
float growth=smoothstep(42.,206.,side+116.*(moss-.32)+78.*(grain-.45));
float3 turf=lerp(float3(.027,.114,.068),float3(.126,.334,.069),saturate(moss*1.32+.24*grain));
tile=lerp(tile,turf*(.82+.45*grain),growth*.94);
float band=1.-smoothstep(21.,25.,abs(side));
tile=lerp(tile,lerp(jade,faction,.34)*(.77+grain*.55),band);
float gold=1.-smoothstep(1.5,4.5,abs(abs(side)-21.));
float stepMark=abs(frac((x+157.5)/315.)-.5)*315.;
float diamond=abs(stepMark*.57+abs(side)-13.);
gold=max(gold,1.-smoothstep(1.,3.5,diamond));
float baseDist=min(abs(length(float2(x-2350.,y))-348.),abs(length(float2(x-4650.,y))-470.));
float pad=1.-smoothstep(15.,19.,baseDist);
tile=lerp(tile,faction*.69,pad*.70);
gold=max(gold,1.-smoothstep(1.,4.,abs(baseDist-17.)));
float seal=1.-smoothstep(630.,636.,r);
float spoke=abs(sin(theta*8.));
float3 center=lerp(float3(.18,.36,.349),float3(.33,.395,.351),smoothstep(160.,511.,r));
center*=.83+.32*grain;
float petal=abs(r-(317.+98.*cos(theta*8.)));
float inner=abs(r-(147.+52.*cos(theta*8.)));
float inlay=1.-smoothstep(3.,7.,min(petal,inner));
float annulus=1.-smoothstep(26.,30.,abs(r-551.));
center=lerp(center,jade*(.86+.42*grain),max(inlay*.7,annulus));
float spokeMark=(1.-smoothstep(.12,.18,spoke))*annulus;
float etch=min(abs(r-626.),min(abs(r-478.),abs(abs(r-551.)-28.)));
float decoration=max(1.-smoothstep(2.,6.,etch),spokeMark);
decoration=max(decoration,.73*(1.-smoothstep(1.,4.,min(petal,inner))));
tile=lerp(tile,center,seal);
gold=lerp(gold,decoration,seal);
tile=lerp(tile,brass*(.80+.5*grain),gold*.9);
return tile;
"""
    # Follow the actual structure positions, including resized arena layouts.
    tower_x=abs(by['CombatTurret_Blue'].get_actor_location().x)
    core_x=abs(by['CombatNexus_Blue'].get_actor_location().x)
    code=code.replace('2350.',f'{tower_x:.2f}').replace('4650.',f'{core_x:.2f}')
    if tower_x<2000:
        code=code.replace('565.+','485.+').replace('*128.+','*184.+').replace('3100.,3700.', '2300.,2740.')
        code=code.replace('return tile;',"""
float2 offset=abs(float2(x,y)-float2(765.,1070.))-float2(438.,248.);
float bed=length(max(offset,0.))+min(max(offset.x,offset.y),0.)-22.;
float3 root=lerp(float3(.018,.068,.046),float3(.11,.247,.069),moss)*(.87+.38*grain);
tile=lerp(tile,root,1.-smoothstep(-9.,16.,bed));
tile=lerp(tile,float3(.57,.71,.26),.72*(1.-smoothstep(1.5,5.,abs(bed))));
return tile;
""")
    work.set_editor_properties(dict(inputs=pins,output_type=u.CustomMaterialOutputType.CMOT_FLOAT3,description='Sunlit causeway / jade and brass',code=code))
    for child,key in zip((xy,stone,moss),('PointXY','RockRGB','MossRGB')):link(child,work,key)
    def output(child,key):
        assert edit.connect_material_property(child,'',getattr(u.MaterialProperty,'MP_'+key))
    output(work,'BASE_COLOR')
    output(node('Constant',-350,200,r=.76),'ROUGHNESS')
    output(node('Constant',-350,330,r=.23),'SPECULAR')
    edit.recompile_material(m)
    save(m)
    for name,a in by.items():
        if name.startswith('Tile_') or name in ('Center_Arena_Medallion','Center_Arena_OuterDisc'):
            c=a.get_component_by_class(u.StaticMeshComponent)
            if not c:continue
            a.modify()
            c.modify()
            c.set_material(0,m)
        if name.endswith('_Sanctuary_Gate') or '_Wall_' in name:
            scale=a.get_actor_scale3d()
            a.modify()
            a.set_actor_scale3d(u.Vector(scale.x,scale.y,.37 if name.endswith('_Sanctuary_Gate') else .33))
    u.log('LOOK avenue ready')

def bursts():
    # Local one-shot particles are spawned and retired by the existing GroundImpact cue.
    choices=[
        ('Milady_Drop','/Game/ParagonGadget/FX/Abilities/Primary/FX/P_PrimaryZap_Projectile_Explode',390,(.18,.37,1.)),
        ('Milady_UltDetonate','/Game/ParagonGadget/FX/Abilities/StickyBomb/FX/P_StickyBomb_Explosion_Unattached',540,(.62,.26,1.)),
        ('Hainuo_Shock','/Game/Assets/Minions/ParagonMinions/FX/Particles/SharedGameplay/States/ShadowPlane/P_PhaseShiftShockwave_Radial',490,(.04,1.,.65))]
    for key,particle,radius,rgb in choices:
        impact=setup(bp(base+'Presentation/BP_Impact_'+key,'MobaSkillImpact'),
            ring_material=load(base+'Presentation/M_JadeImpact'),impact_particle_template=load(particle),
            particle_reference_radius=float(radius),ring_duration=.56,impact_life_span=1.15,
            friendly_tint=u.LinearColor(*rgb,1.),hostile_tint=u.LinearColor(1.,.12,.025,1.))
        setup(load(gas+'GameplayCues/GCN_'+key),impact_actor_class=impact)
        u.log('LOOK impact '+key)

def prime_decals():
    # Match the decal template to the material used when creating a dynamic instance.
    # UDecalComponent::PostLoad can then precache the correct PSO before the first cue.
    components={
        base+'Presentation/BP_SkillIndicator':('range_decal',),
        base+'Presentation/BP_SkillImpact':('impact_ring',)}
    for key in ('Milady_Drop','Milady_UltDetonate','Hainuo_Shock'):
        components[base+'Presentation/BP_Impact_'+key]=('impact_ring',)
    for key in ('Hainuo_Anchor','Hainuo_FormMelee','Hainuo_Mark','Hainuo_Recall','Milady_Drone','Milady_UltMark'):
        components[gas+'GameplayCues/GCN_'+key]=('inner','outer_ring')
    for path,keys in components.items():
        b=load(path)
        obj=defaults(b)
        mat=obj.get_editor_property('ring_material')
        if not mat:continue
        obj.modify()
        for key in keys:
            decal=comp(obj,key)
            decal.set_editor_property('decal_material',mat)
            assert decal.get_decal_material()==mat
        save(b)
        u.log('LOOK primed '+b.get_name()+' '+mat.get_name())

def dais():
    # Reuse the impact shader on the two spawn pads, so the first draw happens
    # during map load / selection, before a combat cue needs the shader.
    edit=u.MaterialEditingLibrary
    for side,rgb in [('Blue',(.025,.54,.83)),('Red',(.94,.24,.055))]:
        label=side+'_Fountain_Aureole'
        m=create(base+'Presentation/MI_'+label,u.MaterialInstanceConstant,u.MaterialInstanceConstantFactoryNew())
        m.modify()
        edit.set_material_instance_parent(m,load(base+'Presentation/M_JadeImpact'))
        edit.set_material_instance_scalar_parameter_value(m,'Strength',.285)
        edit.set_material_instance_vector_parameter_value(m,'Tint',u.LinearColor(*rgb,1.))
        edit.update_material_instance(m)
        save(m)
        a=by.get(label)
        pos=u.Vector(by['PlayerStart_'+side].get_actor_location().x,0,48)
        rot=u.Rotator(pitch=-90.,yaw=0.,roll=0.)
        if a is None:
            a=actors.spawn_actor_from_class(u.DecalActor,pos,rot)
            a.set_actor_label(label)
            by[label]=a
        a.modify()
        a.set_actor_location_and_rotation(pos,rot,False,True)
        c=a.get_component_by_class(u.DecalComponent)
        c.modify()
        c.set_editor_properties(dict(decal_material=m,decal_size=u.Vector(20,264,264),sort_order=0))
        u.log('LOOK dais '+label)

if not globals().get('layout_only'):
    framing()
    avenue()
    mist()
    daylight()
    effects()
    bursts()
    prime_decals()
    dais()
    assert level.save_current_level()
    u.log('LOOK art pass saved')
