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

def verify_chain(item):
    # Match native start counts and damage with the first observed transition of
    # each frame-level field. A summary alone could mask a missing intermediate hit.
    assert item['hits']==[260,135,161,135,420,135] and len(item['gaps'])==5 and max(item['gaps'])<.95
    inputs=item['inputs']
    assert ''.join(i['key'] for i in inputs)=='FQFEF' and all(i['queued'] for i in inputs)
    # The fixture must never overwrite a previous request to keep up with a wall clock.
    # Sampled dispatch is a falling edge on the owner, not a timeout since key-down.
    offsets=(.207,.144,.212,.205)
    assert all(b['press']-a['dispatchOrExpiry']>=delay-.0001
               for a,b,delay in zip(inputs,inputs[1:],offsets))
    assert all(i['press']<i['bufferSeen']<i['dispatchOrExpiry'] for i in inputs)
    assert all(i['press']<i['release']<i['dispatchOrExpiry'] for i in inputs if i['key']=='F')
    assert item['animationInstances']['Leap']==3
    assert item['montageStarts']==dict(Charge=1,Advance=1,Leap=3,Cleave=1,Pillar=1)
    trace=item['trace']
    assert 0<item['peakFrameMs']<=1000*item['contactSeconds'][-1]
    links=item['ownerLink']
    assert [row[0] for row in links]==[row[0] for row in trace]
    assert all(len(row)==5 and all(math.isfinite(v) and v>=0 for v in row) for row in links)
    assert all(a[3]<=b[3] and a[4]<=b[4] for a,b in zip(links,links[1:]))
    assert trace[0][1]==trace[0][4]==0 and trace[-1][4]==6 and trace[-1][1]==0
    edges=list(zip(trace,trace[1:]))
    assert all(a[0]<b[0] and b[4]-a[4] in (0,1) for a,b in edges)
    stamps=[b[0] for a,b in edges if a[4]!=b[4]]
    assert stamps==item['contactSeconds'] and len(stamps)==6
    assert item['gaps']==[round(b-a,4) for a,b in zip(stamps,stamps[1:])]
    assert [b[0] for a,b in edges if a[1]<b[1]]==[i['bufferSeen'] for i in inputs]
    assert [b[0] for a,b in edges if a[1]>b[1]]==[i['dispatchOrExpiry'] for i in inputs]


def admissions(log):
    rows=re.findall(r'Buffered admit (\S+) contact=([\d.]+) lead=(-?[\d.]+) rtt=([\d.]+) allowance=([\d.]+)',log)
    for tag,contact,lead,rtt,limit in rows:
        assert float(lead)<=.22005 and float(contact)>0
        assert abs(min(.90,max(.12,3*float(rtt)+.12))-float(limit))<=.00021
    return rows


