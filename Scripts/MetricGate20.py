"""Rebuild the measured baseline from raw UE samples. Report20 adds the final suite totals."""
import ast
import collections
import csv
import hashlib
import json
import math
import re
import statistics
import sys
from pathlib import Path
from MetricTimeline20 import build_timeline
from MobaGate import ROOT, BAD, read_log, full_hd

def sha(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()

def distribution(values):
    a=sorted(values)
    assert a and all(math.isfinite(n) for n in a)
    return dict(n=len(a),mean=round(statistics.mean(a),4),p50=round(statistics.median(a),4),
                p95=round(a[math.ceil(len(a)*.95)-1],4),p99=round(a[math.ceil(len(a)*.99)-1],4),
                min=round(a[0],4),max=round(a[-1],4))

def read_csv(path):
    with path.open(encoding='utf8',newline='') as f:return list(csv.DictReader(f))

def traffic(out,data):
    rows=read_csv(out/data['raw'])
    assert len(data['targets'])==6 and 'Hero_' in data['targets'][0]
    assert all('BP_Minion_' in c for c in data['targets'][1:4]) and len(set(data['targets'][4:]))==2
    windows=data['windows']
    assert [x['mode'] for x in windows]==['lit','brush','lit','far']*2
    assert sum(w['frames'] for w in windows)==len(rows)
    for i,w in enumerate(windows):
        sample=[r for r in rows if int(r['trial'])==i]
        a,b=sample[0],sample[-1]
        mask=63 if w['mode']=='lit' else 0
        assert len(sample)==w['frames']>60 and 0<=w['transitionMs']<=500
        assert all(r['mode']==w['mode'] and int(r['known'])==63 and int(r['closing'])==0
                   and int(r['open'])==int(r['relevant'])==int(r['replica'])==mask for r in sample)
        assert all(int(r['frame'])==int(a['frame'])+n for n,r in enumerate(sample))
        assert set(int(r['step']) for r in sample)==set(range(31)) and w['steps']==30
        assert float(a['seconds'])==0 and float(b['seconds'])==w['duration']>=3
        for stat in ('bytes','packets'):
            assert int(b[stat])-int(a[stat])==w[stat]>0
    result={}
    for group in ('lit','brush','far','hidden'):
        trial=[w for w in windows if (w['mode']!='lit' if group=='hidden' else w['mode']==group)]
        seconds=sum(w['duration'] for w in trial)
        size=sum(w['bytes'] for w in trial)
        packets=sum(w['packets'] for w in trial)
        result[group]=dict(seconds=round(seconds,4),frames=sum(w['frames'] for w in trial),
                           bytes=size,packets=packets,bytesPerSecond=round(size/seconds,2),bytesPerPacket=round(size/packets,3),
                           relevant=[1,3,2] if group=='lit' else [0,0,0],
                           transitionMs=distribution([w['transitionMs'] for w in trial]))
    rate=lambda key:round(100*(1-result['hidden'][key]/result['lit'][key]),2)
    assert all(result[k]['bytesPerPacket']<result['lit']['bytesPerPacket'] for k in ('brush','far'))
    assert rate('bytesPerSecond')>0
    return dict(groups=result,lessBytesPercent=rate('bytesPerSecond'),lessBytesPerPacketPercent=rate('bytesPerPacket'),
        targets=data['targets'],raw=data['raw'],windows=windows,
        method='Blue connection OutTotalBytes. 30 identical movement steps over 3 s each, after channel convergence. '
               'Masks are relevance, open channel and live client NetGUID in hero / three lane / two neutral order. '
               'Legacy driver. Connection totals include public state and protocol overhead, not per-actor attribution.')

def steady(snapshots):
    assert snapshots[0]['reason']=='initial' and snapshots[-1]['reason']=='drained'
    assert sum(s['reason']=='postGC' for s in snapshots)==12
    for s in snapshots:
        a,b=s['server'],s['client']
        assert a['dedicated']==1 and b['dedicated']==0 and a['frame']==b['frame']
        assert a['processObjects']>0 and a['processMiB']>0
        assert all(a[k]==0 for k in ('audio','playing','widgets','particles','decals','lights','cosmeticMesh')),a
    assert max(s['client']['playing'] for s in snapshots)>0
    sampled=[s for s in snapshots if s['reason']=='fight']
    assert len(sampled)>=100
    after=[s for s in snapshots if s['reason']=='postGC']
    # Median of paired, forced post-GC samples after one warmup. Bound growth under continuous churn;
    # also keep all intermediate values and the final no-mech reading for manual inspection.
    result={}
    fields={'server':{'actors':8,'components':35,'processObjects':900,'processMiB':256,'audio':0},
            'client':{'actors':36,'components':130,'audio':14,'playing':14,'widgets':28,'particles':35,'cosmeticMesh':32}}
    for side,limits in fields.items():
        counts=result[side]={}
        for key,limit in limits.items():
            gc=[s[side][key] for s in after]
            delta=round(statistics.median(gc[-4:])-statistics.median(gc[1:5]),4)
            assert delta<=limit,(side,key,delta,gc)
            counts[key]=dict(fight=distribution([s[side][key] for s in sampled]),postGC=gc,postGcChange=delta,
                             permittedIncrease=limit,drained=snapshots[-1][side][key],initial=snapshots[0][side][key])
    return dict(samples=len(snapshots),counts=result,
       method='Count world actors, owned components and registered audio (including ownerless voices). '
              'UObject estimate and physical memory are editor-process-wide; stored once under server. '
              'PostGC change compares medians of cycles 9–12 and 2–5. Drained after natural despawn of summons; lane still active.')

def match(out,key,data):
    files=data['raw']
    sv,cl=[read_csv(out/files[s]) for s in ('server','client')]
    assert len(sv)==len(cl)>1000
    cycles=data['cycles']
    assert len(cycles)==12 and all(min(x['heroHits'])>0 and x['peak']==5 and x['duration']>=9
                                   and x['botRatio']>.50 and not x['sustain'] for x in cycles)
    # GFrameCounter is process-wide. Some editor frames run no game-world tick. Preserve the
    # elapsed time across those gaps and reject every unpaired, duplicate or out-of-order sample.
    assert all(r['frame']==s['frame'] for r,s in zip(sv,cl))
    increments=[int(later['frame'])-int(earlier['frame']) for earlier,later in zip(sv,sv[1:])]
    assert min(increments)>0
    for trace in (sv,cl):
        assert all(float(b['time'])>float(a['time']) for a,b in zip(trace,trace[1:]))
        assert all(float(s['intervalMs'])>0 for s in trace[1:])
    for r in sv+cl:
        assert float(r['tickMs'])>0 and float(r['intervalMs'])>=0 and float(r['probeMs'])>0
    def units(r):return tuple(int(r[k]) for k in ('heroes','soldiers','mechs','neutrals'))
    def full(r,s):
        h,w,m,n=units(r)
        return (h,m,n)==(2,5,2) and 6<=w<=12 and units(r)==units(s) and int(s['onScreen'])==h+w+m+n and (
                 int(r['botBT']),int(r['laneBT']),int(r['campBT']))==(1,w+m,2)
    start=float(sv[0]['time'])
    end=float(sv[-1]['time'])
    active=[(r,s) for r,s in zip(sv,cl) if float(r['time'])>=start+9 and
            float(r['time'])<data['population'][-2]['server']['time']]
    pairs=[(r,s) for r,s in active if full(r,s)]
    assert end-start>=115 and len(pairs)>=600,(end-start,len(pairs))
    assert all(int(s['liuErLOD'])==(0 if key=='staff20' else -1) for _,s in pairs)
    def committed(rows,name):return dict(collections.Counter(r[name] for r,s in rows if r[name]!='None'))
    for who in ['ownerCommit','botCommit']:
        assert any('_Attack_' not in ga for ga in committed(pairs,who)),(key,who,committed(pairs,who))
    owner=committed(active,'ownerCommit')
    assert all(any('_'+skill+'_' in ga for ga in owner) for skill in 'QWE'),owner
    def stats(group):
        return dict(frames=len(group),serverTickMs=distribution([float(r['tickMs']) for r,_ in group]),
            clientTickMs=distribution([float(s['tickMs']) for _,s in group]),
            pieIntervalMs=distribution([float(r['intervalMs']) for r,_ in group]),
            bothProbesMs=distribution([float(r['probeMs'])+float(s['probeMs']) for r,s in group]),
            ownerCommits=committed(group,'ownerCommit'),botCommits=committed(group,'botCommit'))
    summary=dict(pair=data['pair'],seconds=round(end-start,3),totalFrames=len(sv),full=stats(pairs),
        wallSeconds=round(sum(float(r['intervalMs']) for r in sv)*.001,3),
        engineFrameSteps=dict(collections.Counter(increments)),sustained=stats(active),
        soldiers=sorted({int(r['soldiers']) for r,_ in pairs}),heroHits=[sum(c['heroHits'][i] for c in cycles) for i in range(2)],
        liuErLOD=0 if key=='staff20' else None,raw=files,population=steady(data['population']))
    return summary,pairs

def inventory(out):
    roots=json.loads((out/'CookRoots.json').read_text(encoding='utf8'))
    classes=roots['classCountsInBlueprintsAndAudio']
    blueprints=roots['blueprints']
    ga=[path for path in blueprints if '/GA_' in path]
    cue=[path for path in blueprints if '/GameplayCues/GCN_' in path]
    art=[path for path in blueprints if '/Presentation/CombatFX/' in path or '/Presentation/SlashFX/' in path]
    assert len(ga)>=16 and len(set(art+cue))==len(art)+len(cue)
    assert [classes[k] for k in ('BehaviorTree','BlackboardData','SoundCue','SoundWave')]==[3,3,70,177]
    return dict(GABlueprints=len(ga),behaviorTrees=classes['BehaviorTree'],blackboards=classes['BlackboardData'],
        soundCues=classes['SoundCue'],soundWaves=classes['SoundWave'],itemDefinitions=classes['MobaItemDefinition'],
        heroDefinitions=classes['MobaHeroDefinition'],cueNotifies=len(cue),vfxPackages=len(art),
        combatFX=sum('/CombatFX/' in p for p in art),slashFX=sum('/SlashFX/' in p for p in art),
        method='Distinct reachable UE registry packages in CookRoots.json. VFX counts CombatFX plus SlashFX folders '
               'including templates, materials, palette and meshes; excludes GCNs, weapons, UI, range indicators and shared samples.')

def source_size():
    counts={}
    for name in ('MobaDemo','MobaTools'):
        files=sorted(p for p in (ROOT/'Source'/name).rglob('*') if p.suffix in ('.cpp','.h','.inl'))
        counts[name]=dict(files=len(files),lines=sum(len(p.read_text(encoding='utf-8-sig').splitlines()) for p in files))
    counts['total']={key:sum(item[key] for item in counts.values()) for key in ('files','lines')}
    return counts

def build(out,logfile,counts=None,*,scope='release'):
    log=read_log(logfile)
    assert not re.search(BAD,log) and 'when no more RPCs are allowed' not in log
    assert '-AudioMixer' in log and 'P15 VOICE UEDPIE_' in log and 'PHASE20 METRICS PASS' in log
    raw=out/'MetricsInputs.json'
    data=json.loads(raw.read_text(encoding='utf8'))
    cases=data['cases']
    totals=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
    assert list(cases)==['fog20','staff20','fate20'] and len(totals)==log.count('MOBA3 PIE FINISHED')==3
    assert totals==[case['passed'] for case in cases.values()]
    assert sum(totals)==data['checks']==log.count('MOBA3 CHECK PASS')>=78
    assert len(data['frames'])==8
    for stem,digest in data['frames'].items():
        assert f' FRAME {stem} 1920x1080' in log
        full_hd(out/(stem+'.png'))
        assert sha(out/(stem+'.png'))==digest
    def observed(case,label):
        return [ast.literal_eval(line) for line in re.findall('P20 METRIC '+case+' '+label+r' (\{.*\})',log)]
    assert observed('fog20','window')==cases['fog20']['windows']
    for key in ('staff20','fate20'):
        assert observed(key,'cycle')==cases[key]['cycles']
        for label in ('postGC','initial','drained'):
            expected=[{world:row[world] for world in ('server','client')}
                      for row in cases[key]['population'] if row['reason']==label]
            assert observed(key,label)==expected,(key,label)
    fog=traffic(out,cases['fog20'])
    matches={}
    samples=[]
    rawfiles=[raw,out/fog['raw'],logfile]
    for key in ('staff20','fate20'):
        matches[key],pairs=match(out,key,cases[key])
        samples.extend(pairs)
        rawfiles.extend(out/file for file in matches[key]['raw'].values())
    all_pairs=dict(frames=len(samples),serverTickMs=distribution([float(r['tickMs']) for r,_ in samples]),
                   clientTickMs=distribution([float(s['tickMs']) for _,s in samples]),
                   pieIntervalMs=distribution([float(r['intervalMs']) for r,_ in samples]))
    buildlog=read_log(out/'EditorBuild.log')
    assert 'Result: Succeeded' in buildlog and not re.search(r'C4996|deprecated|弃用|\berror( [A-Z]+\d+)?:',buildlog,re.I)
    assert 'Violations = 0' in read_log(out/'Audit.log')
    assert all(f'PHASE20 SHOT {stem}' in log for stem in data['frames'])
    for path in rawfiles:
        assert path.stat().st_mtime>=(out/'EditorBuild.log').stat().st_mtime
    assert not re.search(r'CreateSavedMove: Hit limit|Reliable buffer overflow|Network Failure:',log)
    if counts is None:counts=dict(Metrics=sum(totals))
    assert counts['Metrics']==sum(totals)
    result=dict(schema=1,environment=dict(engine=re.search(r'LogInit: Build: (.+)',log)[1].strip(),
        system=re.search(r'LogInit: OS: (.+)',log)[1].strip(),mode='Development Editor PIE, single process, RenderOffscreen',
        viewport=[1920,1080],audio='AudioMixer',timeDilation=1,
        timing='OnWorldTickStart to OnWorldTickEnd on the game thread, including network dispatch and flush. '
               'Interval is the time between consecutive server ticks and includes client, rendering waits, GC, '
               'Python and sampling costs. Not GPU timings or standalone server throughput. Nearest-rank percentiles.',
        fixture='One Milady player vs one real hero BT per match. Both waves and camps retained near mid. '
                'Increased HP and replenished mana, repeated Q/W/E cooldown and charge setup in PIE. '
                'Twelve 9 s cycles with forced GC. Exclude first 9 s and despawn tail for sustained timings. '
                'Full frames additionally require both actors and all six soldiers, five mechs, two camps, '
                'correct running BTs and recent client mesh render timestamps (<200 ms) on matching engine frames.'),
        fog=fog,combat=matches,fullFrames=all_pairs,source=source_size(),assets=inventory(out),
        gates=dict(audit9=0,buildErrors=0,deprecated=0,scope=scope if len(counts)>1 else 'metrics only',
                   checksBySuite=counts,pieChecks=sum(counts.values())),
        rawSha256={p.name:sha(p) for p in rawfiles},frames=data['frames'])
    (out/'MetricsReport.json').write_text(json.dumps(result,indent=2,ensure_ascii=False)+'\n',encoding='utf8')
    build_timeline(out,result)
    return result

def metrics(report,*,scope='release'):
    report.inspect('Metrics','PHASE20 METRICS PASS',3,78)
    data=build(report.out,report.out/'Metrics.log',report.counts,scope=scope)
    report.frames['Metrics']=[report.out/(key+'.png') for key in data['frames']]
    return data

if __name__=='__main__':
    path=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'Saved/Phase20_Verification/Metrics.log'
    d=build(path.parent,path)
    print('PHASE20 METRICS VERIFIED',d['gates'],d['fullFrames'])
