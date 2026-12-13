"""Preserve the 148x22 footprint at the screen widget pivot, including all three legacy tracks."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'Moba10Material.py').read_text(encoding='utf8'))
emblem=ui_graph('M_OverheadMarkEmblem',emblem_code,EmblemKind=0.,RadialProgress=1.,Echo=0.)
segments=ui_graph('M_HealthSegments',"""
float grid=Coord.x*Segments;
float tick=floor(grid+.5);
float major=1.-step(.5,fmod(tick,max(1.,MajorStep)));
float px=abs(grid-tick)/max(fwidth(grid),.0001);
float stripe=1.-smoothstep(.10+major*.5,1.0+major*.5,px);
float interior=step(.5,tick)*step(tick+.001,Segments);
return float4(.002,.006,.012,stripe*interior*lerp(.80,.98,major));
""",Segments=3.,MajorStep=5.)
b=load(ui+'WBP_OverheadHealthBar')
b.modify()
root=add(b,u.SizeBox,'BarFootprint')
root.modify()
root.set_width_override(232)
root.set_height_override(192)
tracks=add(b,u.CanvasPanel,'OverheadTracks')

def at(parent,typ,name,x,y,w,h):
    item=add(b,typ,name,parent)
    item.modify()
    position(item,(0,0),(x,y+16 if parent==tracks else y),(w,h),(0,0))
    return item

def plate(parent,name,x,y,w,h,rgb,alpha=1):
    item=at(parent,u.Image,name,x,y,w,h)
    item.set_color_and_opacity(u.LinearColor(*rgb,alpha))
    return item

def label(parent,name,x,y,w,h,txt,size,rgb):
    item=at(parent,u.TextBlock,name,x,y,w,h)
    text_style(item,txt,size,rgb)
    item.set_shadow_color_and_opacity(u.LinearColor(.002,.008,.02,1))
    item.set_shadow_offset(u.Vector2D(1,1))
    return item

def meter(parent,name,x,y,w,h):
    item=at(parent,u.ProgressBar,name,x,y,w,h)
    item.set_editor_property('border_padding',u.Vector2D(0,0))
    item.set_percent(1.)
    return item

at(tracks,u.Image,'Frame',42,69,148,22)
for name,y,h in [('Health',73,8),('Mana',84,4),('Shield',73,4)]:
    at(tracks,u.ProgressBar,name+'ProgressBar',52,y,128,h)
gold=(1,.69,.17)
ice=(.21,.95,1)
dark=(.006,.015,.04)
collapsed=u.SlateVisibility.COLLAPSED
overlay=at(tracks,u.Image,'HealthSegmentOverlay',52,73,128,8)
overlay.set_brush_from_material(segments)
overlay.get_editor_property('slot').set_z_order(1)
overlay.set_visibility(collapsed)
level=at(tracks,u.CanvasPanel,'LevelBadgeContainer',16,68,24,24)
plate(level,'LevelBadgeEdge',0,0,24,24,gold)
plate(level,'LevelBadgeInk',1,1,22,22,dark)
plate(level,'LevelSpecular',2,1,20,1,(1,.96,.79),.7)
label(level,'LevelBadgeText',0,1,24,22,'1',12,(1,.94,.76)).set_shadow_offset(u.Vector2D(0,1))
level.set_visibility(collapsed)
panel=at(tracks,u.CanvasPanel,'StatusContainer',60,39,112,28)
plate(panel,'StatusContainerEdge',0,0,112,28,(.38,.52,.62),.86)
plate(panel,'StatusContainerInk',1,1,110,26,dark,.98)
label(panel,'StatusLabel',1,0,110,22,'眩晕',12,gold)
meter(panel,'StatusProgressBar',3,22,106,4)
panel.set_visibility(collapsed)
panel=at(tracks,u.CanvasPanel,'MarkBadgeContainer',93,-9,46,46)
for old in ('MarkBadgeContainerEdge','MarkBadgeContainerInk','MarkCountdownBar'):
    for entry in widgets.get_widgets(b).widgets:
        if entry.widget and entry.widget.get_name()==old:entry.widget.set_visibility(collapsed)
at(panel,u.Image,'MarkEmblem',0,0,46,46).set_brush_from_material(emblem)
label(panel,'MarkBadgeText',45,11,48,24,'2.8s',13,(1,.55,.91)).get_editor_property('slot').set_z_order(2)
panel.set_visibility(collapsed)
energy=at(tracks,u.CanvasPanel,'EnergyContainer',51,91,130,8)
plate(energy,'EnergyBack',0,0,130,8,dark)
meter(energy,'EnergyProgressBar',1,1,128,6)
for k in (30,60):
    plate(energy,'EnergyTick'+str(k),int(128*k/60)-1,0,2,8,(1,.96,.75))
energy.set_visibility(u.SlateVisibility.COLLAPSED)
meter(tracks,'LifeProgressBar',52,92,128,4).set_visibility(u.SlateVisibility.COLLAPSED)
for name,x,w,h,txt,size,color in [('FormBadge',192,25,22,'远',12,ice),
                                  ('EnhancedBadge',192,24,22,'◆',13,gold),
                                  ('FrenzyBadge',192,40,20,'狂暴',12,(1,.21,.65))]:
    group=name+'Container'
    panel=at(tracks,u.CanvasPanel,group,x,80-h/2,w,h)
    plate(panel,group+'Edge',0,0,w,h,color)
    plate(panel,group+'Ink',1,1,w-2,h-2,dark,.98)
    item=add(b,u.TextBlock,name,panel)
    if item.get_parent()!=panel:
        widgets.move_widget(b,item,panel)
    assert item.get_parent()==panel,name
    label(panel,name,0,0,w,h,txt,size,color).set_shadow_offset(u.Vector2D(0,1))
    item.get_editor_property('slot').set_z_order(1)
    item.set_visibility(u.SlateVisibility.COLLAPSED)
    panel.set_visibility(u.SlateVisibility.COLLAPSED)
widgets.compile_widget_blueprint(b)
save(b)
u.log('PHASE10 OVERHEAD ASSEMBLED')
