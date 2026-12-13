"""Launch the combat FX review in a fresh 2P client PIE session."""
from pathlib import Path
import unreal as u
review_cases=['planes','forms','vault','field','rush','tower7','home','army']
review_fx=True
exec((Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts/PIE7.py').read_text(encoding='utf8'))
