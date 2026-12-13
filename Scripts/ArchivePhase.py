"""Extract the last run of each required PIE scenario, preserving original output."""
from pathlib import Path
import re,shutil,sys
root=Path(__file__).resolve().parents[1]
phase=sys.argv[1]
out=root/'Saved'/f'Phase{phase}_Verification'
log=(out/'PIE.log').read_text(encoding='utf8',errors='replace')
if phase=='VFX' and len(sys.argv)==2:
    assembly=(out/'AssetAssembly.log').read_text(encoding='utf8',errors='replace')
    assert 'PHASE8 READY 28 styles' in assembly or 'FX READY 18 styles' in assembly
    assert not re.search(r'Failed to compile Material .*CombatFX|LogBlueprint: Error|LogLinker: Warning:.*?/Game/Blueprints/',log)
    assert not re.search(r'C4996|deprecated|error [A-Z]+\d+', (out/'EditorBuild.log').read_text(encoding='utf8',errors='replace'),re.I)
    for name,minimum in dict(forms=24,vault=12,field=18,rush=33,tower7=12,home=10,planes=16,army=16).items():
        case=log.rsplit('LogPython: CASE '+name+'\n',1)[-1].split('LogPython: CASE ')[0]
        assert 'FX SEEN '+name in case and 'PASS FX no visuals on dedicated server' in case
        assert 'PASS FX transient impacts retired' in case
        sys.argv.append(name+'='+str(minimum+4))
    photos=set(re.findall(r'Tracing Screenshot "(\w+)" taken',log))
    assert {'Moba7Domain','Moba7Rewind','Moba7Clones','Moba7Signal'}<=photos
    sys.argv.extend(name+'.png' for name in sorted(photos))
if phase=='7' and len(sys.argv)==2:
    assembly=(out/'AssetAssembly.log').read_text(encoding='utf8',errors='replace')
    assert 'ASSEMBLY COMPLETE HeroCatalog=3' in assembly
    assert 'PHASE7 RELOAD HeroCatalog 3 / startup 15 / GCN 6 / required references OK' in log
    assert not re.search(r'LogBlueprint: Error|LogLinker: Warning:.*?/Game/Blueprints/',log)
    assert not re.search(r'C4996|deprecated|error [A-Z]+\d+', (out/'EditorBuild.log').read_text(encoding='utf8',errors='replace'),re.I)
    sys.argv.extend('energy=19 vault=11 rush=31 home=10 fate=14 forms=23 caps=10 tower7=12 planes=16 army=16 field=16 tempo=11 rewards=13 vision=42 economy=30 rematch=48'.split())
    sys.argv.extend(name+'.png' for name in sorted(set(re.findall(r'Tracing Screenshot "(\w+)" taken',log))))
if '--veil-review' in sys.argv:
    sys.argv.remove('--veil-review')
    review=(out/'VeilReview.log').read_text(encoding='utf8',errors='replace')
    assert all('Moba veil '+feature+' enabled' in review for feature in ['Clothing','MorphTargets'])
    assert not re.search(r'M_BushVeil.*missing usage flag',review)
    for name in ['rematch','duel','vision']:
        assert 'LogPython: CASE '+name+'\n' in review
    log+='\n'+review
if '--mech-review' in sys.argv:
    sys.argv.remove('--mech-review')
    review=(out/'MechReview.log').read_text(encoding='utf8',errors='replace')
    assert not re.search('missing usage flag.*Quaternius',review)
    log+='\n'+review
assert 'Result: Succeeded' in (out/'EditorBuild.log').read_text(encoding='utf8',errors='replace')
assert (out/'Audit.txt').read_text(encoding='utf8').endswith('Violations = 0')
assert not re.search('Fatal error:|Ensure condition failed',log)
lines=[]
for arg in sys.argv[2:]:
    if arg.endswith('.png'):
        assert f'"{arg[:-4]}" taken' in log,arg
        shutil.copy2(root/'Saved/Screenshots/WindowsEditor'/arg,out/arg)
        continue
    name,minimum=arg.split('=')
    case=log.rsplit('LogPython: CASE '+name+'\n',1)
    assert len(case)==2,name
    session=case[1].split('LogPython: CASE ')[0]
    checks=[line.split('CHECK ',1)[1] for line in session.splitlines() if 'MOBA3 CHECK ' in line]
    assert len(checks)>=int(minimum) and all(c.startswith('PASS ') for c in checks),name
    assert 'MOBA3 PIE FINISHED ('+str(len(checks))+', 0)' in session,name
    lines.extend([f'{name} ({len(checks)})',*checks,''])
(out/'FinalChecks.txt').write_text('\n'.join(lines),encoding='utf8')
print(sum(1 for l in lines if l.startswith('PASS ')), 'passed')
