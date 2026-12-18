"""Run after RunPhase.ps1 Hit Contact Scripts/TestLiuErHitDecals.py. Requires Pillow and NumPy."""
from pathlib import Path
import sys
import numpy as np
from PIL import Image

logfile=Path(sys.argv[1]) if len(sys.argv)>1 else Path(__file__).resolve().parents[1]/'Saved/PhaseHit_Verification/Contact.log'
owner=logfile.parent
out=owner if owner.name=='PhaseHit_Verification' else owner.with_name(owner.name.removesuffix('_Verification')+'_RegressionHit')

def green_area(path):
    # Fixed 1490 camera, target's feet on the central blue stone. Count the
    # muted green of the default decal, excluding the gold rings and grass.
    with Image.open(path) as frame:
        assert frame.size==(1920,1080),path
        rgb=np.asarray(frame,dtype=np.int16)[400:730,920:1420,:3]
    r,g,b=rgb.transpose(2,0,1)
    return int(((r>109)&(r<203)&(g>r+5)&(g<r+37)&(b<r-13)&(b>r-69)).sum())

log=logfile.read_text(encoding='utf8',errors='replace')
assert 'HIT DECALS PASS' in log and 'CHECK FAIL' not in log and 'LogPython: Error:' not in log
for key in ['Strike','Repeat','Sunk']:
    frames=[out/f'PHI_{key}_{i:02}.png' for i in range(8)]
    assert all(f'FRAME {f.stem} 1920x1080' in log for f in frames)
    counts=[green_area(f) for f in frames]
    # Reproduced default grid covers >6,000 pixels, including partially occluded frames.
    assert max(counts)<1200,(key,counts)
    print(key,counts)
print('HIT DECAL FRAMES PASS 24/24')
