"""Decal programs. p.x is longitudinal, positive toward the cast direction."""
sun = ((.10,.015,.01),(.90,.19,.04),(1,.84,.42))
cloud = ((.024,.09,.18),(.55,.88,1),(1,.92,.65))
tide = ((.02,.07,.16),(.06,.62,.94),(1,.82,.38))
mark = (tide[0],(.12,.72,1),(1,.82,.36))
volt = ((.03,.04,.14),(.24,.44,1),(.76,.94,1))
violet = (volt[0],(.48,.24,.96),volt[2])
danger = ((.14,.01,.03),(.86,.14,.22),(1,.62,.30))

flames = """
float blade=frac((a+2.2*r-3.6*t-phase*phase)*.477465);
float bend=abs(r-.41-.5*blade);
float gather=abs(r-lerp(.92,.19,phase));
ink=max(ink,max(smoothstep(.2,1.,blade)*(1-smoothstep(.012,.057+aa,bend)),exp2(-gather*33.)));
gold=max(smoothstep(.54,1.,blade)*(1-smoothstep(.002,.013+aa,bend)),exp2(-gather*86.));
rim=max(rim,1-smoothstep(.052,.11+aa,bend));
"""
mist = """
float drift=abs(r-.71-.074*cos(3*a+t*3));
ink=max(ink*.6,exp2(-drift*33.));
gold=smoothstep(.4,.95,cos(5*a+2*t))*ink;
"""
clock = """
float h=a+6.283185*phase;
float hand=max(abs(sin(h))*r,max(.09-r,r-.81))+step(cos(h),0.);
float tick=max(abs(sin(a*12.))*.062,abs(r-.873)-.028);
float dial=min(tick,hand);
float key=abs(r-.735)+abs(sin(a*2.))*.18;
rim=max(rim,1-smoothstep(.018,.032+aa,dial));
ink=max(ink,max(exp2(-abs(r-.77)*90.),exp2(-abs(r-.62-.06*cos(6.*h))*34.)*.63));
gold=max(1-smoothstep(.003,.009+aa*.6,dial),1-smoothstep(.023,.04+aa,key));
"""
star = """
float spoke=abs(r-.78)+.29*abs(sin(2.*a+.7*t));
float axis=abs(r-.58-.09*cos(4.*a+2*t));
ink=max(ink,exp2(-axis*28.));
gold=1-smoothstep(.055,.082+aa,spoke);
rim=max(rim,1-smoothstep(.08,.14+aa,spoke));
"""
field = """
float sector=(a+3.141593)*.95493;
float gap=step(.07,frac(sector))*step(frac(sector),.93);
float live=step(phase*6.,floor(sector)+.999);
float band=abs(r-.831);
float cell=gap*(1-smoothstep(.049,.058+aa,band));
float beat=pow(saturate(.5+.5*cos(phase*37.69911)),6.);
float2 grid=abs(frac(p*4.)-.5);
rim=max(rim,1-smoothstep(.089,.118+aa,band));
ink=max(ink*gap,cell*(.18+.82*live));
ink=max(ink,step(.46,max(grid.x,grid.y))*step(r,.71)*.125);
gold=max(cell*live*step(.84,r)*(.42+.58*beat),beat*exp2(-abs(r-.65)*38.));
"""
charge = """
float arc=step(frac(a*.159155+.5),phase);
ink=max(ink*.55,arc*(1-smoothstep(.04,.07+aa,abs(r-.8))));
gold=exp2(-abs(r-.8)*38.)*arc;
rim=max(rim,1-smoothstep(.08,.12+aa,abs(r-.8)));
"""
hit = """
float ramp=1.-pow(1.-phase,3.);
fade=1.-smoothstep(.38,1.,phase);
float wave=abs(r-.09-.84*ramp);
"""
slam = hit+"""
float crack=abs(sin(7.*a+.55*sin(a*21.)+sin(15*r)*.38))*r;
float shards=smoothstep(.12,.48,r)*(1.-smoothstep(.7,.91,r));
rim=max(rim,max(1-smoothstep(.025,.061+aa,crack),1-smoothstep(.04,.09+aa,wave)));
ink=max(ink,max(exp2(-wave*29.),exp2(-crack*46.)*shards));
gold=max(exp2(-wave*86.)*smoothstep(-.4,.7,cos(4*a)),exp2(-crack*99.)*shards);
"""
slash = hit+"""
float y=abs(p.y);
float edge=max(abs(p.x),y+.07*sin(13*p.x+3*p.y));
float cut=abs(p.y-.05*sin(p.x*15.)-.034*sin(p.x*47.));
float fork=abs(cut-abs(frac(3.*p.x)-.5)*.84);
rim=max(1-smoothstep(.80,.98,edge),exp2(-cut*14.));
ink=max(exp2(-cut*15.),max(exp2(-fork*35.)*.81,exp2(-abs(edge-.82)*32.)));
gold=exp2(-cut*59.)+exp2(-fork*96.)*.4;
inside=1-smoothstep(.86,1.,edge);
rim*=max(ink,step(.67,edge));
"""
rush = hit+"""
float y=abs(p.y);
float cap=length(float2(max(0.,abs(p.x)*Aspect-Aspect+1.),p.y));
float edge=abs(cap-.87);
float twin=abs(y-.28-.095*cos(p.x*4.+phase*3.)+.06*p.x);
float spark=exp2(-abs(p.x+1.-ramp*2.)*14.);
rim=max(1-smoothstep(.05,.13+aa,edge),1-smoothstep(.075,.18+aa,twin));
ink=max(exp2(-edge*39.),max(exp2(-twin*13.),exp2(-abs(twin-.19)*40.)*.75));
gold=exp2(-twin*53.)*(.62+.38*spark);
inside=1-smoothstep(.93,1.,cap);
"""
sweep = hit+"""
float streak=frac((a-5.*phase)*.31831);
float curve=min(abs(r-.39-.51*streak),abs(r-.56-.37*streak));
rim=max(rim,1-smoothstep(.033,.078+aa,curve));
ink=max(ink*.73,exp2(-curve*21.)*sqrt(streak));
gold=exp2(-curve*70.)*streak;
"""
rewind = hit+"""
float back=abs(r-.93+.82*phase);
float ticks=abs(r-.81)+.15*abs(sin(12.*a));
rim=max(rim,1-smoothstep(.043,.09+aa,back));
ink=max(ink,max(exp2(-back*23.),exp2(-wave*37.)*.75));
gold=max(exp2(-back*95.),1-smoothstep(.035,.062+aa,ticks));
"""
hexagon = hit+"""
float2 q=abs(p);
float hex=max(q.x,dot(q,float2(.5,.866025)));
float side=abs(hex-.84);
float plate=abs(hex-.14-.63*ramp);
float notch=step(.18,frac(a*1.909859+.09));
inside=1-smoothstep(.88,.94,hex);
rim=1-smoothstep(.04,.094+aa,min(side,plate));
ink=max((1-smoothstep(.01,.026+aa,side))*notch,exp2(-plate*37.));
gold=max(exp2(-plate*85.),exp2(-side*50.)*smoothstep(.7,.94,cos(a*6.)));
"""
programs = dict(SunSigil=(flames,sun,.12), Cloud=(mist,cloud,.10), SunImpact=(slam,sun,.14),
                Cleave=(slash,sun,.15), SunRush=(rush,sun,.20), TideSigil=(clock,tide,.12),
                Fate=(star,mark,.12), Sweep=(sweep,tide,.12), TideImpact=(rewind,tide,.12),
                VoltSigil=(field,danger,.12), VoltLock=(star,volt,.12), Charge=(charge,volt,.12),
                VoltImpact=(hexagon,volt,.14), Detonate=(hexagon,danger,.12))
