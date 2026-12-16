from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
act=create(player+'IA_ManualStrike',u.InputAction,None)
act.set_editor_property('value_type',u.InputActionValueType.BOOLEAN)
save(act)
mapping=load(player+'IMC_MobaDefault')
mapping.unmap_key(act,key('F'))
mapping.map_key(act,key('F'))
save(mapping)
setup(load(player+'BP_PlayerController'),manual_strike_action=act)
exec((scripts/'Assemble12Anim.py').read_text(encoding='utf8'))
u.log('PHASE14 COMBO PASS')
