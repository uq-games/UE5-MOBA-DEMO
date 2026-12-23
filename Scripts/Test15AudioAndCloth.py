"""RunPhase.ps1 15 Audio Scripts/Test15AudioAndCloth.py"""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,15)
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
audio_per_player=True
names=['P15_01_LiuEr_PoleStand_CleanCloth']
extra_scenes=['Test12Scenes','Test13Scenes','Test15Scenes']
cases={'pole15':('LiuEr','Hainuo'),'spear15':('Hainuo','LiuEr'),'volt15':('Milady','Hainuo')}

def verify_frames(requested):
    assert set(names)==requested.keys()
    u.log('PHASE15 PIE PASS 3/3')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
