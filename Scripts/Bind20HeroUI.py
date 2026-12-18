"""Author only with 'RunPhase.ps1 20 BindHeroUI Scripts/Bind20HeroUI.py'. All other invocations are read-only."""
from pathlib import Path
import json
import re
import unreal as u

folder = Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir())) / 'Scripts'
exec((folder / 'MobaEditor.py').read_text(encoding='utf8'))
write_profiles = bool(re.search(r'[/\\]Phase20_Verification[/\\]BindHeroUI\.log\b',
                                u.SystemLibrary.get_command_line()))
specs = {
    'LiuEr': (u.MobaHeroGauge.ENERGY, '积攒心能扩大攻击范围，技能强化下一次普攻'),
    'Hainuo': (u.MobaHeroGauge.FORM, '以命运印记联动追击与回复，远程移形留下回溯锚点'),
    'Milady': (u.MobaHeroGauge.CHARGES, '击败单位召唤机械仆从，场上最多五台'),
}
profiles = {}
for hero, (gauge, text) in specs.items():
    obj = load(base + 'Heroes/DA_Hero_' + hero)
    assert str(obj.get_editor_property('hero_id')) == hero
    if write_profiles and (obj.get_editor_property('gauge') != gauge or
                           str(obj.get_editor_property('passive_description')) != text):
        obj.modify()
        obj.set_editor_properties(dict(gauge=gauge, passive_description=text))
        save(obj)
    assert obj.get_editor_property('gauge') == gauge
    assert str(obj.get_editor_property('passive_description')) == text
    abilities = [a.get_path_name() for a in obj.get_editor_property('startup_abilities')]
    assert len(set(abilities)) == len(abilities) == 6
    profiles[hero] = dict(gauge=gauge.name, passive=text, asset=obj.get_path_name(), abilities=abilities)
    u.log('P20 HERO UI ' + hero + ' ' + gauge.name + ' ' + text)
out = folder.parent / 'Saved/Phase20_Verification'
out.mkdir(exist_ok=True, parents=True)
name = 'BoundHeroUI.json' if write_profiles else 'ReadbackHeroUI.json'
(out / name).write_text(json.dumps(profiles, ensure_ascii=False, indent=2), encoding='utf8')
u.log('PHASE20 HERO UI ' + ('BIND' if write_profiles else 'READBACK') + ' PASS 3')
