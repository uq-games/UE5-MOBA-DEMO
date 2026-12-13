# Override incompatible imported material slots only on our summon blueprint.
def mech_material(b):
    c=comp(defaults(b),'mesh')
    material=create(minions+'M_MechAlloy',u.Material,u.MaterialFactoryNew())
    material.modify()
    edit=u.MaterialEditingLibrary
    edit.delete_all_material_expressions(material)
    material.set_editor_property('used_with_skeletal_mesh',True)
    def make(kind,x,y,**props):
        expr=edit.create_material_expression(material,getattr(u,'MaterialExpression'+kind),x,y)
        expr.set_editor_properties(props)
        return expr
    def output(node,key):
        assert edit.connect_material_property(node,'',getattr(u.MaterialProperty,'MP_'+key))
    output(make('Constant3Vector',-420,-220,constant=u.LinearColor(.078,.16,.22,1)),'BASE_COLOR')
    output(make('Constant',-400,-70,r=.68),'METALLIC')
    output(make('Constant',-400,25,r=.34),'ROUGHNESS')
    rim=make('Fresnel',-940,180,exponent=3.8,base_reflect_fraction=.01)
    tint=make('Constant3Vector',-940,370,constant=u.LinearColor(.1,.9,1.45,1))
    edge=make('Multiply',-450,200)
    assert edit.connect_material_expressions(rim,'',edge,'A')
    assert edit.connect_material_expressions(tint,'',edge,'B')
    output(edge,'EMISSIVE_COLOR')
    edit.recompile_material(material)
    save(material)
    for i in range(c.get_num_materials()):
        current=c.get_material(i)
        u.log('MECH slot '+str((i,current)))
        if not current or current.get_path_name().startswith('/Engine/') or current==material:
            c.set_material(i,material)
    save(b)
mech_material(load(minions+'BP_Summon_MiladyMech'))
