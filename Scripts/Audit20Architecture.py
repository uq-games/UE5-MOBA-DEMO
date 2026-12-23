"""Static cross-check for both project modules, in addition to AuditPhase.py 9.

Only reads source and project settings. This is a conservative text inventory, not
a UHT replacement. The source review and in-engine lifetime checks remain required.
"""
from collections import Counter, defaultdict
import hashlib
import json
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
OUT = ROOT / 'Saved/Phase20_Verification'
MODULES = ('MobaDemo', 'MobaTools')
ADD = r'\.(Add(?:UObject|UniqueDynamic|Dynamic|Raw|WeakLambda|Lambda|SP|Static))\s*\('
REMOVE = r'\.(Remove(?:Dynamic|All)?)\s*\('
HERO = r'(?i)liuer|hainuo|milady'


def sources():
    paths = sorted(p for p in (ROOT / 'Source').rglob('*')
                   if p.suffix in ('.cpp', '.h', '.inl', '.cs'))
    return {p.relative_to(ROOT).as_posix(): p.read_text(encoding='utf-8-sig') for p in paths}


def stripped(text):
    return re.sub(r'//[^\n]*|/\*.*?\*/', lambda m: '\n' * m[0].count('\n'), text, flags=re.S)


def lineno(text, index):
    return text.count('\n', 0, index) + 1


def function(text, offset):
    names = re.findall(r'^\S[^\n;{}]*?\b(\w+::\w+)\s*\(', text[:offset], re.M)
    if not names:
        inline = re.findall(r'void (StartupModule|ShutdownModule)\(\) override', text[:offset])
        return inline[-1] if inline else '(file)'
    return names[-1]


def receiver(text, offset):
    # The event may follow a chained ASC accessor split over several lines.
    head = text[:offset].rstrip()
    if head.endswith(')'):
        depth = 0
        for i in range(len(head)-1, -1, -1):
            depth += (head[i] == ')') - (head[i] == '(')
            if not depth:
                head = head[:i].rstrip()
                break
    return re.search(r'(\w+)$', head)[1]


def delegates(code, path, errors):
    removals = defaultdict(list)
    for m in re.finditer(REMOVE, code):
        removals[receiver(code, m.start())].append(m.start())
    for m in re.finditer(r'->UnregisterGameplayTagEvent\(', code):
        removals['RegisterGameplayTagEvent'].append(m.start())
    pairs = []
    for m in re.finditer(ADD, code):
        event = receiver(code, m.start())
        line = lineno(code, m.start())
        matching = removals[event]
        call = code[m.end():].split(';', 1)[0]
        handler = re.search(r'&(\w+::\w+)', call)
        handler = handler[1] if handler else ''
        subject = ''
        if event in ('RegisterGameplayTagEvent', 'GetGameplayAttributeValueChangeDelegate'):
            # A different attribute or handle in the same widget cannot clear this one.
            before = code[code.rfind(';', 0, m.start())+1:m.start()]
            api = before[before.rfind(event):]
            assign = re.search(r'\b(\w+)\s*=\s*\w+->'+event, before)
            if event == 'RegisterGameplayTagEvent':
                subject = re.sub(r'\s+', '', api)[len(event)+1:-1]
                matching = [i for i in matching if assign and
                            re.sub(r'\s+', '', code[i:].split(';', 1)[0]) ==
                            f'->UnregisterGameplayTagEvent({assign[1]},{subject})']
            elif 'UMobaAttributeSet::' in api:
                subject = re.search(r'UMobaAttributeSet::(\w+)', api)[1]
                matching = [i for i in matching if '::'+subject+'(' in code[code.rfind(event, 0, i):i]]
                if assign:
                    matching = [i for i in matching if code[i:].startswith(f'.Remove({assign[1]})')]
            else:
                subject = 'attribute loop'
        if handler and 'Dynamic' in m[1]:
            matching = [i for i in matching if code[i:].startswith('.RemoveAll') or
                        handler in code[i:].split(';', 1)[0]]
        if path.endswith('/MobaHUDWidget.cpp') and event == 'OnClicked':
            bind = code[code.rfind(';', 0, m.start())+1:m.start()]
            widget = re.search(r'(?:GetWidgetFromName|FindPart)\((?:TEXT\()?"(\w+)"',bind)
            subject = widget[1] if widget else 'RematchButton'
            if not widget and 'RematchButton->' not in bind:
                matching = []
            matching = [i for i in matching if (f'FName("{subject}")' if widget else 'RematchButton->')
                        in code[code.rfind(';',0,i)+1:i]]
        if not matching:
            errors.append(f'{path}:{line} unpaired event {event} {handler}')
        pairs.append(dict(line=line, event=event, method=m[1], handler=handler,subject=subject,
                          bindIn=function(code, m.start()),
                          teardown=[dict(line=lineno(code, i), method=function(code, i)) for i in matching]))
    return pairs


