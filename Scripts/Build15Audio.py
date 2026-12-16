"""Build the source set outside UE. Requires requests, numpy, scipy, imageio-ffmpeg and bsdtar."""
from pathlib import Path
import hashlib, json, subprocess, zipfile
from functools import lru_cache
import imageio_ffmpeg, requests
import numpy as np
from scipy import signal
from scipy.io import wavfile
from Audio15Catalog import catalog, variants, loops

root=Path(__file__).resolve().parents[1]
dest=root/'AudioSource15'
cache=root/'Saved/Phase15_Source'
rate=48000
samples={}
used=set()
packs=json.loads(Path(__file__).with_name('Audio15Sources.json').read_text())
def prepare():
    dest.mkdir(exist_ok=True)
    cache.mkdir(parents=True,exist_ok=True)
    for name,(author,url,checksum) in packs.items():
        path=cache/name
        if not path.exists():
            data=requests.get(url,timeout=120)
            data.raise_for_status()
            path.write_bytes(data.content)
        if hashlib.sha256(path.read_bytes()).hexdigest()!=checksum:
            raise ValueError('Source changed: '+name)
        if path.suffix=='.zip':
            with zipfile.ZipFile(path) as z:
                for member in z.namelist():
                    if member.endswith('.ogg') and '__MAC' not in member:
                        samples[Path(member).stem]=(name,member,z.read(member))
        else:
            for member in subprocess.check_output(['tar','-tf',str(path)],text=True).splitlines():
                if member.endswith('.flac'):
                    samples[Path(member).stem]=(name,member,subprocess.check_output(['tar','-xOf',str(path),member]))

def seq(pattern,*indexes):
    return [pattern%i for i in indexes]
voices=dict(stick=seq('swosh-%02d',1,4,7),stick2=seq('swosh-%02d',2,3,6),
            leaves=seq('rustle%02d',2,6,9),cloth=seq('cloth%d',1,3,4),
            hit=seq('bfh1_hit_%02d',1,6,10),thud=seq('hit_%02d',1,3,4),
            metal=seq('bfh1_metal_hit_%02d',1,2,5),wood=seq('bfh1_wood_hit_%02d',1,2,3),
            air=seq('sfx100v2_air_%02d',1,2,3),sub=['lowFrequency_explosion_000','explosion'],
            boom=seq('explosionCrunch_%03d',0,2,3),rock=seq('bfh1_rock_breaking_%02d',1,2,3),
            debris=seq('bfh1_rock_falling_%02d',2,6,8),stones=seq('sfx100v2_stones_%02d',1,2,3),
            gong=['gong_01','gong_02'],bell=['bell_01','bell_02','bell_03'],
            glass=['bfh1_glass_hit_01','bfh1_glass_hit_02','sfx100v2_glass_01'],
            crystal=seq('bfh1_glass_breaking_%02d',1,3,5,6),chop=['chop'],
            knife=['knifeSlice','knifeSlice2'],draw=seq('drawKnife%d',1,2,3),
            coin=['handleCoins','handleCoins2'],click=['metalClick'],latch=['metalLatch'],
            field=seq('forceField_%03d',1,2,4),laser=seq('laserSmall_%03d',0,2,3),
            jet=seq('thrusterFire_%03d',1,2,4),motor=seq('engineCircular_%03d',0,2,4),
            beam=seq('laserLarge_%03d',0,1,3),electric=seq('impactMetal_%03d',2,3,4))
voices['reverse']=voices['stick2']

def band(x,low,high):
    return signal.sosfilt(signal.butter(2,[low,high],'bandpass',fs=rate,output='sos'),x)

@lru_cache(None)
def decode(source):
    used.add(source)
    raw=subprocess.check_output([imageio_ffmpeg.get_ffmpeg_exe(),'-v','error','-i','pipe:0',
                                 '-ac','1','-ar',str(rate),'-f','f32le','pipe:1'],input=samples[source][2])
    x=np.frombuffer(raw,dtype='<f4').astype(float)
    start=np.flatnonzero(abs(x)>.06*max(abs(x)))[0]
    return x[max(0,start-100):]

