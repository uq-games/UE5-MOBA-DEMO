"""Preserve the 148x22 footprint at the screen widget pivot, including all three legacy tracks."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
b=load(ui+'WBP_OverheadHealthBar')
b.modify()
root=add(b,u.SizeBox,'BarFootprint')
root.modify()
root.set_width_override(232)
root.set_height_override(160)
tracks=add(b,u.CanvasPanel,'OverheadTracks')

def at(parent,typ,name,x,y,w,h):
    item=add(b,typ,name,parent)
    item.modify()
    position(item,(0,0),(x,y),(w,h),(0,0))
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
for badge,group,y,width in [(True,'MarkBadgeContainer',7,140),(False,'StatusContainer',37,112)]:
    panel=at(tracks,u.CanvasPanel,group,116-width/2,y,width,29)
    plate(panel,group+'Edge',0,0,width,28,gold if badge else (.38,.52,.62),.86)
    plate(panel,group+'Ink',1,1,width-2,26,dark,.98)
    label(panel,'MarkBadgeText' if badge else 'StatusLabel',1,0,width-2,22,
          '命运印记' if badge else '眩晕',12,ice if badge else gold)
    meter(panel,'MarkCountdownBar' if badge else 'StatusProgressBar',3,22,width-6,4)
    panel.set_visibility(u.SlateVisibility.COLLAPSED)
energy=at(tracks,u.CanvasPanel,'EnergyContainer',51,91,130,8)
plate(energy,'EnergyBack',0,0,130,8,dark)
meter(energy,'EnergyProgressBar',1,1,128,6)
for k in (30,60):
    plate(energy,'EnergyTick'+str(k),int(128*k/60)-1,0,2,8,(1,.96,.75))
energy.set_visibility(u.SlateVisibility.COLLAPSED)
meter(tracks,'LifeProgressBar',52,92,128,4).set_visibility(u.SlateVisibility.COLLAPSED)
for name,x,w,h,txt,size,color in [('FormBadge',15,25,22,'远',12,ice),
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