def properties(text, path, errors):
    pattern = r'UPROPERTY\s*\(((?:[^()]|\([^()]*\))*)\)\s*([^;]+);'
    for m in re.finditer(pattern, text, re.S):
        flags, decl = m.groups()
        if re.search(r'\b[UA]\w+\s*\*', decl):
            errors.append(f'{path}:{lineno(text, m.start())} raw reflected reference')
        if not re.search(r'\bReplicated(?:Using)?\b', flags):
            continue
        owner = re.findall(r'\bclass\s+(?:\w+_API\s+)?(\w+)\s*(?:final\s*)?:', text[:m.start()])[-1]
        field = decl.split('=')[0].strip().split()[-1]
        notify = re.search(r'ReplicatedUsing\s*=\s*(\w+)', flags)
        yield owner, field, notify[1] if notify else '', lineno(text, m.start())


def analyse(raw):
    errors, files = [], {}
    deps = defaultdict(set)
    cross = {'h': Counter(), 'cpp': Counter()}
    headers = {Path(p).name: p for p in raw if p.endswith('.h')}
    regs, fields, calls, force = defaultdict(list), {}, [], []
    code = {p: stripped(t) for p, t in raw.items()}
    runtime = '\n'.join(t for p,t in code.items() if p.startswith('Source/MobaDemo/'))
    for name in MODULES:
        rule = code[f'Source/{name}/{name}.Build.cs']
        if name == 'MobaTools' and not all(f'"{dep}"' in rule for dep in ('MobaDemo','UnrealEd')):
            errors.append('missing editor dependencies')
    # The packaged smoke probe queries whether the editor module was loaded; it must never load it.
    scan = runtime.replace('FModuleManager::Get().IsModuleLoaded(TEXT("MobaTools"))', '')
    if re.search(r'\b(?:MobaTools|UnrealEd|BlueprintGraph|BehaviorTreeEditor|AnimGraph)\b', scan):
        errors.append('editor dependency in runtime')
    for target in ('Game', 'Server', 'Editor'):
        file = 'Source/MobaDemo' + (target if target!='Game' else '') + '.Target.cs'
        rule = code[file]
        if (not all(v in rule for v in ('TargetType.'+target,'BuildSettingsVersion.Latest',
                                        'EngineIncludeOrderVersion.Latest','"MobaDemo"')) or
                ('"MobaTools"' in rule) != (target == 'Editor')):
            errors.append('target dependency '+file)
    descriptor = json.loads((ROOT/'MobaDemo.uproject').read_text(encoding='utf-8-sig'))
    types = {m['Name']: m['Type'] for m in descriptor['Modules']}
    if types.get('MobaTools') != 'Editor' or types.get('MobaDemo') != 'Runtime':
        errors.append('module type')
    if any(p.get('TargetAllowList') != ['Editor'] for p in descriptor['Plugins']
           if p['Name'] in ('PythonScriptPlugin','EditorScriptingUtilities')):
        errors.append('unrestricted editor plugin')
    for path, text in code.items():
        parts = path.split('/')
        module = parts[1] if parts[1] in MODULES else 'Targets'
        kind = path.rsplit('.',1)[1]
        zone = parts[3] if len(parts)>4 else 'Root'
        includes = re.findall(r'^\s*#include\s*["<]([^">]+)[">]', text, re.M)
        if len(includes) != len(set(includes)):
            errors.append('duplicate include '+path)
        if any(h.endswith('.generated.h') for h in includes[:-1]):
            errors.append('generated header order '+path)
        if (zone in ('Framework','AI','AbilitySystem','Character') or '/Hero/Common/' in path) and re.search(HERO,text):
            errors.append('hero-specific policy '+path)
        if zone in ('AI','Framework') and re.search(r'\bAbility_Skill_[QWE]\b', text):
            errors.append('concrete skill slot in AI or Framework '+path)
        if zone in ('UI','AbilitySystem') and re.search(r'(?i)Hero/(?:liuer|hainuo|milady)/|[UA]Moba(?:LiuEr|Hainuo|Milady)', text):
            errors.append('hero type in shared logic '+path)
        # A staged server montage must have an explicit client prediction path too.
        if (module == 'MobaDemo' and kind == 'h' and
                re.search(r'\bBeginSequence\s*\([^)]*\)\s*override', text) and
                not re.search(r'\bUsesStagedMotion\s*\(\s*\)\s*const\s*override', text)):
            errors.append('missing staged prediction '+path)
        if module == 'MobaDemo' and re.search(r'\b(?:Blade|Beam)\s*\(', text):
            errors.append('legacy segmented effect '+path)
        if module == 'MobaDemo' and re.search(r'\bT(?:Strong)?ObjectPtr<\s*(?:class\s+)?USound',text):
            errors.append('hard sound reference '+path)
        for inc in includes:
            other = headers.get(inc.rsplit('/',1)[-1])
            if not other:
                continue
            deps[path].add(other)
            if module=='MobaDemo' and ('MobaTools/' in other or ('/Public/' in path and '/Private/' in other)):
                errors.append(f'reverse include {path} -> {other}')
            if module=='MobaDemo' and 'MobaDemo/' in other:
                to = other.split('/')[3] if len(other.split('/'))>4 else 'Root'
                if zone != to:
                    cross[kind][zone+' -> '+to] += 1
        for owner, field, notify, line in properties(text, path, errors):
            key = owner+'::'+field
            if key in fields or field == 'IncomingDamage':
                errors.append('invalid replicated field '+key)
            fields[key] = dict(owner=owner, field=field, notify=notify, header=path, line=line)
        for reg in re.finditer(r'\b(DOREPLIFETIME\w*)\s*\(([^)]+)\)',text):
            args=[a.strip() for a in reg[2].split(',')]
            regs['::'.join(args[:2])].append(dict(macro=reg[1],flags=args[2:],path=path,line=lineno(text,reg.start())))
        for rpc in re.finditer(r'UFUNCTION\s*\(([^()]*(?:Server|Client|NetMulticast)[^()]*)\)\s*void\s+(\w+)\(',text):
            owner = re.findall(r'\bclass\s+(?:\w+_API\s+)?(\w+)\s*(?:final\s*)?:',text[:rpc.start()])[-1]
            if owner not in ('AMobaPlayerController','AMobaMilady') or 'NetMulticast' in rpc[1]:
                errors.append('unexpected RPC owner '+owner)
            if runtime.count(owner+'::'+rpc[2]+'_Implementation(')!=1:
                errors.append('RPC implementation '+rpc[2])
            calls.append(dict(owner=owner,name=rpc[2],flags=rpc[1],path=path,line=lineno(text,rpc.start())))
        for update in re.finditer(r'\bForceNetUpdate\s*\(', text):
            force.append(dict(path=path,line=lineno(text,update.start()),method=function(text,update.start())))
        files[path] = dict(module=module,zone=zone,lines=len(raw[path].splitlines()),
                           sha256=hashlib.sha256(raw[path].encode()).hexdigest(),
                           includes=sorted(deps[path]),delegates=delegates(text,path,errors),
                           properties=text.count('UPROPERTY('),objects=text.count('TObjectPtr<'),
                           weak=text.count('TWeakObjectPtr<'),soft=text.count('TSoftObjectPtr<'))
    # Every reflected network field has one registration. Distinguish GAS RepNotify
    # from the manual call or explicit server action in ordinary actors/components.
    for key in sorted(set(fields) | set(regs)):
        if key not in fields or len(regs[key]) != 1:
            errors.append('registration count '+key)
            continue
        entry = fields[key]
        reg = regs[key][0]
        entry['registration'] = reg
        source = code[reg['path']]
        if '"Net/UnrealNetwork.h"' not in source:
            errors.append('network include '+key)
        if entry['notify']:
            name = entry['notify']
            if entry['owner']+'::'+name+'(' not in source:
                errors.append('notify definition '+key)
            if entry['owner']=='UMobaAttributeSet':
                if ('REPNOTIFY_Always' not in reg['flags'] or
                    'GAMEPLAYATTRIBUTE_REPNOTIFY(UMobaAttributeSet, '+entry['field']+',' not in source):
                    errors.append('GAS notification '+key)
                entry['handoff'] = 'GAS attribute'
            else:
                entry['serverSites'] = [lineno(source,m.start()) for m in re.finditer(r'(?<!:)\b'+name+r'\(',source)]
                if not entry['serverSites']:
                    errors.append('no local notify call '+key)
    for rpc in calls:
        sites=[]
        for path, text in code.items():
            if not path.endswith('.cpp'):
                continue
            for use in re.finditer(r'\b'+rpc['name']+r'\s*\(', text):
                method=function(text,use.start())
                sites.append(dict(path=path,line=lineno(text,use.start()),method=method))
                if 'Reliable' in rpc['flags'] and method.endswith(('::Tick','::PlayerTick','::TickComponent','::NativeTick')):
                    errors.append('reliable RPC in tick '+method)
        rpc['sites']=sites
    expected = {'UMobaAbilityCharges::State', 'UMobaAbilityCharges::Period', 'AMobaHeroCharacter::RecoveryClip',
                'AMobaHeroCharacter::ComboIndex', 'AMobaHainuo::Anchor', 'AMobaHainuoAnchor::RecordedTimestamp'}
    actual = {k for k,v in fields.items() if 'COND_OwnerOnly' in v.get('registration',{}).get('flags',[])}
    if expected!=actual:
        errors.append('owner conditions '+str(sorted(expected^actual)))
    if 'COND_InitialOnly' not in fields.get('AMobaMiladyDroneActor::FlightEnd',{}).get('registration',{}).get('flags',[]):
        errors.append('drone endpoint condition')
    for bind, release in [('AddTicker(', 'RemoveTicker('),('GetActionEventBindings()', 'RemoveBindingByHandle(')]:
        for path, text in code.items():
            if bind in text and release not in text:
                errors.append(f'{path} missing {release}')
    # Full header graph, including indirect chains.
    seen = set()

    def visit(path, stack):
        if path in stack:
            errors.append('include cycle '+' -> '.join(stack+[path]))
            return
        if path not in seen:
            for nxt in sorted(deps[path]):
                visit(nxt, stack+[path])
            seen.add(path)
    for file in headers.values():
        visit(file, [])
    totals = Counter()
    for path, file in files.items():
        if path.endswith('.cs'):
            totals['buildRules'] += 1
        else:
            totals[file['module']+'Files'] += 1
            totals[file['module']+'Lines'] += file['lines']
        for key in ('weak','soft','properties','objects'):
            totals[key] += file[key]
        totals['delegateSites'] += len(file['delegates'])
    totals.update(networkFields=len(fields),ownerOnly=len(actual),notifyFields=sum(bool(f['notify']) for f in fields.values()),
                  forceSites=len(force),rpcs=len(calls),reliable=sum('Reliable' in c['flags'] for c in calls))
    return dict(totals=dict(totals),files=files,crossLayerIncludes=cross,replication=fields,
                rpcs=calls,forceUpdates=force,violations=errors)


