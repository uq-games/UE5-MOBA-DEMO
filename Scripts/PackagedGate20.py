"""Check independent process logs, receipts, on-disk staged build and rendered frames together."""
import argparse
import csv
from collections import Counter
from datetime import datetime
import hashlib
import json
from pathlib import Path
import re
from PIL import Image, ImageStat
from MobaGate import BAD, ROOT, full_hd, read_log

OUT = ROOT / 'Saved/Phase20_Verification'
ARENA = '/Game/Assets/Maps/L_Mojia1v1'
FAIL = (BAD + r'|SMOKE20 TIMEOUT|Unhandled Exception|Assertion failed:|Network Failure:|NetworkFailure:|'
        r'Connection TIMED OUT|Failed to load (?:.*?/Game/|.*?Material)|Can.t find file .*?/Game/|'
        r'Failed to find (?:object|package).*?/Game/|Couldn.t find file for package .*?/Game/|'
        r'Missing cached shadermap for /Game/|Failed to create (?:material|shader)|when no more RPCs are allowed')
READY = re.compile(r'SMOKE20 READY mode=(\w+) map=(\S+) GameState=(\S+) BattleStart=([\d.]+) players=(\d+) '
                   r'HeroCatalog=(\d+) items=(\d+) ASC=(\d+) picks=(\S+) cooked=(\d) tools=(\d)')
ASSETS = re.compile(r'SMOKE20 ASSETS audio=(\d+) waves=(\d+) mix=1 materials=(\d+) meshes=(\d+) styles=(\d+) icons=1')


def digest(path):
    with path.open('rb') as stream:
        return hashlib.file_digest(stream, 'sha256').hexdigest()


def inventory():
    """Use the engine CSV, without inspecting or extracting any binary asset."""
    roots = json.loads(read_log(OUT/'CookRoots.json'))
    registry = read_log(OUT/'CookRoots.log')
    assert 'PHASE20 COOK ROOTS PASS' in registry and not re.search(BAD,registry)
    assert len(roots['expected']) >= 301 and [ARENA] == roots['maps']
    assert len(roots['previewRedirects']) >= 6
    packages = set()
    for row in csv.DictReader(read_log(OUT/'IoStore.csv').splitlines(), skipinitialspace=True):
        name = row['PackageName'].strip()
        path = row['Filename'].replace('\\','/')
        if not name.startswith('/Game/') and '/MobaDemo/Content/' in path:
            name = '/Game/'+path.partition('/MobaDemo/Content/')[2].rsplit('.',1)[0]
        if name.startswith('/Game/'):
            packages.add(name.casefold())
    required = set(roots['expected']+roots['maps'])
    required.update(n for n in roots['blueprints'] if n.startswith(('/Game/Blueprints/AI/',
                    '/Game/Blueprints/AbilitySystem/GameplayCues/','/Game/Blueprints/Presentation/SlashFX/')))
    missing = sorted(n for n in required if n.casefold() not in packages)
    assert not missing, (len(missing),missing[:16])
    assert all(n.casefold() not in packages for n in roots['excluded'])
    item_count = sum(n.startswith('/game/blueprints/items/item_') for n in packages)
    assert item_count==7, item_count
    for mesh in ('SM_FieldGrass_01','SM_MountainRock_Closed'):
        assert any(n.endswith('/'+mesh.lower()) for n in packages)
    assert not any(n.endswith(('/orion_proto_retarget','/paragon_proto_retarget')) for n in packages)
    return dict(required=len(required),gamePackages=len(packages),items=item_count,
                excluded=len(roots['excluded']),sha256=digest(OUT/'IoStore.csv'))


def package(flavor):
    log = read_log(OUT/f'Package{flavor}.log')
    if flavor == 'Server' and 'UNSUPPORTED_SERVER_TARGET UBT=' in log:
        assert 'Server targets are not currently supported from this engine distribution' in log
        assert 'STAGE_VERIFIED' not in log
        return dict(target='MobaDemoServer', status='unsupported', reason='UBT installed distribution',
                    exitCode=int(re.search(r'UNSUPPORTED_SERVER_TARGET UBT=(\d+)', log)[1]))
    cook = read_log(OUT/f'Cook{flavor}.log')
    receipt = json.loads(read_log(OUT/f'Receipt{flavor}.json'))
    assert receipt['TargetType'] == ('Game' if flavor == 'Client' else 'Server')
    assert [receipt[k] for k in ('Platform','Configuration')] == ['Win64','Development']
    assert receipt['Version']['MajorVersion'] == 5 and receipt['Version']['MinorVersion'] == 9
    assert receipt['LinkedGameObjects']>0 and receipt['LinkedEditorTools']==0 and len(receipt['LinkSha256'])==64
    assert 'BUILD SUCCESSFUL' in log and 'AutomationTool exiting with ExitCode=0' in log
    for text in [log, cook]:
        assert ARENA in text
        errors = [line for line in text.splitlines() if re.search(
            BAD + r'|warning C4996|Failed to load .+?/Game/|Can.t find file .+?/Game/|GreystonePlayerCharacter',line,re.I)]
        assert not errors, errors[:6]
    summary = re.search(r'Success - 0 error\(s\), (\d+) warning\(s\)', cook)
    assert summary
    missing = sorted(set(re.findall(r'has a dependency on package (\S+) which does not exist',cook)))
    assert not missing, missing
    stage = ROOT/'Saved/Phase20_Builds'/flavor
    n, exe = re.search(r'^STAGE_VERIFIED flavor=\w+ bytes=(\d+) executable=(.*)$', log, re.M).groups()
    binary = Path(exe.strip())
    assert binary.is_relative_to(stage) and binary.name == receipt['TargetName']+'.exe'
    assert binary.is_file() and any(stage.rglob('*.utoc')) and any(stage.rglob('*.ucas'))
    assert not any(stage.rglob('*MobaTools*'))
    assert int(n) == sum(p.stat().st_size for p in stage.rglob('*') if p.is_file()), 'the stage has changed'
    return dict(target=receipt['TargetName'], status='staged', bytes=int(n), sha256=digest(binary),
                errors=0, warnings=int(summary[1]), exe=str(binary.relative_to(ROOT)), build=receipt['Version']['Changelist'])


