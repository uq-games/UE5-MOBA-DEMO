"""UE editor pass for existing UMG assets. Safe on both a new and a previously aligned HUD."""
from pathlib import Path
import unreal as u

scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaWidgetLayout'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))

center=u.HorizontalAlignment.H_ALIGN_CENTER
middle=u.VerticalAlignment.V_ALIGN_CENTER
mid=(.5,.5)
left=(0,.5)

def slot(w):
    return w.get_editor_property('slot')

def align(s, horizontal=center, padding=(0,0,0,0)):
    s.modify()
    s.set_horizontal_alignment(horizontal)
    s.set_vertical_alignment(middle)
    s.set_padding(u.Margin(*padding))

def natural(name, y=None, x=None):
    # Standalone labels have no need for another container. Align their desired
    # size to the anchor, not the fixed designer height of a text box.
    w=tree[name]
    w.modify()
    s=slot(w)
    assert isinstance(s,u.CanvasPanelSlot),name
    s.modify()
    point=s.get_position()
    s.set_alignment(u.Vector2D(.5,.5))
    s.set_position(u.Vector2D(point.x if x is None else x,point.y if y is None else y))
    s.set_auto_size(True)
    w.set_render_translation(u.Vector2D(0,0))

def control(name):
    w=tree[name]
    w.modify()
    assert isinstance(slot(w),u.ButtonSlot)
    align(slot(w),padding=(4,2,4,2))
    w.set_render_translation(u.Vector2D(0,0))
    button=w.get_parent()
    button.modify()
    style=button.get_editor_property('widget_style')
    style.set_editor_property('normal_padding',u.Margin(0,0,0,0))
    button.set_editor_property('widget_style',style)
    w.set_visibility(u.SlateVisibility.HIT_TEST_INVISIBLE)

def attach(parent,w):
    w.modify()
    old=w.get_parent()
    if old!=parent:
        old.modify()
        assert old.remove_child(w),w.get_name()
        assert parent.add_child(w),w.get_name()
    return slot(w)

def flow(name,parent,a,x,y,width,height,z,children,vertical=False,fill=False):
    # Only the art's inner area is fixed. The row/column takes its desired height.
    area=place(name+'Area',x,y,width,height,z,a,u.SizeBox,parent)
    kind=u.VerticalBox if vertical else u.HorizontalBox
    box=add(bp,kind,name,area)
    assert box.get_parent()==area
    box.modify()
    box.set_visibility(u.SlateVisibility.HIT_TEST_INVISIBLE)
    align(slot(box),u.HorizontalAlignment.H_ALIGN_FILL if fill else center)
    for key,gap in children:
        w=tree[key]
        align(attach(box,w),u.HorizontalAlignment.H_ALIGN_FILL if fill else center,
              (0,gap,0,0) if vertical else (gap,0,0,0))
        w.set_render_translation(u.Vector2D(0,0))
    assert [box.get_child_at(i).get_name() for i in range(box.get_children_count())]==[k for k,_ in children]

opening('WBP_BattleHUD','BattleCanvas')
panel=tree['HeroSelectPanel']
for name in ('LockLabel','SoloLabel','RematchLabel'):
    control(name)

# Keep the existing match timer/visibility bindings. Only the winning or losing
# title is visible at any one time, centered over the same painted panel.
shade=tree['ResultBackdrop']
shade.modify()
slot(shade).modify()
slot(shade).set_z_order(55)
shade.set_brush_color(u.LinearColor(.004,.012,.028,.82))
# UImage's desired-size override is transient. Persist the panel's size on
# a SizeBox so that its brush still fills the overlay after an editor restart.
assert not shade.get_children_count() or shade.get_child_at(0).get_name()=='OutcomeArea'
area=add(bp,u.SizeBox,'OutcomeArea',shade)
area.modify()
area.set_width_override(748)
area.set_height_override(184)
align(slot(area))
outcome=add(bp,u.Overlay,'MatchOutcome',area)
outcome.modify()
assert outcome.get_parent()==area
plate=add(bp,u.Image,'OutcomePlate',outcome)
assert plate.get_parent()==outcome
plate.modify()
plate.set_brush(tree['DetailGlass'].get_editor_property('brush'))
for child in (outcome,plate):
    s=slot(child)
    s.modify()
    s.set_horizontal_alignment(u.HorizontalAlignment.H_ALIGN_FILL)
    s.set_vertical_alignment(u.VerticalAlignment.V_ALIGN_FILL)
    s.set_padding(u.Margin(0,0,0,0))
