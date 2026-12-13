"""Scan project runtime sources. Fail on forbidden APIs, reverse dependencies or reliable calls reachable from tick."""
import re,sys
from pathlib import Path
root=Path(__file__).resolve().parents[1]
out=root/'Saved'/('Phase'+sys.argv[1]+'_Verification')
errors=[]
calls={}
rpcs=set()
for f in sorted((root/'Source').rglob('*')):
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
if sys.argv[1] in ('7','VFX','8_VFX','9'):
    # Match a reflected field to its declaring class, including headers with several UCLASS blocks.
    src=root/'Source'
    runtime='\n'.join(f.read_text(encoding='utf-8-sig') for f in src.rglob('*.cpp'))
    for f in src.rglob('*.h'):
        header=re.sub(r'//[^\n]*|/\*.*?\*/','',f.read_text(encoding='utf-8-sig'),flags=re.S)
        for m in re.finditer(r'UPROPERTY\s*\((.*?)\)\s*([^;]+);',header,re.S):
            flags,decl=m.groups()
            if re.search(r'\b[UA]\w+\s*\*',decl):
                errors.append(f'{f.name} raw UObject property: {decl.strip()}')
            if not re.search(r'\bReplicated(?:Using)?\b',flags):continue
            owner=re.findall(r'\bclass\s+(?:\w+_API\s+)?(\w+)\s*(?:final\s*)?:',header[:m.start()])[-1]
            field=decl.split('=')[0].strip().split()[-1]
            if not re.search(r'\bDOREPLIFETIME\w*\(\s*'+owner+r'\s*,\s*'+field+r'\b',runtime):
                errors.append('Missing replication registration '+owner+'::'+field)
    for f in src.rglob('*.cpp'):
        body=f.read_text(encoding='utf-8-sig')
        if 'DOREPLIFETIME' in body and 'Net/UnrealNetwork.h' not in body:
            errors.append('Missing replication header '+f.name)
if sys.argv[1]=='9':
    ai=(src/'MobaDemo/Private/AI/MobaHeroAIController.cpp').read_text(encoding='utf8')
    for unit in ('Candidate','Building'):
        gate='UMobaVisionSubsystem::CanSee(Self, '+unit+')'
        access=unit+'->'
        scan=ai.split('auto* '+unit+' = *It;',1)[-1]
        if gate not in scan or scan.find(gate)>scan.find(access):
            errors.append('AI reads '+unit+' before visibility')
    if 'UMobaVisionSubsystem::CanSee(GetPawn(), Candidate)' not in ai or 'MoveToActor(' in ai:
        errors.append('AI does not revalidate aim or tracks hidden targets')
    for path in src.rglob('*.h'):
        if re.search(r'TObjectPtr<[^>]*USoundBase>\s+(ActivationSound|ImpactSound|DeathSound|DestructionSound|HitSound)',path.read_text(encoding='utf-8-sig')):
            errors.append('Hard combat sound reference '+path.name)
visited=set()
def visit(name):
    if name in visited:return
    visited.add(name)
    for callee in calls.get(name,()):visit(callee)
for name in calls:
    if 'Tick' in name:visit(name)
errors.extend('Tick -> '+name for name in visited&rpcs)
report=(['Reflected UObject fields / DOREPLIFETIME registrations / replication includes'] if sys.argv[1] in ('7','VFX','8_VFX','9') else [])+['Reliable RPCs '+str(sorted(rpcs)),'Tick roots '+str(sorted(n for n in calls if 'Tick' in n)), 'Project checks: ConstructorHelpers / SNew / RebuildWidget / NetMulticast / deprecated APIs / reverse includes / Tick -> Reliable',*errors, 'Violations = '+str(len(errors))]
if sys.argv[1]=='9':report.insert(1,'AI visibility guards, aim revalidation, location-only paths, soft combat sounds')
(out/'Audit.txt').write_text('\n'.join(report),encoding='utf8')
print(*report,sep='\n')
sys.exit(bool(errors))
