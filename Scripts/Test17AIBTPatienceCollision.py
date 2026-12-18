"""RunPhase.ps1 17 Special Scripts/Test17AIBTPatienceCollision.py"""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,17)
names="""P17_01_MidWaveCleared_PushToTower
P17_02_TowerDown_PushToNexus
P17_03_Neutral_PatienceDraining
P17_04_Neutral_ReturnedToSpawnHome
P17_05_LiuEr_LeapOverMinions_FullHit
P17_06_LiuEr_W_OverMinions_FullHit""".split()
extra_scenes=['Test12Scenes','Test13Scenes','Test17Scenes']
cases={'lane17':('Milady','Hainuo'),'camp17':('Hainuo','LiuEr'),'arc17':('LiuEr','Hainuo')}
def verify_frames(requested):
    assert set(names)==requested.keys(),set(names)^requested.keys()
    u.log('PHASE17 PIE PASS 3/3')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
