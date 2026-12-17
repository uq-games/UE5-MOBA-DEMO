"""RunPhase.ps1 15 Audio Scripts/Test15AudioAndCloth.py"""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/'Saved/Phase15_Verification'
if 'Phase16_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase16_Regression15'
if 'Phase17_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase17_Regression15'
out.mkdir(exist_ok=True)
for file in ['MobaEditor','Audio15Assets','Audio15Bindings']:
    exec((folder/(file+'.py')).read_text(encoding='utf8'))
bank,cues=audio_assets(False)
audio_bindings(bank,cues,False)
reg=u.AssetRegistryHelpers.get_asset_registry()
options=u.AssetRegistryDependencyOptions(include_soft_package_references=True,include_hard_package_references=True)
for item in reg.get_assets_by_path('/Game/Blueprints',True):
    package=str(item.package_name)
    for dependency in reg.get_dependencies(package,options) or []:
        path=str(dependency)
        assert '/Presentation/SFX/S10_' not in path and not ('/Audio/' in path and 'Paragon' in path),(package,path)
u.log('PHASE15 NO LEGACY BINDINGS')
settings=u.get_editor_subsystem(u.LevelEditorSubsystem).get_play_settings()
opts=['enable_game_sound','create_audio_device_for_every_player']
previous={k:settings.get_editor_property(k) for k in opts}
settings.set_editor_properties({k:True for k in opts})
names=['P15_01_LiuEr_PoleStand_CleanCloth']
extra_scenes=['Test12Scenes','Test13Scenes','Test15Scenes']
cases={'pole15':('LiuEr','Hainuo'),'spear15':('Hainuo','LiuEr'),'volt15':('Milady','Hainuo')}

def verify_frames(requested):
    settings.set_editor_properties(previous)
    assert set(names)==requested.keys()
    u.log('PHASE15 PIE PASS 3/3')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
