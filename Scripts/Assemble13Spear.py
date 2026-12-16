from pathlib import Path
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
for f in ('MobaEditor','Moba13Spear'):
    exec((scripts/(f+'.py')).read_text(encoding='utf8'))
staff=load('/Game/Assets/HeroPrototypes/Hainuo/Staff/Hainuo_PrototypeStaff/StaticMeshes/Hainuo_PrototypeStaff')
for key in ('HainuoSpear','HainuoEcho'):
    blueprint=load(combat+'BP_'+key)
    fit_spear(blueprint,staff)
    save(blueprint)
u.log('PHASE13 SPEAR PASS 2/2')
