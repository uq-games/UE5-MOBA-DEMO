"""Generate mono PCM sound effects. No recorded samples or dialogue dependencies."""
from pathlib import Path
from math import sin, exp, tau
from random import Random
from array import array
import wave
import unreal as u
scripts=Path(u.Paths.convert_relative_path_to_full(u.Paths.project_dir()))/'Scripts'
exec((scripts/'MobaEditor.py').read_text(encoding='utf8'))
folder=base+'Presentation/SFX'
temp=scripts.parent/'Saved/Phase10_Verification/SFX'
temp.mkdir(exist_ok=True,parents=True)
rate=48000
jobs=[]
def render(name,notes,length=.21,step=.065,noise=0.,slide=0.):
    # Decaying inharmonic chimes and filtered transients. Pitch sweeps settle exponentially.
    rng=Random(name)
    buf=[0.] * int(rate*(length+step*len(notes)))
    for j,hz in enumerate(notes):
        low=slow=0.
        for i in range(int(rate*length)):
            t=i/rate
            phase=tau*hz*(t+slide*.033*(1-exp(-t/.033)))
            low+=.35*(rng.uniform(-1,1)-low)
            slow+=.06*(low-slow)
            tone=sin(phase)+.29*sin(2.008*phase)+.13*sin(3.95*phase)
            transient=(low-slow)*noise*exp(-t*14)
            env=min(1,t/.003)*exp(-6*t/length)*min(1,(length-t)*100)
            buf[i+int(j*step*rate)]+=env*(tone+transient)
    scale=19400/max(map(abs,buf))
    path=temp/('S10_'+name+'.wav')
    with wave.open(str(path),'wb') as f:
        f.setparams((1,2,rate,0,'NONE','NONE'))
        f.writeframes(array('h',(round(v*scale) for v in buf)).tobytes())
    if not assets.does_asset_exist(folder+'/'+path.stem):
        task=u.AssetImportTask()
        task.set_editor_properties(dict(filename=str(path),destination_path=folder,automated=True,save=True))
        jobs.append(task)
for name,notes in dict(Select=[740],Lock=[494,740],Recall=[370,494,554,740],Revive=[494,740,988],
                       Kill=[294,440,587],FirstBlood=[247,370,494,740],Objective=[196,294,392],
                       Victory=[392,494,587,784,988],Defeat=[392,330,294,247],LowMana=[330,247],
                       Cooldown=[370,330],Shop=[988,1480],Level=[587,740,880,1175]).items():
    long=name in ('Victory','Defeat','Recall','Revive')
    render(name,notes,.73 if long else .24,.145 if long else .06)
render('Fall',[220,147,98],.45,.07,1.,.68)
render('Collapse',[86,71,58],.61,.079,3.6,1.3)
render('Hit',[124],.16,noise=3.3,slide=1.6)
render('Critical',[155,622],.28,.017,2.1,1.4)
for hero,hz,bite,bend in [('LiuEr',138,4.8,1.1),('Hainuo',370,.85,-.62),('Milady',587,.46,1.2)]:
    for slot,ratio in [('Attack',1.),('Q',1.5),('W',1.25),('E',.75)]:
        render(hero+slot,[hz*ratio,hz*ratio*1.5],.38 if slot=='E' else .17,.035,bite,bend)
if jobs:tools.import_asset_tasks(jobs)
def effect(name):
    obj=load(folder+'/S10_'+name)
    assert isinstance(obj,u.SoundWave),name
    return obj
number=asset_class(base+'Presentation/BP_DamageNumber')
signals={key+'_sound':effect(name) for key,name in zip(
    'select lock recall revive first_blood kill objective victory defeat low_mana cooldown'.split(),
    'Select Lock Recall Revive FirstBlood Kill Objective Victory Defeat LowMana Cooldown'.split())}
for hero in ['LiuEr','Hainuo','Milady']:
    data=load(base+'Heroes/DA_Hero_'+hero)
    data.modify()
    data.set_editor_properties(signals)
    save(data)
    setup(load(base+'Character/BP_Hero_'+hero),death_sound=effect('Fall'),recovery_number=number)
    for slot in ['Attack','Q','W','E']:
        setup(load(gas+hero+'/GA_'+hero+'_'+slot),activation_sound=effect(hero+slot),
              impact_sound=effect('Hit'),crit_sound=effect('Critical'))
setup(load(gas+'GameplayCues/GCN_Combat_Hit'),hit_sound=effect('Hit'))
setup(load(player+'BP_PlayerController'),level_sound=effect('Level'),shop_sound=effect('Shop'),reward_number=number)
for side in ['Blue','Red']:
    for kind in ['Turret','Nexus']:
        setup(load(structures+'BP_'+kind+'_'+side),destruction_sound=effect('Collapse'))
u.log('PHASE10E ASSEMBLED 29 instrumental effects')
