"""Regression for a neutral camp pulling Milady's lane summons backwards."""
def neutral20(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,700,2010)
    for w in [server,*clients]:G.set_global_time_dilation(w,1.)
    goto(z,5260,0)
    goto(x,-260,-660)
    qa(x,'MaxHealth',12000)
    qa(x,'Health',12000)
    camps=lambda:units(server,cls('NeutralCreepCharacter'))
    yield from waitfor(lambda:len(camps())==2,22.)
    elite=next(a for a in camps() if 'Elite' in a.get_name())
    qa(elite,'MaxHealth',20000)
    qa(elite,'Health',20000)
    yield .35
    check('idle elite in sight before W',any('Elite' in a.get_name() for a in units(b,cls('NeutralCreepCharacter'))))
    yield from cast(b,'W',around(elite,240,330),.55)
    yield from waitfor(lambda:len(mechs(server))==2 and all(not tagged(a,'State.Summon.Activating') for a in mechs(server)),2.2)
    cohort=mechs(server)
    check('two active W summons near a live idle camp',len(cohort)==2 and all(300<dist(a,elite)<720 for a in cohort),
          [round(dist(a,elite)) for a in cohort])
    def target(a):
        return a.get_controller().get_component_by_class(u.BlackboardComponent).get_value_as_object('CombatTarget')
    pulled=False
    start=now(server)
    while now(server)-start<.42:
        pulled |= any(target(a)==elite for a in cohort)
        yield .02
    check('unmarked camp does not pull the wave off lane',not pulled and hp(elite)>19999,
          [(str(target(a)),round(pos(a).x),round(pos(a).y)) for a in cohort])
    if case=='assist20':
        # Clear competing red lane targets for the assist-only case. The E mark
        # is tested with the real wave still present and must override it.
        for opponent in wave17(server,'Red'):
            dmg(structs(server,T,'Blue'),opponent,50000)
        check('engaged camp is the only nearby opponent',not any(dist(a,elite)<1400 for a in wave17(server,'Red')))
        dmg(x,elite,55)
        yield from waitfor(lambda:all(target(a)==elite for a in cohort),.65)
        check('mechs assist their hero at an engaged camp',hp(elite)<20000 and len(cohort)==2 and
              all(target(a)==elite for a in cohort),[str(target(a)) for a in cohort])
        return
    yield from cast(b,'E',elite,.35)
    yield from waitfor(lambda:tagged(elite,'State.Mark.MiladyUlt') and all(target(a)==elite for a in cohort),1.2)
    check('explicit E mark still redirects both mechs to the camp',len(cohort)==2 and
          tagged(elite,'State.Mark.MiladyUlt') and all(target(a)==elite for a in cohort),
          [str(target(a)) for a in cohort])

assist20=neutral20
