"""Scan project runtime sources. Fail on forbidden APIs, reverse dependencies or reliable calls reachable from tick."""
import re,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root/'Saved'/('Phase'+sys.argv[1]+'_Verification')
errors=[]
calls={}
rpcs=set()
for f in sorted((root/'Source/MobaDemo').rglob('*')):
    if f.suffix not in ['.cpp','.h']:continue
    code=re.sub(r'//[^\n]*|/\*.*?\*/','',f.read_text(encoding='utf-8-sig'),flags=re.S)
    forbidden=r'\b(ConstructorHelpers|SNew|RebuildWidget|NetMulticast|DynamicAbilityTags|AbilityTags)\b|\bNetUpdateFrequency\s*='
    for m in re.finditer(forbidden,code):
        errors.append(f'{f.name}: {m.group()}')
    if f.stem in ['MobaAttributeSet','MobaGameplayAbility'] and re.search(r'#include .*(HeroCharacter|MinionCharacter|TurretActor|PlayerController|NeutralCamp)',code):
        errors.append('Reverse include '+f.name)
    rpcs.update(re.findall(r'UFUNCTION\s*\([^)]*\bReliable\b[^)]*\)\s*(?:virtual\s+)?void\s+(\w+)',code))
    for fn in re.finditer(r'\w+::(\w+)\s*\([^{};]*\)\s*(?:const\s*)?\{',code):
        i=fn.end()
        depth=1
        while i<len(code) and depth:
            depth+=(code[i]=='{')-(code[i]=='}')
            i+=1
        calls.setdefault(fn[1],set()).update(re.findall(r'\b(\w+)\s*\(',code[fn.end():i]))
visited=set()
def visit(name):
    if name in visited:return
    visited.add(name)
    for callee in calls.get(name,()):visit(callee)
for name in calls:
    if 'Tick' in name:visit(name)
errors.extend('Tick -> '+name for name in visited&rpcs)
report=['Reliable RPCs '+str(sorted(rpcs)),'Tick roots '+str(sorted(n for n in calls if 'Tick' in n)), 'Runtime checks: ConstructorHelpers / SNew / RebuildWidget / NetMulticast / deprecated APIs / reverse includes / Tick -> Reliable',*errors, 'Violations = '+str(len(errors))]
(out/'Audit.txt').write_text('\n'.join(report),encoding='utf8')
print(*report,sep='\n')
sys.exit(bool(errors))
