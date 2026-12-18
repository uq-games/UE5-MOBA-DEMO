"""Use the actual Slate geometry of name, strip and header, including DPI scaling."""
def plate19(pc,pawn,label):
    comp=pawn.get_component_by_class(u.WidgetComponent)
    panel=comp.get_user_widget_object()
    measure=u.MobaAnimTools.measure_widget
    strip=measure(widget(panel,u.ProgressBar,'HealthProgressBar'))
    name=measure(widget(panel,u.TextBlock,'HeroName'))
    score=measure(widget(ui(pc),u.Image,'MatchPanel'))
    screen=proj(pc,comp.get_world_location())
    gap=name.y-name.w*.5-score.y-score.w*.5
    reading=(label,round(screen.x,2),round(screen.y,2),round(name.y,2),round(strip.y,2),round(gap,2))
    u.log('P19 PLATE '+str(reading))
    assert abs(screen.x-960)<350 and -68<screen.y<95 and strip.z>95 and name.z>10,reading
    check('hero plate clears scoreboard '+label,gap>=6 and 9<strip.y-name.y<40,reading)

    # Measure absolute Slate centers against the score's absolute center.
    # A sufficiently close lens leaves room above the head. The regular
    # top-down lens here puts the head inside the reserved band.
    shift=round(strip.x-(screen.x+score.x-960),2)
    if label=='opponent':
        check('plate moves to the side of the head',175<shift<265,shift)
    else:
        check('portrait plate remains centered '+label,abs(shift)<3,shift)

def edge19(server,x,z,b):
    # Pan the rival into the top-center of a legal gameplay view. The actual
    # camera boom and HUD stay at their gameplay settings.
    zoom(b,1160)
    goto(x,-265,250)
    goto(z,75,70)
    yield .35
    for _ in range(6):
        rival=next(h for h in units(b,H) if side(h)=='Red')
        comp=rival.get_component_by_class(u.WidgetComponent)
        src=comp.get_world_location()
        screen=proj(b,src)
        if abs(screen.x-960)<318 and 20<screen.y<66:break
        dx=proj(b,src+u.Vector(10,0,0))-screen
        dy=proj(b,src+u.Vector(0,10,0))-screen
        ex,ey=1100-screen.x,45-screen.y
        det=dx.x*dy.y-dx.y*dy.x
        goto(z,pos(z).x+10*(ex*dy.y-ey*dy.x)/det,pos(z).y+10*(ey*dx.x-ex*dx.y)/det)
        yield .35
    plate19(b,rival,'opponent')
    capture(b,'P19X_Score')
    yield .23
