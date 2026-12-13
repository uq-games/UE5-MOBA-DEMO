def data(path,name,**values):
    f=u.DataAssetFactory()
    f.set_editor_property('data_asset_class',cls(name))
    obj=create(path,cls(name),f)
    obj.modify()
    obj.set_editor_properties(values)
    return save(obj)
def modifiers(values):
    out=[]
    for name,value in values.items():
        prop='/Script/MobaDemo.MobaAttributeSet'
        op='MultiplyAdditive' if name=='MoveSpeed' and value<=2 else 'AddBase'
        m=u.GameplayModifierInfo()
        m.import_text(f"""(Attribute=(AttributeName="{name}",Attribute={prop}:{name},AttributeOwner="/Script/CoreUObject.Class'{prop}'"),ModifierOp={op},ModifierMagnitude=(MagnitudeCalculationType=ScalableFloat,ScalableFloatMagnitude=(Value={value})))""")
        out.append(m)
    return out
def infinite(path,**values):
    return setup(bp(path,u.GameplayEffect),duration_policy=u.GameplayEffectDurationType.INFINITE,modifiers=modifiers(values))
exec((scripts/'MobaHeroEffects.py').read_text(encoding='utf8'))
