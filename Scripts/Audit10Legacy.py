"""Read-only inventory of legacy candidates. Never delete, even when there are no static edges."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
project=scripts.parent
assets=u.get_editor_subsystem(u.EditorAssetSubsystem)
report=project/'Saved/Phase10_Verification/LegacyReferences.txt'
files={str(p.relative_to(project)):p.read_text(encoding='utf-8-sig',errors='replace')
       for folder in ('Scripts','Source','Config') for p in (project/folder).rglob('*')
       if p.is_file() and p.suffix.lower() in ('.py','.ps1','.cpp','.h','.ini') and p.name!='Audit10Legacy.py'}
candidates={'GE_Clone_DefaultAttributes','BP_CloneAI','BP_Summon_LiuErClone','GA_SkillQ',
            'GE_Cooldown_SkillQ','GE_Cost_SkillQ','GE_HeroDefaultAttributes'}
out=['All candidates retained. Static references cannot exclude names assembled at runtime.']
def archive(label,needle,refs):
    found=[p for p,s in files.items() if needle in s or needle.replace('.','_') in s]
    tests=[p for p in found if Path(p).name.startswith('Test')]
    out.append(f'{label}  asset_refs={refs}  tests={tests}  text={found}')
seen=set()
for path in sorted(assets.list_assets('/Game/Blueprints',True)):
    package=path.split('.')[0]
    name=package.split('/')[-1]
    if not (name in candidates or name.startswith('AM_')):continue
    seen.add(name)
    # Query metadata only. Loading every dependent also compiles unrelated, retired sample BPs.
    refs=list(assets.find_package_referencers_for_asset(package,False))
    archive(package,name,refs)
for missing in sorted(candidates-seen):archive('not in Blueprints: '+missing,missing,None)
for tag in ['Hero.LiuEr','Hero.Hainuo','Hero.Milady','Unit.Summon.Clone','State.Buff.LiuErShieldReactive',
            'State.Buff.LiuErCounter','State.Mark.LiuEr','GameplayCue.LiuEr.Shield','GameplayCue.LiuEr.Clone']:
    archive(tag,tag,'tag - dynamic references possible')
report.write_text(chr(10).join(out),encoding='utf8')
u.log(f'PHASE10F LEGACY {len(seen)} packages reviewed, zero deletions')
