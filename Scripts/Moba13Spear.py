"""The staff is authored along Z. Its ornamental head is the wide end at +Z."""
def fit_spear(bp,staff):
    extent=staff.get_bounds().box_extent
    assert extent.z>8*max(extent.x,extent.y),extent
    body=comp(defaults(bp),'body')
    body.set_static_mesh(staff)
    # Align mesh +Z to projectile +X. A zero component pitch would point skyward.
    body.set_relative_rotation(u.MathLibrary.make_rot_from_z(u.Vector(1,0,0)),False,True)
    body.set_relative_scale3d(u.Vector(*([103/extent.z]*3)))
    for i in range(body.get_num_materials()):
        body.set_material(i,load(base+'Presentation/CombatFX/M_StarCurrent'))
    defaults(bp).set_editor_property('level_flight',True)

def verify_flight(body,displacement):
    axis=body.get_up_vector()
    speed=displacement.length()
    assert speed>1 and abs(displacement.z)<.5,displacement
    dot=(axis.x*displacement.x+axis.y*displacement.y+axis.z*displacement.z)/speed
    assert abs(axis.z)<.01 and dot>.98,(axis,displacement,dot)
    return dot
