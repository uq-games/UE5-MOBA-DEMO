"""Read only live replicated pawns, widget instances and dynamically registered world components."""
def part(unit,name):
    w=unit.get_component_by_class(u.WidgetComponent).get_user_widget_object()
    typ=u.Image if name in ('MarkEmblem','HealthSegmentOverlay') else u.ProgressBar if name.endswith('Bar') else u.CanvasPanel if name.endswith('Container') else u.TextBlock
    item=widget(w,typ,name) if w else None
    assert item,(unit.get_name(),name)
    return item

def shown(unit,name):
    return part(unit,name).get_visibility() not in (u.SlateVisibility.COLLAPSED,u.SlateVisibility.HIDDEN)

def gauge(unit,name):
    return prop(part(unit,name),'percent')

def label(unit,name):
    return str(part(unit,name).get_text())

def status10(unit):
    return label(unit,'StatusLabel') if shown(unit,'StatusContainer') else ''

def find10(unit,name,visible=True):
    typ=u.MaterialBillboardComponent
    return [c for c in unit.get_components_by_class(typ) if name in [str(k) for k in prop(c,'component_tags')]
            and (not visible or c.is_visible())]

def sigils10(world,name,visible=True):
    if name=='AnchorGuide':
        return [c for a in units(world,cls('SkillIndicator')) if a.actor_has_tag('AnchorGuide')
                for c in a.get_components_by_class(u.StaticMeshComponent)
                if c.get_name()=='AimShape' and (not visible or c.is_visible())]
    return [c for actor in units(world,sigil) for c in find10(actor,name,visible)]

def attached10(component,owner):
    return (component.get_attach_parent()==prop(owner,'root_component') and
            not prop(component,'absolute_location') and prop(component,'absolute_rotation') and
            prop(component,'absolute_scale'))

def trim10(unit,name):
    item=part(unit,name)
    panel=part(unit,name+'Container')
    return item.get_parent()==panel and shown(unit,name) and shown(unit,name+'Container')

def cd10(pc,key,size,caption=None):
    item=widget(ui(pc),u.TextBlock,'CD'+key)
    text=str(item.get_text())
    actual=prop(prop(item,'font'),'size')
    check('cooldown font '+key,near(actual,size) and (caption is None or text==caption),(text,actual))

def server10(server):
    actors=units(server,H)+units(server,T)+mechs(server)+units(server,M)
    extra=[(a.get_name(),c.get_name()) for a in actors+units(server,sigil)
           for t in (u.DecalComponent,u.ParticleSystemComponent,u.AudioComponent) for c in a.get_components_by_class(t)]
    check('no dedicated unit decals or particles',not extra,extra[:10])
    check('dedicated server has no overhead widgets, glyphs or anchor guide',
          not any(a.get_components_by_class(u.MaterialBillboardComponent) or
                  a.get_components_by_class(u.WidgetComponent) for a in actors)
          and not sigils10(server,'AnchorGuide',False) and not sigils10(server,'AnchorCore',False))

def scalar10(unit,parameter):
    name='HealthSegmentOverlay' if parameter=='Segments' else 'MarkEmblem'
    return part(unit,name).get_dynamic_material().get_scalar_parameter_value(parameter)

