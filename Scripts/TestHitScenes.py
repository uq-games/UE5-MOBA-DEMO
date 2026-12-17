"""First-use regression. Keep the real decals and particle layers enabled on both clients."""
def hit_decals(server,clients,pcs):
    x,z,b,r=yield from show9(server,clients,pcs,170,1490)
    for key in ['Strike','Repeat','Sunk']:
        skill=key=='Sunk'
        dx,dy=(130,97.5) if skill else (68,51)
        goto(x,-dx,240-dy)
        goto(z,dx,240+dy)
        yield .46
        events(z,True)
        yield from cast(b,'Q' if skill else 'A',z,0)
        if not skill:
            yield .09
            press(b,'StopMove')
        yield from waitfor(lambda:bool(events(z)),.75)
        actor='GCN_LiuEr_Sunk' if skill else 'BP_FX_LiuEr_Strike'
        material='M_SunSigil' if skill else 'M_SunImpact'
        for i in range(8):
            yield 0
            capture(b,f'PHI_{key}_{i:02}')
            if i==1:
                for view,pc in [('attacker',b),('victim',r)]:
                    actors=G.get_all_actors_of_class(pc,u.Actor)
                    fx=[a for a in actors if a.get_name().startswith(actor)]
                    decals=[c.get_decal_material().get_name() for a in fx for c in a.get_components_by_class(u.DecalComponent)
                            if c.is_visible() and c.get_decal_material()]
                    check(key+' original visible decal '+view,any(material in d for d in decals),decals)
                    layers=[prop(c,'template').get_name() for a in fx for c in a.get_components_by_class(u.ParticleSystemComponent)
                            if c.is_visible() and prop(c,'template')]
                    expected=['OffensiveGroundInteraction'] if skill else ['Primary_ImpactFirey','Primary_Trail']
                    check(key+' original particles '+view,all(any(s in n for n in layers) for s in expected),layers)
                    if skill:
                        check('Q rock ridge alive '+view,any(a.get_name().startswith('MobaVolumeFX') for a in actors))
        yield .95
        check(key+' single hit',len(events(z))==1 and near(events(z)[0],161 if skill else 60),events(z))
