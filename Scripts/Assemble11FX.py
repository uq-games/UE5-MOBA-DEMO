"""UE Python only. Update existing cue bindings, materials and data without replacing hero definitions."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for mod in ('MobaEditor','MobaFXMaterial','Moba10Material'):
    exec((scripts/(mod+'.py')).read_text(encoding='utf8'))

root=base+'Presentation/CombatFX/'
cues=gas+'GameplayCues/GCN_'
def surface(name,code,solid=False,**params):
    mat=create(root+'M11_'+name,u.Material,u.MaterialFactoryNew())
    mat.modify()
    edit.delete_all_material_expressions(mat)
    # Depth-test lacquer and gilt as solid geometry. The two instanced batches
    # share an origin and have no guaranteed translucent draw order.
    mode=u.BlendMode.BLEND_MASKED if solid else u.BlendMode.BLEND_TRANSLUCENT
    mat.set_editor_properties(dict(blend_mode=mode,
        shading_model=u.MaterialShadingModel.MSM_UNLIT,used_with_skeletal_mesh=True,
        used_with_instanced_static_meshes=True,two_sided=True))
    finish_material(mat,code,params)
    return mat

flash=surface('Flash','return float4(4.,3.85,3.6,.7*saturate(1.-(ClockTime-Birth)/.08));',Birth=0.)
setup(load(cues+'Combat_Hit'),flash_material=flash)
drone=load(combat+'BP_MiladyDrone')
alloy=surface('PlasmaWing',"""
float band=pow(saturate(.5+.5*cos(Coord.y*29.-ClockTime*7.)),8.);
float lattice=smoothstep(.79,.97,cos(Coord.x*57.));
float3 hull=lerp(float3(.12,.026,.28),float3(.55,.22,1.4),band+.33*lattice);
return float4(hull*(1.+1.5*Heat)+float3(.05,.07,.2), FadeAlpha*.97);
""",FadeAlpha=1.,Heat=0.)
setup(drone,flight_material=alloy)
model=defaults(drone).get_editor_property('model').get_editor_property('skeletal_mesh_asset')
assert model
gold=((.13,.012,.002),(1,.17,.014),(1,.79,.24))
cyan=((.015,.05,.12),(.01,.65,1),(1,.88,.39))
violet=((.06,.01,.2),(.63,.15,1),(.72,.8,1))
ring="""
float edge=abs(r-.956);
ink=max(ink,exp2(-edge*55.));
gold=max(gold,exp2(-edge*98.)*(.7+.3*cos(a*18.+ClockTime*9.)));
rim=max(rim,exp2(-edge*21.));
wash=.012;
"""
volt=decal(root+'M11_Pulse',ring,violet,.01,1.8)
wave=decal(root+'M11_Wave',ring,cyan,.01,2.)
lock=decal(root+'M11_Lock',ring+'gold=max(gold,step(.91,cos(4.*a))*smoothstep(.42,.59,r));',gold,.02,1.9)
setup(load(cues+'Milady_UltMark'),beacon_mesh=model,beacon_glow=alloy,pulse_material=volt)
setup(load(cues+'Hainuo_Domain'),radius=680.,pulse_material=wave)
setup(load(cues+'LiuEr_Enhanced'),radius=520.,pulse_material=lock)
setup(load(combat+'BP_HainuoSpear'),piercing=True,max_range=950.,speed=1820.)
box=decal(root+'M11_Rectangle',"""
float boxEdge=max(abs(p.x),abs(p.y));
inside=1.-smoothstep(.995,1.+aa,boxEdge);
rim=smoothstep(.91,.975,boxEdge);
ink=max(.23,smoothstep(.961,.981,boxEdge));
gold=step(.0,Charge)*saturate(1.-abs(p.x+1.-2.*Charge)*18.);
wash=.22;
""",sky,.22,1.5,Charge=-1.)
setup(load(base+'Presentation/BP_SkillIndicator'),rectangle_material=box)
shaft=surface('Lacquer',"""
float glow=pow(.5+.5*sin(26.*Coord.y+ClockTime*8.),4.);
float rim=pow(abs(Coord.x*2.-1.),6.);
return float4((float3(.255,.008,.002)+float3(.255,.028,.005)*glow)*(1.-.28*rim),1.);
""",solid=True)
cap=surface('Gilt',"""
float s=pow(.5+.5*cos(Coord.y*11.+ClockTime*9.),3.);
float glint=pow(saturate(1.-abs(Coord.x-.38)*3.),4.);
return float4(float3(.72,.22,.012)+float3(.89,.51,.098)*s+float3(.36,.24,.09)*glint,1.);
""",solid=True)
staff=bp(combat+'BP_LiuErGoldenStaff','MobaGoldenStaffActor')
setup(staff,panel=load('/Engine/BasicShapes/Cube'),lacquer=shaft,gold=cap)
setup(load(cues+'LiuEr_Slam'),staff_class=staff.generated_class())
fracture="""
float arc=frac(a*2.387+.1*sin(r*22.+a*4.));
float cut=abs(arc-.5);
float ripple=abs(r-frac(phase*2.7));
float open=smoothstep(0.,.16,phase);
ink=max(exp2(-ripple*32.),exp2(-cut*17.)*step(r,.72+.24*cos(a*4.)));
gold=max(exp2(-ripple*105.),exp2(-cut*57.))*(1.-phase);
rim=max(rim,exp2(-cut*6.));
fade=(1.-smoothstep(.56,1.,phase))*open;
"""
slam=decal(root+'M11_Fissure',fracture,gold,.07,2.)
fan=decal(root+'M11_Crescent',fracture+'inside*=smoothstep(-.59,-.48,p.x);',gold,.07,1.9)
tide=decal(root+'M11_TimeWheel',ring+"""
float digit=step(.86,cos(60.*a)) * smoothstep(.855,.90,r);
float rewind=exp2(-abs(r-frac(a*1.91+1.2*t))*75.);
float stars=step(.98,cos(a*41.+r*4.+3.*t))*rewind;
gold=max(gold,max(digit,stars));
ink=max(ink,.5*rewind+exp2(-abs(r-.85)*120.));
wash=.08;
""",cyan,.08,1.7)
reach=decal(root+'M11_LeapReach',ring+"""
gold=max(gold,step(.91,cos(a*12.-ClockTime*2.))*smoothstep(.884,.963,r));
""",gold,.01,1.6)
palette=load(root+'DA_CombatEffects')
styles=dict(palette.get_editor_property('styles').items())
for key,value in [('Hainuo.Domain',tide),('LiuEr.Slam',slam),('LiuEr.Finisher',fan),('LiuEr.Enhanced',reach)]:
    style=next(v for k,v in styles.items() if ('GameplayCue.'+key+'"') in k.export_text())
    style.set_editor_property('ground',value)
palette.modify()
palette.set_editor_property('styles',styles)
save(palette)
def set_skill(hero,slot,preview=None,**props):
    if preview:
        view=u.MobaAbilityPreviewInfo()
        view.import_text(preview)
        props['preview']=view
    setup(load(gas+hero+'/GA_'+hero+'_'+slot),**props)

set_skill('Hainuo','E','(Shape=Circle,CastRange=680,Radius=680)')
for key,length,width in [('Q',410,240),('W',480,260)]:
    set_skill('LiuEr',key,f'(Shape=Line,CastRange={length},Width={width},bRectangle=True)')
swing=load(base+'Character/LiuEr/AM9_LiuEr_Slam')
set_skill('LiuEr','Attack',heavy_montage=swing)
set_skill('LiuEr','E','(Shape=Circle,Radius=420,CastRange=420)',attack_montage=swing,
          strike_time=.15,stages=[],sequence_effect=None,channel_effect=None,base_damage=240.,attack_damage_scale=1.6)
air=load(gas+'LiuEr/GE_LiuEr_Knockup')
duration=defaults(air).get_editor_property('duration_magnitude')
duration.import_text('(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value=0.85))')
setup(air,duration_magnitude=duration)
hero=load(base+'Heroes/DA_Hero_LiuEr')
info=dict(hero.get_editor_property('ability_display_map').items())
for k,v in info.items():
    if 'Skill.E' in k.export_text():
        v.set_editor_properties(dict(name='金箍震地',description='立棒震地，击飞周围敌人 0.85 秒。每消耗 30 心能，半径增加 80，伤害提高 25%。'))
hero.modify()
hero.set_editor_property('ability_display_map',info)
save(hero)
u.log('PHASE11 FX PASS')