def runtime(case, entry, client, dedicated):
    assert entry['case'] == case and entry['code'] == 0 and not entry.get('forced')
    assert datetime.fromisoformat(entry['ended']) > datetime.fromisoformat(entry['started'])
    path = OUT/'Packaged'/entry['log']
    text = read_log(path)
    role, executable = entry['role'], Path(entry['binary'])
    assert path == OUT/f'Packaged/{case}/{role}.log'
    assert 'LogExit: Exiting' in text and ARENA in text, path
    faults = [row for row in text.splitlines() if re.search(FAIL,row,re.I)]
    assert not faults, (role,faults[:4])
    info = dict(pid=entry['pid'], log='Packaged/'+entry['log'], code=0, binary=executable.name,
                logSha256=digest(path), warnings=len(re.findall(': Warning:',text)))
    cooked = role != 'EditorServer'
    if cooked:
        suspect = [row for row in text.splitlines() if re.search(
            r'Log(Material|Linker|UObjectGlobals|Streaming): Warning:.*(dropped |could not|unable to|missing |failed |not found)',row,re.I)]
        assert not suspect, (role,suspect[:3])
        target = dedicated if role == 'Server' else client
        assert executable == ROOT/target['exe']
        assert datetime.fromisoformat(entry['started']).timestamp() >= (OUT/f'Package{"Server" if role=="Server" else "Client"}.log').stat().st_mtime
    else:
        assert executable.name == 'UnrealEditor.exe' and '-server' in entry['arguments']
    if role == 'SoloBot':
        assert '-Seconds=35' in entry['arguments'] and '-MobaPackageSmoke' not in entry['arguments']
        assert 'Solo battle BP_Hero_Hainuo' in text and 'FX.ParticleSystemPool.Enable = "1"' in text
        assert 'r.PSOPrecache.ProxyCreationStrategy:0' in text and 'Solo cast Hainuo Ability.Skill.Q' in text
        assert not re.search(r'Skipping CreateSceneProxy .*BP_Hero_',text)
        contacts = text.count('Authoritative montage contact AM12_Hainuo_')
        impacts = re.findall(r'LogParticles: Verbose: CreateSceneProxy @ ([\d.]+)s P_Minion_Melee_Impact', text)
        assert contacts >= 2 and len(impacts)>=10 and max(map(float,impacts))>12, (contacts,len(impacts))
        assert 'Camp spawn BP_Neutral_Elite' in text and 'Camp spawn BP_Neutral_RiverCrab' in text
        return dict(info,mode='SoloBot',cooked=True,seconds=35,contacts=contacts,meleeParticleDraws=len(impacts))
    if role == 'GameFlag':
        assert '-server' in entry['arguments'] and '-nullrhi' in entry['arguments']
        assert f'SMOKE20 STANDALONE mode=NM_Standalone map={ARENA} driver=0 dedicated=0' in text
        assert not re.search(r'LogNet: .*listening on port',text) and 'SMOKE20 READY' not in text
        return dict(info, mode='NM_Standalone', cooked=True)
    ready = READY.findall(text)
    assert len(ready)==1, (role, ready)
    mode, map_name, state, start, players, heroes, items, asc, picks, is_cooked, tools = ready[0]
    server = role in ('EditorServer','Server','Host')
    expected = ('NM_ListenServer' if role == 'Host' else 'NM_DedicatedServer') if server else 'NM_Client'
    assert mode == expected and map_name == ARENA and float(start)>0 and state.endswith('_C')
    assert [players,heroes,items,asc] == ['2','3','7','2' if server else '1']
    assert bool(int(is_cooked)) == cooked and (not cooked or tools == '0')
    stable = re.findall(r'SMOKE20 PASS stable=([\d.]+)',text)
    assert len(stable)==1 and float(stable[0]) >= (18 if server else 23)
    info.update(mode=mode, cooked=cooked, editorModuleLoaded=bool(int(tools)), GameState=state,
                battleStart=float(start), heroes=int(heroes), items=int(items), picks=picks.split(','),
                verifiedASC=int(asc), stableSeconds=float(stable[0]))
    if server:
        assert 'SMOKE20 DRAINED connections=0' in text and 'listening on port '+entry['socket'].split(':')[-1] in text
        assert text.count('LogNet: Join succeeded:')==(1 if role=='Host' else 2)
        info['socket']=entry['socket']
    else:
        assert 'LogNet: Welcomed by server' in text and '127.0.0.1:' in text and 'SMOKE20 RELEASE' in text
    if mode == 'NM_DedicatedServer':
        assert 'SMOKE20 ASSETS' not in text and 'SMOKE20 FRAME' not in text
    else:
        media = ASSETS.findall(text)
        assert len(media)==1
        cues,waves,mats,meshes,styles=map(int,media[0])
        assert (cues,waves)==(70,177) and mats>=4 and meshes>=5 and styles>0
        assert 'r.PSOPrecache.ProxyCreationStrategy:0' in text
        assert not re.search(r'Skipping CreateSceneProxy .*BP_Hero_',text)
        drawn=re.findall(r'SMOKE20 DRAW mesh=(\S+) proxy=1 visible=1 pending=(\d) rendered=([\d.]+) age=([-\d.]+)',text)
        assert len(drawn)==1 and drawn[0][0]!='None' and float(drawn[0][2])>0 and abs(float(drawn[0][3]))<=.75,drawn
        info.update(mesh=drawn[0][0],psoPending=bool(int(drawn[0][1])),lastDrawAge=float(drawn[0][3]))
        frame=path.with_suffix('.png')
        full_hd(frame)
        with Image.open(frame) as im:
            assert min(ImageStat.Stat(im.convert('RGB')).stddev)>10, frame
        info.update(audio=cues,waves=waves,materials=mats,meshes=meshes,styles=styles,
                    frame=frame.relative_to(OUT).as_posix(),frameSha256=digest(frame))
    return info


