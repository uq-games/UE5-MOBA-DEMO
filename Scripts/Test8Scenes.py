"""Executed in each fresh VerifyMoba world. All casts go through Enhanced Input."""
sigil=cls('GCN_Sigil')
impact=cls('SkillImpact')
indicator=cls('SkillIndicator')

def zoom(pc,length):
    prop(pc.get_view_target(),'camera_boom').set_editor_property('target_arm_length',float(length))

def setup8(server,clients,pcs,distance=320,length=1100):
    x,z,b,r=prepare(server,pcs,distance,410)
    for w in [server,*clients]:G.set_global_time_dilation(w,.55)
    zoom(b,length)
    yield .75
    check('DS + two local previews',len(clients)==2 and not units(server,indicator)
          and all(len(units(c,indicator))==1 for c in clients))
    for pc in (b,r):
        obj=units(pc,indicator)[0]
        parts=obj.get_components_by_class(u.StaticMeshComponent)
        names={'OuterRange','AimShape','Tether','TargetLock',*('Echo'+str(i) for i in range(6))}
        check('paired preview layers '+side(pc.get_controlled_pawn()),
              not obj.get_components_by_class(u.DecalComponent) and len(parts)==24 and
              {c.get_name() for c in parts}==names|{n+'_Outline' for n in names} and
              all(prop(c,'static_mesh') and not prop(c,'receives_decals') for c in parts))
    return x,z,b,r

def layers(pc):
    return {d.get_name():d.get_material(0) for a in units(pc,indicator) if a.get_owner()==pc
            for d in a.get_components_by_class(u.StaticMeshComponent) if d.is_visible()}

def active(w,key):
    def live(a):
        if key=='LiuEr_Enhanced':
            return any(c.is_visible() and prop(c,'template') for c in a.get_components_by_class(u.ParticleSystemComponent))
        return any(c.is_visible() for c in a.get_components_by_class(u.DecalComponent))
    return [a for a in units(w,sigil)+units(w,impact) if key in a.get_class().get_name() and live(a)]

def verify_fx(pc,key):
    actors=active(pc,key)
    templates=[prop(p,'template') for a in actors for p in a.get_components_by_class(u.ParticleSystemComponent)
               if p.is_visible() and prop(p,'template')]
    check('live cue '+key,bool(templates),[v.get_name() for v in templates])
    check('no server FX '+key,not active(state['server'],key))
    return actors

def preview(pc,index,*required):
    shown=layers(pc)
    check('preview '+str(index),{'OuterRange',*required}<=shown.keys(),list(shown))
    press(pc,"Skill"+{1:"Q",2:"W",3:"Q",4:"W",5:"Q",6:"E"}[index])
    capture(pc,index)

def sun8(server,clients,pcs):
    x,z,b,r=yield from setup8(server,clients,pcs,335,1570)
    yield from hold(b,'SkillQ',pos(z),.25)
    initial=layers(b)['AimShape'].get_scalar_parameter_value('LengthCm')
    press(b,'SkillQ')
    capture(b,'SEQ_LiuEr_BaseRange')
    yield 0
    qa(x,'Energy',60)
    for _ in range(24):
        press(b,'SkillQ')
        yield 0
    check('energy expands arrow by 25 percent',near(layers(b)['AimShape'].get_scalar_parameter_value('LengthCm'),initial*1.25))
    preview(b,1,'AimShape')
    yield 0
    zoom(b,950)
    yield from waitfor(lambda:active(b,'LiuEr_Cleave'))
    yield .14
    verify_fx(b,'LiuEr_Cleave')
    verify_fx(r,'LiuEr_Cleave')
    capture(b,7)
    yield .95
    qa(x,'Energy',0)
    zoom(b,1750)
    yield .22
    yield from hold(b,'SkillW',around(x,460,140),.95)
    preview(b,2,'AimShape','Tether')
    mat=layers(b)['AimShape']
    c=mat.get_vector_parameter_value('PrimaryColor')
    check('live gold charge and growth',.3<mat.get_scalar_parameter_value('Charge')<.94 and
          c.r>.98 and .70<c.g<.78 and attr(x,'Energy')>10,(str(c),attr(x,'Energy')))
    verify_fx(b,'LiuEr_PoleVault')
    yield .075
    zoom(b,820)
    yield from waitfor(lambda:active(b,'LiuEr_Slam'))
    yield .135
    verify_fx(b,'LiuEr_Slam')
    capture(b,8)
    yield 1.08
    check('vault cleanup',not active(b,'PoleVault') and not active(r,'PoleVault') and not layers(b))
    goto(x,-220,410)
    goto(z,80,410)
    qa(x,'Energy',60)
    zoom(b,1240)
    yield .4
    yield from cast(b,'E',z,.26)
    verify_fx(b,'LiuEr_UltClones')
    capture(b,'SEQ_LiuEr_Clones')
    yield from waitfor(lambda:active(b,'LiuEr_Rush'),1.5)
    verify_fx(b,'LiuEr_Rush')
    yield .075
    capture(b,9)
    yield 1.2
    zoom(b,820)
    press(b,'Recall')
    yield .48
    press(b,'Recall')
    yield .16
    verify_fx(b,'LiuEr_CloudRecall')
    capture(b,10)
    yield .18
    dmg(z,x,15)
    yield .38
    check('cloud removed on interrupt',not active(b,'CloudRecall') and not active(r,'CloudRecall'))

