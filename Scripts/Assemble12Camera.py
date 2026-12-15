from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
b=load(base+'Camera/BP_MobaCameraRig')
comp(defaults(b),'camera_boom').set_editor_property('target_arm_length',2100.)
setup(b,max_zoom_length=2100.)
assert defaults(b).get_editor_property('max_zoom_length')==2100
u.log('PHASE12 CAMERA PASS')
