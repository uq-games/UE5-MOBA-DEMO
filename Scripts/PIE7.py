from pathlib import Path
import unreal as u,time,traceback
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
env=dict(queue=globals().get('review_cases') or ['energy','vault','rush','home','fate','forms','caps','tower7','planes','army','field','tempo','rewards','vision','economy','rematch'],running=False,stamp=None,start=time.monotonic())
def complete(failed):
    env['running']=False
    finished=env['queue'].pop(0)
    if failed:
        env.setdefault('pending',{})[finished]=env['stamp']
    else:
        env.setdefault('pending',{}).pop(finished,None)
    if not env['queue'] and env['pending']:
        env['queue']=list(env['pending'])
    env['stamp']=None
def dispatch(_):
    if env['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if (folder.parent/'Saved'/'EndVerification').exists() or not env['queue'] or time.monotonic()-env['start']>4500:
        u.unregister_slate_post_tick_callback(env['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        return
    case=env['queue'][0]
    p=folder/'VerifyMoba.py'
    stamp=[f.stat().st_mtime_ns for f in [p,*folder.glob('Test*.py')]]
    if stamp==env.get('pending',{}).get(case):return
    env.update(stamp=stamp,running=True)
    u.log('CASE '+case)
    try:exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),dict(phase7=True,review_fx=globals().get('review_fx',False),stage='6',selection=True,fog=True,folder=folder,case=case,completion=complete))
    except Exception:
        u.log_error(traceback.format_exc())
        complete(True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
env['callback']=u.register_slate_post_tick_callback(dispatch)
