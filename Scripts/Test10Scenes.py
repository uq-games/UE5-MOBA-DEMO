"""Read only live replicated pawns, widget instances and dynamically registered world components."""
def part(unit,name):
    w=unit.get_component_by_class(u.WidgetComponent).get_user_widget_object()
    typ=u.ProgressBar if name.endswith('Bar') else u.CanvasPanel if name.endswith('Container') else u.TextBlock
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
    typ=u.DecalComponent if name=='AnchorGuide' else u.MaterialBillboardComponent
    return [c for c in unit.get_components_by_class(typ) if name in [str(k) for k in prop(c,'component_tags')]
            and (not visible or c.is_visible())]

def sigils10(world,name,visible=True):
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
           for t in (u.DecalComponent,u.ParticleSystemComponent) for c in a.get_components_by_class(t)]
    check('no dedicated unit decals or particles',not extra,extra[:10])
    check('dedicated server has no overhead widgets, glyphs or anchor guide',
          not any(a.get_components_by_class(u.MaterialBillboardComponent) or
                  a.get_components_by_class(u.WidgetComponent) for a in actors)
          and not sigils10(server,'AnchorGuide',False) and not sigils10(server,'AnchorCore',False))

def badge10(unit,bomb=False):
    glyph='MagneticBeacon' if bomb else 'FatePrism'
    title='磁场引爆' if bomb else '命运印记'
    planes=find10(unit,glyph)
    value=gauge(unit,'MarkCountdownBar')
    text=label(unit,'MarkBadgeText')
    arc=planes[0].get_material(0).get_scalar_parameter_value('RadialProgress') if planes else -1
    check(glyph+' visible with synchronized clock',len(planes)==1 and shown(unit,'MarkBadgeContainer')
          and attached10(planes[0],unit) and title in text and 0<value<=1 and abs(arc-value)<.05,(unit.get_name(),text,value,arc))
    return value

def sea10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,640,1430)
    check('dedicated world and two owning clients',len(clients)==2 and len(pcs)==2 and
          all(not pc.has_authority() for pc in pcs.values()) and x.has_authority())
    check('no initial anchor',not units(server,cls('HainuoAnchor')))
    user=b.get_controlled_pawn()
    edge=widget(user.get_component_by_class(u.WidgetComponent).get_user_widget_object(),u.Image,'FormBadgeContainerEdge')
    check('ranged cyan frame',trim10(user,'FormBadge') and prop(edge,'color_and_opacity').b>.9)
    cd10(b,'E',12,'无锚点')
    check('ranged badge',label(b.get_controlled_pawn(),'FormBadge')=='远')
    yield from cast(b,'Q',z,1.02)
    target=heroes(b)[1]
    initial=badge10(target)
    badge10(r.get_controlled_pawn())
    server10(server)
    yield from clear(x,'Q')
    yield from hold(b,'SkillQ',pos(z),.35)
    planes=find10(target,'FatePrism')
    check('Q echo highlight',planes and planes[0].get_material(0).get_scalar_parameter_value('Echo')>.9)
    press(b,'SkillQ')
    capture(b,'Detail_EchoPreview')
    second=badge10(target)
    check('seven second countdown',initial>.86 and .06<initial-second<.19,(initial,second))
    yield 1.04
    refreshed=badge10(target)
    check('Q refresh extends mark',refreshed>second+.035,(second,refreshed))
    goto(z,3850,400)
    yield .52
    check('fog removes enemy widget, glyph and cue particles',tagged(z,'State.Mark.Hainuo') and len(units(b,H))==1
          and not active(b,'Hainuo_Mark') and not any(a.get_components_by_class(u.ParticleSystemComponent)
          for a in units(b,sigil) if 'Hainuo_Mark' in a.get_class().get_name()))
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
    anchor=units(server,cls('HainuoAnchor'))[0]
    guide=sigils10(b,'AnchorGuide')
    check('fixed takeoff point, blue guide and core',dist(x,anchor)>220 and (pos(anchor)-start).length()<35
          and len(guide)==1 and sigils10(b,'AnchorCore'),(len(guide),str(pos(anchor)),str(start)))
    check('only translation inherited from local root',len(guide)==1 and attached10(guide[0],user))
    check('no enemy guide component',not sigils10(r,'AnchorGuide',False))
    check('melee gold frame',trim10(user,'FormBadge') and prop(edge,'color_and_opacity').b<.2)
    check('melee badge',label(b.get_controlled_pawn(),'FormBadge')=='近')
    server10(server)
    goto(z,pos(x).x+335,540)
    yield .35
    badge10(target)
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

def volt10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,505,1530)
    yield from cast(b,'W',around(x,-140,-230),.52)
    bots=mechs(b)
    check('mechs charging',len(bots)==2 and all(status10(a)=='激活中' and
          0<gauge(a,'StatusProgressBar')<1 for a in bots),[status10(a) for a in bots])
    capture(b,'Detail_MechActivation')
    yield .55
    yield from cast(b,'E',z,.42)
    yield from waitfor(lambda:ult(z))
    yield .22
    target=heroes(b)[1]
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
    yield .69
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
          and find10(local,'MagneticBeacon') and 0<gauge(local,'MarkCountdownBar')<.68,
          gauge(local,'MarkCountdownBar'))

    yield from cast(b,'Q',around(x,690,0),.48)
    cd10(b,'Q',12,'分裂')
    capture(b,'Detail_Split')
    yield from cast(b,'Q',around(x,690,0),.48)
    cd10(b,'Q',23)

def sun10(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,216,1110)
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
    check('recall clock',status10(user)=='回城中' and .76<gauge(user,'StatusProgressBar')<1,status10(user))
    press(b,'Recall')
    yield .32
    check('cloud route clock',status10(user)=='筋斗云' and .72<gauge(user,'StatusProgressBar')<1,status10(user))
    dmg(z,x,40)
    yield .28
    check('interrupt clears recall bar',not status10(user),status10(user))
