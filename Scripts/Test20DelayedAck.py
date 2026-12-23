"""Three separate paired-client worlds. The short lag step is independent of the fixed weak profile."""
from pathlib import Path
import json,shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,20,beside_log=True)
extra_scenes=['Test12Scenes','Test13Scenes','Test14Scenes','Test17Scenes','Test18Scenes','Monitor19','Weak20Scenes','Delayed20Scenes']
cases={name:('LiuEr','Hainuo') for name in ('late20','abort20','timeout20')}

def verify_frames(requested):
    assert not requested and capture.records.keys()==cases.keys()
    (out/'DelayedAck.json').write_text(json.dumps(capture.records,indent=2)+'\n',encoding='utf8')
    u.log('PHASE20 DELAY PASS 3/3')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