def render(key,i):
    bus,count,length,layers=catalog[key]
    rng=np.random.default_rng(int(hashlib.sha256((key+str(i)).encode()).hexdigest()[:8],16))
    n=round(length*rate)
    y=np.zeros(n)
    tracks=[]
    for j,part in enumerate(layers):
        name,speed,gain,*delay=part.split(':')
        choices=voices[name]
        source=choices[(i+j)%len(choices)]
        x=decode(source)
        speed=float(speed)*rng.uniform(.94,1.06)
        start=round((4+float(delay[0] if delay else 0)+rng.uniform(0,2))*48)
        tracks.append('%s ×%.3f @%dms'%(source,speed,round(start/48)))
        # Resample before mixing. Tune the sub layer from the explosion's real pressure envelope.
        x=signal.resample_poly(x,100,round(speed*100))
        if name in ('field','beam','electric'):
            t=np.arange(len(x))
            x=np.interp(t*(.93+.1*t/len(x)),t,x,right=0)
            x*=np.exp(-t/(rate*.27))
        if name=='reverse':
            x=x[:int(.29*rate)][::-1]
        if key=='Deploy' and name=='motor':
            x*=np.exp(-np.arange(len(x))/5100)
        if key=='TurretLockAlert':
            x=x[:4750]
        if name=='sub':
            x=band(x,40,60)*np.exp(-np.arange(len(x))/8600)
        if key in loops and j==0 and len(x)<n:
            x=np.resize(np.r_[x,x[::-1]],n)
        x=x[:n-start]
        x=x/(np.max(abs(x))+1e-10)
        fade=min(len(x)//2,192)
        x[:fade]*=np.linspace(0,1,fade)
        x[-fade:]*=np.linspace(1,0,fade)
        y[start:start+len(x)]+=float(gain)*x
    y=band(y,26 if bus!='UI' else 75,16800)
    if key=='PoleWind':
        y=band(y,125,1250)
    if key=='SpearHit':
        y+=2.65*band(y,3000,6000)*np.exp(-np.arange(n)/4800)
    if key in ('Swing','StaffHit','Pillar','Finisher','Landing','Implode'):
        y+=.56*band(y,62,270)
    # Fast/slow envelope ratio accentuates isolated attacks without lifting the tail noise.
    def envelope(a):
        return signal.lfilter([a],[1,a-1],abs(y))
    if key not in loops:
        y*=1+.26*np.clip(envelope(.01)/(envelope(.00085)+.002)-1,0,1)
    ir=rng.normal(size=round(.145*rate))*np.exp(-np.arange(round(.145*rate))/1410)
    ir[:550]=0
    y+=signal.fftconvolve(y,ir/np.linalg.norm(ir))[:n]*(.19 if key in ('Pillar','Domain','Confirm') else .085)
    y-=np.mean(y)
    energy=np.sqrt(np.mean(y*y))
    y=np.tanh(.154*y/energy)
    y-=np.mean(y)
    y[:192]*=np.linspace(0,1,192)
    fade=192 if key in loops else 1680
    y[-fade:]*=np.linspace(1,0,fade)**2
    y*=min(.85/np.max(abs(y)),.126/np.sqrt(np.mean(y*y)))
    wavfile.write(dest/(variants(key)[i]+'.wav'),rate,np.rint(y*32767).astype('<i2'))
    return tracks

if __name__=='__main__':
    prepare()
    ledger=['# Phase 15 音效来源','','所有原包均按 OpenGameArt 发布页的 [CC0 1.0](https://creativecommons.org/publicdomain/zero/1.0/) 选用。仅使用器物、环境及电子效果。未引入音乐、语音或角色发声。','',
            '| 作者 | 许可页 | 下载 | SHA-256 |','|---|---|---|---|']
    for name,(author,url,sha) in packs.items():
        slug=Path(name).stem
        ledger.append(f'| {author} | [{slug}](https://opengameart.org/content/{slug}) | [原包]({url}) | `{sha}` |')
    ledger+=['','## 工程混音','','运行 `python Scripts/Build15Audio.py` 可从校验过的原包复建 `AudioSource15`。需要 Python requests、numpy、scipy、imageio-ffmpeg 和支持 7z 的 bsdtar。配方增益见 `Scripts/Audio15Catalog.py`。下表依次记录原音文件名、速度倍率与起点。DSP 包含重采样、瞬态整形、分频、短房间卷积和软限幅。','','| WAV | 分轨 |','|---|---|']
    from concurrent.futures import ThreadPoolExecutor
    with ThreadPoolExecutor(6) as workers:
        list(workers.map(decode,sorted({s for v in voices.values() for s in v})))
    for key in catalog:
        for i,name in enumerate(variants(key)):
            ledger.append('| '+name+' | '+' · '.join(render(key,i))+' |')
    ledger+=['','## 原音索引','','| 文件名 | 原包 | 包内路径 |','|---|---|---|']
    for key in sorted(used):
        ledger.append('| '+key+' | '+samples[key][0]+' | '+samples[key][1]+' |')
    (root/'Docs/Audio_Licenses.md').write_text('\n'.join(ledger)+'\n',encoding='utf8')
    print(len(catalog),'cues',len(list(dest.glob('*.wav'))),'variants')
