"""RunPhase.ps1 Hit Contact Scripts/TestLiuErHitDecals.py in a new editor process."""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,'Hit')
extra_scenes=['Test12Scenes','Test13Scenes','TestHitScenes']
cases={'hit_decals':('LiuEr','Hainuo')}

def verify_frames(requested):
    assert set(requested)=={f'PHI_{key}_{i:02}' for key in ['Strike','Repeat','Sunk'] for i in range(8)}
    u.log('HIT DECALS PASS')

exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
