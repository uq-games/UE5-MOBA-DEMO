"""Finite two-client regression using the seven gameplay cases including Phase 11 graded slam and normal PIE settings."""
from pathlib import Path
import unreal as u
import time,traceback
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
queue='forms tower7 planes rush vault fate caps'.split()
suite=dict(running=False,failures=[])
def complete(failed):
    key=queue.pop(0)
    if failed:suite['failures'].append(key)
    suite['running']=False
def dispatch(_):
    if suite['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if not queue:
        u.unregister_slate_post_tick_callback(suite['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        assert not suite['failures'],suite['failures']
        u.log('PHASE10 CORE PASS 7/7')
        return
    suite['running']=True
    u.log('CASE '+queue[0])
    p=folder/'VerifyMoba.py'
    try:
        exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),
             dict(phase7=True,stage='6',selection=True,fog=True,folder=folder,case=queue[0],completion=complete))
    except Exception:
        u.log_error(traceback.format_exc())
        complete(True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
suite['callback']=u.register_slate_post_tick_callback(dispatch)