def badge10(unit,bomb=False):
    panel=part(unit,'MarkBadgeContainer')
    arc=scalar10(unit,'RadialProgress')
    text=label(unit,'MarkBadgeText')
    # Screen-space component children may return empty cached geometry in offscreen PIE.
    # Check the live common Canvas slots, including echo scale about the panel pivot.
    def slot(w):return prop(w,'slot')
    transform=prop(panel,'render_transform')
    scale=prop(transform,'scale').y
    mark=part(unit,'MarkEmblem')
    mark_top=slot(panel).get_position().y+prop(transform,'translation').y
    mark_top+=(1-scale)*slot(panel).get_size().y*prop(panel,'render_transform_pivot').y
    mark_top+=slot(mark).get_position().y*scale
    coords=[mark_top,mark_top+slot(mark).get_size().y*scale]
    if status10(unit):
        status=slot(part(unit,'StatusContainer'))
        coords+=[status.get_position().y,status.get_position().y+status.get_size().y]
    coords.append(slot(part(unit,'HealthProgressBar')).get_position().y)
    check('2D emblem above bars',shown(unit,'MarkBadgeContainer') and shown(unit,'MarkEmblem')
          and mark.get_parent()==panel and panel.get_parent()==part(unit,'HealthProgressBar').get_parent()
          and slot(mark).get_size().x==46 and scale>=1 and all(a<b for a,b in zip(coords,coords[1:])) and 0<arc<=1
          and not any(find10(unit,g,False) for g in ['FatePrism','MagneticBeacon'])
          and scalar10(unit,'EmblemKind')==int(bomb) and shown(unit,'MarkBadgeText')==bomb
          and (not bomb or (text.endswith('s') and abs(float(text[:-1])-arc*3)<.12)),(unit.get_name(),coords,text,arc))
    return arc

def map10(pc,count):
    names=[prop(m,'portrait').get_name() for m in markers(pc) if prop(m,'portrait')]
    check('visible minimap portraits '+str(count),len(names)==count and all(n.startswith('T_Portrait_') for n in names),names)

def bars10(a,hero=False,segments=False):
    ok=shown(a,'LevelBadgeContainer')==hero and shown(a,'HealthSegmentOverlay')==segments
    check('level and segment visibility '+a.get_name(),ok and (not hero or 1<=int(label(a,'LevelBadgeText'))<=15))

def number10(pc,kind):
    import re
    rgb=dict(Magic=(.78,.34,1),Critical=(1,.4,.04),Damage=(1,.57,.27),Healing=(.16,1,.45),Gold=(1,.77,.09))[kind]
    found=[]
    for a in units(pc,cls('DamageNumber')):
        w=a.get_component_by_class(u.WidgetComponent).get_user_widget_object()
        if not w:continue
        t=widget(w,u.TextBlock,'DamageText')
        color=prop(t,'color_and_opacity').export_text()
        channels=tuple(float(v) for v in re.findall(r'[RGB]=([0-9.]+)',color)[:3])
        font=prop(t,'font')
        found.append((str(t.get_text()),channels,prop(font,'size'),prop(prop(font,'outline_settings'),'outline_size')))
    check('live number '+kind,any(c==rgb and outline==2 and (kind!='Gold' or label.endswith(' G'))
          and (kind!='Healing' or label.startswith('+')) for label,c,size,outline in found),found)

def montage10(unit):
    current=prop(unit,'mesh').get_anim_instance().get_current_active_montage()
    return current.get_name() if current else ''

def draft10(pc,hero):
    if case=='board10':return
    for _ in range(3):
        u.MobaAnimTools.size_showcase(pc)
        yield 0
    u.SystemLibrary.execute_console_command(pc,'DisableAllScreenMessages',pc)
    yield .2
    lines=str(widget(ui(pc),u.TextBlock,'HeroDetails').get_text()).splitlines()
    check('draft passive and QWE '+hero,len(lines)==3 and all(row.startswith(key) and len(row)>12 for row,key in zip(lines,'QWE'))
          and '被动' in str(widget(ui(pc),u.TextBlock,'PassiveDetails').get_text()),lines)
    capture(pc,'Detail_Draft_'+hero)
    yield .15

