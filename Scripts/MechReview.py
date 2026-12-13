from pathlib import Path
import unreal as u,time,traceback
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
def assemble():
    scope={}
    exec((folder/'MobaEditor.py').read_text(encoding='utf8'),scope)
    exec((folder/'MobaMechMaterial.py').read_text(encoding='utf8'),scope)
assemble()
env=dict(queue=['swarm','magnet','siege'],running=False,stamp=None,start=time.monotonic())
def complete(failed):
    env['running']=False
    if not failed:
        env['queue'].pop(0)
        env['stamp']=None
def dispatch(_):
    if env['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if (folder.parent/'Saved'/'EndVerification').exists() or not env['queue'] or time.monotonic()-env['start']>1400:
        u.unregister_slate_post_tick_callback(env['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        return
    case=env['queue'][0]
    p=folder/'VerifyMoba.py'
    extra=folder/'Test5A.py'
    stamp=[f.stat().st_mtime_ns for f in [p,*folder.glob('Test*.py')]]
    if stamp==env['stamp'] or (case=='vision' and not stamp[1]):return
    env.update(stamp=stamp,running=True)
    u.log('CASE '+case)
    try:exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),dict(stage='5C',selection=True,fog=True,folder=folder,case=case,completion=complete))
    except Exception:
        u.log_error(traceback.format_exc())
        complete(True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
env['callback']=u.register_slate_post_tick_callback(dispatch)
