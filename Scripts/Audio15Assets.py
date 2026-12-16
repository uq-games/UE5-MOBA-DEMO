"""Editor-only import and graph verification. Execute after MobaEditor."""
exec((scripts/'Audio15System.py').read_text(encoding='utf8'))
exec((scripts/'Audio15Catalog.py').read_text(encoding='utf8'))

def audio_assets(write):
    system=audio_system(write)
    wave_folder=audio_root+'Waves'
    if write:
        jobs=[]
        for key in catalog:
            for name in variants(key):
                path=scripts.parent/'AudioSource15'/(name+'.wav')
                task=u.AssetImportTask()
                task.set_editor_properties(dict(filename=str(path),destination_path=wave_folder,
                    automated=True,save=True,replace_existing=True,factory=u.SoundFactory()))
                jobs.append(task)
        tools.import_asset_tasks(jobs)
    cues={}
    for key,(bus,count,length,layers) in catalog.items():
        path=audio_root+'Cues/C15_'+key
        cue=create(path,u.SoundCue,u.SoundCueFactoryNew()) if write else load(path)
        waves=[load(wave_folder+'/'+name) for name in variants(key)]
        assert len(set(w.get_path_name() for w in waves))==count,key
        att=dict(Structure='StructureHeavy',MinionAmbient='MinionSoft').get(bus,'HeroCombat')
        con='MinionSwarm' if bus=='MinionAmbient' else 'BasicHits' if bus=='CombatImpact' or key in ('CannonHit','StructureHit') else None
        assert u.MobaAudioTools.variant_graph(cue,waves,system['SC_'+bus],
            None if bus=='UI' else system['ATT_'+att],system['CON_'+con] if con else None,
            key in loops,write),key
        if write:save(cue)
        cues[key]=cue
    path=audio_root+'DA_BattleAudio'
    if write:
        factory=u.DataAssetFactory()
        typ=cls('MobaBattleAudio')
        factory.set_editor_property('data_asset_class',typ)
        bank=create(path,typ,factory)
        bank.modify()
        bank.set_editor_properties(dict(clips=cues,impact_duck=system['SM_BigImpactDuck'],
                                        heavy_events=['C15_'+k for k in sorted(heavy)]))
        save(bank)
    bank=load(path)
    assert all(bank.get_editor_property('clips')[k]==v for k,v in cues.items())
    assert bank.get_editor_property('impact_duck')==system['SM_BigImpactDuck']
    assert set(map(str,bank.get_editor_property('heavy_events')))=={'C15_'+k for k in heavy}
    u.log('PHASE15 GRAPHS PASS %d cues %d waves'%(len(cues),sum(v[1] for v in catalog.values())))
    return bank,cues
