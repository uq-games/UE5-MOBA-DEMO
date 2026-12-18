"""Reconcile the six repeated DS lane runs and both focused camp controls."""
import ast
import hashlib
import json
from pathlib import Path
import re
import sys

from MobaGate import BAD, ROOT, full_hd, read_log


def verify(log_path):
    log=read_log(log_path)
    assert not re.search(BAD,log) and 'when no more RPCs are allowed' not in log
    assert 'PHASE20 LANE PASS 6/6' in log
    assert log.count('MOBA3 PIE FINISHED')==8
    checks=list(map(int,re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)))
    assert checks==[9,10]+[15]*6 and sum(checks)==log.count('MOBA3 CHECK PASS')
    assert re.findall(r'LogPython: CASE (\w+)',log)==['neutral20','assist20']+['lane17']*6
    assert log.count('CHECK PASS unmarked camp does not pull the wave off lane')==2
    assert log.count('CHECK PASS explicit E mark still redirects both mechs to the camp')==1
    assert log.count('CHECK PASS mechs assist their hero at an engaged camp')==1
    assert log.count('CHECK PASS no stalls or retreats after wave clear []')==6
    result=[]
    for i,run in enumerate(log.split('LogPython: CASE lane17')[1:],1):
        assert 'P17 LIVING STRIKE BP_Turret_Red' in run and 'P17 LIVING STRIKE BP_Nexus_Red' in run
        assert 'CHECK PASS tower then nexus' in run
        raw={k:ast.literal_eval(v) for k,v in re.findall(r'P17 HANDOFF (\S+) [^ ]+ (.*)',run)}
        decisions={k:ast.literal_eval(v) for k,v in re.findall(r'P17 TARGET (\S+) (.*)',run)}
        lane={k:ast.literal_eval(v) for k,v in re.findall(r'P17 LANE (\S+) (.*)',run)}
        assert len(raw)==2 and raw.keys()==decisions.keys() and len(lane)==5
        for actor,trace in raw.items():
            assert trace[0][4:6]==(1,1) and all(v[4]==v[5] for v in trace)
            # samples is seeded before entering the loop, then both lists
            # record the same t=0 tick. Check the seed and every paired tick.
            assert len(trace)>=10 and trace[0][:2]==(0.,lane[actor][0])
            assert [v[1] for v in trace]==lane[actor][1:1+len(trace)]
            assert all('Neutral' not in target[-1] for target in decisions[actor])
            first=next(v for v in trace if not v[4])
            moving=next(v for v in trace if v[3]>0 and not v[4])
            # The first ten-sample check in lane17 includes the post-wave-clear
            # starting position. The original gate uses floating point positions.
            assert first[0]<=moving[0] and trace[9][1]-lane[actor][0]>=20
            result.append(dict(run=i,actor=actor,firstFree=first[0],firstMoving=moving[0],
                               tenthSampleCm=trace[9][1]-lane[actor][0],targets=decisions[actor]))
    assert len(result)==12
    out=log_path.parent
    frames={}
    for image in sorted((out/'LaneHandoff').glob('P20_Lane*_*.png')):
        full_hd(image)
        assert f' FRAME {image.stem} 1920x1080' in log
        assert -2<=log_path.stat().st_mtime-image.stat().st_mtime<900
        frames[image.name]=hashlib.sha256(image.read_bytes()).hexdigest()
    assert len(frames)==12
    summary=dict(runs=8,checks=sum(checks),mechs=len(result),
                 minProgressCm=min(r['tenthSampleCm'] for r in result),
                 maxObservedWakeToMove=round(max(r['firstMoving']-r['firstFree'] for r in result),3))
    data=dict(summary=summary,mechs=result,frames=frames)
    (out/'LaneReport.json').write_text(json.dumps(data,indent=2)+'\n',encoding='utf8')
    return data


def lane(report):
    report.inspect('Lane','PHASE20 LANE PASS 6/6',8,109)
    data=verify(report.out/'Lane.log')
    report.images('Lane',20,12,report.out/'LaneHandoff')
    return data


if __name__=='__main__':
    path=Path(sys.argv[1]) if len(sys.argv)>1 else ROOT/'Saved/Phase20_Verification/Lane.log'
    print('PHASE20 LANE VERIFIED',verify(path)['summary'])
