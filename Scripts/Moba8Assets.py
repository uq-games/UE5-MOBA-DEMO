"""Phase 8 source templates. Fail before saving if any dependency is missing."""
import unreal as u
heroes_root = '/Game/Assets/Heroes/Paragon'
wu = heroes_root+'SunWukong/FX/Particles/Wukong/'
gi = heroes_root+'Gideon/FX/Particles/Gideon/'
gd = '/Game/ParagonGadget/FX/Abilities/'
paths = {}
def group(prefix, names, stem='P_'):
    for key in names.split():
        paths[key] = prefix+stem+key

group(wu+'Skins/GreatSage/FX/', '''
Primary_Trail Primary_ImpactFirey Toggle_Offense_LoopStaff Poke_StaffExtend_Offensive
Poke_OffensiveGroundInteraction Poke_ImpactFirey Toggle_StaffSwirls Toggle_Offense_BurstStaff
DJO_StaffImpact DJO_Radius DJO_StaffResolve ULT_CloneSpawn ULT_CloneDespawn DJO_WeaponFire
DJE_CloudSpawn DJE_CloudStep DJE_CloudExtraFootFX DJE_CloudBurst''','P_Wukong_GreatSage_')
group(wu+'Abilities/Primary/FX/', 'Wukong_Impact_Empowered')
group(wu+'Abilities/Poke/FX/', 'StaffExtend_Shockwave','p_')
group(gi+'Abilities/Primary/FX/', 'Gideon_Primary_Projectile Gideon_Primary_HitCharacter')
group(gi+'Abilities/Burden/FX/', 'Gideon_Burden_DoT Gideon_Burden_HitCharacter')
group(gi+'Abilities/Portal/FX/', 'Gideon_RingLight Portal_Cast')
group(gi+'Skins/Undertow/', '''
Gideon_RMB_Proj_Undertow Gideon_Meteor_Trail_Undertow Portal_Entrance_Undertow Portal_Exit_Undertow
Gideon_Ultimate_Undertow Gideon_MeteorBigImpact_Undertow Gideon_Meteor_Portal_Undertow''')
group(heroes_root+'Greystone/FX/Particles/Greystone/Skins/Novaborn/', 'Greystone_Novaborn_HToKill_Resurrect')
group(gd+'Primary/FX/', '''
PrimaryZap_Muzzle Gadget_Bullet_Trail_Smoke_Spline PrimaryZap_Projectile_Trail
PrimaryZap_Projectile_Explode_Player PrimaryZap_Projectile_Explode''')
group(gd+'Ultimate/FX/', 'Turret_Activation Turret_DamageFX')
group(gd+'StickyBomb/FX/','StickyBomb_Explosion_Unattached')
group(gd+'ElectroGate/FX/', 'SpeedBuffActivate_Feet ElectroGate_Side')
group(gd+'VisionBot/FX/', 'VisionBot_Lensflare')
particles = {key:u.load_asset(path) for key,path in paths.items()}
missing = [paths[key] for key,p in particles.items() if not isinstance(p,u.ParticleSystem)]
assert not missing, missing
star_ring = u.load_asset(heroes_root+'Gideon/Characters/Heroes/Gideon/Meshes/SM_Gideon_Ring_Outer')
assert isinstance(star_ring,u.StaticMesh), star_ring
u.log('PHASE8 SOURCES '+str(len(particles))+' Cascade templates and '+star_ring.get_path_name())
