"""Full visual assertions, reusable by later releases."""
from MobaGate import full_hd
import re,hashlib,json

def visual(report,key='Visual',earlier=False):
    marker='PHASE19 VISUAL PASS 24/24'
    if earlier:
        log=report.inspect(key,marker)
        checks=re.findall(r'MOBA3 PIE FINISHED \((\d+), 0\)',log)
        assert len(checks)==log.count('MOBA3 PIE FINISHED')==3
        assert sum(map(int,checks))==log.count('MOBA3 CHECK PASS')==123
    else:
        log=report.inspect(key,marker,3,129)
        assert log.count('CHECK PASS hero plate clears scoreboard')==3
        assert log.count('CHECK PASS portrait plate remains centered')==3
    if report.phase==19:
        root=report.out/key
    else:
        root=report.out.parent/f'Phase{report.phase}_Regression19'
    core=report.images(key,19,24,root)
    details=report.frames[key+'Extra']=sorted((root/'Details').glob('P19D_*.png'))
    assert len(details)==14
    data=json.loads((root/'Visual19.json').read_text(encoding='utf8'))
    assert len(data['frames'])==38 and len(data['compressed'])==16
    assert sum(d['contact'] is not None for d in data['compressed'].values())==14
    for name,v in data['compressed'].items():
        assert (.038 if 'Milady' in name else .036)<=v['blend_in']<=.044
        assert v['contact'] is None or abs(v['contact']-v['goal'])<=.0001
    for p in core+details:
        full_hd(p)
        assert f' FRAME {p.stem} 1920x1080' in log,p
        record=data['frames'][p.stem[4:] if p in core else p.stem[3:]]
        assert hashlib.sha256(p.read_bytes()).hexdigest()==record['sha256'],p
    assert log.count('CHECK PASS dedicated zero FX audio UI')==44
    for v in data['compressed'].values():
        assert v['compressed'] and v['error_ms']<15 and v['max_grip']<15
    frames=data['frames']
    lit,full=[frames[k]['layers']['Field'] for k in ('22_Frenzy','23_Field')]
    assert lit['Violet']>=16 and full['Violet']>lit['Violet'],(lit,full)
    for v in (lit,full):
        assert v['GoldRing']==1 and v['IonRing']==2 and v['Iris']==1
    early,late=[frames[k]['layers']['Implode'] for k in ('24_Implode','D_Release')]
    assert early['Singularity']==1 and not early.get('Pulse')
    assert not late.get('Singularity') and late['Pulse']==1 and late['Forks']>=54
    assert 2.8<frames['24_Implode']['at']-frames['22_Frenzy']['at']<3.2
    groups=data['measures']
    peaks=[x for group in groups.values() for x in group['peaks']]
    assert {x['key'] for x in peaks}==set(data['compressed']) and all(x['ms']<15 for x in peaks)
    for hero in ('ocean19','queen19'):
        for role in ('owner','observer'):
            m=groups[hero]['grip'][role]
            assert 0<m['max_grip']<15 and .5<m['min_finger']<=m['max_finger']<7 and m['frames']>200
    for hero in ['ocean19','swing19']:
        m=groups[hero]
        assert 124==m['hits']['Hit'] and 179.8==m['hits']['HeavyHit']
        flights=sum(p['key'].endswith('_Traverse') for p in m['peaks']) if hero=='ocean19' else 2
        assert len(m['echoes'])==3*flights and 0<max(m['echoes'].values())<=.35
    return data


def visual_lifecycle(report):
    """Require both player views, closed channels and actual first-use decal control frames."""
    import sys,subprocess
    from MobaGate import ROOT
    lifetime=report.inspect('Lifetime','PHASE19 WEAPON LIFETIME PASS',2,52)
    for label in ('no leaked parts','local unaffected','respawned channel','local outside'):
        assert lifetime.count(label+' weapons per hero')==3,label
    for label in ('dead owner','dead observer','owner after respawn','rival after respawn'):
        assert label+' weapons per hero' in lifetime,label
    assert lifetime.count('CHECK PASS no combat leftovers in new match')==2
    assert lifetime.count('CHECK PASS dedicated zero FX audio UI')==7
    assert 'P19 BURST hits=12 feedback=[(12, 12), (12, 12)]' in lifetime
    assert 'when no more RPCs are allowed' not in lifetime
    assert lifetime.count('burst keeps separate values')==2
    base=report.out if report.phase==19 else report.out.parent/f'Phase{report.phase}_Regression19'
    assert 'CHECK PASS hero plate clears scoreboard opponent' in lifetime
    assert 'CHECK PASS plate moves to the side of the head' in lifetime
    report.images('Lifetime','19X',2,base/'Lifetime')
    contact=report.inspect('Contact','HIT DECALS PASS',1,22)
    for label in ('original visible decal','original particles'):
        for role in ('attacker','victim'):
            assert contact.count(label+' '+role)==3
    report.images('Contact','HI',24,report.out.parent/f'Phase{report.phase}_RegressionHit')
    subprocess.run([sys.executable,str(ROOT/'Scripts/VerifyHitDecals.py'),str(report.out/'Contact.log')],check=True)
