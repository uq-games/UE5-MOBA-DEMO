"""Extra random-loss qualification. Six fresh worlds run the original five-chain case verbatim."""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,20,beside_log=True)
extra_scenes=['Test12Scenes','Test13Scenes','Test14Scenes','Test17Scenes','Test18Scenes','Monitor19','Weak20Scenes']
cases={'repeat20':('LiuEr','Hainuo')}
def verify_frames(requested):
    assert not requested
    u.log('PHASE20 STRESS PASS 6/6')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
queue[:]=['repeat20']*6