def verify_delay(out,log,saturation=False):
    """The one-way delay step is intentionally separate from the fixed 90/15/2 suite."""
    marker='PHASE20 MOVEMENT RECOVERY PASS 1/1' if saturation else 'PHASE20 DELAY PASS 3/3'
    assert not re.search(BAD,log) and marker in log
    assert not any(v in log for v in ('when no more RPCs are allowed','Reliable buffer overflow',
                                     'Connection TIMED OUT','Network Failure:'))
    name='MoveRecovery.json' if saturation else 'DelayedAck.json'
    data=json.loads((out/name).read_text(encoding='utf8'))
    expected=['saturation20'] if saturation else ['late20','abort20','timeout20']
    assert list(data)==re.findall(r'LogPython: CASE (\w+)',log)==expected
    counts=[20] if saturation else [19,20,20]
    assert [d['passed'] for d in data.values()]==counts
    assert log.count('MOBA3 CHECK PASS')==sum(counts)
    for i,(case,record) in enumerate(data.items(),start=2 if saturation else 0):
        text=log.split('LogPython: CASE '+case)[1].split('MOBA3 PIE FINISHED')[0]
        row=record['ack']
        assert ast.literal_eval(re.search(r' ack (\{.*\})',text)[1])==row
        links=[ast.literal_eval(v) for v in re.findall(r'P20 DELAY LINK (\(.*\))',text)]
        assert [v[0] for v in links]==[90,90,90,2400 if saturation else 1200 if i==2 else 485,90]
        for ms,p in links:
            assert [p[k] for k in ('lag','variance','loss','other')]==[ms,0,0,0]
        assert row['uplink']==links[3][0] and row['downlink']==90
        assert 135<row['initialRtt']==links[3][1]['rttMs']<400
        assert row['q']<row['f']<=row['queued']<row['cleared']
        assert .65<row['firstHit']<row['enhanced']
        assert row['starts'].get('AM12_LiuEr_Cleave')==1
        entry,=admissions(text)
        assert entry[0]=='Ability.Attack.Basic'
        ready=re.findall(r'Buffered ready Ability.Attack.Basic contact=([\d.]+) wait=([\d.]+)',text)
        expired=re.findall(r'Buffered timeout Ability.Attack.Basic contact=([\d.]+) wait=([\d.]+)',text)
        if i==0:
            assert len(ready)==1 and not expired and ready[0][0]==entry[1]
            assert .55<float(ready[0][1])<=float(entry[-1])+.0001
            assert row['hits']==[161,135] and row['starts'].get('AM12_LiuEr_Leap')==1
            assert row['enhanced']<=row['cleared'] and row['leap']==row['cleared'] and not row['stop']
        else:
            assert not ready and row['hits']==[161] and row['leap'] is None
            assert 'AM12_LiuEr_Leap' not in row['starts'] and row['cleared']<row['firstHit']
            if i==1:
                assert not expired and 0<row['cleared']-row['stop']<.15
            else:
                assert len(expired)==1 and expired[0][0]==entry[1] and not row['stop']
                assert float(entry[-1])<=float(expired[0][1])<float(entry[-1])+.15
        drain=record['fresh']
        assert ast.literal_eval(re.search(r' fresh (\{.*\})',text)[1])==drain
        assert drain['oldRaw']==links[-1][1]['rawMs']>row['uplink']-120
        samples=drain['samples']
        assert len(samples)>2 and .2099<=samples[-1][0]-samples[0][0] and samples[-1][0]<5
        assert samples[-1][3]-samples[0][3]>=3
        assert all(120<ms<400 and 0<count<32 for age,ms,count,packets in samples)
        assert all(a[0]<b[0] and a[3]<=b[3] for a,b in zip(samples,samples[1:]))
        recovery=record['restored']
        assert ast.literal_eval(re.search(r' restored (\{.*\})',text)[1])==recovery
        assert 0<recovery['peakMoves']<=96 and 0<=recovery['savedMoves']<32
        assert 0<=recovery['settleMs']<=3600 and recovery['travelCm']>=210 and recovery['goalErrorCm']<=90
        assert len(recovery['clientErrorsCm'])==2 and max(recovery['clientErrorsCm'])<=8
        stop=[sample for sample in recovery['approach'] if sample[0]>=recovery['stableFrom']]
        assert stop[0][0]==recovery['stableFrom'] and stop[-1][0]-stop[0][0]>=.1199
        assert all(max(frame[1:4])<=10 and max(frame[4:])<=8 for frame in stop)
        assert len(recovery['holdErrorsCm'])>3 and all(len(frame)==2 and 0<=min(frame)<=max(frame)<=8
            for frame in recovery['holdErrorsCm'])
        assert recovery['strikes']==row['hits'] and recovery['starts']==row['starts']
        if saturation:
            assert 'CreateSavedMove: Hit limit of 96' in text
            assert row['firstHit']>2.4 and row['enhanced']>2.4
        if 'CreateSavedMove: Hit limit' in text:
            assert i==2 and recovery['peakMoves']>=90
            assert 'CreateSavedMove: Hit limit' not in text.split(' fresh {',1)[1]
            assert 'CreateSavedMove: Hit limit' not in text.split('P20 DELAY LINK ('+str(row['uplink'])+',',1)[0]
    return data


def delayed(report):
    return verify_delay(report.out,report.inspect('Delayed','PHASE20 DELAY PASS 3/3',3,59))


def move_recovery(report):
    log=report.inspect('Saturation','PHASE20 MOVEMENT RECOVERY PASS 1/1',1,20)
    return verify_delay(report.out,log,True)['saturation20']