def verify(suite='All', save=False):
    client, dedicated = package('Client'), package('Server')
    installed = dedicated['status']=='unsupported'
    cases = {'Solo':['SoloBot'], 'Listen':['Host','Client1'], 'Dedicated':['EditorServer' if installed else 'Server','Client1','Client2']}
    if installed:
        cases = {'Standalone':['GameFlag'], **cases}
    if suite!='All':
        cases = {suite:cases[suite]}
    results = {}
    files = []
    for case, roles in cases.items():
        entries = json.loads(read_log(OUT/f'Packaged/{case}/processes.json'))
        assert [entry['role'] for entry in entries]==roles
        assert len({entry['pid'] for entry in entries})==len(entries)
        files.extend([OUT/'Packaged'/entry['log'] for entry in entries])
        data = results[case] = {e['role']:runtime(case,e,client,dedicated) for e in entries}
        if case in ('Standalone','Solo'):
            continue
        assert len({x['GameState'] for x in data.values()})==1
        assert max(x['battleStart'] for x in data.values())-min(x['battleStart'] for x in data.values())<.0001
        assert all(entry['arguments'].startswith(data[roles[0]]['socket']+' ') for entry in entries[1:])
        expect = ['LiuEr','Milady'] if case=='Listen' else ['Hainuo','LiuEr']
        assert Counter(data[roles[0]]['picks'])==Counter(expect)
        if case=='Listen':
            assert data['Client1']['picks']==['Milady']
        else:
            assert Counter(data['Client1']['picks']+data['Client2']['picks'])==Counter(expect)
    report = dict(client=client,server=dedicated,inventory=inventory(),map=ARENA,runs=results,processes=len(files))
    if suite=='All':
        combined=''.join(f'===== {f.relative_to(OUT).as_posix()} =====\n{read_log(f)}\n' for f in files)
        combined+='PHASE20 PACKAGED PASS\n'
        if save:
            (OUT/'PackagedSmoke.log').write_text(combined,encoding='utf8',newline='\n')
            (OUT/'PackagedSmoke.json').write_text(json.dumps(report,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
        else:
            assert read_log(OUT/'PackagedSmoke.log')==combined
            assert json.loads(read_log(OUT/'PackagedSmoke.json'))==report
    return report


if __name__=='__main__':
    parser=argparse.ArgumentParser()
    parser.add_argument('--suite',default='All',choices=['All','Standalone','Solo','Listen','Dedicated'])
    parser.add_argument('--inventory',action='store_true')
    args=parser.parse_args()
    if args.inventory:
        print('PHASE20 INVENTORY PASS',inventory())
        raise SystemExit(0)
    summary=verify(args.suite,save=True)
    print('PHASE20 PACKAGED PASS',args.suite,summary['processes'],'processes',summary['client']['sha256'])