def run(save=False):
    result=analyse(sources())
    if save:
        OUT.mkdir(parents=True,exist_ok=True)
        (OUT/'Architecture.json').write_text(json.dumps(result,indent=2,ensure_ascii=False,sort_keys=True)+'\n',encoding='utf8')
    if result['violations']:
        raise ValueError('\n'.join(result['violations']))
    return result


def binding_proofs(out=OUT):
    """Verify normalized UE readbacks against the 1.0 asset set, even on a new checkout."""
    def proof(name):
        return json.loads((out/(name+'.json')).read_text(encoding='utf8'))

    def digest(data):
        canonical=json.dumps(data,sort_keys=True,ensure_ascii=False,separators=(',',':')).encode()
        return hashlib.sha256(canonical).hexdigest()

    bindings=proof('ArchitectureBindings')
    locks=proof('ActionLocks')
    profiles=proof('ReadbackHeroUI')
    # Ignore unrelated Marketplace BPs, but include all project native parents and all startup grants.
    project={k:bindings[k] for k in ('actions','roster','nativeParents')}
    expected=dict(project='55aedb3158eaa20b1268c614d069df16884abe1608c6924d7f5ab6b43f63bf7d',
                  actions='4369d13a297c695a8a88c24c792496539cd5fb7e45e12c3503742c84d7963b98',
                  display='01a4d4aaa1268f7e046cb33b9839d756c3c9e02f30eb84a7d31c3d713ae7b86c')
    fingerprints=dict(project=digest(project),actions=digest(locks),display=digest(profiles))
    if fingerprints!=expected:
        raise ValueError(f'Review changed 1.0 CDO/registry/UI data: {fingerprints}')
    if (out/'BoundHeroUI.json').exists():
        assert profiles==proof('BoundHeroUI')
    if (out/'ActionLocksBefore.json').exists():
        assert locks==proof('ActionLocksBefore')
    if (out/'BindingsBefore.json').exists():
        baseline=proof('BindingsBefore')
        assert all(value==baseline[k] for k,value in project.items())
    for hero in bindings['roster']:
        assert hero['abilities']==profiles[hero['id']]['abilities']
        assert all(k in locks for k in [hero['pawn'],*hero['abilities']])
    return dict(sha256=fingerprints,blueprints=bindings['blueprints'],types=len(bindings['nativeParents']),
                projectChildren=sum(map(len,bindings['nativeParents'].values())),locks=len(locks))


