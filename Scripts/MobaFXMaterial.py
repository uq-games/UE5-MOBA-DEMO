"""Shared three-ink decal builder. Execute inside the editor after MobaEditor.py."""
edit = u.MaterialEditingLibrary
sky = ((.012, .046, .098), (.14, .78, 1), (.77, .97, 1))

# Masks are independent of the palette. Only the primary strokes and highlights emit.
prelude = """
float2 p = (Coord * 2 - 1) / .96;
float r = length(p), a = atan2(p.y, p.x + .00001);
float aa = clamp(.65 * fwidth(r), .002, .045);
float t = max(ClockTime - Birth, 0.);
float phase = saturate(t / max(.01, Span));
float d = abs(r - .972);
float rim = 1 - smoothstep(.027, .038+aa, d);
float ink = 1 - smoothstep(.005, .011+aa, d);
float gold = 0, wash = Fill, fade = 1;
float inside = 1 - smoothstep(.99, 1.01, r);
"""
finish = """
float stroke = saturate(max(ink,gold));
float opacity = max(min(wash, .22), max(.78*saturate(rim), .92*stroke));
return float3(max(.26*(1-saturate(rim)),saturate(ink)), saturate(gold), saturate(inside*fade)*opacity);
"""

def decal(path, body, palette=sky, fill=.14, glow=1.4, **params):
    assert 0 <= fill <= .22 and 1.15 <= glow <= 2
    obj = create(path, u.Material, u.MaterialFactoryNew())
    obj.modify()
    edit.delete_all_material_expressions(obj)
    obj.set_editor_properties(dict(material_domain=u.MaterialDomain.MD_DEFERRED_DECAL,
                                   blend_mode=u.BlendMode.BLEND_TRANSLUCENT))
    def node(kind, x, y, **opts):
        n = edit.create_material_expression(obj, getattr(u, 'MaterialExpression'+kind), x, y)
        if opts: n.set_editor_properties(opts)
        return n
    def scalar(key, value, y):
        return node('ScalarParameter', -1550, y, parameter_name=key, default_value=float(value))
    def custom(label, code, args, x, y, size=3):
        n = node('Custom', x, y)
        slots = []
        for key in args:
            i = u.CustomInput()
            i.set_editor_property('input_name', key)
            slots.append(i)
        n.set_editor_properties(dict(inputs=slots, output_type=getattr(u.CustomMaterialOutputType,'CMOT_FLOAT'+str(size)),
                                     description=label, code=code))
        for k, v in args.items():
            assert edit.connect_material_expressions(v, '', n, k), k
        return n
    def output(expr, prop):
        assert edit.connect_material_property(expr, '', getattr(u.MaterialProperty,'MP_'+prop))
    args = dict(Coord=node('TextureCoordinate',-1550,-420), ClockTime=node('Time',-1550,-210))
    for i,(k,v) in enumerate(dict(Birth=0,Span=1.5,Fill=fill,**params).items()):
        args[k] = scalar(k,v,i*175)
    mask = custom(obj.get_name(), prelude + body + finish, args,-1100,0)
    colors = {k:node('VectorParameter',-820,420+i*250,parameter_name=k,default_value=u.LinearColor(*rgb,1))
              for i,(k,rgb) in enumerate(zip(('DarkRimColor','PrimaryColor','CoreColor'),palette))}
    output(custom('Alpha','return M.z;',dict(M=mask),-430,250,1),'OPACITY')
    output(custom('Ink','return lerp(lerp(DarkRimColor,PrimaryColor,M.x),CoreColor,M.y);',
                  dict(M=mask,**colors),-430,-250),'BASE_COLOR')
    output(custom('Blade','return clamp(Gain,1.15,2.)*lerp(PrimaryColor*.53*M.x,CoreColor,M.y);',
                  dict(M=mask,PrimaryColor=colors['PrimaryColor'],CoreColor=colors['CoreColor'],
                       Gain=scalar('Gain',glow,-640)),-430,0),'EMISSIVE_COLOR')
    edit.recompile_material(obj)
    save(obj)
    u.log('FX MATERIAL '+path)
    return obj
