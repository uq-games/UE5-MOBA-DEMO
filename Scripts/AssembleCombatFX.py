"""Attach the combat cue palette without saving maps or modifying presentation templates."""
from pathlib import Path
import unreal as u

scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaHeroes'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))
root=base+'Presentation/CombatFX/'
edit=u.MaterialEditingLibrary

def material(name,program,volume=False,burst=False):
    obj=create(root+'M_'+name,u.Material,u.MaterialFactoryNew())
    obj.modify()
    edit.delete_all_material_expressions(obj)
    if volume:
        obj.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_SURFACE,blend_mode=u.BlendMode.BLEND_ADDITIVE,
                                       shading_model=u.MaterialShadingModel.MSM_UNLIT,two_sided=True))
    else:
        obj.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_DEFERRED_DECAL,blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    def node(k,x,y,**opts):
        n=edit.create_material_expression(obj,getattr(u,'MaterialExpression'+k),x,y)
        if opts:n.set_editor_properties(opts)
        return n
    def link(a,b,key):
        assert edit.connect_material_expressions(a,'',b,key),key
    def output(a,key):
        assert edit.connect_material_property(a,'',getattr(u.MaterialProperty,'MP_'+key)),key
    def scalar(k,v,y):
        return node('ScalarParameter',-1080,y,parameter_name=k,default_value=float(v))
    tint=node('VectorParameter',-700,-420,parameter_name='Tint',default_value=u.LinearColor(.03,.72,1,1))
    if volume:
        delta=node('Subtract',-1080,-270)
        link(node('WorldPosition',-1450,-350),delta,'A')
        link(node('ObjectPositionWS',-1450,-80),delta,'B')
        values={'DeltaWS':delta,'ClockTime':node('Time',-1080,10),'Birth':scalar('Born',0,180),
                'Span':scalar('Seconds',1.5,340),'Tall':scalar('Height',220,510),'IsBurst':scalar('Burst',0,660)}
    else:
        values={'Coord':node('TextureCoordinate',-1080,-150)}
        if burst:
            values['Power']=scalar('Strength',1,10)
            if name=='SunRush':values['Ratio']=scalar('Aspect',3,180)
        else:
            values.update(ClockTime=node('Time',-1080,10),Birth=scalar('Born',0,180),Span=scalar('Seconds',1.5,340))
    shader=node('Custom',-645,20)
    inputs=[]
    for key in values:
        i=u.CustomInput()
        i.set_editor_property('input_name',key)
        inputs.append(i)
    shader.set_editor_properties(dict(inputs=inputs,output_type=u.CustomMaterialOutputType.CMOT_FLOAT1,description=name,code=program))
    for key,n in values.items():link(n,shader,key)
    glow=node('Multiply',-340,-225,const_b=3.6 if volume else (2.85 if burst else 2.05))
    link(tint,glow,'A')
    output(glow,'EMISSIVE_COLOR')
    if not volume:output(tint,'BASE_COLOR')
    output(shader,'OPACITY')
    edit.recompile_material(obj)
    save(obj)
    u.log('FX MATERIAL '+name)
    return obj

# Screen derivatives keep the hand, ticks and outlines distinct as the camera zooms.
ground="""
float2 p=(Coord*2.-1.)/.96;
float r=length(p);
float a=atan2(p.y,p.x+.00001);
float aa=clamp(.75*fwidth(r),.002,.032);
float edge=1.-smoothstep(.012,.012+aa,abs(r-.976));
float halo=exp2(-abs(r-.93)*22);
float clipMask=1.-smoothstep(.993,1.+aa,r);
float w=0;
"""
cycle=ground+"""
float t=max(0.,ClockTime-Birth);
float progress=Span>.01?saturate(t/max(Span,.01)):0.;
float pulse=.5+.5*cos(6.283185*progress);
float ring=exp2(-abs(r-lerp(.84,.22,progress))*40)*step(.01,Span);
"""
sun=cycle+"""
// Three curved, tapered blades accelerate towards release.
float spin=a-3.4*t-2.*progress*progress+2.6*r;
float sweep=frac(spin*.4774648);
float b=abs(r-(.48+.43*sweep));
float flame=1.-smoothstep(.005,.024+aa,b-.055*sweep);
float lick=exp2(-b*21.)*sweep;
float scale=smoothstep(-.6,.1,cos(a*3.-t*4.));
float tail=exp2(-abs(r-.825)*34)*smoothstep(.6,.93,cos(spin*9.));
w=.76*edge*scale+.27*halo+flame*sqrt(sweep)+lick*.88+tail+.7*ring;
w*=.82+.18*progress;
"""
tide=cycle+"""
// The clock turns back once over the actual cast window.
float phase=Span>.01?progress*6.283185:t*.7;
float h=a+phase;
float needle=exp2(-abs(sin(h))*r*48)*step(0.,cos(h))*smoothstep(.23,.4,r)*(1.-smoothstep(.72,.78,r));
float ticks=1.-smoothstep(.018,.028+aa,abs(sin(24.*a))*.22+abs(r-.889));
float compass=1.-smoothstep(.04,.05+aa,abs(r-.823)+.17*abs(sin(6.*a)));
float orbit=exp2(-abs(r-.741)*64)*smoothstep(-.32,.1,cos(6.*a-1.8*t));
float lens=exp2(-abs(r-.63-.09*cos(a*6.+phase))*48)*.35;
float star=exp2(-12.*(abs(r-.74)+abs(sin(h))*r))*step(0.,cos(h));
w=.8*edge+.28*halo+ticks+.94*compass+orbit*.88+ring+.84*needle+lens+star;
"""
lock=cycle+"""
// Six staggered sectors show the signal pulses.
float turn=(a+3.141593)*.15915494;
float live=step(progress*6.,floor(turn*6.)+.998);
float gated=step(.07,frac(turn*6.));
float cells=(1.-smoothstep(.036,.04+aa,abs(r-.866)))*gated;
float beat=pow(saturate(.5+.5*cos(progress*37.69911)),6.);
float reticle=max(abs(p.x),abs(p.y));
float fins=(1.-smoothstep(.025,.03+aa,abs(reticle-.54)))*smoothstep(.25,.39,min(abs(p.x),abs(p.y)));
float dot=exp2(-abs(r-.71)*42)*smoothstep(.79,.97,cos(a*12.+t*2.5));
w=edge*.74*gated+.38*halo+cells*(.19+.81*live)+fins+dot+ring*(.62+.38*beat)+beat*.23*smoothstep(.28,.74,r);
"""
end="return saturate(w)*clipMask;"

