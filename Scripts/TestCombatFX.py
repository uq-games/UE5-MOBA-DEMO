"""Run the normal ability cases with extra rendering and lifetime probes."""
fx_tests={
    'vault':('SunSigil','SunImpact'),
    'rush':('SunSigil','SunImpact','SunRush'),
    'forms':('TideSigil','Sweep'),
    'field':('VoltSigil','VoltImpact'),
    'home':('TideSigil','Cloud'),
    'tower7':('TideSigil','TideImpact'),
    'planes':('VoltLock',),
    'army':('VoltImpact',),
}
original_test=globals()[case]
def fx_run(server,clients,pcs):
    palette=G.get_game_state(server).get_editor_property('combat_effects')
    styles=palette.get_editor_property('styles')
    check('FX palette loaded',len(styles)>=28 and all(v.get_editor_property('ground') for v in styles.values()))
    active=cls('GCN_Sigil')
    burst=cls('SkillImpact')
    seen=[set(),set(),set()]
    worlds=[pcs['Blue'],pcs['Red'],server]
    # Preserve sub-second input windows when shader compilation stalls the offscreen renderer.
    # All three PIE worlds and all gameplay clocks advance at the same rate.
    if case in ('field','rush'):
        for w in (server,*clients):G.set_global_time_dilation(w,.50)
    photos=set()
    start={}
    def sample():
        for index,w in enumerate(worlds):
            for actor in units(w,active)+units(w,burst):
                for c in actor.get_components_by_class(u.DecalComponent):
                    if not c.is_visible():continue
                    mat=c.get_decal_material()
                    if not isinstance(mat,u.MaterialInstanceDynamic):continue
                    name=mat.get_editor_property('parent').get_name().removeprefix('M_')
                    seen[index].add(name)
                    seen[index].add(actor.get_class().get_name())
                    if index==0 and name in fx_tests[case] and name not in photos:
                        age=now(server)-start.setdefault(name,now(server))
                        if age>(1.3 if case=='field' and name=='VoltSigil' else .095):
                            shot(pcs['Blue'],'FX_'+case+'_'+name)
                            photos.add(name)
                for c in actor.get_components_by_class(u.ParticleSystemComponent):
                    p=c.get_editor_property('template')
                    if p and c.is_visible():seen[index].add(p.get_name())
    for delay in original_test(server,clients,pcs):
        end=now(server)+delay
        sample()
        yield 0
        while now(server)<end:
            sample()
            yield 0
    # Killing a marked hero can spawn fresh mechs, each with its own future impact.
    # Check the lifetime of the actual observed actors independently of later spawns.
    previous=[a for w in clients for a in units(w,burst)]
    yield 1.55
    sample()
    u.log('FX SEEN '+case+' '+str([sorted(s) for s in seen]))
    check('FX no visuals on dedicated server',not seen[2])
    for name in fx_tests[case]:
        check('FX owner '+name,name in seen[0])
    layers={'vault':'P_Wukong_GreatSage_Toggle_StaffSwirls','rush':'p_StaffExtend_Shockwave',
            'forms':'P_Gideon_Ultimate_Undertow','home':'P_Wukong_GreatSage_DJE_CloudStep','field':'P_Turret_DamageFX'}
    if case in layers:
        check('FX local particle '+layers[case],layers[case] in seen[0])
    if case in ('rush','forms','field'):
        check('FX opposing client sees '+layers[case],layers[case] in seen[1])
    if case=='tower7':
        check('FX restored tower effect on client','BP_FX_Hainuo_TurretRewind_C' in seen[0])
        check('FX no hidden tower rewind at enemy fountain','BP_FX_Hainuo_TurretRewind_C' not in seen[1])
    if case=='planes':
        check('FX drone on owner and opponent',all('GCN_Milady_Drone_C' in s and 'VoltLock' in s for s in seen[:2]))
    if case=='forms':
        check('FX anchor on owner and visible opponent',all('GCN_Hainuo_Anchor_C' in s for s in seen[:2]))
        check('FX sweep and domain on client',{'BP_FX_Hainuo_Sweep_C','GCN_Hainuo_Domain_C'}<=seen[0])
    if case=='army':
        check('FX summoned mech explosion','BP_FX_Milady_MechExplode_C' in seen[0])
    names={'vault':'LiuEr_PoleVault','rush':'LiuEr_UltClones','forms':'Hainuo_Domain',
           'field':'Milady_UltMark','home':'LiuEr_CloudRecall','tower7':'Hainuo_Domain','planes':'Milady_Drone'}
    if case in names:
        def cleaned(w):
            return not any(a.get_components_by_class(u.StaticMeshComponent) or a.get_components_by_class(u.ParticleSystemComponent) or
                           any(d.is_visible() for d in a.get_components_by_class(u.DecalComponent))
                           for a in units(w,active) if names[case] in a.get_class().get_name())
        check('FX expired cue cleared on both clients',all(cleaned(w) for w in clients))
    check('FX transient impacts retired',not any(u.SystemLibrary.is_valid(a) for a in previous)
          and all(a.get_game_time_since_creation()<1.55 for w in clients for a in units(w,burst)))
globals()[case]=fx_run