def sea10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,620,1580)
    qa(z,'MaxHealth',1000)
    qa(z,'Health',1000)
    check('dedicated world and two owning clients',len(clients)==2 and len(pcs)==2 and
          all(not pc.has_authority() for pc in pcs.values()) and x.has_authority())
    check('no initial anchor',not units(server,cls('HainuoAnchor')))
    user=b.get_controlled_pawn()
    edge=widget(user.get_component_by_class(u.WidgetComponent).get_user_widget_object(),u.Image,'FormBadgeContainerEdge')
    check('ranged cyan frame',trim10(user,'FormBadge') and prop(edge,'color_and_opacity').b>.9)
    cd10(b,'E',12,'无锚点')
    check('ranged badge',label(b.get_controlled_pawn(),'FormBadge')=='远')
    bars10(user,True,True)
    map10(b,2)
    check('600 HP thirds',near(scalar10(user,'Segments'),3),scalar10(user,'Segments'))
    yield from cast(b,'Q',z,.78)
    number10(b,'Magic')
    capture(b,'Detail_Minimap_And_MagicDmg')
    yield .24
    target=heroes(b)[1]
    initial=badge10(target)
    badge10(r.get_controlled_pawn())
    server10(server)
    yield from clear(x,'Q')
    yield from hold(b,'SkillQ',pos(z),.35)
    check('Q echo highlight local only',scalar10(target,'Echo')>.9 and scalar10(r.get_controlled_pawn(),'Echo')==0)
    press(b,'SkillQ')
    capture(b,'Detail_EchoPreview')
    second=badge10(target)
    check('seven second countdown',initial>.86 and .06<initial-second<.19,(initial,second))
    yield 1.04
    refreshed=badge10(target)
    check('release clears echo',scalar10(target,'Echo')==0)
    check('Q refresh extends mark',refreshed>second+.035,(second,refreshed))
    goto(z,3850,400)
    yield .52
    check('fog removes enemy widget, glyph and cue particles',tagged(z,'State.Mark.Hainuo') and len(units(b,H))==1
          and not active(b,'Hainuo_Mark') and not any(a.get_components_by_class(u.ParticleSystemComponent)
          for a in units(b,sigil) if 'Hainuo_Mark' in a.get_class().get_name()))
    map10(b,1)
    goto(z,355,425)
    yield .51
    target=heroes(b)[1]
    returned=badge10(target)
    check('return to sight preserves expiry',returned<refreshed-.08,(refreshed,returned))
    start=pos(x)
    yield from cast(b,'W',z,.01)
    end=now(server)+.55
    samples=[]
    while now(server)<end:
        guides=sigils10(b,'AnchorGuide')
        anchors=units(b,cls('HainuoAnchor'))
        if guides and anchors:
            delta=pos(anchors[0])-pos(user)
            delta.z=0
            offset=guides[0].get_world_location()-pos(user)
            offset.z=0
            samples.append((delta.length(),(offset-delta*(141/delta.length())).length()))
        yield 0
    check('bearing follows local root through W',len(samples)>=2 and max(e for d,e in samples)<.2,
          (len(samples),samples[:2],samples[-1:]))
    number10(b,'Healing')
    anchor=units(server,cls('HainuoAnchor'))[0]
    guide=sigils10(b,'AnchorGuide')
    check('fixed takeoff point, blue guide and core',dist(x,anchor)>220 and (pos(anchor)-start).length()<35
          and len(guide)==1 and sigils10(b,'AnchorCore'),(len(guide),str(pos(anchor)),str(start)))
    check('guide tracks hero translation independently from rotation',len(guide)==1 and
          near(guide[0].get_world_location().z,2.5) and near(guide[0].get_world_rotation().pitch,0))
    check('no enemy guide component',not sigils10(r,'AnchorGuide',False))
    check('melee gold frame',trim10(user,'FormBadge') and prop(edge,'color_and_opacity').b<.2)
    check('melee badge',label(b.get_controlled_pawn(),'FormBadge')=='近')
    server10(server)
    goto(z,pos(x).x+335,540)
    yield .35
    badge10(target)
    check('800 HP quarters',near(scalar10(user,'Segments'),4),scalar10(user,'Segments'))
    check('owner-only minimap anchor',prop(chart(b),'has_local_anchor') and not prop(chart(r),'has_local_anchor'))
    capture(b,1)
    yield from cast(b,'E',z,.7)
    user=b.get_controlled_pawn()
    check('domain armor priority',status10(user)=='霸体' and find10(user,'DomainGuard') and
          .24<gauge(user,'StatusProgressBar')<.85,status10(user))
    cd10(b,'E',23)
    scales=[prop(c,'relative_scale3d').x for a in active(b,'Hainuo_Domain')
            for c in a.get_components_by_class(u.ParticleSystemComponent)
            if prop(c,'template') and 'Gideon_Ultimate_Undertow' in prop(c,'template').get_name()]
    check('live domain particle scale',len(scales)==1 and near(scales[0],.36,.001),scales)
    ring=prop(user,'mesh').get_socket_transform('outer_ring_base').get_editor_property('scale3d')
    check('domain portal accessory no longer eclipses targets',1<ring.x<1.8,str(ring))
    capture(b,2)
    yield 1.2
    check('domain guard cleared',not find10(user,'DomainGuard') and status10(user)!='霸体')

    bush=next(a for a in units(server,cls('BushVolume')) if prop(a,'bush_id')==1)
    pt=pos(bush)
    depth=prop(bush,'region').get_scaled_box_extent().y
    goto(x,pt.x,pt.y-depth-160)
    goto(z,pt.x,pt.y)
    yield .52
    check('nearby bush conceals marked target',tagged(z,'State.InBush') and tagged(z,'State.Mark.Hainuo')
          and len(units(b,H))==1 and not active(b,'Hainuo_Mark'),(dist(x,z),len(units(b,H))))
    map10(b,1)
    goto(x,-140,800)
    creep=next(a for a in units(server,M) if side(a)=='Red')
    creep.get_component_by_class(u.CharacterMovementComponent).disable_movement()
    goto(creep,45,800)
    qa(creep,'MaxHealth',2000)
    qa(creep,'Health',2000)
    yield from clear(x,'Q')
    yield from cast(b,'Q',creep,.82)
    local=next(a for a in units(b,M) if (pos(a)-pos(creep)).length()<35)
    check('Q marks a Minimal ASC minion',tagged(creep,'State.Mark.Hainuo'))
    badge10(local)
    bars10(local)