def sea8(server,clients,pcs):
    x,z,b,r=yield from setup8(server,clients,pcs,630,1500)
    yield from cast(b,'Q',z,1.02)
    verify_fx(b,'Hainuo_Mark')
    yield from clear(x,'Q')
    zoom(b,2890)
    yield .17
    yield from hold(b,'SkillQ',pos(z),.43)
    preview(b,3,'AimShape','Echo0')
    yield .09
    zoom(b,1200)
    yield .36
    check('spear and extra projectile',len([p for p in units(b,P) if 'Hainuo' in p.get_class().get_name()])>=2)
    capture(b,11)
    yield .72
    zoom(b,1400)
    yield .24
    yield from hold(b,'SkillW',around(x,-410,0),.28)
    ranged=layers(b)['AimShape'].get_vector_parameter_value('PrimaryColor')
    check('ranged prediction',ranged.b>.98 and ranged.r<.2,str(ranged))
    press(b,'SkillW')
    capture(b,'SEQ_Hainuo_Ranged')
    yield 0
    for _ in range(22):
        aim(b,pos(z))
        press(b,'SkillW')
        yield 0
    preview(b,4,'AimShape')
    c=layers(b)['AimShape'].get_vector_parameter_value('PrimaryColor')
    check('melee prediction',c.r>.9 and c.b<.3,str(c))
    yield .78
    verify_fx(b,'Hainuo_Anchor')
    zoom(b,1320)
    yield from cast(b,'E',z,.73)
    for pc in [b,r]:verify_fx(pc,'Hainuo_Domain')
    check('anchor mesh',any(prop(c,'static_mesh').get_name()=='SM_Gideon_Ring_Outer'
        for a in active(b,'Hainuo_Anchor') for c in a.get_components_by_class(u.StaticMeshComponent)))
    capture(b,12)
    yield 1.3
    check('domain removed',all(not active(pc,'Hainuo_Domain') for pc in [b,r]))
    # Move the still-marked enemy outside allied vision, not merely beyond the screen.
    check('mark before losing sight',bool(active(b,'Hainuo_Mark')))
    goto(z,3850,400)
    yield .52
    check('no remote mark under fog',len(units(b,H))==1 and not active(b,'Hainuo_Mark') and
          not any(a.get_components_by_class(u.ParticleSystemComponent) for a in units(b,sigil)
                  if 'Hainuo_Mark' in a.get_class().get_name()))

def tower8(server,clients,pcs):
    x,z=heroes(server)
    b,r=pcs['Blue'],pcs['Red']
    tower=structs(server,T,'Blue')
    t=pos(tower)
    goto(x,t.x+235,t.y)
    zoom(b,1640)
    yield from cast(b,'W',around(x,-450,0),.55)
    goto(x,t.x+235,t.y)
    yield 5.7
    dmg(z,tower,99999)
    yield .45
    check('tower down',hp(tower)==0)
    yield from cast(b,'E',tower,1.5)
    yield from waitfor(lambda:active(b,'Hainuo_TurretRewind'))
    yield .24
    verify_fx(b,'Hainuo_TurretRewind')
    check('tower restored and hidden from enemy fountain',hp(tower)>0 and not active(r,'Hainuo_TurretRewind'))
    capture(b,13)
    yield 1.35

