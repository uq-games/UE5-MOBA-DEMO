"""Complete the existing battle canvas without rerunning the Phase 9 importers."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
act=create(player+'IA_Scoreboard',u.InputAction,None)
act.set_editor_property('value_type',u.InputActionValueType.BOOLEAN)
save(act)
mapping=load(player+'IMC_MobaDefault')
mapping.unmap_key(act,key('Tab'))
mapping.map_key(act,key('Tab'))
save(mapping)
setup(load(player+'BP_PlayerController'),scoreboard_action=act)
hud=load(ui+'WBP_BattleHUD')
hud.modify()
canvas=add(hud,u.CanvasPanel,'BattleCanvas')
panel=add(hud,u.CanvasPanel,'HeroSelectPanel',canvas)
gold=(1,.77,.37)
white=(.91,.96,1)
ice=(.40,.82,1)
sea=load(ui+'M_UI_Obsidian')
mid=(.5,.5)

def put(parent,typ,name,x,y,w,h,z=1,anchor=(0,0)):
    v=add(hud,typ,name,parent)
    v.modify()
    assert v.get_parent()==parent,name
    position(v,anchor,(x,y),(w,h),(.5,.5))
    v.get_editor_property('slot').set_z_order(z)
    v.set_visibility(u.SlateVisibility.HIT_TEST_INVISIBLE)
    return v

def art(parent,name,x,y,w,h,z=1,tint=None,anchor=(0,0)):
    v=put(parent,u.Image,name,x,y,w,h,z,anchor)
    if tint:v.set_color_and_opacity(u.LinearColor(*tint))
    else:v.set_brush_from_material(sea)
    return v

def caption(parent,name,x,y,w,h,size,color,value='',anchor=(0,0),left=False):
    v=put(parent,u.TextBlock,name,x,y,w,h,10,anchor)
    text_style(v,value,size,color)
    if left:v.set_editor_property('justification',u.TextJustify.LEFT)
    v.set_shadow_offset(u.Vector2D(0,1))
    return v

# Absolute positions keep repeated assembly deterministic.
def move(name,x,y,w,h):
    obj=next(e.widget for e in widgets.get_widgets(hud).widgets if e.widget and e.widget.get_name()==name)
    obj.modify()
    position(obj,mid,(x,y),(w,h),(.5,.5))
move('SelectTitle',0,-487,830,70)
move('SelectClock',0,-432,850,42)
for i in range(3):
    x=(i-1)*426
    for k,y,w,h in [('Hero',-83,398,625),('Focus',-83,399,625),('Card',-83,391,617),('Art',-193,376,376),
                    ('Veil',-77,376,146),('Title',-44,375,55),('Role',17,380,30)]:
        move(k+str(i),x,y,w,h)
    for j,letter in enumerate('QWE'):
        for k,y,w,h in [('CardSkill',96,73,73),('SkillName',152,122,32),('SkillHint',187,122,28)]:
            move(k+str(i)+letter,x+120*(j-1),y,w,h)
art(panel,'DetailGlass',0,323,1250,154,8,anchor=mid)
caption(panel,'PassiveDetails',0,276,1190,34,16,gold,anchor=mid,left=True)
caption(panel,'HeroDetails',0,344,1190,95,15,white,anchor=mid,left=True)
move('LockHeroButton',-180,462,326,74)
move('SoloButton',180,462,326,74)
art(canvas,'StatsGlass',213,-217,398,39,1,anchor=(0,1))
caption(canvas,'StatsBar',213,-215,394,26,12,white,anchor=(0,1)).get_editor_property('slot').set_z_order(2)
board=put(canvas,u.CanvasPanel,'ScoreboardPanel',0,-20,1060,362,18,mid)
art(board,'BoardGlass',530,181,1060,362)
caption(board,'BoardTitle',530,40,1010,48,23,gold,'对局战绩     /     1 v 1')
for k,x,w,txt in [('Hero',163,260,'英雄   /   等级'),('KDA',364,142,'K / D / A'),('CS',474,70,'补刀'),
                  ('Gold',586,140,'总经济'),('Items',838,354,'出装')]:
    caption(board,'BoardLabel'+k,x,94,w,32,14,ice,txt)
for side,y,tint in [('Blue',154,(.06,.50,.97)),('Red',247,(1,.16,.11))]:
    prefix='Board'+side
    art(board,prefix+'Wash',530,y,1000,84,2,(*tint,.125))
    art(board,prefix+'Rail',32,y,4,84,3,(*tint,1))
    put(board,u.Image,prefix+'Portrait',87,y,68,68,3)
    for k,x,w,color in [('Name',209,165,white),('KDA',364,142,white),('CS',474,70,white),('Gold',586,140,gold)]:
        caption(board,prefix+k,x,y+2,w,32,16,color)
    for j in range(6):
        x=692+j*60
        art(board,prefix+'Frame'+str(j),x,y,56,56,3)
        put(board,u.Image,prefix+'Item'+str(j),x,y,49,49,4)
caption(board,'BoardHint',530,326,1020,29,13,(.59,.75,.86),'总经济含已购装备价值       ·       松开 TAB 返回战场')
board.set_visibility(u.SlateVisibility.COLLAPSED)
widgets.compile_widget_blueprint(hud)
save(hud)
u.log('PHASE10F ASSEMBLED HUD and Tab')
