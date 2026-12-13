"""One real owning client + DS. Bot never receives injected input."""
def select_run(server,clients,pcs):
    b=pcs['Blue']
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
    check('AI standard red pawn '+enemy,enemy in z.get_class().get_name() and ai.is_a(cls('HeroAIController')) if hasattr(ai,'is_a') else 'HeroAIController' in ai.get_class().get_name() and enemy in z.get_class().get_name(),ai)
    check('AI PlayerState ASC and recommendation',asc(z)==asc(z.get_editor_property('player_state')) and str(bag(z)[0])==('Item_IronSword' if enemy=='LiuEr' else 'Item_SpellBook'),bag(z))
    check('single human client',len(clients)==1 and len(units(server,cls('PlayerState')))==2)
    if enemy=='Hainuo':
        capture(b,2)
        yield .35
        press(b,'QuickBuy')
        yield .42
        check('G purchased via owning PC',len(bag(x))==1 and bag(x)==bag(b) and gold(b)<220,bag(b))
    start=pos(z).x
    yield 1.1
    check('lane advance '+enemy,pos(z).x<start-100,(start,pos(z).x))
    if enemy=='Hainuo':
        bush=next(a for a in units(server,cls('BushVolume')) if a.get_editor_property('bush_id')==1)
        pt=pos(bush)
        goto(x,pt.x,pt.y)
        goto(z,pt.x+480,pt.y-360)
        yield .46
        check('no bush vision',tagged(x,'State.InBush') and not tagged(x,'State.Revealed') and ai.visible_target()!=x,(str(pos(z)),ai.visible_target()))
    qa(x,'MaxHealth',9900)
    qa(x,'Health',9900)
    goto(x,-165,550)
    goto(z,165,550)
    events(x,True)
    yield 2.45
    check('combat ability '+enemy,any(probe(z,k).y>0 for k in 'QWE'),[probe(z,k).y for k in 'QWE'])
    check('visible target + damage '+enemy,ai.visible_target()==x and bool(events(x)),(ai.visible_target(),events(x)))
