"""Generate or read back the slash library without touching imported art."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for stem in ['Hands19','Geometry19','SlashArt19']:
    filename=scripts/(stem+'.py')
    exec(compile(filename.read_text(encoding='utf8'),str(filename),'exec'))
readonly19='Readback' in u.SystemLibrary.get_command_line()
palette19=slash_assets19(readonly19)

motions19={
    'LiuEr':dict(AttackA='Forehand',AttackB='Backhand',AttackC='Rising',Leap='Leap',Advance='Vault'),
    'Hainuo':dict(AttackA='CastStar',AttackB='CastStar',Spear='CastStar',Close='Clockwise',CloseAlt='Return',Blade='Equinox'),
    'Milady':dict(Launch='Launch')}
catalog={}
for hero,pairs in motions19.items():
    for key,label in pairs.items():
        am=load(folder19(hero)+'AM12_'+hero+'_'+key)
        catalog[u.Name(am.get_name())]=u.Name(label)
if not readonly19:
    palette19.modify()
    palette19.set_editor_property('motion_cues',catalog)
    save(palette19)
assert dict(get19(palette19,'motion_cues').items())==catalog
# The drone still uses the standard missile. Only the primary attack has a tether.
pulse_name=combat+'BP_MiladyMissile_Pulse'
pulse=load(pulse_name) if readonly19 else bp(pulse_name,asset_class(combat+'BP_MiladyMissile'))
attack=load(gas+'Milady/GA_Milady_Attack')
if not readonly19:setup(attack,projectile_class=setup(pulse,flight_stroke='Pulse'))
assert get19(defaults(attack),'projectile_class')==pulse.generated_class()
assert str(get19(defaults(pulse),'flight_stroke'))=='Pulse'
assert get19(defaults(load(combat+'BP_MiladyDrone')),'missile')==asset_class(combat+'BP_MiladyMissile')
for projectile,style in [('HainuoOrb','Orb'),('HainuoSpear','Spear'),('HainuoEcho','Echo')]:
    b=load(combat+'BP_'+projectile)
    if not readonly19:setup(b,flight_stroke=style)
    assert str(get19(defaults(b),'flight_stroke'))==style
u.log('PHASE19 SLASH PASS 12/12')
