"""UE registry and class-default boundary check. No asset writes, no loading unrelated sample content."""
from pathlib import Path
import collections,json,re
import unreal as u

root=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
exec((root/'Scripts/MobaEvidence.py').read_text(encoding='utf8'))
out = evidence_dir(root/'Scripts', 20, beside_log=True)
def prop(a,k):return a.get_editor_property(k)
def defaults(path):
    kind=u.EditorAssetLibrary.load_blueprint_class('/Game/Blueprints/'+path)
    assert kind,path
    return u.get_default_object(kind)
def gettag(d,key):
    return str(d.get_tag_value(key) or '')
reg=u.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
native=collections.defaultdict(list)
allBP=0
for asset in reg.get_assets_by_path('/Game',True):
    if not str(asset.asset_class_path.asset_name).endswith('Blueprint'):continue
    allBP+=1
    parent=gettag(asset,'NativeParentClass') or gettag(asset,'ParentClass')
    if '/Script/MobaDemo.' in parent:
        native[parent.split('/Script/MobaDemo.')[-1].rstrip("'")].append(str(asset.package_name))
u.log('P20 PROJECT PARENTS '+str({k:len(v) for k,v in native.items()}))
assert native['MobaPlayerController'] and native['MobaGameState'] and native['MobaGA_Recovery']
for k,v in native.items():
    if k.startswith('MobaGA_'):u.log('P20 ABILITIES '+k+' '+str(v))
pc=defaults('Player/BP_PlayerController')
config=prop(pc,'input_config')
actions={str(prop(row,'input_tag').export_text()):prop(row,'input_action').get_path_name()
         for row in prop(config,'ability_bindings')}
u.log('P20 ACTIONS '+str(actions))
gs=defaults('Game/BP_MobaGameState')
roster=[dict(id=str(prop(row,'hero_id')),pawn=prop(row,'hero_pawn_class').get_path_name(),
             abilities=[a.get_path_name() for a in prop(row,'startup_abilities')]) for row in prop(gs,'hero_catalog')]
u.log('P20 ROSTER '+str(roster))
assert all(len(hero['abilities'])==6 and len(set(hero['abilities']))==6 for hero in roster)
assert [h['id'] for h in roster]==['LiuEr','Hainuo','Milady']
assert len(actions)==6
# Compare sets, not serialization order. A BP may intentionally override the parent defaults.
def blocks(kind,field):
    value=prop(u.get_default_object(kind),field)
    return sorted(set(re.findall(r'State\.[A-Za-z0-9_.]+',value.export_text())))
locks={}
for row in prop(gs,'hero_catalog'):
    pawn=prop(row,'hero_pawn_class')
    locks[pawn.get_path_name()]=blocks(pawn,'hard_movement_blocked_tags')
    for ability in prop(row,'startup_abilities'):
        locks[ability.get_path_name()]=blocks(ability,'activation_blocked_tags')
movement=blocks(u.MobaCharacterBase,'hard_movement_blocked_tags')
casting=blocks(u.MobaGameplayAbility,'activation_blocked_tags')
assert len(movement)==10 and len(casting)==9,(movement,casting)
assert len(set(movement)&set(casting))==8
assert set(movement)-set(casting)=={'State.CrowdControl.Root','State.Ability.LiuErUltChanneling'}
assert set(casting)-set(movement)=={'State.Ability.LiuErCombo'}
assert len(locks)==17 and all('State.Dead' in v for v in locks.values()),locks
u.log('P20 BLOCKING TAGS '+str(locks))
proof=out/'ActionLocksBefore.json'
if proof.exists():
    assert json.loads(proof.read_text(encoding='utf8'))==locks
    u.log('P20 ALL 17 ACTION TAG SETS MATCH')
(out/'ActionLocks.json').write_text(json.dumps(locks,indent=2,sort_keys=True),encoding='utf8')
data=dict(blueprints=allBP,nativeParents={k:sorted(v) for k,v in sorted(native.items())},roster=roster,actions=actions)
(out/'ArchitectureBindings.json').write_text(json.dumps(data,indent=2,ensure_ascii=False),encoding='utf8')
original=out/'BindingsBefore.json'
if original.exists():
    baseline=json.loads(original.read_text(encoding='utf8'))
    for key in ('roster','actions','nativeParents'):
        assert baseline[key]==data[key],key
    u.log('P20 PREVIOUS ROSTER ACTIONS NATIVE PARENTS MATCH')
u.log('PHASE20 ARCHITECTURE BINDINGS PASS '+str(allBP))
