"""Install the six local aiming materials. No map save."""
from pathlib import Path
import unreal as u

scripts = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaFXMaterial'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))

root = base+'Presentation/Indicators/M_Indicator_'
outer = decal(root+'OuterRange', """
wash = Fill * r*r*r;
rim = 1-smoothstep(.012,.020+aa,d);
ink = 1-smoothstep(.002,.005+aa,d);
float tick = abs(r-.93)+abs(sin(2*a))*.35;
gold = 1-smoothstep(.023,.033+aa,tick);
""", fill=.065)

arrow = decal(root+'LineArrow', """
// Signed distances in centimetres preserve the 18 degree fork across aspect ratios.
float x=(p.x*.5+.5)*LengthCm, y=abs(p.y)*WidthCm*.5;
float w=max(25.,RailWidth*.47);
float head=min(w*1.7,.29*LengthCm);
float tip=(LengthCm-x)*1.33*w/head;
float border=min(max(y-w,x-LengthCm+head),max(y-tip,LengthCm-head-x));
float fw=clamp(fwidth(y)*.65,1.,6.);
float edge=abs(border);
float trail=frac(3.*(x/max(1.,LengthCm)-.23*t)-y*.0016);
float pulse=smoothstep(.8,1.,trail)*step(x,LengthCm-head);
rim=1-smoothstep(7.,11.+fw,edge);
ink=max(1-smoothstep(2.,3.+fw,edge),pulse*.86*step(border,0.));
gold=(1-smoothstep(.4,1.9+fw,edge))*step(LengthCm-head,x);
wash=Fill*step(border,0.)*(.86+.14*x/max(1.,LengthCm));
float along=x-.50*LengthCm;
float fork=abs(y-max(0.,along)*SplitSlope)/sqrt(1.+SplitSlope*SplitSlope);
float dash=step(.01,SplitSlope)*step(0.,along)*step(.27,frac(along/43.+.31));
if(SplitSlope>.01 && along>0.) {rim*=.32;ink*=.3;gold*=.28;}
rim=max(rim,dash*(1-smoothstep(6.,10.+fw,fork)));
gold=max(gold,dash*(1-smoothstep(1.,3.+fw,fork)));
inside=step(abs(p.x),1.)*step(.025,x/max(1.,LengthCm));
if(SplitSlope>.01) inside*=1.-smoothstep(.957,.972,length(float2(x,y))/LengthCm);
""", LengthCm=500, WidthCm=200, RailWidth=120, SplitSlope=0)

target = decal(root+'TargetAoE', """
float2 q=abs(p);
float crosshair=min(abs(q.x+q.y-.17)*.71,max(min(q.x,q.y),r-.28));
float guide=min(abs(r-.866),crosshair);
float chargeRing=abs(r-.20-.63*saturate(Charge));
float active=step(0.,Charge);
rim=max(rim,1-smoothstep(.03,.052+aa,guide));
ink=max(ink,1-smoothstep(.007,.014+aa,guide));
gold=max(1-smoothstep(.003,.011+aa,crosshair),
    (1-smoothstep(.013,.025+aa,chargeRing))*active*(.68+.32*Charge));
ink=max(ink,active*exp2(-chargeRing*17.));
""", Charge=-1)
self_area = decal(root+'SelfAoE', """
float mark=abs(sin(8.*a))*.09+abs(r-.87);
gold=1-smoothstep(.024,.041+aa,mark);
ink=max(ink,exp2(-abs(r-.81)*80.)*smoothstep(-.2,.36,cos(a*8.)));
wash=Fill*(.8+.2*r);
""", fill=.13)
tether = decal(root+'Tether', """
float u=(p.x+1)*.5;
inside=step(abs(p.x),1.)*step(.36,frac(u*LengthCm/34.-t*.68));
rim=1-smoothstep(.58,.91,abs(p.y));
ink=1-smoothstep(.19,.45,abs(p.y));
wash=0;
""", fill=.10, LengthCm=320)
lock = decal(root+'LockReticle', """
float2 q=abs(float2(cos(a+t*1.4),sin(a+t*1.4))*r);
float bracket=max(abs(max(q.x,q.y)-.65),.32-min(q.x,q.y));
float star=abs(r-.78)+abs(sin(a*2.+t))*.27;
float cut=lerp(bracket,abs(r-.66),Echo);
rim=1-smoothstep(.068,.1+aa,cut);
ink=1-smoothstep(.021,.048+aa,cut);
gold=1-smoothstep(.047,.069+aa,star);
inside=1-smoothstep(.97,1.,r);
wash=0;
""", fill=.10, Echo=0)
bp_asset=load(base+'Presentation/BP_SkillIndicator')
setup(bp_asset,outer_range_material=outer,line_arrow_material=arrow,TargetAoEMaterial=target,
      SelfAoEMaterial=self_area,tether_material=tether,lock_reticle_material=lock)
u.log('PHASE8 INDICATORS READY')
