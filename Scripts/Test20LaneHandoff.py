"""Repeat the unchanged Phase 17 lane assertions across six fresh DS worlds."""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,20,beside_log=True)/'LaneHandoff'
cases={s:('Milady','Hainuo') for s in ('neutral20','assist20','lane17')}
extra_scenes=['Test12Scenes','Test13Scenes','Test17Scenes','Lane20Scenes']
names=[f'P20_Lane{i}_{target}' for i in range(1,7) for target in ('Tower','Nexus')]
def verify_frames(requested):
    assert set(names)==requested.keys(),set(names)^requested.keys()
    u.log('PHASE20 LANE PASS 6/6')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
queue[:]=['neutral20','assist20']+['lane17']*6
save_frame=capture
def capture(pc,index):
    save_frame(pc,(6-len(queue))*2+index)
