"""Independently reconcile the PIE connection counters, authoritative hits and the 1080p evidence."""
import ast
import hashlib
import json
import math
import re
import sys
import statistics
from WeakTrace20 import build_trace
from MobaGate import ROOT, BAD, read_log, full_hd

def verify_weak(out,log):
    assert not re.search(BAD,log)
    assert not any(s in log for s in ('CreateSavedMove: Hit limit','when no more RPCs are allowed',
                                      'Reliable buffer overflow','Connection TIMED OUT','Network Failure:'))
    record=json.loads((out/'WeakNetReport.json').read_text(encoding='utf8'))
    runs=record['cases']
    summary=record['summary']
    checks=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
    assert len(runs)==len(checks)==log.count('MOBA3 PIE FINISHED')==9
    assert checks==[v['passed'] for v in runs.values()]
    assert sum(checks)==log.count('MOBA3 CHECK PASS')==summary['checks']>=213
    assert summary==ast.literal_eval(re.search(r'PHASE20 WEAK PASS (\{.*\})',log)[1])
    assert log.count('CHECK PASS dedicated zero FX audio UI')==9
    links={'BlueToServer','RedToServer','ServerToBlue','ServerToRed'}
    profiles=re.findall(r'CHECK PASS native packet simulation on four outgoing connections (\{.*\})',log)
    assert len(profiles)==9
    for entry in profiles:
        initial=ast.literal_eval(entry)
        assert set(initial)==links
        for state in initial.values():
            assert [state[k] for k in ['lag','variance','loss','other']]==[90,15,2,0]
    live=re.findall(r'CHECK PASS all four connections exchange real gameplay traffic (\{.*\})',log)
    assert len(live)==9
    rtts=[]
    for item,trace in zip(runs.values(),live):
        assert set(item['links'])==links and ast.literal_eval(trace)==item['links']
        for counters in item['links'].values():
            assert min(counters[k] for k in ['outPackets','outBytes','inPackets','inBytes'])>0
            assert statistics.median(counters['rttSamplesMs'])>145,counters
            rtts+=counters['rttSamplesMs']
    for k in ['outPackets','outLost']:
        totals=[sum(v['links'][d][k] for v in runs.values()) for d in links]
        assert min(totals)>0 and sum(totals)==summary[k]
    assert round(statistics.median(rtts),2)==summary['medianRttMs']
    assert summary['reportedLossPct']==round(100*summary['outLost']/summary['outPackets'],3)
    assert summary['maxSavedMoves']==max(v['maxSavedMoves'] for v in runs.values())<96
    trials=[runs['combo20']['combo']]+[runs['repeat20']['combo'+str(i)] for i in range(1,6)]
    assert summary['p95RttMs']==round(sorted(rtts)[math.ceil(.95*len(rtts))-1],2)
    assert summary['combos']==6 and summary['inputCount']==summary['impacts']==36
    assert max(max(t['gaps']) for t in trials)==summary['maxGapSeconds']
    for item in trials:
        assert item['hits']==[260,135,161,135,420,135] and len(item['gaps'])==5 and max(item['gaps'])<.95
        assert ''.join(i['key'] for i in item['inputs'])=='FQFEF' and all(i['queued'] for i in item['inputs'])
        assert all(a['press']<a['dispatchOrExpiry']<b['press'] for a,b in zip(item['inputs'],item['inputs'][1:]))
        assert item['animationInstances']['Leap']==3
    assert .14<=runs['expire20']['expiry']['visibleSeconds']<=.31
    assert runs['soldiers20']['vault']['errorCm']<6 and runs['soldiers20']['vault']['hits'].count(260)==1
    assert runs['heal20']['recovery']['bothClearedMs']<=1600
    assert max(runs['heal20']['cooldown']['samples'])<=45 and runs['heal20']['cooldown']['duration']==45
    assert runs['stock20']['stock']['periods']==[12,12,16] and runs['stock20']['stock']['rivalTime']==0
    assert max(runs['tide20']['rewind']['positionErrorsCm'])<45
    assert len(runs['tide20']['pierceDamage'])==3
    assert len(runs['swarm20']['wingDamage'])>=2
    damage=runs['swarm20']['fieldDamage']
    ticks=[i for i,v in enumerate(damage) if abs(v-81.6)<.04]
    assert len(ticks)==6 and abs(damage[ticks[-1]+1]-sum(damage[:ticks[-1]+1])*.25)<.09
    assert [k['cost'] for k in runs['shop20']['shop']['blue']]==[300,300,300,300,280,300,150,150,150]
    assert runs['shop20']['shop']['redPaid']==750
    assert len(record['frames'])==9
    for key,digest in record['frames'].items():
        frame=out/(key+'.png')
        full_hd(frame)
        assert f' FRAME {key} 1920x1080' in log
        assert hashlib.sha256(frame.read_bytes()).hexdigest()==digest
    return record

def weak(report):
    log=report.inspect('Weak','PHASE20 WEAK PASS',9,213)
    data=verify_weak(report.out,log)
    build_trace(report.out,data)
    report.frames['Weak']=[report.out/(key+'.png') for key in data['frames']]
    return data

if __name__=='__main__':
    from pathlib import Path
    path=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'Saved/Phase20_Verification/Weak.log'
    evidence=verify_weak(path.parent,read_log(path))
    build_trace(path.parent,evidence,path.name)
    print(evidence['summary'])
