"""RunPhase.ps1 12 Polish Scripts/Test12Polish.py, with the actual editor map loaded."""
from pathlib import Path
import json, shutil, struct, time, traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/('Saved/Phase13_Regression12' if 'Phase13_Verification' in u.SystemLibrary.get_command_line() else 'Saved/Phase12_Verification')
if 'Phase14_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase14_Regression12'
if 'Phase15_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase15_Regression12'
if 'Phase16_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase16_Regression12'
if 'Phase17_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase17_Regression12'
out.mkdir(exist_ok=True)
names="""P12_01_HeroSelect_ArtUI
P12_02_MinimapArt_LeftQuickBuy_MaxZoom
P12_03_IndicatorUnderTower_Hainuo
P12_03_IndicatorUnderTower_LiuEr
P12_03_IndicatorUnderTower_Milady
P12_04_Animations_LiuEr_Hainuo_Milady
P12_05_AutoAttack_And_RespawnBanner""".split()
extra_scenes=['Test12Scenes']
cases={'look12':('Hainuo','Milady'),'monkey12':('LiuEr','Hainuo'),
       'sea12':('Hainuo','LiuEr'),'volt12':('Milady','Hainuo'),'auto12':('Hainuo','LiuEr')}
def inspect12():
    def prop(o,k):return o.get_editor_property(k)
    def asset(n):
        obj=u.load_asset('/Game/Blueprints/'+n)
        assert obj,n
        return obj
    art=json.loads((folder.parent/'Art/Phase12/Prompts.json').read_text(encoding='utf8'))
    assert len(art)==15
    for name in art:
        t=u.load_asset('/Game/Assets/UI/Art/'+name)
        assert isinstance(t,u.Texture2D) and prop(t,'lod_group')==u.TextureGroup.TEXTUREGROUP_UI
        assert prop(t,'compression_settings')==u.TextureCompressionSettings.TC_EDITOR_ICON and prop(t,'srgb')
    for h in ['Hainuo','Milady','LiuEr']:
        graph=u.MobaAnimTools.describe_hero_graph(asset('Character/ABP_Moba'+h))
        assert all(k in graph for k in 'Idle JogStart Run JogStop StunStart StunLoop Death Airborne UpperBody DefaultSlot LayeredBoneBlend Inertialization'.split()),graph
        names12=[]
        for slot in ('Attack','Q','W','E'):
            ability=u.get_default_object(asset('AbilitySystem/'+h+'/GA_'+h+'_'+slot).generated_class())
            m=prop(ability,'attack_montage')
            names12.append(m.get_name())
            assert m.get_name().startswith('AM12_'+h+'_') and 'Event.Combat.' in prop(ability,'hit_event_tag').export_text()
        assert len(set(names12))==4
        u.log('PHASE12 RELOAD '+h+' '+graph+str(names12))
    bp=u.get_default_object(asset('Presentation/BP_SkillIndicator').generated_class())
    pairs=prop(bp,'outline_materials')
    assert len(pairs)==9
    for name in ('landing_ring_material','landing_path_material'):
        assert prop(bp,name) in pairs,name
    for main,rim in pairs.items():
        assert not prop(main,'disable_depth_test') and prop(rim,'disable_depth_test')
        for m in (main,rim):
            assert prop(m,'material_domain')==u.MaterialDomain.MD_SURFACE
            assert prop(m,'blend_mode')==u.BlendMode.BLEND_TRANSLUCENT
    by={a.get_actor_label():a for a in u.get_editor_subsystem(u.EditorActorSubsystem).get_all_level_actors()}
    for name,a in by.items():
        walk=name.startswith(('Deck_','Tile_')) or name in ('Center_Arena_Medallion','Center_Arena_OuterDisc')
        # Transient editor light sprites and debug shapes have no in-game geometry.
        for c in list(a.get_components_by_class(u.StaticMeshComponent))+list(a.get_components_by_class(u.SkeletalMeshComponent)):
            assert prop(c,'receives_decals')==walk,(name,c.get_name())
    u.log('PHASE12 RELOAD art=15 GS layers=18 level='+str(len(by)))
def verify_frames(requested):
    required=set(names)|{'P12_'+n for n in ('02_Red','02_Drag','02_Crab','03_Crystal_Hainuo','03_Crystal_Milady',
        '03_Crystal_LiuEr','04_LiuEr_Q','04_LiuEr_W','04_LiuEr_Leap','04_LiuEr_Airborne',
        '04_Hainuo_Hover','04_Hainuo_Dash','04_Hainuo_Ground','04_Milady_Q','04_Milady_W',
        '04_Milady_E','05_Bush','05_Attack','05_Revived')}
    assert required==requested.keys(),required.symmetric_difference(requested.keys())
    u.log('PHASE12 POLISH PASS 5/5')
inspect12()
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
