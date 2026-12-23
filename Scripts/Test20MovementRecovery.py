"""Isolated move-history overflow control. Keep the fixed 90/15/2 and delay-step suites separate."""
from pathlib import Path
import json,shutil,struct,time,traceback
import unreal as u

def saturation20(server,clients,pcs):
    yield from delayed20(server,clients,pcs,force_saturation=True)

if globals().get('case')!='saturation20':
    folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
    exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
    out=evidence_dir(folder,20,beside_log=True)
    extra_scenes=['Test12Scenes','Test13Scenes','Test14Scenes','Test17Scenes','Test18Scenes','Monitor19','Weak20Scenes','Delayed20Scenes']
    cases={'saturation20':('LiuEr','Hainuo')}
    extra_scenes.append('Test20MovementRecovery')

    def verify_frames(requested):
        assert not requested and capture.records.keys()==cases.keys()
        (out/'MoveRecovery.json').write_text(json.dumps(capture.records,indent=2)+'\n',encoding='utf8')
        u.log('PHASE20 MOVEMENT RECOVERY PASS 1/1')

    exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
