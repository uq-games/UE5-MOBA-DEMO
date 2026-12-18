"""PIE regression for real IMC resolution. Drive FKeys, never inject IA_* actions."""
from pathlib import Path
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
case='keyboard'
stage='6'
phase7=selection=fog=True
expected=dict(Scoreboard='Tab',Move='RightMouseButton',StopMove='S',Zoom='MouseWheelAxis',
              SkillQ='Q',SkillW='W',SkillE='E',Shop='B',QuickBuy='G',Recall='T',Recovery='D',BasicAttack='A',ManualStrike='F',
              ToggleCameraLock='Y',RecenterCamera='SpaceBar',CameraPan='Right Left Up Down')
def audit_keys():
    imc=u.load_asset('/Game/Blueprints/Player/IMC_MobaDefault')
    rows=imc.get_editor_property('default_key_mappings').get_editor_property('mappings')
    for row in rows:
        key=row.get_editor_property('key')
        assert u.InputLibrary.key_is_valid(key),(row.get_editor_property('action'),key.export_text())
    u.log('INPUT ASSET valid keys '+str(len(rows)))
def completion(failed):
    u.EditorPythonScripting.set_keep_python_script_alive(False)
    if failed:u.log_error('KEYBOARD FAIL')
    else:u.log('KEYBOARD PASS')
def keyboard(server,clients,pcs):
    x,z,b,r=prepare(server,pcs,155,475)
    yield 1.2
    for team,pc in pcs.items():
        sub=u.get_local_player_subsystem(ui(pc).get_owning_local_player(),u.EnhancedInputLocalPlayerSubsystem)
        for action,keys in expected.items():
            ia=u.load_asset('/Game/Blueprints/Player/IA_'+action)
            actual={k.export_text() for k in sub.query_keys_mapped_to_action(ia)}
            check(team+' '+action,set(keys.split())<=actual,sorted(actual))
    def send(pc,key,down):
        u.SystemLibrary.execute_console_command(pc,'Input.'+('+' if down else '-')+'key '+key,pc)
    def tap(pc,key,delay=.15):
        send(pc,key,True)
        yield delay
        send(pc,key,False)
        yield .15
    def shown(pc):
        return [d.get_name() for a in units(pc,cls('SkillIndicator'))
                if a.get_owner()==pc for d in a.get_components_by_class(u.StaticMeshComponent) if d.is_visible()]
    # Test before minions arrive. Damage and CC interrupt recall during combat.
    aim(b,pos(z))
    yield .2
    events(z,True)
    yield from tap(b,'A')
    yield from tap(b,'S')  # Clear only the persistent A order during the first swing.
    yield .70
    check('A basic attack damages target',bool(events(z)),(events(z),dist(x,z),probe(x,'A').x))
    yield .6
    yield from tap(r,'T')
    yield .18
    began=tagged(z,'State.Ability.Recalling')
    check('T starts recall',began)
    yield from tap(r,'S')
    check('S cancels recall',began and not tagged(z,'State.Ability.Recalling'))
    for pc in [b,r]:
        board=widget(ui(pc),u.CanvasPanel,'ScoreboardPanel')
        send(pc,'Tab',True)
        yield .2
        check('hold Tab opens board',board.get_visibility()==u.SlateVisibility.HIT_TEST_INVISIBLE)
        send(pc,'Tab',False)
        yield .2
        check('release Tab hides board',board.get_visibility()==u.SlateVisibility.COLLAPSED)
        shop=widget(ui(pc),u.CanvasPanel,'ShopPanel')
        yield from tap(pc,'B')
        check('B opens local shop',shop.get_visibility()!=u.SlateVisibility.COLLAPSED)
        yield from tap(pc,'B')
        check('B closes local shop',shop.get_visibility()==u.SlateVisibility.COLLAPSED)
    rig=b.get_view_target()
    yield from tap(b,'Y')
    origin=pos(rig)
    for key in ('Right','Left','Up','Down'):
        start=pos(rig)
        yield from tap(b,key)
        check('unlocked camera pan '+key,(pos(rig)-start).length()>10,str(pos(rig)))
    yield from tap(b,'Right',.32)
    yield from tap(b,'SpaceBar')
    check('space recenters camera',(pos(rig)-origin).length()<15,str(pos(rig)))
    for k in 'QWE':
        aim(b,pos(z))
        yield .2
        send(b,k,True)
        yield .35
        check('hold '+k+' preview','AimShape' in shown(b) and not shown(r),shown(b))
        if k=='W':check('W charge on server',tagged(x,'State.Ability.LiuErWCharging'))
        send(b,k,False)
        yield .32
        check('release '+k+' casts and closes preview',not shown(b) and probe(x,k).y>0,str(probe(x,k)))
        yield 1
audit_keys()
exec((folder/'VerifyMoba.py').read_text(encoding='utf8'))
roster[case]=('LiuEr','Hainuo')
