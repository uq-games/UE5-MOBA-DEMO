"""RunPhase 19 BindWeapons to assemble, Readback19 to verify without saving."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
def script19(stem):
    f=scripts/(stem+'.py')
    exec(compile(f.read_text(encoding='utf8'),str(f),'exec'),globals())

for stem in ['Hands19','Geometry19','Armaments19','StaffMotion19']:script19(stem)
command19=u.SystemLibrary.get_command_line()
readonly19='Readback' in command19
if not readonly19:magic19()
equip19(readonly19)
locomotion19(readonly19)
actions19(readonly19)
u.log('PHASE19 ARMS PASS 3/3')
