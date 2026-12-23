"""RunPhase.ps1 20 Weak Scripts/Test20WeakNet.py. Real PIE net drivers on all three worlds."""
from pathlib import Path
import hashlib,json,math,shutil,statistics,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,20,beside_log=True)
extra_scenes=['Test12Scenes','Test13Scenes','Test14Scenes','Test17Scenes','Test18Scenes','Monitor19','Weak20Scenes','Weak20Cases']
cases={'combo20':('LiuEr','Hainuo'),'soldiers20':('LiuEr','Hainuo'),'heal20':('Hainuo','Milady'),
       'tide20':('Hainuo','LiuEr'),'swarm20':('Milady','Hainuo'),'shop20':('LiuEr','Hainuo'),
       'expire20':('LiuEr','Hainuo'),'repeat20':('LiuEr','Hainuo'),'stock20':('Milady','Hainuo')}

def verify_frames(requested):
    assert set(capture.records)==set(cases)
    groups=capture.records
    links=[r['links'] for r in groups.values()]
    rtts=[s for g in links for r in g.values() for s in r['rttSamplesMs']]
    lost=sum(r['outLost'] for g in links for r in g.values())
    sent=sum(r['outPackets'] for g in links for r in g.values())
    # Average RTT samples are collected per-connection, after the initial stat interval.
    assert all(sum(g[k]['outLost'] for g in links)>0 for k in links[0]),links
    assert 0<lost<sent and statistics.median(rtts)>145,(lost,sent,rtts)
    summary=dict(checks=sum(r['passed'] for r in groups.values()),outLost=lost,outPackets=sent,
                 reportedLossPct=round(100*lost/sent,3),medianRttMs=round(statistics.median(rtts),2),
                 p95RttMs=round(sorted(rtts)[math.ceil(.95*len(rtts))-1],2),
                 maxSavedMoves=max(r['maxSavedMoves'] for r in groups.values()))
    trials=[groups['combo20']['combo']]+[groups['repeat20']['combo'+str(i)] for i in range(1,6)]
    gaps=sorted(t for trial in trials for t in trial['gaps'])
    summary.update(combos=len(trials),inputCount=sum(1+len(t['inputs']) for t in trials),
                   impacts=sum(len(t['hits']) for t in trials),maxGapSeconds=max(gaps),
                   p95GapSeconds=gaps[math.ceil(.95*len(gaps))-1])
    frames={name:hashlib.sha256((out/(name+'.png')).read_bytes()).hexdigest() for name in sorted(requested)}
    data=dict(profile=dict(transport='PIE DedicatedServer + 2 clients',outgoingMs=90,varianceMs=15,
                           outgoingLossPct=2,globalTimeDilation=1),summary=summary,cases=groups,frames=frames)
    (out/'WeakNetReport.json').write_text(json.dumps(data,indent=2),encoding='utf8')
    u.log('PHASE20 WEAK PASS '+str(summary))
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