def volt10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,505,1530)
    qa(z,'MaxHealth',3000)
    qa(z,'Health',3000)
    yield from cast(b,'W',around(x,-140,-230),.52)
    bots=mechs(b)
    check('mechs charging',len(bots)==2 and all(status10(a)=='激活中' and
          0<gauge(a,'StatusProgressBar')<1 for a in bots),[status10(a) for a in bots])
    for bot in bots:bars10(bot)
    def pose(bot):
        anim=prop(bot,'mesh').get_anim_instance().get_animation_asset()
        return anim.get_name() if anim else ''
    check('replicated sitting pose',len(bots)==2 and all('Robot_Sitting' in pose(a) for a in bots),[pose(a) for a in bots])
    capture(b,'Detail_MechActivation')
    yield .55
    yield from cast(b,'E',z,.42)
    yield from waitfor(lambda:ult(z))
    yield .22
    target=heroes(b)[1]
    check('activation released',all(pose(a) and 'Robot_Sitting' not in pose(a) for a in bots),[pose(a) for a in bots])
    first=badge10(target,True)
    check('signal stun and stars',status10(target)=='眩晕' and find10(target,'StunStars'),status10(target))
    check('frenzy and remaining life',len(bots)==2 and all(trim10(a,'FrenzyBadge') and shown(a,'LifeProgressBar')
          and .6<gauge(a,'LifeProgressBar')<1 for a in bots),[gauge(a,'LifeProgressBar') for a in bots])
    server10(server)
    stars=find10(target,'StunStars')
    top=target.get_component_by_class(u.CapsuleComponent).get_scaled_capsule_half_height()
    check('stacked stars at +20',stars and attached10(stars[0],target) and
          near(prop(stars[0],'relative_location').z-top,20))
    capture(b,3)
    yield .39
    number10(b,'Magic')
    capture(b,'Detail_MiladyMagic')
    yield .30
    check('stun yields to slow',status10(target)=='减速' and not find10(target,'StunStars'),status10(target))
    yield from clear(x,'W')
    yield from cast(b,'W',around(x,120,220),.49)
    capture(b,4)
    yield .58
    last=badge10(target,True)
    check('three second countdown in final warning',first>.79 and 0<last<.27,(first,last))
    capture(b,'Detail_PreDetonation')
    yield .85
    check('detonation clears countdown',not shown(target,'MarkBadgeContainer') and not find10(target,'MagneticBeacon'))
    yield from clear(x,'E')
    # A living allied summon grants genuine vision and can follow its owner to the turret.
    for bot in mechs(server):dmg(z,bot,99999)
    tower=structs(server,T,'Red')
    goto(x,pos(tower).x-480,pos(tower).y-350)
    zoom(b,2040)
    yield .69
    yield from cast(b,'E',around(tower,0,0)+u.Vector(0,0,150),1)
    local=structs(b,T,'Red')
    bars10(local,False,True)
    badge10(local,True)
    check('tower immune to CC',ult(tower) and not status10(local) and not find10(local,'StunStars'))
    capture(b,'Detail_TowerBeacon')
    server10(server)
    yield .31
    goto(x,-250,425)
    yield .52
    check('tower under fog hides 3D and overhead',ult(tower) and not find10(local,'MagneticBeacon')
          and not shown(local,'MarkBadgeContainer') and not active(b,'Milady_UltMark'),
          (ult(tower),local.get_component_by_class(u.WidgetComponent).is_visible(),len(find10(local,'MagneticBeacon')),
           shown(local,'MarkBadgeContainer'),len(active(b,'Milady_UltMark'))))

    goto(x,pos(tower).x-480,pos(tower).y-350)
    yield .42
    check('revealed tower resumes with original clock',ult(tower) and shown(local,'MarkBadgeContainer')
          and 0<scalar10(local,'RadialProgress')<.68,scalar10(local,'RadialProgress'))

    yield from cast(b,'Q',around(x,690,0),.23)
    heights=[]
    until=now(server)+.25
    while now(server)<until:
        for drone in drones(b):heights.append(prop(prop(drone,'model'),'relative_location').z)
        yield 0
    check('client drone hover only',len(heights)>2 and max(heights)-min(heights)>1 and max(map(abs,heights))<=6.01
          and all(abs(prop(prop(d,'model'),'relative_location').z)<.01 for d in drones(server)),heights[::5])
    cd10(b,'Q',12,'分裂')
    capture(b,'Detail_Split')
    yield from cast(b,'Q',around(x,690,0),.48)
    cd10(b,'Q',23)

