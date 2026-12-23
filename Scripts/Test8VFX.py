"""Run with RunPhase.ps1 8_VFX Gallery Scripts/Test8VFX.py in a fresh UE editor."""
from pathlib import Path
import os
import shutil
import time
import traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
archive = os.environ.get('MOBA_VFX_ARCHIVE')
out = Path(archive) if archive else evidence_dir(folder, '8_VFX')
out.mkdir(parents=True,exist_ok=True)
extra=out/'Sequence'
extra.mkdir(exist_ok=True)
names = """
IND_Line_LiuErQ
IND_TargetAoE_LiuErW_Charging
IND_Line_HainuoQ_MarkedEcho
IND_Line_HainuoW_MeleeVsRanged
IND_Line_MiladyQ_SplitPreview
IND_SingleTarget_MiladyE_Lock
VFX_LiuEr_Q_Cleave
VFX_LiuEr_W_Slam
VFX_LiuEr_E_ClonesAndRush
VFX_LiuEr_CloudRecall
VFX_Hainuo_Q_VolleyAndMark
VFX_Hainuo_E_DomainAndAnchor
VFX_Hainuo_TurretRewind
VFX_Milady_Q_MissileAndSplit
VFX_Milady_W_DropAndMechExplode
VFX_Milady_E_MagneticFieldAndDetonate
""".split()
exec((folder/'Moba8Assets.py').read_text(encoding='utf8'))
def prop(o,k):return o.get_editor_property(k)
def default(path):return u.get_default_object(u.load_asset('/Game/Blueprints/'+path).generated_class())
def audit():
    palette=prop(default('Game/BP_MobaGameState'),'combat_effects')
    assert palette.get_name()=='DA_CombatEffects'
    # Removing the old property is stronger than accepting an empty value.
    try:shell=prop(palette,'Shell')
    except Exception as error:
        assert 'Failed to find property' in str(error),error
        shell=None
    assert not shell or '/Engine/BasicShapes/Cylinder' not in shell.get_path_name()
    registry=u.AssetRegistryHelpers.get_asset_registry()
    deps=registry.get_dependencies(palette.get_path_name().split('.')[0],
        u.AssetRegistryDependencyOptions(include_hard_package_references=True,include_soft_package_references=True))
    assert not any('BasicShapes/Cylinder' in str(d) for d in deps)
    mats=set()
    seen=set()
    indicator=default('Presentation/BP_SkillIndicator')
    for n in ('OuterRange','LineArrow','Rectangle','TargetAoE','SelfAoE','Tether','LockReticle'):
        m=prop(indicator,n+'Material')
        edge=prop(indicator,'outline_materials')[m]
        assert m and m.get_name()=='M12_'+n and not prop(m,'disable_depth_test'),n
        assert edge and prop(edge,'disable_depth_test') and edge.get_name()=='M12_'+n+'_Outline'
        for obj in (m,edge):
            assert prop(obj,'material_domain')==u.MaterialDomain.MD_SURFACE
            assert prop(obj,'blend_mode')==u.BlendMode.BLEND_TRANSLUCENT
    styles=prop(palette,'styles')
    assert len(styles)>=28
    for key,v in styles.items():
        accent=prop(v,'accent_mesh')
        if accent:assert accent==star_ring and prop(v,'accent_mesh_material')
        sources=[prop(v,k) for k in ('loop_particle','burst_particle','exit_particle')]+list(prop(v,'layers'))
        assert any(sources) or accent,key
        seen.update(p for p in sources if p)
        assert prop(v,'ground') and prop(v,'particle_scale')>0,key
        mats.add(prop(v,'ground'))
        cue=key.export_text().split('GameplayCue.')[-1].split('"')[0].replace('.','_')
        notify=default('AbilitySystem/GameplayCues/GCN_'+cue)
        assert prop(notify,'gameplay_cue_tag').export_text()==key.export_text(),key
        if not prop(v,'loop_particle'):
            actor=u.get_default_object(prop(notify,'impact_actor_class'))
            assert prop(actor,'impact_particle_template')==prop(v,'burst_particle'),cue
    for name in ('HainuoOrb','HainuoSpear','HainuoEcho','MiladyMissile','MiladySignalDevice'):
        obj=default('Combat/BP_'+name)
        for k in ('trail_template','impact_particles','secondary_trail'):
            if k=='secondary_trail' and name=='HainuoOrb':continue
            seen.add(prop(obj,k))
    assert seen==set(particles.values()),[p.get_name() for p in set(particles.values())-seen]
    lib=u.MaterialEditingLibrary
    for m in mats:
        fill=lib.get_material_default_scalar_parameter_value(m,'Fill')
        gain=lib.get_material_default_scalar_parameter_value(m,'Gain')
        assert (0<fill<=.08 if m.get_name().endswith('OuterRange') else .09999<=fill<=.22001),m
        assert 1.14999<=gain<=2,m
        assert prop(m,'blend_mode')==u.BlendMode.BLEND_TRANSLUCENT
        assert {'DarkRimColor','PrimaryColor','CoreColor'}<={str(n) for n in lib.get_vector_parameter_names(m)}
        u.log(f'PHASE8 MATERIAL {m.get_name()} Fill={fill:.3f} Gain={gain:.2f}')
    u.log(f'PHASE8 AUDIT PASS {len(styles)} styles {len(mats)} decals {len(seen)} systems')
audit()

requested={}
def capture(pc,index):
    name=names[index-1] if isinstance(index,int) else index
    path=folder.parent/'Saved/Screenshots/WindowsEditor'/(name+'.png')
    requested[name]=(path,path.stat().st_mtime_ns if path.exists() else None)
    u.SystemLibrary.execute_console_command(pc,'Shot filename='+name+'.png -nosuffix',pc)
    u.log('PHASE8 PHOTO '+name)

# VerifyMoba owns the 2P DS settings, selection UI, clock and teardown. Inject only the gallery case.
cases={'sun8':('LiuEr','Hainuo'),'sea8':('Hainuo','LiuEr'),'tower8':('Hainuo','Milady'),
       'volt8':('Milady','Hainuo'),'mech8':('Milady','LiuEr')}
queue=list(cases)
result=dict(running=False,failures=[],start=time.monotonic())
def complete(failed):
    result['running']=False
    key=queue.pop(0)
    if failed:result['failures'].append(key)
def run_next(_):
    if result['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if not queue or time.monotonic()-result['start']>1200:
        u.unregister_slate_post_tick_callback(result['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        assert not result['failures'] and not queue,result
        assert set(names)<=requested.keys(),set(names)-requested.keys()
        for name,(path,old_stamp) in requested.items():
            assert path.stat().st_mtime_ns!=old_stamp and path.stat().st_size>50000,name
        for name,(path,_) in requested.items():
            shutil.copy2(path,(out if name in names else extra)/path.name)
        u.log('PHASE8 GALLERY PASS 16/16')
        return
    key=queue[0]
    result['running']=True
    u.log('CASE '+key)
    context=dict(stage='6',phase7=True,selection=True,fog=True,folder=folder,case=key,completion=complete,
                 prop=prop,capture=capture)
    try:
        for file in ['VerifyMoba.py','Test8Scenes.py']:
            p=folder/file
            exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),context)
        context['roster'].update(cases)
    except Exception:
        u.log_error(traceback.format_exc())
        if 'done' in context:
            context['state']['error']=True
            context['done']()
        else:complete(True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
result['callback']=u.register_slate_post_tick_callback(run_next)