burst=ground+"""
float age=1.-sqrt(saturate(Power));
float ramp=1.-pow(1.-age,3.);
float wave=exp2(-abs(r-.12-.83*ramp)*24);
float tail=exp2(-abs(r-.52*ramp-.14)*20);
float fade=1.-smoothstep(.18,1.,age);
"""
sunHit=burst+"""
float slash=frac((a+.84*r-1.9*age)*.63662);
float shard=exp2(-abs(r-.2-.7*slash)*25)*slash;
float cracks=pow(saturate(cos(a*11.+sin(a*23.)*.82+1.7*r)),12.)*smoothstep(.17,.72,r);
w=(wave*1.4+.64*tail+.96*cracks+.5*halo+shard+edge*.57)*fade;
"""
tideHit=burst+"""
float iris=exp2(-abs(r-.58-.24*cos(3.*a+age*6.+r*1.2))*36.);
float ticks=smoothstep(.73,.98,cos(24.*a))*smoothstep(.75,.9,r);
float glints=exp2(-24.*(abs(r-.72)+abs(sin(a*4.+age*3.))*.36));
w=(wave+tail*.8+edge*.85+.39*halo+iris+.9*ticks+glints)*fade;
"""
voltHit=burst+"""
float2 q=abs(p);
float hex=max(q.x,dot(q,float2(.5,.866)));
float plate=exp2(-abs(hex-.18-.62*ramp)*48);
float scan=exp2(-abs(hex-.16-.4*ramp)*30);
float cuts=step(.22,frac(a*1.90986+.14));
float arc=smoothstep(.6,.89,cos(a*6.+r*3.-age*2.));
w=(wave*arc+.26*halo+.9*edge*cuts+1.3*plate+.75*scan+.52*tail)*fade;
"""
rush=burst+"""
float cap=length(float2(p.x,max(0.,abs(p.y)*Ratio-(Ratio-1.))));
float streak=abs(p.x-.15*sin(p.y*7.+age*5.));
float wake=exp2(-abs(streak-.39)*15)+.62*exp2(-abs(streak-.57)*34);
float splinter=pow(.5+.5*cos(35.*p.x+cos(12.*p.y)*.9),8.);
float glint=exp2(-abs(p.y+1.-ramp*2.)*7.);
return saturate((wake+glint+.35*splinter+exp2(-abs(cap-.9)*18.))*fade)*(1.-smoothstep(.92,1.,cap));
"""

# Cylinder sides only. Both cap faces fade out at the normalized height limits.
ribbon="""
float z=DeltaWS.z/max(Tall,1.)+.5;
float a=atan2(DeltaWS.y,DeltaWS.x+.00001);
float t=max(0.,ClockTime-Birth);
float progress=Span>.01?saturate(t/max(Span,.01)):0.;
float life=lerp(1.,1.-smoothstep(.12,.96,progress),IsBurst);
float curtain=smoothstep(.001,.065,z)*(1.-smoothstep(.83,.996,z));
float phase=frac((a+3.141593)*.15915494);
float cell=floor(phase*28.);
float seed=frac(sin(cell*31.7)*1543.217);
float shard=abs(frac(phase*28.)-.5);
float flight=frac(seed+t*(.48+.46*seed));
float ember=exp2(-14.*shard-38.*abs(z-flight))*step(.24,seed);
float light=0;
"""
sunBand=ribbon+"""
float path=frac(phase*3.-t*1.42-.65*progress);
float height=.13+.61*path+.07*sin(a*3.-t*4.);
float d=abs(z-height);
float blade=exp2(-d*33.)+.53*exp2(-abs(d-.083)*64.);
light=ember*1.9+blade*path+.15*exp2(-d*8.)+.14*(1.-z);
"""
tideBand=ribbon+"""
float sweep=frac(phase*2.+t*.75);
float v=abs(z-(.16+.46*sweep+.12*sin(a*3.+t*3.)));
float spire=exp2(-28.*abs(frac(phase*12.+.5)-.5))*(1.-smoothstep(.18,.84,z));
float curving=exp2(-v*63.)+.31*exp2(-v*13.);
light=1.35*ember+.86*curving*sweep+.8*spire+.23*exp2(-abs(z-.15)*24.);
"""
voltBand=ribbon+"""
float cut=smoothstep(.12,.17,frac(phase*6.));
float beamDistance=abs(z-.15-.56*frac(t*2.));
float beam=exp2(-46.*abs(frac(phase*6.)-.5));
float brackets=exp2(-48.*abs(z-.68))+.65*exp2(-38.*abs(z-.22));
float spark=pow(.5+.5*cos(12.56637*t),5.);
light=(brackets*.63+exp2(-beamDistance*41.)*.62)*cut+beam*(.48+spark*.5)+ember;
"""
stop="return saturate(light*life*curtain);"

