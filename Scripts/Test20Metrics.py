"""PIE with native world timers, actual Actor channels, audio mixer and two real bot matchups."""
from pathlib import Path
import hashlib,json,shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,20,beside_log=True)
extra_scenes=['Test12Scenes','Test17Scenes','Metric20Scenes']
cases={'fog20':('Milady','Hainuo'),'staff20':('Milady','LiuEr'),'fate20':('Milady','Hainuo')}
solo_cases={'staff20','fate20'}

def verify_frames(requested):
    assert set(capture.records)==set(cases)
    frames={key:hashlib.sha256((out/(key+'.png')).read_bytes()).hexdigest() for key in sorted(requested)}
    checks=sum(row['passed'] for row in capture.records.values())
    (out/'MetricsInputs.json').write_text(json.dumps(dict(cases=capture.records,frames=frames,checks=checks),
                                                    indent=2),encoding='utf8')
    u.log('PHASE20 METRICS PASS '+str(checks)+' PIE checks, raw frames saved')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
