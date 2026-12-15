"""Rebuild Scheme B using the existing native bindings and live WidgetBlueprint trees."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'Moba10Material.py').read_text(encoding='utf8'))

common="""
float2 p=Coord*2-1;
float r=length(p), ang=frac(atan2(p.x,-p.y)/6.2831853+1);
float3 ink=float3(.003,.013,.034), honey=float3(.98,.59,.165), cyan=float3(.1,1.1,1.4);
float t=ClockTime;
"""
sweep=ui_graph('M_UI_RadialCooldown',common+"""
float f=1-saturate(Remaining);
float shade=step(f,ang), edge=step(.001,Remaining)*saturate(1-abs(f-ang)*90);
float pulse=saturate(1-(t-ReadyAt)*2.8)*step(ReadyAt,t);
float flash=saturate((max(abs(p.x),abs(p.y))-.62)*3)*pulse;
float2 d=float2(abs(p.x),abs(p.y))*.7071;
float2 link=float2(frac((d.x+d.y)*2)-.5,(d.x-d.y)*3.4);
float chain=Locked*saturate(2-abs(length(link*float2(1,1.5))-.32)*16);
float3 c=lerp(ink,float3(.005,.08,.31),Blue);
c=lerp(c,float3(.95,.79,.51),chain);
return float4(c+edge*.68*cyan+flash*lerp(honey,cyan,Coord.y),saturate(max(max(.75*shade,Blue*.68),max(.55*Inactive,Locked*.55))+flash+chain+edge));
""",Remaining=0.,Blue=0.,Inactive=0.,Locked=0.,ReadyAt=-100.)
seal=common+"""
float2 q=float2(abs(p.x),p.y);
float needle=step(q.x,.07)*step(-.32,q.y)*step(q.y,.66);
float star=abs(q.x+abs(q.y+.29)-.3);
float halo=abs(length(p+float2(0,.27))-.41);
float staff=max(needle,max(step(star,.072),step(halo,.045)*step(q.y,-.35)));
float slash=abs(q.x+.52*q.y-.27);
float blade=max(step(slash,.105)*step(q.y,.55)*step(-.63,q.y),step(abs(q.y-.18),.068)*step(q.x,.42));
float mark=lerp(staff,blade,Melee);
float3 hue=lerp(cyan,honey,Melee);
return float4(ink+hue*(mark+smoothstep(.72,.87,r)*.45+.22*(1-r)),1-smoothstep(.9,1,r));
"""
logo=ui_graph('T_Icon_Hainuo_Ranged',seal,Melee=0.)
ui_graph('T_Icon_Hainuo_Melee',seal,Melee=1.)
heart=ui_graph('M_UI_ThreeHearts',common+"""
float x=Coord.x;
float split=abs(frac(x*3)-.5);
float streak=pow(saturate(1-abs(frac(x-t*.58)-.5)*3),4);
float pulse=.5+.5*sin(t*10);
float3 fire=lerp(float3(.65,.24,.035),float3(1.45,.095,.015),step(.999,Power));
float3 gold=fire+honey*(.6*Coord.y+.65*step(.5,Power)*streak+Ready*pulse);
float filament=step(.43,split)*step(.5,Power)*pulse;
float3 bar=lerp(ink,gold,step(x,Power))+filament*honey;
return float4(lerp(bar,honey*.72,step(.8,abs(p.y))),step(split,.476));
""",Power=0.,Ready=0.)
lamps=ui_graph('M_UI_Mechanism',common+"""
float a=saturate(Stock-floor(Coord.x*3));
p.x=frac(Coord.x*3)*2-1;
r=length(p);
float b=frac(atan2(p.x,-p.y)/6.2831853+1);
float3 jewel=lerp(ink,float3(.85,.26,1.6)*(1.3-r),step(.999,a));
float3 rim=honey*(.26+step(b,a));
return float4(lerp(jewel,rim,step(.68,r)),1-smoothstep(.84,.94,r));
""",Stock=0.)
dial=ui_graph('M_UI_AnchorDial',common+"""
float mark=step(abs(abs(p.x)+abs(p.y)-.44),.085);
float3 c=lerp(float3(.15,.17,.21),cyan,step(.001,Fraction));
return float4(ink+c*mark+step(.71,r)*(.18*c+honey*step(ang,Fraction)),1-smoothstep(.88,.98,r));
""",Fraction=0.)
plate=ui_graph('M_UI_CutGold',common+"""
float2 pix=abs(p)*float2(W,H)*.5, d=float2(W,H)*.5-pix;
float dist=min(min(d.x,d.y),(d.x+d.y-min(H*.23,23))*.707);
float peak=pow(saturate(1-abs(p.x)),8);
float rim=1-smoothstep(1,2,dist);
float filament=1-smoothstep(.1,1.,abs(dist-5));
float kite=step(abs(abs(pix.x- W*.205)+d.y-10),1);
float3 sky=ink+float3(.015,.052,.092)*(.2+.65*(1-Coord.y)+.22*cos(17*p.x)+.24*peak);
float3 trim=honey*(.36+.37*pow(sin(p.x*9),2)+peak);
return float4(sky+trim*(rim+.43*filament+kite),smoothstep(0,.9,dist)*.97);
""",W=890.,H=160.)
mapframe=ui_graph('M_UI_JadeMap',common+"""
float d=length(max(abs(p)-.88,0));
float bright=step(.096,d)+.53*step(.054,d)*step(d,.066);
return float4(ink+honey*.77*bright,1-smoothstep(.108,.12,d));
""")
quick=ui_graph('M_UI_QuickCoin',common+"""
float glint=Ready*pow(saturate(cos(ang*6.283-t*3)),4);
float3 c=ink+honey*step(.79,r)*(.45+Ready*.3+glint)+glint*.5;
return float4(c,smoothstep(.72,.74,r)*(1-smoothstep(.93,.98,r)));
""",Ready=0.)
# Each path is a polyline in a 20-unit square. Bake consistent filament widths at all scales.
paths=[
['3,17 16,2 18,2 18,5 3,17','3,10 10,17'],
['3,17 12,8','8,6 15,2 18,5 14,12 8,6','3,4 6,4','4,2 4,6'],
['2,5 10,2 18,5 16,13 10,18 4,13 2,5','10,3 10,14'],
['2,4 15,4 13,11 18,14 18,16 5,16 7,10 3,10','1,7 9,7'],
['10,1 12,8 19,10 12,12 10,19 8,12 1,10 8,8 10,1'],
['3,17 17,3','3,3 17,17','2,11 9,18','11,18 18,11'],
['2,7 5,3 15,3 18,7 16,13 13,13 13,17 7,17 7,13 4,13 2,7','6,9 8,10','14,9 12,10'],
['6,2 14,2 12,6 17,12 16,17 4,17 3,12 8,6 6,2','6,6 14,6','10,10 10,13']]
def glyph(i):
    code='float v=30; float2 pt=Coord*20;'
    for stroke in paths[i]:
        nodes=stroke.split()
        for a,b in zip(nodes,nodes[1:]):
            code+=' {float2 start=float2('+a+'),vec=float2('+b+')-start,rel=pt-start; v=min(v,length(rel-vec*saturate(dot(rel,vec)/dot(vec,vec))));}'
    return ui_graph('M_UI_Micro'+str(i),code+'return float4(1,.7,.29,1-smoothstep(.61,1.45,v));')
icons=[glyph(i) for i in range(len(paths))]

gold=(1,.79,.4)
white=(.94,.97,1.)
bottom=(.5,1)
top=(.5,0)
corner=(0,0)
hidden=u.SlateVisibility.COLLAPSED
def opening(asset,root):
    global bp,tree,canvas
    bp=load(ui+asset)
    bp.modify()
    tree={e.widget.get_name():e.widget for e in widgets.get_widgets(bp).widgets if e.widget}
    canvas=tree[root]
def hide(*items):
    for n in items:
        if n in tree:
            w=tree[n]
            w.modify()
            w.set_visibility(hidden)
            if isinstance(w,u.TextBlock):w.set_text('')
def place(n,x,y,w,h,z=1,a=bottom,kind=None,root=None,hit=False):
    obj=tree.get(n) or add(bp,kind,n,root or canvas)
    tree[n]=obj
    obj.modify()
    position(obj,a,(x,y),(w,h),(.5,.5))
    obj.get_editor_property('slot').set_z_order(z)
    obj.set_visibility(u.SlateVisibility.VISIBLE if hit else u.SlateVisibility.HIT_TEST_INVISIBLE)
    return obj
def image(n,m,x,y,w,h,z=1,a=bottom,root=None):
    obj=place(n,x,y,w,h,z,a,u.Image,root)
    obj.set_color_and_opacity(u.LinearColor(1,1,1,1))
    obj.set_brush_from_material(m)
    return obj
def label(n,size,x,y,w,h,z=3,a=bottom,color=white,txt=''):
    obj=place(n,x,y,w,h,z,a,u.TextBlock)
    text_style(obj,txt,size,color)
    obj.set_shadow_color_and_opacity(u.LinearColor(.001,.004,.009,1))
    obj.set_shadow_offset(u.Vector2D(1,1))
def meter(n,x,y,w,h,z,a=bottom,clear=False):
    bar=place(n,x,y,w,h,z,a,u.ProgressBar)
    bar.set_editor_property('border_padding',u.Vector2D(0,0))
    if clear:
        style=bar.get_editor_property('widget_style')
        brush=style.get_editor_property('background_image')
        brush.set_editor_property('draw_as',u.SlateBrushDrawType.NO_DRAW_TYPE)
        style.set_editor_property('background_image',brush)
        bar.set_editor_property('widget_style',style)
    if n=='DamageLagBar':
        bar.set_percent(0.)
        bar.set_fill_color_and_opacity(u.LinearColor(1,.81,.63,1))
def finish():
    widgets.compile_widget_blueprint(bp)
    save(bp)
opening('WBP_BattleHUD','BattleCanvas')
hide('Crest','PassiveLabel','StatsGlass','StatsBar','StatsLine','Telemetry','JungleClock',
     'Satchel','HPValue','MPValue','BattleNews','NewsFrame')
for side in ['Red','Blue']:
    hide(*(side+s for s in ('Health','Face','Timer')))
image('Dock',plate,0,-85,890,160,0)
place('HeroPortrait',-355,-86,124,124,1)
place('HeroRim',-355,-86,126,126,2)
place('LevelPlate',-400,-43,41,41,3)
label('LevelBadge',14,-400,-43,40,28,4,color=gold)
place('ExperienceBar',-355,-18,106,4,3)
image('FormLogo',logo,-310,-46,44,44,4)
for i in range(5):
    y=-135+25*i
    image('Sigil'+str(i),icons[i],-265,y,19,19,2)
    label('Stat'+str(i),12,-228,y,55,24)
for i,k in enumerate('QWET'):
    hide('Shade'+k,'Stock'+k,'MP'+k)
    x=-132+88*i
    place('SkillFrame'+k,x,-105,80,80,1,hit=True)
    place('Icon'+k,x,-105,76,76,2)
    image('Sweep'+k,sweep,x,-105,76,76,3)
    label('CD'+k,23,x,-107,76,46,4)
    place('KeyPlate'+k,x+28,-77,22,22,4)
    label('Key'+k,11,x+28,-77,22,21,5,color=gold,txt=k)
image('HeartGauge',heart,0,-168,328,14,4)
image('AnchorDial',dial,0,-169,39,39,4)
image('ChargeLamps',lamps,0,-167,104,34,4)
hide('HeartGauge','AnchorDial','ChargeLamps','FormLogo')
meter('DamageLagBar',0,-46,346,16,1)
meter('HealthBar',0,-46,346,16,2,clear=True)
image('HealthBarShine',ui_graph('M_UI_DockTicks',
    'return float4(.003,.009,.015,.55*step(.96,frac(12*Coord.x)));'),0,-46,346,16,3)
place('ManaBar',0,-26,346,9,1)
place('ManaBarShine',0,-26,346,9,2)
for i in range(6):
    hide('Energy'+str(i))
    x=220+(i%3)*52
    y=-111+(i//3)*52
    place('Slot'+str(i),x,y,48,48,1,hit=True)
    image('Socket'+str(i),plate,x,y,48,48,2)
    image('Empty'+str(i),icons[4],x,y,18,18,3).set_render_opacity(.23)
    place('Bag'+str(i),x,y,43,43,4)
button=place('ShopButton',386,-85,64,94,1,kind=u.Button,hit=True)
button.set_editor_property('is_focusable',False)
button.set_background_color(u.LinearColor(.045,.098,.15,1))
image('Purse',icons[7],386,-100,36,36,2)
label('WalletText',13,386,-64,76,26,color=gold)
image('MatchPanel',plate,0,34,536,60,0,top)
label('MatchClock',18,0,34,114,40,2,top)
for side,sign,tint in [('Blue',-1,(.21,.73,1)),('Red',1,(1,.22,.15))]:
    label(side+'Score',24,sign*91,33,64,50,3,top,tint)
for n,x,i,width in [('Kills',-222,5,36),('Deaths',-161,6,36),('Gold',159,7,75)]:
    image('Tiny'+n,icons[i],x,34,20,20,2,top)
    label('Personal'+n,12,x+12+width/2,34,width,25,3,top)
image('MapRim',mapframe,149,149,278,278,0,corner)
place('Minimap',149,149,260,260,2,corner,hit=True)
place('QuickBuyButton',337,69,70,70,1,corner,hit=True)
place('NextIcon',337,69,54,54,2,corner)
image('QuickRim',quick,337,69,80,80,3,corner)
label('NextItem',14,337,119,97,29,3,corner,gold)
label('QuickKey',12,366,94,24,24,4,corner,gold,'G')
for n in ('BoardGlass','ShopGlass'):
    tree[n].modify()
    tree[n].set_brush_from_material(plate)
hide('BoardLabelKDA','BoardLabelGold','BoardLabelCS')
for i,x in [(5,342),(6,386),(0,474),(7,586)]:
    image('BoardIcon'+str(i),icons[i],x,94,25,25,6,corner,tree['ScoreboardPanel'])
finish()

opening('WBP_OverheadHealthBar','OverheadTracks')
hide('StatusLabel','StatusContainerEdge','StatusContainerInk','MarkBadgeText','FormBadge','FrenzyBadge',
     'FrenzyBadgeContainer','FormBadgeContainerEdge','FormBadgeContainerInk','EnergyProgressBar',
     'EnergyTick30','EnergyTick60','EnergyBack')
def panel(n,x,y,w,h):
    item=place(n,x,y,w,h,4,corner)
    item.set_visibility(hidden)
    return item
panel('StatusContainer',116,57,104,4)
place('StatusProgressBar',52,2,104,4,1,corner)
panel('MarkBadgeContainer',116,30,46,46)
label('HeroName',12,116,72,162,22,4,corner)
meter('DamageLagBar',116,93,128,8,1,corner)
meter('HealthProgressBar',116,93,128,8,2,corner,True)
meter('ShieldProgressBar',116,91,128,4,3,corner,True)
place('HealthSegmentOverlay',116,93,128,8,4,corner)
place('LifeProgressBar',116,109,128,2,2,corner)
panel('FormBadgeContainer',206,96,31,31)
image('FormLogo',logo,15.5,15.5,31,31,1,corner,tree['FormBadgeContainer'])
panel('EnergyContainer',104,110,51.2,6)
image('HeartGauge',heart,25.6,3,51.2,6,1,corner,tree['EnergyContainer'])
hide('HeroName','LifeProgressBar')
assert abs(tree['HeartGauge'].get_editor_property('slot').get_size().x/128-.4)<.0001
finish()
u.log('PHASE11 UI PASS')
