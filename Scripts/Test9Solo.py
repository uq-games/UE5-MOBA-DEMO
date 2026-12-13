"""One real owning client + DS. Bot never receives injected input."""
def select_run(server,clients,pcs):
    b=pcs['Blue']
    for _ in range(3):
        u.MobaAnimTools.size_showcase(b)
        yield 0
    u.SystemLibrary.execute_console_command(b,'DisableAllScreenMessages',b)
    enemy=case[3:]
    player='LiuEr' if enemy!='LiuEr' else 'Milady'
    yield 1
    press_button(b,'Hero'+str(['LiuEr','Hainuo','Milady'].index(player)))
    yield .45
    if enemy=='Hainuo':
        capture(b,1)
        yield .24
        press_button(b,'SoloButton')
    else:b.server_start_solo_bot_match(enemy)
    yield from waitfor(lambda:len(units(server,H))==2,3)
    yield .7
    x,z=heroes(server)
    ai=z.get_controller()
    check('AI standard red pawn '+enemy,'HeroAIController' in ai.get_class().get_name() and enemy in z.get_class().get_name(),ai)
    check('AI PlayerState ASC and recommendation',asc(z)==asc(z.get_editor_property('player_state')) and str(bag(z)[0])==('Item_IronSword' if enemy=='LiuEr' else 'Item_SpellBook'),bag(z))
    check('single human client',len(clients)==1 and len(units(server,cls('PlayerState')))==2)
    if enemy=='Hainuo':
        hud=ui(b)
        for key in ('HeroPortrait','IconQ','IconW','IconE','IconT','NextIcon'):
            check('real dock '+key,widget(hud,u.Image,key).is_visible())
        check('HUD values',all('/' in str(widget(hud,u.TextBlock,key).get_text()) for key in ('HPValue','MPValue','StatsLine')))
        capture(b,2)
        yield .35
        # Exercise the saved G mapping, including FKey parsing and Enhanced Input.
        u.SystemLibrary.execute_console_command(b,'Input.+key G',b)
        yield .12
        u.SystemLibrary.execute_console_command(b,'Input.-key G',b)
        yield .42
        check('G purchased via owning PC',len(bag(x))==1 and bag(x)==bag(b) and gold(b)<220,bag(b))
    start=pos(z).x
    yield 1.1
    check('lane advance '+enemy,pos(z).x<start-100,(start,pos(z).x))
    if enemy=='Hainuo':
        bush=next(a for a in units(server,cls('BushVolume')) if a.get_editor_property('bush_id')==1)
        pt=pos(bush)
        goto(x,pt.x-150,pt.y-500)
        goto(z,pt.x+210,pt.y-500)
        yield from waitfor(lambda:ai.visible_target()==x,.65)
        check('acquires before entering grass',ai.visible_target()==x)
        goto(x,pt.x,pt.y)
        goto(z,pt.x+480,pt.y-360)
        yield .46
        check('no bush vision',tagged(x,'State.InBush') and not tagged(x,'State.Revealed') and ai.visible_target()!=x,(str(pos(z)),ai.visible_target()))
    max_hp=attr(x,'MaxHealth')
    qa(x,'MaxHealth',9900)
    qa(x,'Health',9900)
    goto(x,-165,550)
    goto(z,165,550)
    events(x,True)
    yield 2.45
    check('combat ability '+enemy,any(probe(z,k).y>0 for k in 'QWE'),[probe(z,k).y for k in 'QWE'])
    check('visible target + damage '+enemy,ai.visible_target()==x and bool(events(x)),(ai.visible_target(),events(x)))

    if enemy=='LiuEr':
        tower=structs(server,T,'Red')
        point=pos(tower)
        goto(x,point.x-665,point.y+75)
        goto(z,point.x-383,point.y+80)
        qa(x,'MaxHealth',max_hp)
        qa(x,'Health',max_hp)
        zoom(b,2050)
        yield .68
        red=structs(b,T,'Red')
        ring=prop(red,'range_ring_decal')
        check('danger ring and target',ring.is_visible() and ring.get_decal_material().get_scalar_parameter_value('Danger')>.9 and tower.get_locked_target()==x)
        capture(b,12)
        yield .32

    if enemy=='Milady':
        goto(x,-5150,0)
        yield from waitfor(lambda:any(side(m)=='Blue' for m in units(server,M)),5)
        creep=next(m for m in units(server,M) if side(m)=='Blue')
        pt=pos(z)
        goto(creep,pt.x-350,pt.y)
        qa(creep,'Armor',0)
        qa(creep,'Health',20)
        start=gold(z)
        yield from waitfor(lambda:not u.SystemLibrary.is_valid(creep) or creep.is_dead(),4)
        check('bot army clears minion with reward',gold(z)>=start+45,(start,gold(z)))
