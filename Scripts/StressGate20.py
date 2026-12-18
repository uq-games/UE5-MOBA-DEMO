"""Rebuild the optional long combo stress report from each native event and client trace."""
import ast
import hashlib
import json
import re
from pathlib import Path
import sys

from MobaGate import BAD, ROOT, read_log
from WeakGate20 import admissions, verify_chain


def verify(path):
    log=read_log(path)
    assert not re.search(BAD,log) and 'PHASE20 STRESS PASS 6/6' in log
    for error in ('Buffered timeout ', 'when no more RPCs are allowed','CreateSavedMove: Hit limit',
                  'Reliable buffer overflow','Connection TIMED OUT','Network Failure:'):
        assert error not in log,error
    blocks=log.split('LogPython: CASE repeat20')[1:]
    assert len(blocks)==6 and log.count('MOBA3 PIE FINISHED')==6
    gaps=[]
    confirms=[]
    sent=lost=0
    trials=[]
    for n,block in enumerate(blocks,1):
        assert block.count('MOBA3 CHECK PASS')==51 and 'MOBA3 PIE FINISHED (51, 0)' in block
        def evidence(name):
            return ast.literal_eval(re.search(re.escape('CHECK PASS '+name)+r' (\{.*\})',block)[1])
        initial=evidence('native packet simulation on four outgoing connections')
        network=evidence('all four connections exchange real gameplay traffic')
        assert initial.keys()==network.keys()=={'BlueToServer','RedToServer','ServerToBlue','ServerToRed'}
        for key,state in initial.items():
            assert [state[k] for k in ('lag','variance','loss','other')]==[90,15,2,0]
            link=network[key]
            assert link['rttSamplesMs'] and min(link['outPackets'],link['inPackets'])>0
            sent+=link['outPackets']
            lost+=link['outLost']
        allowed=admissions(block)
        ready=re.findall(r'Buffered ready (\S+) contact=([\d.]+) wait=(-?[\d.]+)',block)
        assert [v[:2] for v in ready]==[v[:2] for v in allowed]
        assert [v[0] for v in allowed]==['Ability.Attack.Basic','Ability.Skill.Q','Ability.Attack.Basic',
                                       'Ability.Skill.E','Ability.Attack.Basic']*5
        timings=[]
        for a,r in zip(allowed,ready):
            assert float(r[-1])<=float(a[-1])+.0001
            confirms.append(float(r[-1]))
            timings.append(dict(input=a[0],predictedContact=float(a[1]),lead=float(a[2]),
                                rtt=float(a[3]),budget=float(a[4]),wait=float(r[-1])))
        chains=[ast.literal_eval(v) for v in re.findall(r'P20 repeat20 [\d.]+ combo\d+ (\{.*\})',block)]
        assert len(chains)==5 and block.count('CHECK PASS same final victim HP on authority and both clients')==5
        for c in chains:
            verify_chain(c)
            gaps.extend(c['gaps'])
        trials.append(dict(world=n,links=network,combos=chains,buffered=timings))
    assert len(gaps)==150 and len(confirms)==150 and .0<min(gaps)<=max(gaps)<.95 and 0<lost<sent
    summary=dict(worlds=len(blocks),checks=306,combos=30,inputs=180,hits=180,
                 outPackets=sent,outLost=lost,lossPct=round(100*lost/sent,3),
                 maxGapSeconds=max(gaps),maxWaitSeconds=max(confirms),
                 waitsOver550ms=sum(wait>.55 for wait in confirms))
    data=dict(summary=summary,cases=trials,sha256=hashlib.sha256(path.read_bytes()).hexdigest())
    (path.parent/'ChainStress.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf8')
    return data


def stress(report):
    report.inspect('Stress','PHASE20 STRESS PASS 6/6',6,306)
    return verify(report.out/'Stress.log')


if __name__=='__main__':
    path=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'Saved/Phase20_Verification/Stress.log'
    print('PHASE20 STRESS VERIFIED',verify(path)['summary'])
