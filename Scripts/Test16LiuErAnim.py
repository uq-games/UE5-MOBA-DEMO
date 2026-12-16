"""RunPhase.ps1 16 Action Scripts/Test16LiuErAnim.py"""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u
scripts=folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
exec((scripts/'Actions16.py').read_text(encoding='utf8'))
out=path16
verify16()
extra_scenes=['Test12Scenes','Test13Scenes','Test16Scenes']
cases={'swing16':('LiuEr','Hainuo')}
def verify_frames(requested):
    expected={'P16_'+k+'_'+p for k in actions16 for p in ('Windup','Impact','Follow')}|{'P16_Charge','P16_FirstContact'}
    assert expected==requested.keys(),expected.symmetric_difference(requested)
    u.log('PHASE16 ANIM PASS 7/7')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
