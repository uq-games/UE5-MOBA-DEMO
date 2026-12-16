from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'Audio15Assets.py').read_text(encoding='utf8'))
bank,cues=audio_assets(True)
exec((scripts/'Audio15Bindings.py').read_text(encoding='utf8'))
audio_bindings(bank,cues,True)