def verify_weak(out,log):
    assert not re.search(BAD,log)
    assert not any(s in log for s in ('CreateSavedMove: Hit limit','when no more RPCs are allowed',
                                      'Reliable buffer overflow','Connection TIMED OUT','Network Failure:'))
    record=json.loads((out/'WeakNetReport.json').read_text(encoding='utf8'))
    runs=record['cases']
    summary=record['summary']
    checks=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
    assert 'Buffered timeout ' not in log
    for name,n in (('combo20',1),('repeat20',5)):
        section=log.split('LogPython: CASE '+name)[1].split('MOBA3 PIE FINISHED')[0]
        allowed=admissions(section)
        assert [v[0] for v in allowed]==['Ability.Attack.Basic','Ability.Skill.Q','Ability.Attack.Basic',
                                         'Ability.Skill.E','Ability.Attack.Basic']*n,allowed
        assert re.findall(r'Buffered ready (\S+) contact=([\d.]+)',section)==[v[:2] for v in allowed]
    assert len(runs)==len(checks)==log.count('MOBA3 PIE FINISHED')==9
    assert checks==[v['passed'] for v in runs.values()]
    assert sum(checks)==log.count('MOBA3 CHECK PASS')==summary['checks']>=226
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
        verify_chain(item)
    assert log.count('CHECK PASS native montage delegates confirm one real start per action')==6
    late=runs['expire20']['lateAck']
    assert late['starts'].get('AM12_LiuEr_Leap')==1 and late['hits']==[135]
    peer=log.split("CHECK PASS predicted heavy attack starts locally")[-1].split('MOBA3 PIE FINISHED')[0]
    assert re.search(r'P16 confirmed stage AM12_LiuEr_Leap at [\d.]+ key=\d+ predicted=\d+ current=-1\b',peer)
    assert .14<=runs['expire20']['expiry']['visibleSeconds']<=.31
    assert runs['soldiers20']['vault']['errorCm']<6 and runs['soldiers20']['vault']['hits'].count(260)==1
    assert runs['heal20']['recovery']['bothClearedMs']<=1600
    assert max(runs['heal20']['cooldown']['samples'])<=45 and runs['heal20']['cooldown']['duration']==45
    assert runs['stock20']['stock']['periods']==[12,12,16] and runs['stock20']['stock']['rivalTime']==0
    assert max(runs['tide20']['rewind']['positionErrorsCm'])<45
    assert len(runs['tide20']['pierceDamage'])==3
    tide=log.split("LogPython: CASE tide20")[1].split('MOBA3 PIE FINISHED')[0]
    actions=runs['tide20']['actionStarts']
    assert actions=={k:dict(Spear=1,Traverse=2,Blade=1,Domain=2,Rewind=2) for k in ('owner','authority')}
    assert ast.literal_eval(re.search(r'P20 tide20 [\d.]+ actionStarts (\{.*\})',tide)[1])==actions
    for side in actions:
        assert tide.count('CHECK PASS Hainuo stages start once per cast on '+side)==1
    for stage in ('Traverse','Domain'):
        clip='AM12_Hainuo_'+stage
        predicted=re.findall(r'P16 predicted stage '+clip+r' key=(\d+) instance=(\d+)',tide)
        confirmed=re.findall(r'P16 confirmed stage '+clip+r' at [\d.]+ key=(\d+) predicted=(\d+) current=-?\d+',tide)
        assert len(set(predicted))==len(predicted)==2 and predicted==confirmed
        assert tide.count('Authoritative montage contact '+clip)==2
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
    log=report.inspect('Weak','PHASE20 WEAK PASS',9,226)
    data=verify_weak(report.out,log)
    build_trace(report.out,data)
    report.frames['Weak']=[report.out/(key+'.png') for key in data['frames']]
    return data

if __name__=='__main__':
    from pathlib import Path
    path=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'Saved/Phase20_Verification/Weak.log'
    if '--saturation' in sys.argv:
        print('PHASE20 MOVEMENT VERIFIED',list(verify_delay(path.parent,read_log(path),True)))
        sys.exit(0)
    if '--delay' in sys.argv:
        print('PHASE20 DELAY VERIFIED',list(verify_delay(path.parent,read_log(path))))
        sys.exit(0)
    evidence=verify_weak(path.parent,read_log(path))
    build_trace(path.parent,evidence,path.name)
    print(evidence['summary'])
