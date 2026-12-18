"""Offline, strict source gate for UE import."""
import hashlib,json,sys
from pathlib import Path
from scipy.io import wavfile
import numpy as np
from Audio15Catalog import variants,catalog

root=Path(__file__).resolve().parents[1]
folder=root/'AudioSource15'
files={p.stem for p in folder.glob('*.wav')}
expected={v for k in catalog for v in variants(k)}
assert files==expected,files^expected
rows={}
errors=[]
def db(x):
    return round(float(20*np.log10(max(x,1e-12))),4)
def rms(x):
    return np.sqrt(np.mean(x*x))

for name in sorted(files):
    path=folder/(name+'.wav')
    rate,pcm=wavfile.read(path)
    assert rate==48000 and pcm.dtype==np.int16 and pcm.ndim==1 and len(pcm)>4800,name
    x=pcm.astype(float)/32768
    peak=db(np.max(abs(x)))
    level=db(rms(x))
    env=np.array([rms(frame) for frame in np.array_split(x,len(x)//240)])
    transient=float(np.max(abs(np.diff(env)))/max(env.max(),1e-9))
    def spectrum(y):
        p=abs(np.fft.rfft(y))**2
        return p/max(p.sum(),1e-20),np.fft.rfftfreq(len(y),1/rate)
    p,hz=spectrum(x)
    bands=np.histogram(hz,bins=[25,90,200,500,1100,2200,4000,6500,10000,16000],weights=p)[0]
    rich=int((bands>.001).sum())
    attack,f=spectrum(x[:4800])
    glass=float(attack[(f>=3000)&(f<=6000)].sum())
    bass=float(p[(hz>=40)&(hz<=60)].sum())
    rows[name]=dict(peak=peak,rms=level,dc=float(x.mean()),bands=rich,transient=transient,
                    attack3_6k=glass,sub40_60=bass,sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    if not (peak<=-1 and -25<level<-14 and abs(x.mean())<.002 and x[0]==x[-1]==0 and
            rich>=4 and transient>.025 and p.max()<.38 and
            ('SpearHit' not in name or glass>.075) and
            ('Pillar' not in name or (bass>.06 and db(rms(x[48000:]))>-45))):
        errors.append(name)
        print(name,rows[name],p.max())
assert len({v['sha256'] for v in rows.values()})==len(files)
for key in catalog:
    xs=[wavfile.read(folder/(v+'.wav'))[1] for v in variants(key)]
    assert np.max(abs(np.corrcoef(xs)-np.eye(len(xs))))<.97,key
out=root/'Saved'/('Phase20_Verification' if '--phase20' in sys.argv else 'Phase15_Verification')
out.mkdir(exist_ok=True,parents=True)
(out/'AudioReport.json').write_text(json.dumps(dict(cues=len(catalog),waves=len(files),rate=48000,
    bits=16,errors=errors,measurements=rows),indent=2))
assert not errors,errors
print('WAVE PASS',len(files),'peak',max(v['peak'] for v in rows.values()),'rms',min(v['rms'] for v in rows.values()),max(v['rms'] for v in rows.values()))