def assemble():
    families=[
        ('Sun',sun,sunHit,sunBand),
        ('Tide',tide,tideHit,tideBand),
        ('Volt',lock,voltHit,voltBand)]
    ground_mats={}
    bands={}
    for family,idle,hit,air in families:
        ground_mats[family]=material(family+'Sigil',idle+end)
        ground_mats[family+'Hit']=material(family+'Impact',hit+end,burst=True)
        bands[family]=material(family+'Ribbon',air+stop,volume=True)
    ground_mats['Rush']=material('SunRush',rush,burst=True)
    styles={}
    def style(key,kind,rgb,height=0,seconds=0,rim=.9):
        item=u.MobaCueStyle()
        item.set_editor_properties(dict(ground=ground_mats[kind],tint=u.LinearColor(*rgb,1),height=height,
                                        seconds=seconds,rim_scale=rim))
        if height:item.set_editor_property('ribbon',bands[kind.removesuffix('Hit')])
        styles[tag('GameplayCue.'+key)]=item
    style('LiuEr.PoleVault','Sun',(1,.42,.034),290,1.5)
    style('LiuEr.UltClones','Sun',(1,.21,.018),167,.60,.78)
    style('LiuEr.CloudRecall','Sun',(.26,.89,1),129,0,.8)
    style('LiuEr.Slam','SunHit',(1,.37,.024),96,.46)
    style('LiuEr.Rush','Rush',(1,.41,.025),0,.48)
    style('Hainuo.Domain','Tide',(.028,.71,1),225,1.5,.96)
    style('Hainuo.Recall','Tide',(.23,.81,1),315,4,.67)
    style('Hainuo.Anchor','Tide',(.022,.65,.87),95,0,.79)
    style('Hainuo.FormMelee','Sun',(.035,.62,.78))
    style('Hainuo.Mark','Tide',(1,.64,.065),0,7)
    style('Hainuo.Sweep','TideHit',(.025,.92,.85),92,.48)
    style('Hainuo.Shock','TideHit',(.035,.93,.93),140,.64)
    style('Hainuo.TurretRewind','TideHit',(.04,1,.7),490,1.04,.84)
    style('Milady.Drone','Volt',(.19,.47,1))
    style('Milady.UltMark','Volt',(1,.048,.32),217,3,.84)
    style('Milady.UltDetonate','VoltHit',(.9,.085,.85),257,.6)
    style('Milady.MechExplode','VoltHit',(.57,.21,1),0,.41)
    style('Milady.Drop','VoltHit',(.22,.39,1),166,.56)
    palette=data(root+'DA_CombatEffects','MobaCuePalette',shell=load('/Engine/BasicShapes/Cylinder'),styles=styles)
    setup(load(base+'Game/BP_MobaGameState'),combat_effects=palette)
    for key,kind,particle in [
            ('Hainuo.Sweep','TideHit',None),
            ('LiuEr.Rush','Rush',None),
            ('Hainuo.TurretRewind','TideHit',None),
            ('Milady.MechExplode','VoltHit','/Game/ParagonGadget/FX/Abilities/Primary/FX/P_PrimaryZap_Projectile_Explode')]:
        suffix=key.replace('.','_')
        actor=bp(root+'BP_FX_'+suffix,'MobaSkillImpact')
        comp(defaults(actor),'impact_ring').set_editor_property('decal_material',ground_mats[kind])
        impact_class=setup(actor,ring_material=ground_mats[kind],particle_reference_radius=480.,
            impact_particle_template=load(particle) if particle else None,hostile_tint=u.LinearColor(1,.093,.035,1))
        setup(bp(gas+'GameplayCues/GCN_'+suffix,'MobaGCN_GroundImpact'),gameplay_cue_tag=tag('GameplayCue.'+key),
              impact_actor_class=impact_class)
    u.log('FX READY '+str(len(styles))+' styles | 10 materials | 4 impacts')

if __name__=='__main__':
    assemble()
