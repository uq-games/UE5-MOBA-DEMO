"""Rebuild the existing UMG canvas. All geometry is in 1080p design units."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'Import9Icons.py').read_text(encoding='utf8'))
act=create(player+'IA_QuickBuy',u.InputAction,None)
act.set_editor_property('value_type',u.InputActionValueType.BOOLEAN)
save(act)
mapping=load(player+'IMC_MobaDefault')
mapping.unmap_key(act,key('G'))
mapping.map_key(act,key('G'))
save(mapping)
setup(load(player+'BP_PlayerController'),quick_buy_action=act)
hud=load(ui+'WBP_BattleHUD')
canvas=add(hud,u.CanvasPanel,'BattleCanvas')
panel=add(hud,u.CanvasPanel,'HeroSelectPanel',canvas)
shop=add(hud,u.CanvasPanel,'ShopPanel',canvas)
gold=(1,.77,.37)
pearl=(.91,.96,1)
ice=(.45,.81,1)
navy=(.009,.025,.055)
trim=(.58,.40,.17)
click=u.SlateVisibility.HIT_TEST_INVISIBLE
edit=u.MaterialEditingLibrary
def surface(name,rgb,alpha='return 1.;'):
    mat=create(ui+'M_UI_'+name,u.Material,u.MaterialFactoryNew())
    mat.modify()
    edit.delete_all_material_expressions(mat)
    mat.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_UI,blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    uv=edit.create_material_expression(mat,u.MaterialExpressionTextureCoordinate,-750,0)
    for y,code,out,prop in [(0,rgb,3,u.MaterialProperty.MP_EMISSIVE_COLOR),(250,alpha,1,u.MaterialProperty.MP_OPACITY)]:
        n=edit.create_material_expression(mat,u.MaterialExpressionCustom,-420,y)
        slot=u.CustomInput()
        slot.set_editor_property('input_name','UV')
        n.set_editor_properties(dict(inputs=[slot],output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(out)),code=code))
        assert edit.connect_material_expressions(uv,'',n,'UV')
        assert edit.connect_material_property(n,'',prop)
    edit.recompile_material(mat)
    return save(mat)
sea=surface('Obsidian',"""
float2 d=min(UV,1-UV)/max(fwidth(UV),.00001);
float edge=min(min(d.x,d.y),(d.x+d.y-8)*.707);
float glint=pow(abs(2*UV.x-1),4);
float3 base=lerp(float3(.014,.052,.093),float3(.003,.010,.025),UV.y);
return lerp(base+glint*.016,lerp(float3(.26,.15,.057),float3(.89,.64,.24),glint),1-smoothstep(.75,1.7,edge));
""","float2 d=min(UV,1-UV)/max(fwidth(UV),.00001); return .965*smoothstep(7.,8.,d.x+d.y);")
sky=surface('Astra',"""
float2 p=UV-.5;
float r=length(p*float2(1.7,1));
float3 bg=lerp(float3(.004,.009,.024),float3(.018,.102,.166),saturate(1.2-r*1.42));
float v=abs(frac(r*13.)-.5);
float orbit=1.-smoothstep(.001,.002,abs(r-.415));
return bg+(orbit*.23+(.011*(1-smoothstep(.005,.025,v))))*float3(.66,.63,.38);
""")
rim=surface('Portrait',"""float r=length(UV-.5);return lerp(float3(.007,.021,.043),float3(.90,.61,.23),1-smoothstep(.013,.024,abs(r-.465)));""",
              "return smoothstep(.438,.446,length(UV-.5));")
disc=surface('Rank',"return lerp(float3(.01,.028,.052),float3(.95,.66,.24),smoothstep(.422,.46,length(UV-.5)));",
            "return 1-smoothstep(.472,.5,length(UV-.5));")
shine=surface('Gloss','return float3(.6,.94,1);','return .29*pow(1-UV.y,3);')
fade=surface('Fade','return float3(.004,.014,.032);','return smoothstep(.03,.98,UV.y);')
news=surface('News','return lerp(float3(.038,.13,.23),float3(.31,.018,.041),UV.x);','return .95*smoothstep(0.,.22,min(UV.x,1-UV.x));')
def place9(w,x,y,width,height,z=1,a=(.5,1),hit=False):
    position(w,a,(x,y),(width,height),(.5,.5))
    w.get_editor_property('slot').set_z_order(z)
    if not hit:w.set_visibility(click)
    return w
def W(kind,n,x,y,w,h,z=1,a=(.5,1),p=canvas,hit=False):
    return place9(add(hud,kind,n,p),x,y,w,h,z,a,hit)
def image(n,src,*args,**kw):
    w=W(u.Image,n,*args,**kw)
    if isinstance(src,u.Texture2D):w.set_brush_from_texture(src,False)
    elif src:w.set_brush_from_material(src)
    else:w.set_visibility(u.SlateVisibility.COLLAPSED)
    return w
def txt(n,t,size,color,*args,**kw):
    w=W(u.TextBlock,n,*args,**kw)
    text_style(w,t,size,color)
    return w
def line(n,color,*args,**kw):
    b=W(u.Border,n,*args,**kw)
    b.set_brush_color(u.LinearColor(*color,1))
    return b
def meter(n,color,*args,**kw):
    w=W(u.ProgressBar,n,*args,**kw)
    w.set_fill_color_and_opacity(u.LinearColor(*color,1))
    return w
def button(n,color,*args,**kw):
    b=W(u.Button,n,*args,hit=True,**kw)
    b.set_editor_property('is_focusable',False)
    b.set_background_color(u.LinearColor(*color,1))
    return b
def hide(n):
    next(e.widget for e in widgets.get_widgets(hud).widgets if e.widget and e.widget.get_name()==n).set_visibility(u.SlateVisibility.COLLAPSED)
for n in ['ScoreSeparator','SkillCooldown','WalletBackground','HeroDetails','SlotQ','SlotW','SlotE']:hide(n)
image('Dock',sea,0,-95,578,174,0)
image('Crest',sea,0,-197,492,39,0)
txt('PassiveLabel','',14,gold,0,-195,480,28,3)
image('HeroPortrait',None,-190,-101,142,142,1)
image('HeroRim',rim,-190,-101,144,144,2)
image('LevelPlate',disc,-145,-49,51,51,3)
txt('LevelBadge','',12,gold,-145,-47,60,23,4)
meter('ExperienceBar',gold,-195,-21,132,6,3)
for i,k in enumerate('QWET'):
    x=-52+91*i
    line('SkillFrame'+k,trim,x,-122,83,83,1)
    image('Icon'+k,None,x,-122,79,79,2)
    line('Shade'+k,(.001,.005,.012),x,-122,79,79,3)
    txt('CD'+k,'',23,pearl,x,-123,82,40,4)
    line('KeyPlate'+k,navy,x-28,-94,23,22,4)
    txt('Key'+k,k,13,gold,x-28,-92,25,24,5)
    txt('MP'+k,'',11,ice,x+20,-148,42,22,5)
    txt('Stock'+k,'',15,gold,x+26,-93,29,27,5)
for i in range(6):meter('Energy'+str(i),(1,.32+.065*i,.055),-63+i*59,-173,56,5,3)
for n,y,c,value in [('HealthBar',-62,(.065,.69,.27),'HPValue'),('ManaBar',-34,(.045,.34,.88),'MPValue')]:
    meter(n,c,84,y,356,25,1)
    image(n+'Shine',shine,84,y,356,25,2)
    txt(value,'',13,pearl,84,y+1,356,24,3)
top=(.5,0)
image('MatchPanel',sea,0,34,438,75,0,top)
txt('MatchClock','00:00',20,pearl,0,37,108,39,2,top)
for side,sign,color in [('Blue',-1,(.19,.71,1)),('Red',1,(1,.22,.19))]:
    txt(side+'Score','0',25,color,sign*94,36,66,48,3,top)
    image(side+'Face',None,sign*161,30,50,50,2,top)
    meter(side+'Health',color,sign*161,61,80,5,2,top)
    txt(side+'Timer','',19,pearl,sign*161,32,55,38,3,top)
image('NewsFrame',news,0,123,570,63,1,top).set_render_opacity(0)
txt('BattleNews','',23,gold,0,126,570,47,2,top).set_visibility(u.SlateVisibility.COLLAPSED)
image('Telemetry',sea,165,54,294,78,0,(0,0))
txt('StatsLine','',14,pearl,165,40,288,27,2,(0,0))
txt('JungleClock','',13,ice,165,71,288,27,2,(0,0))
for i in range(3):
    y=70+58*i
    image('Killer'+str(i),None,-172,y,45,45,2,(1,0))
    image('Victim'+str(i),None,-51,y,45,45,2,(1,0))
    txt('Defeat'+str(i),'',14,gold,-111,y,73,24,3,(1,0))
image('MapRim',sea,-156,-156,280,280,0,(1,1))
W(load(ui+'WBP_Minimap').generated_class(),'Minimap',-156,-156,268,268,2,(1,1),hit=True)
left=(0,1)
image('Satchel',sea,213,-67,398,109,0,left)
txt('WalletText','',15,gold,211,-96,387,30,2,left)
slot=load(ui+'WBP_ShopSlot').generated_class()
for i in range(6):
    x=53+i*64
    W(slot,'Slot'+str(i),x,-50,58,58,1,left,hit=True)
    image('Bag'+str(i),None,x,-50,54,54,2,left)
button('QuickBuyButton',trim,147,-159,263,64,1,left)
image('NextIcon',None,51,-159,52,52,2,left)
txt('NextItem','',15,pearl,175,-157,201,28,3,left)
place9(shop,422,-402,810,410,8,left,True)
image('ShopGlass',sea,405,205,810,410,1,(0,0),shop)
txt('ShopTitle','装备商店      /      点击购买    ·    点击背包出售，返还 70%',17,gold,405,34,790,36,3,(0,0),shop)
for i,item in enumerate(catalog):
    x,y=145+260*(i%3),111+113*(i//3)
    W(slot,'Buy'+str(i),x+28,y,194,100,2,(0,0),shop,True)
    image('ShopIcon'+str(i),item.get_editor_property('icon'),x-98,y,56,56,3,(0,0),shop)
shop.set_visibility(u.SlateVisibility.COLLAPSED)
# Selection cards are UMG buttons with hit-test transparent art and labels above them.
mid=(.5,.5)
bg=image('Celestial',sky,0,0,1,1,1,mid,panel).get_editor_property('slot')
bg.set_anchors(u.Anchors(u.Vector2D(0,0),u.Vector2D(1,1)))
bg.set_alignment(u.Vector2D(0,0))
bg.set_offsets(u.Margin(0,0,0,0))
txt('SelectTitle','云 桥 竞 技 场',35,gold,0,-445,830,70,3,mid,panel)
txt('SelectClock','',17,pearl,0,-380,850,45,3,mid,panel)
descriptions=[['劈地眩晕','蓄力跃砸','化身追击'],['飞杖 / 旋击','位移变身','领域回溯'],['分裂扫射','空投仆从','标记集火']]
for i,hero in enumerate(defaults(load(base+'Game/BP_MobaGameState')).get_editor_property('hero_catalog')):
    x=(i-1)*426
    k=str(i)
    button('Hero'+k,navy,x,-18,398,625,2,mid,panel)
    hide('HeroName'+k)
    line('Focus'+k,gold,x,-18,399,625,3,mid,panel)
    image('Card'+k,sea,x,-18,391,617,4,mid,panel)
    image('Art'+k,hero.get_editor_property('hero_portrait'),x,-128,376,376,5,mid,panel)
    image('Veil'+k,fade,x,-12,376,146,6,mid,panel)
    txt('Title'+k,str(hero.get_editor_property('display_name')),28,pearl,x,21,375,55,7,mid,panel)
    txt('Role'+k,str(hero.get_editor_property('role_title')),14,gold,x,82,380,30,7,mid,panel)
    for j,keyname in enumerate('QWE'):
        info=next(v for t,v in hero.get_editor_property('ability_display_map').items() if 'Ability.Skill.'+keyname in t.export_text())
        sx=x+(j-1)*120
        image('CardSkill'+k+keyname,info.get_editor_property('icon'),sx,161,73,73,7,mid,panel)
        txt('SkillName'+k+keyname,keyname+'  '+str(info.get_editor_property('name')).split('/')[0].strip(),13,pearl,sx,217,122,32,7,mid,panel)
        txt('SkillHint'+k+keyname,descriptions[i][j],12,ice,sx,252,122,28,7,mid,panel)
button('LockHeroButton',(.067,.21,.34),-180,390,326,78,5,mid,panel)
button('SoloButton',(.65,.34,.075),180,390,326,78,5,mid,panel)
text_style(add(hud,u.TextBlock,'SoloLabel',add(hud,u.Button,'SoloButton',panel)),'单人 1v1 人机对战',19,pearl)
widgets.compile_widget_blueprint(hud)
setup(hud,tracked_skill_input_tags=[tag('Ability.Skill.'+k) for k in 'QWE']+[tag('Ability.Utility.Recall')])
u.log('PHASE9B READY')
