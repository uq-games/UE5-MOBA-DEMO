"""RunPhase.ps1 14 Combat Scripts/Test14ComboAINexus.py"""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/'Saved/Phase14_Verification'
if 'Phase15_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase15_Regression14'
if 'Phase16_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase16_Regression14'
if 'Phase17_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase17_Regression14'
out.mkdir(exist_ok=True)
names="""P14_01_LiuEr_W_LandingRing_And_CobaltIndicators
P14_02_LiuEr_2A1A3A_ComboFlow
P14_03_Nexus_CounterAttack
P14_04_MinionAndMech_NoStuck""".split()
extra_scenes=['Test12Scenes','Test13Scenes','Test14Scenes']
cases={'combo14':('LiuEr','Hainuo'),'defense14':('Hainuo','LiuEr'),'traffic14':('Milady','LiuEr')}
def verify_frames(requested):
    required=set(names)|{'P14_'+n for n in ('01_LiuEr_W_Forward','01_Hainuo_Cobalt','01_Milady_Cobalt','03_Blue_Nexus','04_Nexus_Approach')}
    assert required==requested.keys(),required.symmetric_difference(requested.keys())
    u.log('PHASE14 COMBAT PASS 3/3')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
