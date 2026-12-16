"""Same declarations drive assembly and independent verification in a fresh editor."""
def audio_bindings(bank,cues,write):
    def bind(path,is_bp=True,**fields):
        asset=load(path)
        obj=defaults(asset) if is_bp else asset
        if write:
            obj.modify()
            obj.set_editor_properties(fields)
            save(asset)
        for field,value in fields.items():
            actual=obj.get_editor_property(field)
            if isinstance(value,u.GameplayTag):actual,value=actual.export_text(),value.export_text()
            assert actual==value,(path,field,actual,value)
    bind(base+'Game/BP_MobaGameState',battle_audio=bank)
    signals={field+'_sound':cues[key] for field,key in zip(
        'select lock recall revive first_blood kill objective victory defeat low_mana cooldown'.split(),
        'Select Confirm Recall Revive FirstBlood Kill Objective Victory Defeat LowMana Cooldown'.split())}
    number=asset_class(base+'Presentation/BP_DamageNumber')
    slots={
        'LiuEr':[('Swing','StaffHit','Leap'),('Sweep','StoneHit'),('Pole','StoneHit'),('Gather','StoneHit')],
        'Hainuo':[('Orb','BladeHit','Blade'),('Spear','BladeHit','TwinBlade'),('Warp','OrbHit'),('Domain','OrbHit')],
        'Milady':[('Pulse','PulseHit'),('Drone','LaserHit'),('Drop','MagneticHit'),('Lock','MagneticHit')]}
    for hero,rows in slots.items():
        bind(base+'Heroes/DA_Hero_'+hero,False,**signals)
        bind(base+'Character/BP_Hero_'+hero,death_sound=cues['Fall'],recovery_number=number)
        for slot,(start,impact,*alternate) in zip(['Attack','Q','W','E'],rows):
            extra={}
            if alternate:
                extra=dict(alternate_sound=cues[alternate[0]],alternate_sound_tag=tag(
                    'State.Form.Melee' if hero=='Hainuo' else 'State.Buff.LiuErEnhancedAttack'))
            bind(gas+hero+'/GA_'+hero+'_'+slot,activation_sound=cues[start],impact_sound=cues[impact],
                 crit_sound=cues['Critical' if hero=='LiuEr' else impact],**extra)
    for name,impact,launch in [('HainuoSpear','SpearHit',None),('HainuoOrb','OrbHit',None),
        ('HainuoEcho','EchoHit',None),('MiladyMissile','PulseHit',None),('MiladySignalDevice','MagneticHit',None),
        ('Projectile_Turret','CannonHit','Cannon'),('Projectile_Minion','MinionHit','MinionShot')]:
        bind(combat+'BP_'+name,impact_sound=cues[impact],launch_sound=cues.get(launch))
    bind(gas+'GameplayCues/GCN_Combat_Hit',hit_sound=cues['MinionHit'])
    bind(player+'BP_PlayerController',level_sound=cues['Level'],shop_sound=cues['Shop'],reward_number=number)
    for side in ['Blue','Red']:
        for kind in ['Turret','Nexus']:
            bind(structures+'BP_'+kind+'_'+side,destruction_sound=cues['Collapse'])
    u.log('PHASE15 AUDIO BINDINGS PASS')
