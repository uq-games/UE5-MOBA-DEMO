from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
for side in ('Blue','Red'):
    tower=defaults(load(structures+'BP_Turret_'+side))
    crystal=load(structures+'BP_Nexus_'+side)
    props={k:tower.get_editor_property(k) for k in ('range_ring_material','projectile_class','damage_effect_class')}
    assert all(props.values()),props
    src=comp(tower,'target_beam')
    dst=comp(defaults(crystal),'target_beam')
    dst.modify()
    dst.set_static_mesh(src.get_editor_property('static_mesh'))
    dst.set_material(0,src.get_material(0))
    setup(crystal,**props)
    assert comp(defaults(crystal),'target_beam').get_editor_property('static_mesh')
    u.log('PHASE14 DEFENSE PASS '+side)
