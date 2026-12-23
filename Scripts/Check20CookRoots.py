"""Read only. Walk the UE registry before Cook, including soft package dependencies."""
from pathlib import Path
from collections import Counter
import json
import re
import unreal as u

root = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))
exec((root/'Scripts/MobaEvidence.py').read_text(encoding='utf8'))
out = evidence_dir(root/'Scripts', 20, beside_log=True)
config = (root/'Config/DefaultGame.ini').read_text(encoding='utf-8-sig')
dirs = re.findall(r'^\+DirectoriesToAlwaysCook=\(Path="([^"]+)"\)',config,re.M)
maps = re.findall(r'^\+MapsToCook=\(FilePath="([^"]+)"\)',config,re.M)
base = '/Game/Blueprints/'
audio = '/Game/Assets/Audio/'
assert '/Game/Assets/Maps/L_Mojia1v1' in maps and audio[:-1] in dirs
reg = u.AssetRegistryHelpers.get_asset_registry()
reg.search_all_assets(True)
present = {str(a.package_name):str(a.asset_class_path.asset_name) for a in reg.get_assets_by_path('/Game',True)}
opt = u.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True)
seeds = {d:sorted(p for p in present if p.startswith(d+'/')) for d in dirs}
u.log('P20 COOK SEEDS '+str({d:len(v) for d,v in seeds.items()}))
assert all(seeds.values()) and all(m in present for m in maps)
all_roots = {p for pkgs in seeds.values() for p in pkgs} | set(maps)
# Character blueprints are reached from the hero data assets. Never load the obsolete sample just to inspect it.
queue = list(all_roots)
closure = set(queue)
while queue:
    current = queue.pop()
    for ref in reg.get_dependencies(current,opt) or []:
        name = str(ref)
        if name in present and name not in closure:
            closure.add(name)
            queue.append(name)
retired = [base+'Character/BP_MobaHeroCharacter',base+'Character/ABP_MobaGreystone',
           '/Game/Assets/Heroes/Greystone/GreystonePlayerCharacter']
for name in retired:
    u.log('P20 COOK OLD '+name+' <- '+str(reg.get_referencers(name,opt)))
    assert name not in closure,name
required = {base+n for n in ['Game/BP_MobaGamemode','Game/BP_MobaGameState','AbilitySystem/GA_Recovery',
            'AbilitySystem/GE_Recovery_Active','AbilitySystem/GE_CD_Recovery','AI/BT_MobaHeroBot',
            'Presentation/CombatFX/DA_CombatEffects','Presentation/SlashFX/M_MobaSlashArc',
            'Presentation/SlashFX/M_MobaRay','Items/DA_Economy']}
for hero in ('LiuEr','Hainuo','Milady'):
    required.add(base+'Heroes/DA_Hero_'+hero)
    required.add(base+'Character/BP_Hero_'+hero)
    required.update(base+'AbilitySystem/'+hero+'/GA_'+hero+'_'+slot for slot in ('Attack','Q','W','E'))
for key in ('IronSword','SpellBook','ClothArmor','SwiftBoots','WarBoots','ArcaneBoots','GuardBoots'):
    required.update(base+prefix+key for prefix in ('Items/Item_','Items/GE_','UI/Icons/T_Item_'))
required.update(base+'UI/WBP_'+widget for widget in ('BattleHUD','DamageNumber','Minimap','OverheadHealthBar','ShopSlot'))
catalog_source = {}
exec((root/'Scripts/Audio15Catalog.py').read_text(encoding='utf8'),catalog_source)
for key in catalog_source['catalog']:
    required.add(audio+'Cues/C15_'+key)
    required.update(audio+'Waves/'+name for name in catalog_source['variants'](key))
assert required <= closure,sorted(required-closure)
classes = Counter(present[p] for p in closure if p.startswith((base,audio)))
assert classes['MobaItemDefinition']==7,classes
assert classes['BehaviorTree']==3 and classes['BlackboardData']==3, classes
redirects = re.findall(r'\+PackageRedirects=\(OldName="(/Game/(?:Characters|Effects)/[^"]+)",NewName="([^"]+)"\)',
                       (root/'Config/DefaultEngine.ini').read_text(encoding='utf-8-sig'))
for old,new in redirects:
    assert new in present, (old,new)
data = dict(maps=maps,roots={d:len(v) for d,v in seeds.items()},excluded=retired,previewRedirects=redirects,
            expected=sorted(required),blueprints=sorted(p for p in closure if p.startswith(base)),
            classCountsInBlueprintsAndAudio=dict(sorted(classes.items())))
(out/'CookRoots.json').write_text(json.dumps(data,ensure_ascii=False,indent=2)+'\n',encoding='utf8')
u.log('PHASE20 COOK ROOTS PASS %d required, %d reachable Blueprint packages, %d preview redirects' %
      (len(required),len(data['blueprints']),len(redirects)))
