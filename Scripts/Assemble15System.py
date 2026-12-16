from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'Audio15System.py').read_text(encoding='utf8'))
audio_system(True)
audio_system(False)
u.log('PHASE15 SYSTEM PASS 11/11')
