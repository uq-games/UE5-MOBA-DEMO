from pathlib import Path
import unreal as u
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEditor.py').read_text(encoding='utf8'))
exec((folder/'MobaVeilUsage.py').read_text(encoding='utf8'))
review_cases=['rematch','duel','vision']
exec((folder/'PIE6.py').read_text(encoding='utf8'))