for name in ('VictoryPanel','DefeatPanel'):
    title=tree[name]
    align(attach(outcome,title))
    title.set_render_translation(u.Vector2D(0,0))
rematch=tree['RematchButton']
rematch.modify()
rematch.set_editor_property('widget_style',tree['LockHeroButton'].get_editor_property('widget_style'))
rematch.set_background_color(u.LinearColor(1,1,1,1))

natural('SelectTitle',-489)
natural('SelectClock',-437)
for i in range(3):
    k=str(i)
    natural('Title'+k,-46)
    natural('Role'+k,18)
    for j,letter in enumerate('QWE'):
        ident=k+letter
        flow('SkillCaption'+ident,panel,mid,(i-1)*426+(j-1)*120,170,118,61,7,
             [('SkillName'+ident,0),('SkillHint'+ident,6)],vertical=True)
flow('SelectionCopy',panel,mid,0,323,1170,132,10,
     [('PassiveDetails',0),('HeroDetails',5)],vertical=True,fill=True)

for name in ('BlueScore','RedScore','MatchClock','PersonalKills','PersonalDeaths','PersonalGold'):
    natural(name,37)
for name in ('TinyKills','TinyDeaths','TinyGold'):
    s=slot(tree[name])
    s.modify()
    s.set_position(u.Vector2D(s.get_position().x,37))

for key in 'QWET':
    natural('CD'+key,-105)
    natural('Key'+key)
for name in ['LevelBadge','WalletText','ShopTitle',
             'BoardTitle','BoardLabelHero','BoardLabelItems','BoardHint']+[
             'Stat'+str(i) for i in range(5)]+['Defeat'+str(i) for i in range(3)]:
    natural(name)
for team in ('Blue','Red'):
    row='Board'+team
    for field in ('Name','KDA','CS','Gold'):
        natural(row+field,slot(tree[row+'Wash']).get_position().y)

# Create these four labels on the initial Phase 12 upgrade as well as on reruns.
for name,size,color,txt in [('NextItem',14,gold,''),('QuickKey',11,gold,'[G]'),
                             ('DeathCaption',17,(1,.82,.64),'复活倒计时'),('RespawnCountdown',31,gold,'')]:
    if name not in tree:
        label(name,size,0,0,1,1,txt=txt,color=color)
flow('PurchasePrice',canvas,left,51,36,88,30,5,[('NextItem',0),('QuickKey',6)])
flow('RespawnLine',canvas,top,0,196,304,68,13,[('DeathCaption',0),('RespawnCountdown',14)])
natural('PortraitSeconds',-86)
for key in ('DeathCaption','RespawnCountdown'):
    tree[key].set_visibility(hidden)
finish()

opening('WBP_OverheadHealthBar','OverheadTracks')
hide(*(n for n in tree if 'respawn' in n.lower()))
natural('LevelBadgeText',12,12)
natural('EnhancedBadge',11,12)
natural('HeroName')
finish()

shop=load(ui+'WBP_ShopSlot')
shop.modify()
bp=shop
tree={e.widget.get_name():e.widget for e in widgets.get_widgets(bp).widgets if e.widget}
control('ItemLabel')
item=tree['ItemLabel']
f=item.get_editor_property('font')
f.set_editor_property('size',14)
item.set_font(f)
finish()
u.log('MOBA TYPOGRAPHY PASS 3/3')
