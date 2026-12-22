"""Import the complete user-supplied PNG set and wire the existing data assets."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
icons=ui+'Icons/'
catalog=load(base+'Items/DA_Economy').get_editor_property('catalog')
names=[str(item.get_editor_property('item_id')) for item in catalog]+['Skill_Recall']
for hero in ('LiuEr','Hainuo','Milady'):
    names+=['Portrait_'+hero]+['Skill_'+hero+'_'+k for k in 'QWE']
source=scripts.parent/'Resources/UI_Icons'
assert len(names)==22 and set(names)=={p.stem for p in source.glob('*.png')}
jobs=[]
for name in names:
    if assets.does_asset_exist(icons+'T_'+name):continue
    task=u.AssetImportTask()
    task.set_editor_properties(dict(filename=str(source/(name+'.png')),destination_path=icons.rstrip('/'),
        destination_name='T_'+name,automated=True,replace_existing=False,save=True))
    jobs.append(task)
if jobs:tools.import_asset_tasks(jobs)
textures={}
for name in names:
    path=icons+'T_'+name
    if not assets.does_asset_exist(path) and assets.does_asset_exist(icons+name):
        assert assets.rename_asset(icons+name,path)
    t=load(path)
    assert isinstance(t,u.Texture2D)
    t.set_editor_properties(dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=u.TextureGroup.TEXTUREGROUP_UI,mip_gen_settings=u.TextureMipGenSettings.TMGS_NO_MIPMAPS,srgb=True))
    textures[name]=save(t)
    u.log('ICON '+t.get_path_name())
for item in catalog:
    item.set_editor_property('icon',textures[str(item.get_editor_property('item_id'))])
    save(item)
for hero in ('LiuEr','Hainuo','Milady'):
    obj=load(base+'Heroes/DA_Hero_'+hero)
    labels={k:v for k,v in obj.get_editor_property('ability_display_map').items() if 'Ability.Utility.Recall' not in k.export_text()}
    for k in 'QWE':
        info=next(v for t,v in labels.items() if 'Ability.Skill.'+k in t.export_text())
        info.set_editor_property('icon',textures['Skill_'+hero+'_'+k])
    info=u.MobaAbilityDisplayInfo()
    recall = '引导回城，猴子可再次按 T 乘云' if hero == 'LiuEr' else '引导回城'
    info.set_editor_properties(dict(name='回城',description=recall,icon=textures['Skill_Recall']))
    labels[tag('Ability.Utility.Recall')]=info
    obj.set_editor_properties(dict(hero_portrait=textures['Portrait_'+hero],ability_display_map=labels))
    save(obj)
u.log('PHASE9 ICONS READY')
