"""UE Python. Shared creation/verification of the audio buses and modulation graphs."""
audio_root='/Game/Assets/Audio/'
def audio_system(write):
    result={}
    def make(name,typ,factory,value,extra=0):
        path=audio_root+'System/'+name
        obj=create(path,typ,factory()) if write else load(path)
        ambient=result.get('SC_MinionAmbient')
        assert u.MobaAudioTools.system_asset(obj,value,extra,ambient,write),name
        if write:save(obj)
        result[name]=obj
    for track,gain in dict(HeroCombat=1,CombatImpact=.95,Structure=.95,MinionAmbient=.65,UI=.85).items():
        make('SC_'+track,u.SoundClass,u.SoundClassFactory,gain,int(track=='UI'))
    for track,inner,outer in [('HeroCombat',900,2800),('MinionSoft',550,1750),('StructureHeavy',1000,3200)]:
        make('ATT_'+track,u.SoundAttenuation,u.SoundAttenuationFactory,inner,outer)
    make('CON_BasicHits',u.SoundConcurrency,u.SoundConcurrencyFactory,5)
    make('CON_MinionSwarm',u.SoundConcurrency,u.SoundConcurrencyFactory,3,.065)
    make('SM_BigImpactDuck',u.SoundMix,u.SoundMixFactory,.62,10**(-4/20))
    assert len(result)==11
    return result
