"""Run using RunPhase.ps1 9 Test9 Scripts/Test9.py. All pictures are live game viewports."""
import unreal as u
from pathlib import Path
import time,traceback,shutil,struct
folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,9)
extra=out/'Sequence'
extra.mkdir(exist_ok=True)
names="""UI_HeroSelect_Showcase UI_BattleHUD_FullLayout ACT_LiuEr_Combo_4Hit
ACT_LiuEr_W_PoleStanceAndLeap ACT_LiuEr_E_GoldenClones ACT_LiuEr_CloudRecall_Clean
ACT_Hainuo_RealStaff_And_SpinBlade ACT_Hainuo_W_Dash_And_E_Float
ACT_Milady_DroneBeam_And_Airdrop ACT_Milady_E_Command_And_Frenzy
IND_Y_Split_And_NoBushBleed GAME_SoloBot_And_TurretRedRing""".split()
def prop(o,k):return o.get_editor_property(k)
def asset(path):
    obj=u.load_asset('/Game/Blueprints/'+path)
    assert obj,path
    return obj
def default(path):return u.get_default_object(asset(path).generated_class())
def inspect9():
    found=set()
    def icon(texture,name):
        assert texture==asset('UI/Icons/T_'+name),name
        assert prop(texture,'srgb') and prop(texture,'lod_group')==u.TextureGroup.TEXTUREGROUP_UI
        assert prop(texture,'compression_settings')==u.TextureCompressionSettings.TC_EDITOR_ICON
        assert prop(texture,'mip_gen_settings')==u.TextureMipGenSettings.TMGS_NO_MIPMAPS
        found.add(name)
    for hero in ('LiuEr','Hainuo','Milady'):
        obj=asset('Heroes/DA_Hero_'+hero)
        icon(prop(obj,'hero_portrait'),'Portrait_'+hero)
        for key,info in prop(obj,'ability_display_map').items():
            k=key.export_text().split('Ability.')[-1].split('"')[0]
            icon(prop(info,'icon'),'Skill_Recall' if k=='Utility.Recall' else 'Skill_'+hero+'_'+k[-1])
        for slot in ['Attack','Q','W','E']:
            ability=default('AbilitySystem/'+hero+'/GA_'+hero+'_'+slot)
            am=prop(ability,'attack_montage')
            assert am.get_name().startswith('AM9_'+hero) and am.get_play_length()>.1
            assert prop(ability,'activation_sound') and prop(ability,'impact_sound') and prop(ability,'crit_sound')
            if slot=='Attack':assert len(prop(ability,'attacks'))==(2 if hero=='Hainuo' else 3)
            u.log('PHASE9 MONTAGE '+am.get_name()+' length '+str(am.get_play_length()))
    for item in prop(asset('Items/DA_Economy'),'catalog'):icon(prop(item,'icon'),str(prop(item,'item_id')))
    assert len(found)==22 and found=={p.stem for p in (folder.parent/'Resources/UI_Icons').glob('*.png')}
    for name in ('AS9_Throw_Ready','AS9_Ability_Q_Target'):
        assert prop(asset('Character/Milady/'+name),'additive_anim_type')==u.AdditiveAnimationType.AAT_NONE
    for suffix in ('Spear','Echo'):
        body=prop(default('Combat/BP_Hainuo'+suffix),'body')
        assert prop(body,'static_mesh').get_name()=='Hainuo_PrototypeStaff'
    plants=[c for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors() if '_Foliage_' in a.get_actor_label() and a.get_actor_label().startswith('Bush_') for c in a.get_components_by_class(u.StaticMeshComponent)]
    assert len(plants)>=96 and not any(prop(c,'receives_decals') for c in plants)
    assert abs(prop(prop(default('Combat/BP_MiladyDrone'),'model'),'relative_scale3d').x-1.45)<.01
    palette=asset('Presentation/CombatFX/DA_CombatEffects')
    assert len(prop(palette,'motion_cues'))==12
    cloud=next(v for k,v in prop(palette,'styles').items() if 'LiuEr.CloudRecall' in k.export_text())
    assert prop(cloud,'particle_scale')<.55 and prop(cloud,'primary_color').b>.9
    blueprints=u.get_editor_subsystem(u.WidgetBlueprintEditorSubsystem)
    ids={e.widget.get_name() for e in blueprints.get_widgets(asset('UI/WBP_BattleHUD')).widgets if e.widget}
    needed=set('HeroPortrait LevelBadge HealthBar ManaBar HPValue MPValue ExperienceBar StatsLine JungleClock MatchClock BlueScore RedScore QuickBuyButton SoloButton LockHeroButton Minimap'.split())
    needed.update('Icon'+k for k in 'QWET')
    needed.update('Bag'+str(i) for i in range(6))
    needed.update('ShopIcon'+str(i) for i in range(9))
    needed.update('SkillHint'+str(i)+k for i in range(3) for k in 'QWE')
    assert needed<=ids,needed-ids
    u.log('PHASE9 ASSETS PASS 22 icons, 12 abilities, 2 spears, '+str(len(plants))+' foliage, '+str(len(ids))+' HUD widgets')

