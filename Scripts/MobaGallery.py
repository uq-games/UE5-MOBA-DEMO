def prop(o,k):return o.get_editor_property(k)
requested={}
def capture(pc,index):
    name=names[index-1] if isinstance(index,int) else index
    path=folder.parent/'Saved/Screenshots/WindowsEditor'/(name+'.png')
    requested[name]=(path,path.stat().st_mtime_ns if path.exists() else None)
    assert u.MobaAnimTools.capture_game(pc,name),name
    u.log('PHASE'+name[1:3]+' SHOT '+name)

out.mkdir(parents=True,exist_ok=True)
queue=list(cases)
result=dict(running=False,failures=[],start=time.monotonic())
def complete(failed):
    key=queue.pop(0)
    result['running']=False
    if failed:result['failures'].append(key)
def complete_png(path,last):
    # CaptureGame compresses and writes on the worker pool. An updated mtime
    # alone does not mean the last chunk is on disk yet.
    try:
        if path.stat().st_mtime_ns==last or path.stat().st_size<=50000:return False
        with path.open('rb') as f:
            f.seek(-12,2)
            return f.read()==bytes.fromhex('0000000049454e44ae426082')
    except OSError:
        return False

def run_next(_):
    if result['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if not queue or time.monotonic()-result['start']>900:
        if time.monotonic()-result.setdefault('drain',time.monotonic())<30:
            if not all(complete_png(p,t) for p,t in requested.values()):return
        u.unregister_slate_post_tick_callback(result['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        for name,(path,last) in requested.items():
            assert complete_png(path,last),name
            with path.open('rb') as f:w,h=struct.unpack('>II',f.read(24)[16:24])
            u.log(f'PHASE{name[1:3]} FRAME {name} {w}x{h}')
            assert (w,h)==(1920,1080),(name,w,h)
        assert not result['failures'] and not queue,result
        for name,(path,_) in requested.items():
            shutil.copy2(path,out/path.name)
        verify_frames(requested)
        return
    key=queue[0]
    result['running']=True
    u.log('CASE '+key)
    ctx=dict(stage='6',selection=True,phase7=True,folder=folder,case=key,completion=complete,prop=prop,out=out,
             capture=capture,solo9=key in globals().get('solo_cases',()),showcase9=True,
             audio_per_player=globals().get('audio_per_player',False))
    try:
        for file in ['VerifyMoba','Test8Scenes','Test9Actions','Test11Scenes']+extra_scenes:
            p=folder/(file+'.py')
            exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),ctx)
        ctx['roster'].update(cases)
    except Exception:
        u.log_error(traceback.format_exc())
        if 'done' in ctx:
            ctx['state']['error']=True
            ctx['done']()
        else:complete(True)
u.EditorPythonScripting.set_keep_python_script_alive(True)
result['callback']=u.register_slate_post_tick_callback(run_next)
