"""RunPhase.ps1 13 Feel Scripts/Test13FeelAndVFX.py"""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
out=folder.parent/'Saved/Phase13_Verification'
if 'Phase14_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase14_Regression13'
if 'Phase15_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase15_Regression13'
if 'Phase16_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase16_Regression13'
if 'Phase17_Verification' in u.SystemLibrary.get_command_line():out=folder.parent/'Saved/Phase17_Regression13'
out.mkdir(exist_ok=True)
names="""P13_01_AutoAttack_And_AttackMove
P13_02_Hainuo_HorizontalSpear_3DDomain
P13_03_LiuEr_PoleStandW_OffsetRect
P13_04_LiuEr_3DRockUlt_And_QWRidge
P13_05_Milady_SimpleQIndicator_3DDrop_UltCore
P13_06_StatIcons_And_HeroSelectText""".split()
extra_scenes=['Test12Scenes','Test13Scenes']
cases={'attack13':('Hainuo','LiuEr'),'sea13':('Hainuo','LiuEr'),
       'pole13':('LiuEr','Hainuo'),'volt13':('Milady','Hainuo')}
def verify_frames(requested):
    required=set(names)|{'P13_'+n for n in ('02_Pierce','02_Anchor','04_Q_Ridge','04_W_Ridge',
        '05_Airdrop','05_Field','05_Implosion','06_LeapGuide_Stats')}
    assert required==requested.keys(),required.symmetric_difference(requested.keys())
    u.log('PHASE13 FEEL PASS 4/4')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
