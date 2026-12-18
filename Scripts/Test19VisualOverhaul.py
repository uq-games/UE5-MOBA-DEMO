"""Validate the motion itself, its in-game presentation on both clients and the server boundary."""
from pathlib import Path
import shutil,struct,time,traceback,json,hashlib
import unreal as u
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
root=evidence_dir(folder,19)
round19=next((s for s in ('Round1','Round2') if s+'.log' in u.SystemLibrary.get_command_line()),None)
out=root/round19 if round19 else root
extra_scenes=['Test12Scenes','Test13Scenes','Monitor19','Plates19','Test19Scenes']
cases={'ocean19':('Hainuo','LiuEr'),'swing19':('LiuEr','Hainuo'),'queen19':('Milady','Hainuo')}

def readback19():
    env={}
    for stem in ['Hands19','Geometry19','StaffMotion19']:
        f=folder/(stem+'.py')
        exec(compile(f.read_text(encoding='utf8'),str(f),'exec'),env)
    peaks=env['actions19'](True,True)
    assert len(peaks)==16 and sum(bool(r['contact']) for r in peaks.values())==14
    return peaks
compressed19=readback19()

def verify_frames(requested):
    frames=capture.photos
    details=out/'Details'
    details.mkdir(exist_ok=True)
    core={k for k in frames if not k.startswith('D_')}
    assert {int(k[:2]) for k in core}==set(range(1,25)) and len(core)==24
    assert len(requested)==len(frames) and len(frames)==38
    for name in requested:
        p=out/(name+'.png')
        if name.startswith('P19D_'):
            p=p.replace(details/p.name)
            key=name[3:]
        else:key=name[4:]
        frames[key]['sha256']=hashlib.sha256(p.read_bytes()).hexdigest()
    reference=folder.parent/'Saved/Phase19_Verification/Before.json'
    if reference.exists():
        reference=json.loads(reference.read_text(encoding='utf-8-sig'))
        assert set(reference)==core
        for key in sorted(core):
            assert all(reference[key][v]==frames[key][v] for v in ['boom','distance']),key
    # These checks describe the actual photographed instant, not the names of the test cases.
    expected={3:'CastStar',4:'CastStar',7:'Return Chasing',8:'Equinox Chasing',
              10:'Forehand',11:'Backhand',12:'Rising',13:'Leap HeavyHit',14:'Cleave Heat',
              16:'Vault Cross',17:'Corona Faults',19:'Pulse',20:'Lightning'}
    for key in core:
        item=frames[key]
        assert set(expected.get(int(key[:2]),'').split())<=set(item['arcs']),item
    for key,group,marker in [('09_Domain','Domain','Dome'),('14_Cleave','Ridge','Granite'),
                             ('15_Charge','Vortex','FootSeal'),('17_Pillar','Upheaval','Sunbeam'),
                             ('21_Drop','Drop','Lock'),('22_Frenzy','Frenzy','Eyes'),
                             ('22_Frenzy','Frenzy','Stream'),('23_Field','Field','Violet'),
                             ('24_Implode','Implode','Singularity'),('D_Release','Implode','Forks')]:
        assert frames[key]['layers'][group].get(marker,0)>0,(key,group,marker)
    assert set(capture.measured)==set(cases)
    assert {k['key'] for c in capture.measured.values() for k in c['peaks']}==set(compressed19)
    data=dict(frames=frames,measures=capture.measured,compressed=compressed19)
    (out/'Visual19.json').write_text(json.dumps(data,indent=2),encoding='utf8')
    u.log('PHASE19 VISUAL PASS 24/24')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
capture.photos={}
capture.measured={}
