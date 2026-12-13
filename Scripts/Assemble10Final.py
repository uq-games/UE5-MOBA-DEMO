"""Run all Phase 10 asset steps in a single editor with isolated script globals."""
from pathlib import Path
import unreal as u
assert '-MobaDomainOnly' in u.SystemLibrary.get_command_line()
root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for name in ('Assemble10UI','Assemble10FX','AssembleCombatFX','Assemble10D','Assemble10E','Assemble10F','Audit10Legacy'):
    path=root/(name+'.py')
    exec(compile(path.read_text(encoding='utf8'),str(path),'exec'),dict(__file__=str(path),__name__='__main__'))
u.log('PHASE10 ASSEMBLY PASS')
