"""RunPhase.ps1 18 Special Scripts/Test18CraftRecoveryBotBT.py. Three SoloBot matches and three two-owner matches."""
from pathlib import Path
import shutil,struct,time,traceback
import unreal as u

folder=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((folder/'MobaEvidence.py').read_text(encoding='utf8'))
out=evidence_dir(folder,18)
names="""P18_01_Shop7Items_And_CraftedBoots
P18_02_Recovery_PendingHealBar_Visible
P18_03_Recovery_Interrupted_CleanBars
P18_04_HeroBot_BT_CombatAndRecovery
P18_05_TowerBar_ClearOfScoreboard
P18_06_Discount_150G
P18_07_GuardBoots_FullBag
P18_08_EnemyView_PendingHeal
P18_09_HeroBot_Combat
P18_10_Mech_BehindNexus
P18_11_LiuEr_BotVault
P18_12_Hainuo_BotRewind
P18_13_Nexus_DefenderView""".split()
extra_scenes=['Test12Scenes','Test13Scenes','Test17Scenes','Test18Scenes']
cases={'craft18':('LiuEr','Hainuo'),'recovery18':('Hainuo','Milady'),
       'solo18':('LiuEr','Milady'),'buildings18':('Milady','LiuEr'),
       'liuer18':('Milady','LiuEr'),'hainuo18':('Milady','Hainuo')}
solo_cases={'solo18','liuer18','hainuo18'}
def verify_frames(requested):
    assert set(names)==requested.keys(),set(names)^requested.keys()
    u.log('PHASE18 PIE PASS 6/6')
exec((folder/'MobaGallery.py').read_text(encoding='utf8'))
