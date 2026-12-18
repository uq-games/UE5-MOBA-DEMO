"""Point of contact and short-lived fragments and silhouettes in the client palette."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for stem in ['Hands19','Geometry19']:
    path=scripts/(stem+'.py')
    exec(compile(path.read_text(encoding='utf8'),str(path),'exec'))
fx19=base+'Presentation/SlashFX/'

def cloth19(name):
    graph=Shader19(fx19+name,'TRANSLUCENT')
    graph.mat.set_editor_properties(dict(used_with_skeletal_mesh=True,used_with_clothing=True,
                                        used_with_instanced_static_meshes=False,two_sided=False))
    return graph.pin('V','CameraVectorWS').pin('N','PixelNormalWS').pin('Clock','Time').scalar(Birth=0.)

def impact19():
    cloth19('M_HitPrism').luminous('Short rim flash preserving surfaces',"""
float age=saturate((Clock-Birth)/.08);
float rim=1.-saturate(abs(dot(V,N)));
float fade=1.-smoothstep(.055,1.,age);
float3 tint=lerp(float3(1.18,1.09,1.01),float3(2.4,2.03,1.65),rim*rim);
return float4(tint,fade*(.106+.39*rim*rim));
""")
    after=cloth19('M_MobaAfterimage')
    after.scalar(FadeTime=.34).colors(Tint=(.016,.79,1.83)).luminous('Travel echo / mote edge',"""
float age=saturate((Clock-Birth)/max(.02,FadeTime));
float rim=1.-saturate(abs(dot(V,N)));
float dust=sin(UV.y*155.-age*23.)*cos(UV.x*146.+age*6.);
float stripe=.5+.5*sin(UV.y*80.-age*36.);
float stars=pow(saturate(dust),7.);
float3 tone=Tint.rgb*(.44+.98*pow(rim,2.1)+stripe*.27)+float3(1.78,1.39,.55)*stars;
float mask=smoothstep(.0,.49,1.15-age+stripe*.17+dust*.04);
return float4(tone,(.116+.53*pow(rim,1.8)+stars*.61)*(1.-age*.96)*mask);
""")
    cross=Shader19(fx19+'M_HitCross','TRANSLUCENT')
    cross.pin('Clock','Time').scalar(Mode=0.,Opacity=1.,Progress=0.)
    cross.colors(CoreColor=(3.,2.8,1.04),MainColor=(2.15,.17,.012),EdgeColor=(.4,.015,.0))
    cross.luminous('Directional flare and countercut',"""
float p=saturate(Progress);
float2 xy=(UV-.5)*2.;
float grow=.45+.55*smoothstep(0.,.21,p);
float2 q=xy/grow;
float2 cut=float2(dot(q,float2(.80,.60)),dot(q,float2(-.60,.80)));
float r=length(q);
float aa=clamp(fwidth(q.y),.002,.027);
float tip=1.-smoothstep(.38,.95,abs(cut.x-.07));
float tip2=1.-smoothstep(.15,.69,abs(cut.y+.12));
float d=min(abs(cut.y)+abs(cut.x-.08)*.063,abs(cut.x)+abs(cut.y)*.106);
float flash=exp(-11.*r);
float core=(1.-smoothstep(.012,.056+aa,d))*max(tip,tip2);
float paint=(1.-smoothstep(.036,.093+aa,abs(cut.y)+abs(cut.x)*.084))*tip;
paint=max(paint,(1.-smoothstep(.029,.092+aa,abs(cut.x)+abs(cut.y)*.124))*tip2);
float amber=Mode*(1.-smoothstep(.009,.021+aa,abs(r-.71*p)-.024*sin(8.*atan2(q.y,q.x))));
float3 body=lerp(EdgeColor.rgb,MainColor.rgb,saturate(paint*1.26+flash));
body=lerp(body,float3(2.2,.87,.056),amber);
float3 rgb=lerp(body,CoreColor.rgb,saturate(core+flash*1.9));
float alpha=saturate(max(1.6*paint,amber*.97)+1.18*exp(-4.6*r)+core);
return float4(rgb,alpha*(1.-smoothstep(.64,1.,r))*Opacity*(1.-smoothstep(.26,1.,p)));
""")

readonly='Readback' in u.SystemLibrary.get_command_line()
if not readonly:impact19()
palette=load(base+'Presentation/CombatFX/DA_CombatEffects')
cue=load(gas+'GameplayCues/GCN_Combat_Hit')
prism=load(fx19+'M_HitPrism')
trace=load(fx19+'M_MobaAfterimage')
cross=load(fx19+'M_HitCross')
periods={u.Name('AM12_'+key):u.Vector2D(*times) for key,times in
         [('LiuEr_Leap',(0,.32)),('LiuEr_Advance',(0,.38)),('Hainuo_Traverse',(.15,.28))]}
if not readonly:
    setup(cue,flash_material=prism)
    entries=dict(get19(palette,'volume_materials').items())
    entries.update({u.Name('Trace'):trace,u.Name('Cross'):cross})
    palette.modify()
    palette.set_editor_properties(dict(travel_windows=periods,volume_materials=entries))
    save(palette)
assert get19(defaults(cue),'flash_material')==prism
materials=get19(palette,'volume_materials')
assert materials[u.Name('Trace')]==trace and materials[u.Name('Cross')]==cross
times=get19(palette,'travel_windows')
assert len(times)==3 and all(abs(times[key].x-t.x)+abs(times[key].y-t.y)<.0001 for key,t in periods.items())
for shader in [prism,trace]:
    assert get19(shader,'used_with_skeletal_mesh') and get19(shader,'used_with_clothing')
    assert 'Birth' in [str(n) for n in u.MaterialEditingLibrary.get_scalar_parameter_names(shader)]
# LOD1 and LOD3 attach unrelated boot and brow vertices to the cape's simulation
# mesh. Only two heroes can be present. Keep normal cloth on the validated LOD0.
fighter=load(base+'Character/BP_Hero_LiuEr')
mesh=get19(defaults(fighter),'mesh')
skin=get19(mesh,'skeletal_mesh_asset')
errors=[u.MobaGripTools.cape_errors(skin,lod) for lod in range(4)]
assert errors[0]==0,errors
if not readonly:
    fighter.modify()
    mesh.modify()
    mesh.set_forced_lod(1) # component API is one based
    save(fighter)
assert mesh.get_forced_lod()==1 and not get19(mesh,'disable_cloth_simulation')
assert get19(mesh,'cloth_blend_weight')==1
# Q_Slam's four legacy mesh morphs inflate the whole rod in LOD0 and bury the wielder.
# The local IK tracks already telescope it. Preserve the remaining mask and all timing.
def curves19(clip):return u.AnimationLibrary.get_animation_curve_names(clip,u.RawCurveTrackTypes.RCT_FLOAT)
inflation={str(obj.get_name()).casefold() for obj in get19(skin,'morph_targets') if 'weapon_staff' in obj.get_name()}
assert len(inflation)==4
for key in ['Leap','Advance','Pillar']:
    clip=load(folder19('LiuEr')+'AS16_'+key)
    stale=[k for k in curves19(clip) if str(k).casefold() in inflation]
    if not readonly and stale:
        clip.modify()
        for k in stale:u.AnimationLibrary.remove_curve(clip,k,False)
        save(clip)
    left={str(s).casefold() for s in curves19(clip)}
    assert 'mask_geo' in left and not left.intersection(inflation)
u.log('PHASE19 IMPACT PASS 3/3')