def controls():
    """Remove a real guard from an in-memory copy. No header, config or asset is edited."""
    changes = [
        ('MobaGA_Hainuo_W.h','bool UsesStagedMotion()', 'bool MissedPrediction()', 'missing staged prediction'),
        ('MobaGA_Hainuo_E.h','bool UsesStagedMotion()', 'bool MissedPrediction()', 'missing staged prediction'),
        ('MobaDemoServer.Target.cs','"MobaDemo"', '"MobaTools"','target dependency'),
        ('MobaDemo.Build.cs','"EnhancedInput"', '"UnrealEd"', 'editor dependency'),
        ('MobaPlayerController.cpp','#include ', '#include "Hero/LiuEr/MobaLiuErCharacter.h"\n#include ', 'hero-specific'),
        ('MobaHeroAIController.cpp','Use(Ability_Utility_Recall)', 'Use(Ability_Skill_E)', 'concrete skill slot'),
        ('MobaHUDWidget.cpp','#include ', '#include "Hero/Milady/MobaMiladyCharacter.h"\n#include ', 'hero type'),
        ('MobaHeroCharacter.h','#pragma once', '#pragma once\n#include "Framework/MobaCombatCursor.h"', 'reverse include'),
        ('MobaHeroCharacter.h','#pragma once', '#pragma once\n#include "Character/MobaHeroCharacter.h"', 'include cycle'),
        ('MobaHUDWidget.h','#pragma once', '#pragma once\nUPROPERTY() UWidget* Untracked;', 'raw reflected'),
        ('MobaBattleAudio.h','TSoftObjectPtr<', 'TObjectPtr<', 'hard sound'),
        ('MobaGameState.cpp','DOREPLIFETIME(AMobaGameState, BattleStart);', '', 'registration count'),
        ('MobaGameState.cpp','::OnRep_MatchResult()', '::LostNotification()', 'notify definition'),
        ('MobaHeroCharacter.cpp','OnRep_PendingHeal();', 'LostNotification();', 'no local notify call'),
        ('MobaAttributeSet.cpp','REPNOTIFY_Always', 'REPNOTIFY_OnChanged', 'GAS notification'),
        ('MobaAbilityCharges.cpp','Period, COND_OwnerOnly', 'Period, COND_None','owner conditions'),
        ('MobaMiladyDroneActor.cpp','COND_InitialOnly', 'COND_None', 'drone endpoint'),
        ('MobaNeutralAIController.cpp','OnUnitDamaged.RemoveAll(', 'OnUnitDamaged.Missing(', 'unpaired event'),
        ('MobaCharacterBase.cpp','UnregisterGameplayTagEvent(AirborneHandle', 'Missing(AirborneHandle', 'unpaired event'),
        ('MobaTargetedMontageAbility.cpp','OnCancelled.RemoveDynamic(', 'OnCancelled.Missing(', 'unpaired event'),
        ('MobaHUDWidget.cpp','OnPossessedPawnChanged.RemoveDynamic(', 'OnPossessedPawnChanged.Missing(', 'unpaired event'),
        ('MobaHealthBarWidget.cpp','OnPatienceChanged.RemoveAll(', 'OnPatienceChanged.Missing(', 'unpaired event'),
        ('MobaHealthBarWidget.cpp','OnPendingHealChanged.RemoveAll(', 'OnPendingHealChanged.Missing(', 'unpaired event'),
        ('MobaHealthBarWidget.cpp','.Remove(MaxHealthChangedHandle)', '.Remove(HealthChangedHandle)', 'unpaired event'),
        ('MobaHealthBarWidget.cpp','GetEnergyAttribute()).RemoveAll', 'GetShieldAttribute()).RemoveAll', 'unpaired event'),
        ('MobaHUDWidget.cpp','FName("ShopButton")', 'FName("SoloButton")', 'unpaired event'),
        ('MobaCharacterBase.cpp','UnregisterGameplayTagEvent(BushHandle,', 'UnregisterGameplayTagEvent(AirborneHandle,','unpaired event'),
        ('MobaPlayerController.cpp','Super::PlayerTick(DeltaTime);','Server_RequestRematch();', 'reliable RPC in tick'),
        ('MobaSigilLayers.cpp','TransformUpdated.Remove(', 'TransformUpdated.Missing(', 'unpaired event'),
        ('MobaMetricTools.cpp','OnWorldTickStart.Remove(', 'OnWorldTickStart.Missing(', 'unpaired event'),
        ('MobaPackageSmoke.cpp','RemoveTicker(', 'Missing(', 'missing RemoveTicker'),
        ('MobaPlayerController.cpp','RemoveBindingByHandle(', 'Missing(', 'missing RemoveBindingByHandle'),
    ]
    base=sources()
    for name, old, new, reason in changes:
        key, = [k for k in base if Path(k).name==name]
        if old not in base[key]:
            raise ValueError(f'stale negative control {name} {old}')
        result=analyse({**base, key:base[key].replace(old,new,1)})
        if not any(reason in row for row in result['violations']):
            raise ValueError(f'control not rejected {name} {old} {reason}')
        print('Rejected',name,reason)
    print(f'{len(changes)} negative controls rejected')


if __name__=='__main__':
    import sys
    if '--bindings' in sys.argv:
        print('PHASE20 NATIVE DEFAULTS',binding_proofs())
    if '--controls' in sys.argv:
        controls()
    print(json.dumps(run(True)['totals'],sort_keys=True))
    print('PHASE20 ARCHITECTURE PASS')
