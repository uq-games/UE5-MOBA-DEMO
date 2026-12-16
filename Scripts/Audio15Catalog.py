"""Cue key, bus, variants, seconds, layers (alias:speed:gain:delay_ms)."""
catalog={}
def register(bus, rows):
    for row in rows.strip().splitlines():
        key, n, length, *layers=row.split()
        assert key not in catalog and len(layers)>=2
        catalog[key]=(bus,int(n),float(length),layers)

register('HeroCombat',"""
Swing 3 .32 stick:.66:1 cloth:.8:.25:18
Leap 3 .32 stick:1.24:1 air:1.6:.28 knife:1.2:.16:36
Finisher 3 .81 hit:.56:1 sub:.72:1 metal:1:.78 rock:.88:.56:28 debris:1:.32:115
Sweep 3 .38 stick:.53:1 stick2:.95:.55:29 metal:.61:.13
Ridge 3 .48 rock:.87:1 hit:.66:.7 debris:1.25:.45:54
Pole 2 .47 metal:.53:.75 thud:.58:1 sub:.8:.53
PoleWind 2 1.3 air:.49:1 cloth:.5:.18:200
Landing 3 .92 rock:.66:1 thud:.52:.86 debris:.8:.46:95 sub:.64:.9:19 sub:.48:.45:153
Gather 2 .29 reverse:.74:1 stick:.78:.58:50
Pillar 2 1.48 metal:.47:.91 sub:.55:1.28 rock:.56:1 boom:.58:.85 debris:.7:.56:96 rock:.71:.55:244 stones:.76:.38:515 debris:.74:.28:835 gong:.69:.34:18
Spear 3 .32 stick:1.55:1 glass:1.55:.55 knife:1.36:.53
Orb 3 .23 field:1.52:.15 wood:1.71:.31 glass:1.35:.85 stick:1.3:.37
Blade 3 .26 knife:1.32:1 stick:1.34:.9
TwinBlade 3 .43 knife:1.1:.82 stick:1.13:1 draw:1.37:.88:76 stick:1.31:.74:110
Warp 2 .5 reverse:1.14:.78 bell:1.42:.42:63 glass:1.07:.48
ToMelee 2 .26 draw:1.27:.86 glass:1.31:.52:38
ToStaff 2 .33 glass:.96:1 bell:1.45:.54:39
Anchor 2 .62 bell:1.24:.72 crystal:1.14:.47:30
Domain 2 .88 field:.79:.75 glass:.64:.57 bell:.95:.63:70 reverse:.68:.39
Stardust 2 1.6 air:.65:.66 stones:.63:.28 bell:1.3:.15:354 glass:1.1:.14:750
Rewind 2 .46 reverse:1.12:.86 field:1.35:.55 glass:1.61:.41:168
Pulse 3 .19 laser:1.06:.75 click:1.3:.53 stick:1.31:.28
Drone 2 .57 jet:1.13:.8 motor:1.2:.55 latch:1.1:.27
Rotor 2 1.2 motor:.94:.75 air:.85:.62
Split 2 .35 latch:1.08:1 click:1.21:.65:47 jet:1.18:.36:62
Merge 2 .55 field:.86:.68 latch:.87:.83 motor:1.42:.41
Drop 2 .41 stick:.79:.76 jet:1.46:.56
Deploy 3 .65 metal:.83:.87 hit:.64:.82 latch:1.07:.67:82 motor:1.6:.18:108 click:1.18:.45:157
Lock 2 .28 beam:1.3:.7 latch:1.23:.67 electric:1.45:.36
Shock 2 .39 electric:1.27:.96 metal:1.4:.48 laser:1.28:.47
Charge 2 1.12 motor:1.16:.72 field:1.13:.35 click:1.49:.24 click:1.49:.19:382 click:1.49:.22:720
Implode 2 1.08 boom:.87:1 sub:.74:1 electric:.83:.77 metal:.66:.48 field:.82:.5:105
""")
register('CombatImpact',"""
StaffHit 3 .28 thud:.75:1 hit:.68:.63 metal:.74:.21
Critical 3 .45 metal:1.22:.86 hit:.61:1 sub:.75:.7 debris:1.49:.28
StoneHit 3 .34 rock:1.31:.76 hit:.73:.91
SpearHit 4 .22 glass:1.28:.83 crystal:1.68:1 chop:1.41:.65
EchoHit 3 .43 bell:1.68:.66 glass:1.47:1 wood:1.34:.36
OrbHit 3 .23 glass:1.13:.72 hit:1.51:.43
BladeHit 3 .22 chop:1.31:1 knife:1.53:.81 hit:1.12:.56
PulseHit 3 .2 electric:1.46:.57 click:1.45:.47 hit:1.32:.58
LaserHit 3 .24 beam:1.56:.54 electric:1.59:.65 metal:1.62:.29
MagneticHit 3 .28 field:1.19:.16 electric:1.03:.55 metal:.98:.48 hit:.94:.48
Fall 2 .58 thud:.67:1 cloth:.83:.64:25 metal:.62:.28:115
""")
register('Structure',"""
TurretLockAlert 2 .38 glass:.88:.75 wood:1.36:.46 glass:1.11:.85:159 wood:1.58:.47:159
Cannon 3 .57 beam:.71:.67 boom:1.12:.83 metal:.68:.36
NexusCannon 3 .67 field:.85:.56 boom:.76:1 metal:.54:.48
CannonHit 3 .39 electric:.75:.71 hit:.78:.77
StructureHit 3 .44 rock:.61:.89 metal:.54:.64 hit:.72:.72
Collapse 2 1.45 rock:.51:1 boom:.72:.78 debris:.61:.66:180 rock:.76:.6:460 stones:.78:.55:678
""")
register('MinionAmbient',"""
MechHit 3 .17 click:1.29:.63 thud:1.27:.85
MechBurst 3 .29 boom:1.47:.69 latch:1.41:.44
SwarmStone 3 .21 rock:1.32:.81 metal:1.25:.51
MinionBlade 3 .19 stick:1.38:.71 knife:1.13:.4
MinionShot 3 .19 stick:1.55:.77 wood:1.41:.56
MinionHit 3 .19 hit:1.25:.76 wood:1.14:.47
Crab 3 .24 wood:.95:.78 latch:.86:.4
BushRustle 3 .39 leaves:1.04:.91 cloth:1.15:.23
""")
register('UI',"""
Select 3 .16 glass:1.27:.87 wood:1.61:.52
Confirm 2 .82 gong:.96:.82 metal:.71:.38 bell:1.06:.45
Shop 3 .45 coin:1.07:1 glass:1.67:.28:27
Level 2 .64 glass:1.08:.76 bell:1.3:.5:74 bell:1.64:.52:138
Cooldown 2 .14 wood:.83:.9 hit:1.16:.31
LowMana 2 .21 wood:.69:.92 glass:.83:.31:38
Recall 2 1.4 field:.62:.57 reverse:.55:.83 bell:.92:.26:285
Revive 2 .85 gong:1.28:.75 glass:1.36:.42:110
Kill 2 .54 metal:.79:.64 gong:1.04:.81 hit:.57:.59
FirstBlood 2 .86 gong:.71:1 metal:.85:.79 bell:1.12:.47:115
Objective 2 .7 gong:.77:.87 rock:.76:.59 bell:.87:.27
Victory 2 1.23 gong:.88:1 metal:.73:.46 bell:1.13:.73:162 glass:1.45:.51:215
Defeat 2 1.14 gong:.57:1 hit:.58:.74 bell:.71:.41:190
""")
loops=set('PoleWind Stardust Rotor Charge'.split())
heavy=set('Finisher Critical Pillar Domain Implode Kill FirstBlood Fall Collapse'.split())
def variants(key):
    return ['W15_%s_%02d'%(key,i+1) for i in range(catalog[key][1])]
