# Historical entry point always assembles the current SFX set.
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'Assemble15Audio.py').read_text(encoding='utf8'))
