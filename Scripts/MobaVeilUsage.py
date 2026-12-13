# Run inside the editor, before PIE. Hero mesh sections include cloth and morph targets.
veil=load(base+'Vision/M_BushVeil')
library=u.MaterialEditingLibrary
for feature in ['Clothing','MorphTargets']:
    usage=getattr(u.MaterialUsage,next(k for k in dir(u.MaterialUsage) if k.replace('_','').endswith(feature.upper())))
    if not library.has_material_usage(veil,usage):
        veil.modify()
        library.set_base_material_usage(veil,usage,True)
        library.recompile_material(veil)
        save(veil)
    assert library.has_material_usage(veil,usage)
    u.log('Moba veil '+feature+' enabled')
