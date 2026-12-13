"""World-size translucent billboards plus a short, local anchor bearing decal."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaFXMaterial'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))

root=base+'Presentation/CombatFX/'
palette=load(root+'DA_CombatEffects')
guide=decal(root+'M_AnchorBearing',"""
float tip = p.x + abs(p.y)*.63;
float edge = min(abs(tip-.76),abs(tip-.14));
float dash = max(abs(p.y)-.06,abs(p.x+.61)-.19);
float shape = min(edge-.092,dash);
rim=1-smoothstep(.03,.11,shape);
ink=1-smoothstep(.0,.036,shape);
gold=ink*smoothstep(.34,.79,tip)*(.7+.3*sin(t*5.));
inside=1-smoothstep(.62,.98,abs(p.y));
""",fill=0,glow=1.8)
mat=create(root+'M_OverheadSigil',u.Material,u.MaterialFactoryNew())
mat.modify()
edit.delete_all_material_expressions(mat)
mat.set_editor_properties(dict(shading_model=u.MaterialShadingModel.MSM_UNLIT,
                               blend_mode=u.BlendMode.BLEND_TRANSLUCENT,two_sided=True))

# All distances are normalized to the billboard. The server clock drives expiration.
shader="""
float2 p=Coord*2.-1.;
float3 gold=float3(2.7,1.42,.12), mint=float3(.025,1.48,2.4), snow=float3(2.5,2.3,1.7);
float3 night=float3(.009,.02,.072), berry=float3(2.46,.022,.49);
float tt=ClockTime;
float prog=saturate(RadialProgress);
float ink=0, a=0;
float3 col=night;
if (GlyphKind<2.5)
{
    float2 q=float2(p.x,p.y-.19*p.x);
    float d=length(q*float2(1.38,2.58));
    float ring=abs(d-1.);
    float3 amber=float3(.64,.16,.015);
    a=.52*(1.-smoothstep(.012,.068,ring));
    col=lerp(amber,gold,.48+.32*cos(atan2(q.y,q.x)+tt*2.));
    [unroll] for(int j=0;j<3;++j)
    {
        float angle=tt*6.+2.094395*j;
        float2 off=(q-float2(.72*cos(angle),.39*sin(angle)))*float2(1.,.486);
        float rays=.5+.5*cos(5.*atan2(off.x,-off.y+.00001)+tt*3.);
        float radius=.079+.151*pow(saturate(rays),2.2);
        float r=length(off);
        float aa=clamp(fwidth(r),.009,.029);
        float edge=1.-smoothstep(radius-aa,radius+aa,r);
        float3 metal=lerp(amber,gold,1.-smoothstep(.38,.96,r/radius));
        float3 star=lerp(metal,float3(4.,3.6,2.7),1.-smoothstep(.018,.079,r));
        col=lerp(col,star,edge);
        a=max(a,edge);
    }
}
else if (GlyphKind<3.5)
{
    float r=length(p);
    float ang=atan2(p.y,p.x+.00001);
    float light=pow(abs(cos(ang*3.+tt*2.)),5.);
    float d=abs(r-.76);
    a=.63*exp(-d*16.)+.29*exp(-abs(r-.63)*10.);
    a+=light*(1.-smoothstep(.02,.053,d));
    a+=step(.27,cos(ang*12.-tt*4.))*(1.-smoothstep(.0,.021,abs(r-.9)));
    col=lerp(gold,snow,light*.73);
}
else
{
    float x=abs(p.x);
    float gem=x+.96*abs((p.y+.19+.04*sin(tt*3.))*2.);
    float beam=exp(-x*7.)*(1.-smoothstep(.14,.96,abs(p.y)));
    float frame=1.-smoothstep(.025,.078,abs(gem-.52));
    a=max(beam*.77,max(frame,1.-smoothstep(.32,.38,gem)));
    col=lerp(mint*.81,gold,frame);
    col=lerp(col,snow,1.-smoothstep(.035,.23,gem));
}
return float4(col,saturate(a));
"""
exec((scripts/'Moba10Material.py').read_text(encoding='utf8'))
finish_material(mat,shader,dict(GlyphKind=2.,RadialProgress=1.))
palette.modify()
palette.set_editor_properties(dict(guide_material=guide,overhead_material=mat))
save(palette)
u.log('PHASE10 SIGILS ASSEMBLED')