def volt8(server,clients,pcs):
    x,z,b,r=yield from setup8(server,clients,pcs,275,3200)
    yield from hold(b,'SkillQ',around(x,880,0),.36)
    preview(b,5,'AimShape')
    check('split at 18 degrees',near(layers(b)['AimShape'].get_scalar_parameter_value('SplitSlope'),
          math.tan(math.radians(18)),.001))
    yield .08
    zoom(b,1030)
    yield .18
    yield from waitfor(lambda:len(events(z))>=2,.62)
    goto(z,pos(x).x+455,pos(x).y)
    yield from waitfor(lambda:any('MiladyMissile' in p.get_class().get_name() for p in units(b,P)),.65)
    check('third round missile on client',any('MiladyMissile' in p.get_class().get_name() for p in units(b,P)))
    capture(b,'SEQ_Milady_Missile')
    yield .92
    goto(x,-410,505)
    goto(z,160,505)
    yield from clear(x,'Q')
    zoom(b,1290)
    yield from cast(b,'Q',around(x,850,0),.43)
    yield from cast(b,'Q',around(x,850,0),.55)
    check('split pair on both viewers',all(len(drones(pc))==2 for pc in (b,r)))
    verify_fx(b,'Milady_Drone')
    capture(b,14)
    yield 1.65
    zoom(b,2290)
    goto(z,30,505)
    yield .4
    yield from hold(b,'SkillE',around(x,20,-400),.3)
    check('empty cursor keeps range only',set(layers(b))=={'OuterRange'},list(layers(b)))
    press(b,'SkillE')
    capture(b,'SEQ_Milady_Empty')
    yield 0
    # Project beside the enemy capsule at floor height, within the 140 cm assist radius.
    for _ in range(12):
        aim(b,u.Vector(pos(z).x-96,pos(z).y,10))
        press(b,'SkillE')
        yield 0
    check('nearby visible target highlighted','TargetLock' in layers(b))
    for _ in range(12):
        aim(b,pos(z))
        press(b,'SkillE')
        yield 0
    preview(b,6,'TargetLock','Tether')
    for _ in range(6):
        aim(b,pos(z))
        press(b,'SkillE')
        yield 0
    yield .16
    zoom(b,1010)
    yield .24
    capture(b,'SEQ_Milady_Signal')
    yield from waitfor(lambda:active(b,'Milady_UltMark'))
    yield .18
    for pc in (b,r):verify_fx(pc,'Milady_UltMark')
    capture(b,16)
    yield from waitfor(lambda:active(b,'Milady_UltDetonate'),3.3)
    yield .115
    verify_fx(b,'Milady_UltDetonate')
    capture(b,'SEQ_Milady_Detonate')
    yield 1.15
    check('field retired',not active(b,'Milady_UltMark') and not active(r,'Milady_UltMark'))

def mech8(server,clients,pcs):
    x,z,b,r=yield from setup8(server,clients,pcs,340,875)
    yield from cast(b,'W',z,.38)
    verify_fx(b,'Milady_Drop')
    verify_fx(b,'Milady_Activating')
    check('two activating bots',len(mechs(server))==2 and all(tagged(a,'State.Summon.Activating') for a in mechs(server)))
    capture(b,15)
    yield 1.2
    check('activation visuals retired',all(not active(pc,'Milady_Activating') for pc in (b,r)))
    for w in [server,*clients]:G.set_global_time_dilation(w,1.)
    yield from waitfor(lambda:active(b,'Milady_MechExplode'),7.6)
    yield .115
    verify_fx(b,'Milady_MechExplode')
    capture(b,'SEQ_Milady_SelfDestruct')
    yield 1.35
    check('self destruct retired',not active(b,'Milady_MechExplode'))
