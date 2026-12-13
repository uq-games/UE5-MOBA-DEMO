import unreal as u, time, traceback
from pathlib import Path
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
files=[folder/n for n in ['MobaAssemble5B.py','MobaEditor.py','MobaHeroArt.py','MobaHeroes.py','MobaHeroEffects.py','MobaRoster.py']]
env={'stamp':None,'start':time.monotonic()}
def tick(_):
    stamp=[f.stat().st_mtime_ns for f in files]
    if env['stamp']!=stamp:
        env['stamp']=stamp
        try:
            exec(compile(files[0].read_text(encoding='utf8'),str(files[0]),'exec'),{})
        except Exception:
            u.log_error('ASSEMBLY '+traceback.format_exc())
            return
    elif time.monotonic()-env['start']<480:return
    u.unregister_slate_post_tick_callback(env['tick'])
    u.EditorPythonScripting.set_keep_python_script_alive(False)
u.EditorPythonScripting.set_keep_python_script_alive(True)
env['tick']=u.register_slate_post_tick_callback(tick)

