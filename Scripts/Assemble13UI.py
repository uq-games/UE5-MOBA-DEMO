"""Import original transparent PNGs and update the existing UMG and hero data assets."""
from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for module in ('MobaEditor','MobaWidgetLayout'):
    exec((scripts/(module+'.py')).read_text(encoding='utf8'))
art13='/Game/Assets/UI/Art/'
icons=['T_StatIcon_'+s for s in ('AD','AP','Armor','MoveSpeed','Crit')]
jobs=[]
for name in icons:
    path=scripts.parent/'Art/Phase13'/(name+'.png')
    assert path.is_file(),path
    job=u.AssetImportTask()
    job.set_editor_properties(dict(filename=str(path),destination_name=name,destination_path=art13.rstrip('/'),
                                   automated=True,replace_existing=True,save=True))
    jobs.append(job)
tools.import_asset_tasks(jobs)
opening('WBP_BattleHUD','BattleCanvas')
for i,name in enumerate(icons):
    assert jobs[i].get_objects(),name
    tex=load(art13+name)
    assert isinstance(tex,u.Texture2D)
    tex.modify()
    tex.set_editor_properties(dict(compression_settings=u.TextureCompressionSettings.TC_EDITOR_ICON,
        lod_group=u.TextureGroup.TEXTUREGROUP_UI,mip_gen_settings=u.TextureMipGenSettings.TMGS_SHARPEN2,
        filter=u.TextureFilter.TF_TRILINEAR,address_x=u.TextureAddress.TA_CLAMP,address_y=u.TextureAddress.TA_CLAMP,
        srgb=True,never_stream=True))
    save(tex)
    icon=tree['Sigil'+str(i)]
    icon.modify()
    icon.set_brush_from_texture(tex)
    icon.set_color_and_opacity(u.LinearColor(1,1,1,1))
    icon.get_editor_property('slot').set_size(u.Vector2D(20,20))
    assert u.WidgetLibrary.get_brush_resource(icon.get_editor_property('brush'))==tex
    u.log('PHASE13 BOUND '+name)
hero=load(base+'Heroes/DA_Hero_LiuEr')
info=dict(hero.get_editor_property('ability_display_map').items())
for key,title,hint,desc in [
    ('W','冲霄撼岳','立棍跃砸','立棍蓄力获得至多 30 心能，跃砸前方矩形区域，眩晕 0.5 秒并减速。'),
    ('E','擎天金箍','震地击飞','原地立起巨棒，击飞周围敌人 0.85 秒。每消耗 30 心能，半径增加 80，伤害提高 25%。')]:
    v=next(v for k,v in info.items() if 'Ability.Skill.'+key in k.export_text())
    v.set_editor_properties(dict(name=title,description=desc))
    for label,text in [('SkillName0'+key,key+'  '+title),('SkillHint0'+key,hint)]:
        tree[label].modify()
        tree[label].set_text(text)
hero.modify()
hero.set_editor_property('ability_display_map',info)
save(hero)
widgets.compile_widget_blueprint(bp)
save(bp)
u.log('PHASE13 UI PASS')
