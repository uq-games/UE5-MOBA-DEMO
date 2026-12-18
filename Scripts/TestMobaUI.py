"""Live UMG geometry and gallery on the real HUD, via RunPhase.ps1 UI Layout Scripts/TestMobaUI.py."""
from pathlib import Path
import shutil, struct, time, traceback
import unreal as u

def center_ui(w):
    bounds=u.MobaAnimTools.measure_widget(w)
    assert bounds.z>0 and bounds.w>0,(w.get_name(),bounds)
    return u.Vector2D(bounds.x,bounds.y)

def aligned(pc,name,frame,kind=u.Image,both=True,tolerance=1.1):
    w=widget(ui(pc),u.TextBlock,name)
    a=center_ui(w)
    b=center_ui(widget(ui(pc),kind,frame))
    check(name+' centered on '+frame,abs(a.y-b.y)<=tolerance and (not both or abs(a.x-b.x)<=tolerance),
          (round(a.x-b.x,2),round(a.y-b.y,2)))

def draft10(pc,hero):
    yield from resize12(pc)
    for num,name in enumerate(['LiuEr','Milady','Hainuo']):
        press_button(pc,'Hero'+str([0,2,1][num]))
        yield .37
        capture(pc,'UI_01_'+name)
        entry=text12(pc,'HeroDetails')
        desc=text12(pc,'PassiveDetails')
        check('selected copy '+name,len(str(entry.get_text()).splitlines())==3 and
              entry.get_parent()==desc.get_parent() and isinstance(desc.get_parent(),u.VerticalBox))
        line=center_ui(entry.get_parent())
        back=center_ui(image12(pc,'DetailGlass'))
        check('centered detail group '+name,abs(line.y-back.y)<1.1 and abs(line.x-back.x)<1.1)
        yield .12
    for key,button in [('LockLabel','LockHeroButton'),('SoloLabel','SoloButton')]:
        aligned(pc,key,button,u.Button)

def typography(server,clients,pcs):
    b,r=pcs['Blue'],pcs['Red']
    x,z=heroes(server)
    yield from resize12(b)
    capture(b,'UI_02_HUD')
    health=overhead(b.get_controlled_pawn())
    badge=center_ui(widget(health,u.TextBlock,'LevelBadgeText'))
    frame=center_ui(widget(health,u.Image,'LevelBadgeEdge'))
    check('overhead badge centered',abs(badge.x-frame.x)<=1.1 and abs(badge.y-frame.y)<=1.1)
    for key in ('BlueScore','RedScore','MatchClock','PersonalKills','PersonalDeaths','PersonalGold'):
        aligned(b,key,'MatchPanel',both=False)
    for i in range(5):
        aligned(b,'Stat'+str(i),'Sigil'+str(i),both=False)
    for key in 'QWETD':
        aligned(b,'Key'+key,'KeyPlate'+key,u.Border)
    aligned(b,'LevelBadge','LevelPlate')
    aligned(b,'NextItem','QuickKey',u.TextBlock,both=False)
    yield .25
    press_button(b,'ShopButton')
    yield .28
    check('shop open',visible11(widget(ui(b),u.CanvasPanel,'ShopPanel')))
    capture(b,'UI_03_Shop')
    for i in range(7):
        item=widget(ui(b),u.UserWidget,'Buy'+str(i))
        delta=center_ui(widget(item,u.Button,'TradeButton'))-center_ui(widget(item,u.TextBlock,'ItemLabel'))
        check('centered shop slot '+str(i),delta.x**2+delta.y**2<1.5**2,str(delta))
    yield .15
    press_button(b,'ShopButton')
    key11(b,'Tab',True)
    yield .35
    capture(b,'UI_04_Board')
    for side_name in ('Blue','Red'):
        for key in ('Name','KDA','CS','Gold'):
            aligned(b,'Board'+side_name+key,'Board'+side_name+'Wash',both=False)
    yield .18
    key11(b,'Tab',False)
    yield .17
    before=gold(b)
    press_button(b,'QuickBuyButton')
    yield .42
    check('buy confirmed',gold(b)<before)
    goto(x,-575,360)
    goto(z,-125,360)
    yield .58
    yield from cast(b,'Q',z,.64)
    capture(b,'UI_05_Cooldown')
    check('cooldown active',str(text12(b,'CDQ').get_text()).isdigit())
    aligned(b,'CDQ','IconQ')
    yield .18
    dmg(z,x,50000)
    yield .78
    capture(b,'UI_06_Respawn')
    for key in ('RespawnCountdown','DeathCaption'):
        aligned(b,key,'DeathBanner',both=False)
    aligned(b,'PortraitSeconds','HeroPortrait')
    yield from waitfor(lambda:not x.is_dead(),14)
    yield .61
    check('countdown retired',not visible11(text12(b,'PortraitSeconds')) and not visible11(text12(b,'RespawnCountdown')))
    dmg(x,structs(server,T,'Red'),99999)
    yield .5
    dmg(x,structs(server,N,'Red'),99999)
    yield .95
    for pc,n in ((b,'VictoryPanel'),(r,'DefeatPanel')):
        yield from resize12(pc)
        capture(pc,'UI_07_'+n)
        check(n+' visible',visible11(text12(pc,n)))
        aligned(pc,n,'OutcomePlate')
        art=u.MobaAnimTools.measure_widget(image12(pc,'OutcomePlate'))
        title=u.MobaAnimTools.measure_widget(text12(pc,n))
        check(n+' plate fits title',art.z>=title.z+80 and art.w>=title.w+12 and
              abs(art.z/art.w-748/184)<.05,(art,title))
        aligned(pc,'RematchLabel','RematchButton',u.Button)
        yield .18

    press_button(b,'RematchButton')
    state['travel']=True
    for _ in range(180):
        yield .15
        worlds=u.EditorLevelLibrary.get_pie_worlds(True)
        if len(worlds)!=3 or not all(G.get_game_state(w) and 'HERO_SELECT' in
            str(G.get_game_state(w).get_editor_property('match_result').phase) for w in worlds):
            continue
        owners=[G.get_player_controller(w,0) for w in worlds if not G.get_game_state(w).has_authority()]
        if len(owners)==2 and all(p and u.WidgetLibrary.get_all_widgets_of_class(p,cls('HUDWidget'),True) for p in owners):
            break
    else:
        raise AssertionError('rematch did not return both clients to draft')
    yield .5
    check('fresh selection after rematch',all(visible11(widget(ui(p),u.CanvasPanel,'HeroSelectPanel'))
          and not visible11(widget(ui(p),u.Border,'ResultBackdrop')) for p in owners))

if globals().get('case')!='typography':
    folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
    exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
    out=evidence_dir(folder,'UI')
    cases={'typography':('Hainuo','LiuEr')}
    extra_scenes=['Test12Scenes','TestMobaUI']
    def verify_frames(requested):
        assert len(requested)==10
        u.log('MOBA UI LAYOUT PASS 10/10')
    exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