requested={}
def capture(pc,index):
    name=names[index-1] if isinstance(index,int) else index
    path=folder.parent/'Saved/Screenshots/WindowsEditor'/(name+'.png')
    requested[name]=(path,path.stat().st_mtime_ns if path.exists() else None)
    assert u.MobaAnimTools.capture_game(pc,name),name
    u.log('PHASE9 SHOT '+name)

cases={'botHainuo':None,'botLiuEr':None,'botMilady':None,'sun9':('LiuEr','Hainuo'),'sea9':('Hainuo','LiuEr'),'volt9':('Milady','Hainuo')}
queue=list(cases)
result=dict(running=False,failures=[],start=time.monotonic())
def complete(failed):
    key=queue.pop(0)
    result['running']=False
    if failed:result['failures'].append(key)
def run_next(_):
    if result['running'] or u.EditorLevelLibrary.get_pie_worlds(True):return
    if not queue or time.monotonic()-result['start']>900:
        u.unregister_slate_post_tick_callback(result['callback'])
        u.EditorPythonScripting.set_keep_python_script_alive(False)
        for name,(path,last) in requested.items():
            assert path.exists() and path.stat().st_mtime_ns!=last and path.stat().st_size>50000,name
            with path.open('rb') as f:w,h=struct.unpack('>II',f.read(24)[16:24])
            u.log(f'PHASE9 FRAME {name} {w}x{h}')
            assert (w,h)==(1920,1080),(name,w,h)
        assert not result['failures'] and not queue,result
        assert set(names)<=requested.keys(),set(names)-requested.keys()
        for name,(path,_) in requested.items():
            shutil.copy2(path,(out if name in names else extra)/path.name)
        u.log('PHASE9 SHOWCASE PASS 12/12')
        return
    key=queue[0]
    solo=cases[key] is None
    result['running']=True
    u.log('CASE '+key)
    ctx=dict(stage='6',selection=True,phase7=True,folder=folder,case=key,completion=complete,prop=prop,
             capture=capture,solo9=solo,showcase9=True)
    try:
        for file in ['VerifyMoba','Test8Scenes','Test9Solo' if solo else 'Test9Actions']:
            p=folder/(file+'.py')
            exec(compile(p.read_text(encoding='utf8'),str(p),'exec'),ctx)
        if not solo:ctx['roster'].update(cases)
    except Exception:
        u.log_error(traceback.format_exc())
        if 'done' in ctx:
            ctx['state']['error']=True
            ctx['done']()
        else:complete(True)
inspect9()
u.EditorPythonScripting.set_keep_python_script_alive(True)
result['callback']=u.register_slate_post_tick_callback(run_next)