def sun10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,216,1110)
    qa(z,'MaxHealth',1000)
    qa(z,'Health',1000)
    qa(x,'Energy',20)
    yield .28
    user=b.get_controlled_pawn()
    target=heroes(b)[1]
    def tint():return prop(part(user,'EnergyProgressBar'),'fill_color_and_opacity')
    check('low energy tier',near(gauge(user,'EnergyProgressBar'),1/3) and tint().r<.8)
    yield from cast(b,'Q',z,.4)
    check('Q energy replication',shown(user,'EnergyContainer') and attr(x,'Energy')==35 and
          near(gauge(user,'EnergyProgressBar'),attr(x,'Energy')/60) and trim10(user,'EnhancedBadge') and tint().g>.6,
          (attr(x,'Energy'),gauge(user,'EnergyProgressBar')))
    check('stun caption and stars',status10(target)=='眩晕' and find10(target,'StunStars') and
          0<gauge(target,'StatusProgressBar')<1,status10(target))
    capture(b,5)
    server10(server)
    yield .42
    check('sunk outlasts stun',status10(target)=='陷地' and not find10(target,'StunStars'),status10(target))
    qa(x,'Energy',60)
    yield .62
    check('full energy and expired control',near(gauge(user,'EnergyProgressBar'),1) and tint().g<.1 and not status10(target))
    press(b,'Recall')
    yield .46
    check('LiuEr four second recall',montage10(user)=='AM9_LiuEr_Return',montage10(user))
    capture(b,'Detail_Recall_LiuEr')
    check('recall clock',status10(user)=='回城中' and .76<gauge(user,'StatusProgressBar')<1,status10(user))
    press(b,'Recall')
    yield .32
    check('cloud route clock',status10(user)=='筋斗云' and .72<gauge(user,'StatusProgressBar')<1,status10(user))
    dmg(z,x,40)
    yield .28
    check('interrupt clears recall bar',not status10(user),status10(user))

    number10(b,'Damage')
    capture(b,'Detail_Physical')
    qa(x,'Crit',1)
    goto(z,pos(x).x+150,425)
    yield .38
    yield from cast(b,'A',z,.44)
    number10(b,'Critical')
    capture(b,'Detail_Critical')
    while now(server)<state['battle']+6:yield .1
    creep=next(a for a in units(server,M) if side(a)=='Red')
    goto(creep,pos(x).x+60,610)
    yield .35
    dmg(x,creep,9999)
    yield .26
    number10(b,'Gold')
    capture(b,'Detail_Gold')
    yield .25

