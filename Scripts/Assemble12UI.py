"""Import the fifteen source paintings and wire the existing Scheme B widget trees."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','Moba10Material','MobaWidgetLayout','Moba12Art'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))

# Sample only the painted area. Do not resample the reusable transparent originals.
def panel12(key,y0,y1):
    return sample12(key,f'return Texture2DSample(Artwork,ArtworkSampler,float2(UV.x,lerp({y0}.,{y1}.,UV.y)/724.));')
dock=panel12('HUD_ConsoleFrame',202,505)
banner=panel12('HUD_RespawnBanner',68,655)
score=panel12('HUD_TopBar',219,488)
action=panel12('UI_LockInBtn',172,538)
shade=ui_graph('M12_DeathShade','return float4(.011,.014,.03,.09+.45*smoothstep(.22,.77,length(Coord-.5)));')
portrait=sample12('HUD_PortraitRing',"""
float4 img=Texture2DSample(Artwork,ArtworkSampler,UV);
img.a*=1.-smoothstep(.486,.496,length(UV-.5));
return img;
""")
opening('WBP_BattleHUD','BattleCanvas')
mid=(.5,.5)
left=(0,.5)
def paint(n,key,x,y,w,h,z,a=bottom,parent=None):
    obj=place(n,x,y,w,h,z,a,u.Image,parent)
    if isinstance(obj,u.Border):obj.set_brush_color(u.LinearColor(1,1,1,1))
    else:obj.set_color_and_opacity(u.LinearColor(1,1,1,1))
    obj.set_brush_from_texture(paintings[key])
    return obj
panel=tree['HeroSelectPanel']
tree['Celestial'].modify()
tree['Celestial'].set_brush_from_texture(paintings['HeroSelect_BG'])
tree['Celestial'].set_color_and_opacity(u.LinearColor(.7,.78,.8,1))
for i in range(3):
    k=str(i)
    x=(i-1)*426
    place('Hero'+k,x,-83,398,625,2,mid,hit=True)
    place('Card'+k,x,-83,376,594,4,mid)
    paint('Focus'+k,'HeroSelect_CardFrame',x,-83,411,638,9,mid,panel)
    place('Art'+k,x,-190,372,372,5,mid)
    for j,letter in enumerate('QWE'):
        paint('Seal'+k+letter,'HUD_SkillFrame',x+120*(j-1),96,79,79,8,mid,panel)
image('DetailGlass',dock,0,323,1350,161,8,mid,panel)
for name in ['SoloButton','LockHeroButton']:
    b=tree[name]
    b.modify()
    style=b.get_editor_property('widget_style')
    for state in ('normal','hovered','pressed','disabled'):
        temp=u.Image()
        temp.set_brush_from_material(action)
        brush=temp.get_editor_property('brush')
        val={'normal':.78,'hovered':1.,'pressed':.55,'disabled':.24}[state]
        brush.set_editor_property('tint_color',u.SlateColor(specified_color=u.LinearColor(val,val,val,1)))
        style.set_editor_property(state,brush)
    b.set_editor_property('widget_style',style)
    b.set_background_color(u.LinearColor(1,1,1,1))
    b.set_editor_property('is_focusable',False)
image('Dock',dock,0,-87,962,188,0)
place('HeroPortrait',-355,-86,106,106,1)
image('HeroRim',portrait,-355,-86,126,126,2)
image('MatchPanel',score,0,37,604,78,0,top)
for i,k in enumerate('QWET'):
    paint('Carving'+k,'HUD_SkillFrame',-132+88*i,-105,84,84,3)
for i in range(6):
    paint('Socket'+str(i),'HUD_SkillFrame',220+(i%3)*52,-111+(i//3)*52,49,49,4).set_render_opacity(.69)
paint('MapRim','HUD_SkillFrame',149,149,279,279,3,corner)
place('Minimap',149,149,260,260,2,corner,hit=True)
image('QuickPlate',dock,46,0,100,121,0,left)
place('QuickBuyButton',46,0,86,112,1,left,hit=True)
place('NextIcon',46,-11,60,60,2,left)
place('QuickRim',46,-11,76,76,3,left)
paint('QuickTrim','HUD_SkillFrame',46,-11,68,68,4,left)
label('NextItem',15,46,35,76,25,3,left,gold)
label('QuickKey',12,75,14,30,24,5,left,gold,'[G]')
v=image('DeathShade',shade,0,0,1,1,-1,corner)
slot=v.get_editor_property('slot')
slot.set_anchors(u.Anchors(u.Vector2D(0,0),u.Vector2D(1,1)))
slot.set_alignment(u.Vector2D(0,0))
slot.set_offsets(u.Margin(0,0,0,0))
image('DeathBanner',banner,0,196,440,114,12,top)
label('DeathCaption',17,-30,196,152,48,13,top,(1,.82,.64),'复活倒计时')
label('RespawnCountdown',31,62,195,69,64,13,top,gold)
label('PortraitSeconds',35,-355,-86,90,80,8,bottom,white)
for n in ('DeathShade','DeathBanner','DeathCaption','RespawnCountdown','PortraitSeconds'):
    tree[n].set_visibility(hidden)
finish()
opening('WBP_OverheadHealthBar','OverheadTracks')
hide(*(n for n in tree if 'respawn' in n.lower()))
finish()
u.log('PHASE12 UI PASS')