def board10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,390,1330)
    def field(name):return str(widget(ui(b),u.TextBlock,name).get_text())
    def icon(name):
        image=widget(ui(b),u.Image,name)
        resource=u.WidgetLibrary.get_brush_resource(prop(image,'brush'))
        return resource.get_name() if resource and image.is_visible() else ''
    qa(z,'MaxHealth',1000)
    qa(z,'Health',1000)
    before=field('StatsBar')
    b.server_purchase_item('Item_SpellBook')
    r.server_purchase_item('Item_IronSword')
    command(b,'SetLevel 6')
    yield .68
    for client in [b,r]:
        left,right=heroes(client)
        bars10(left,True,True)
        bars10(right,True,True)
        check('level 6 replicated to both views',label(left,'LevelBadgeText')=='6' and label(right,'LevelBadgeText')=='1',
              (label(left,'LevelBadgeText'),label(right,'LevelBadgeText')))
    current=field('StatsBar')
    check('stats react to purchase and level',current!=before and all(ch in current for ch in '攻法护速暴%')
          and str(round(attr(x,'AbilityPower'))) in current,(before,current))
    board=widget(ui(b),u.CanvasPanel,'ScoreboardPanel')
    u.SystemLibrary.execute_console_command(b,'Input.+key Tab',b)
    yield .3
    check('board visible only to input owner',board.is_visible() and not widget(ui(r),u.CanvasPanel,'ScoreboardPanel').is_visible())
    capture(b,'Detail_Scoreboard_And_Stats')
    for team,hero,rank,item in [('Blue','Hainuo',6,'SpellBook'),('Red','Milady',1,'IronSword')]:
        prefix='Board'+team
        row=[field(prefix+k) for k in ['Name','KDA','CS','Gold']]
        icons=[icon(prefix+k) for k in ['Portrait','Item0']]
        check(team+' scoreboard assets and data',icons==['T_Portrait_'+hero,'T_Item_'+item] and 'Lv.'+str(rank) in row[0]
              and row[1]=='0 / 0 / 0' and row[2]=='0' and row[3].endswith(' G')
              and all(not icon(prefix+'Item'+str(i)) for i in range(1,6)),(row,icons))
    u.SystemLibrary.execute_console_command(b,'Input.-key Tab',b)
    yield .25
    check('board released',not board.is_visible())
    press(b,'Recall')
    press(r,'Recall')
    yield 1.13
    for pc in (b,r):
        pair=[montage10(h) for h in heroes(pc)]
        check('two replicated recalls',pair==['AM10_Hainuo_Recall','AM10_Milady_Recall'],pair)
    capture(b,'Detail_Recall_Hainuo_Milady')
    yield .2
    dmg(z,x,30)
    yield .55
    check('interruption clears Hainuo recall',not montage10(b.get_controlled_pawn()) and not status10(b.get_controlled_pawn()))
    yield 2.65
    check('completed Milady recall clears montage',not montage10(r.get_controlled_pawn()) and abs(pos(z).x-5735)<50,str(pos(z)))
    for key in 'QWET':
        frame=widget(ui(b),u.Border,'SkillFrame'+key)
        text=str(prop(frame,'tool_tip_text'))
        check('skill tooltip '+key,frame.get_visibility()==u.SlateVisibility.VISIBLE and text.startswith(key) and len(text)>9,text)
