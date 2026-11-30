"""Author and apply the reusable crystal shell and internal flow in UE 5.9."""

import math

import unreal

MAP = "/Game/Assets/Maps/L_Mojia1v1_Skybridge"
ASSETS = "/Game/Assets/Maps/MojiaSkybridge"
EDIT = unreal.MaterialEditingLibrary
PALETTES = {
    "Blue": ((0.019, 0.17, 0.30), (0.20, 0.90, 1.30), (0.19, 1.25, 2.10)),
    "Red": ((0.32, 0.058, 0.017), (1.28, 0.48, 0.15), (2.10, 0.86, 0.15)),
}

GLASS_OPACITY = """
float frost = 1.0 - smoothstep(0.08, 0.39, UV.y);
float growth = 0.5 + 0.5 * cos(6.2831853 * (UV.y * 5.1 + UV.x * 0.34));
return saturate(0.42 + 0.41 * Edge + 0.11 * frost + 0.024 * growth);
"""

GLASS_COLOR = """
float growth = 0.5 + 0.5 * cos(6.2831853 * (UV.y * 5.1 + UV.x * 0.34));
float facet = saturate(dot(normalize(WorldNormal), float3(-0.37, -0.65, 0.66)));
return 0.23 * Tint * (1.0 + 0.60 * facet + 0.16 * growth) + Rim * (0.041 + 0.40 * Edge);
"""

ENERGY_COLOR = """
float envelope = smoothstep(0.0, 0.12, UV.y) * (1.0 - smoothstep(0.88, 1.0, UV.y));
float width = pow(saturate(sin(3.14159265 * UV.x)), 1.75);
float phase = 6.2831853 * (UV.y * 1.65 - Clock * 0.15);
float packet = pow(0.5 + 0.5 * cos(phase), 3.0);
float halo = 0.5 + 0.5 * cos(phase - 1.1);
return Tint * envelope * width * (0.10 + 0.76 * packet + 0.08 * halo);
"""


def create_or_load(name):
    path = f"{ASSETS}/{name}"
    existing = unreal.EditorAssetLibrary.load_asset(path) if unreal.EditorAssetLibrary.does_asset_exist(path) else None
    if existing is not None:
        return existing, False
    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, ASSETS, unreal.Material, unreal.MaterialFactoryNew()
    )
    if material is None:
        raise RuntimeError(f"Could not create {path}")
    return material, True


def expression(material, kind, x, y, **properties):
    node = EDIT.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        node.set_editor_property(key, value)
    return node


def scalar(material, value, x, y):
    return expression(material, unreal.MaterialExpressionConstant, x, y, r=value)


def rgb(material, value, x, y):
    return expression(material, unreal.MaterialExpressionConstant3Vector, x, y,
                      constant=unreal.LinearColor(*value, 1.0))


def connect(node, material_property, output=""):
    if not EDIT.connect_material_property(node, output, material_property):
        raise RuntimeError(f"Could not connect {material_property.name}")


def custom(material, label, code, result_type, x, y, **inputs):
    pins = []
    for name in inputs:
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", unreal.Name(name))
        pins.append(pin)
    node = expression(material, unreal.MaterialExpressionCustom, x, y,
                      description=label, code=code, output_type=result_type, inputs=pins)
    for name, source in inputs.items():
        if not EDIT.connect_material_expressions(source, "", node, name):
            raise RuntimeError(f"Could not connect {name} to {label}")
    return node


def save(material):
    EDIT.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material):
        raise RuntimeError(f"Could not save {material.get_path_name()}")


def glass_material(side, tint, rim):
    material, needs_graph = create_or_load(f"M_{side}CrystalGlass")
    if not needs_graph:
        programs = {
            "Clear faces and denser cut edges": GLASS_OPACITY,
            "Subtle color in the facets": GLASS_COLOR,
        }
        changed = False
        for node in EDIT.get_material_expressions(material):
            if isinstance(node, unreal.MaterialExpressionCustom):
                program = programs.get(node.get_editor_property("description"))
                if program and node.get_editor_property("code") != program:
                    node.set_editor_property("code", program)
                    changed = True
        if changed:
            save(material)
        return material
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE_PER_PIXEL_LIGHTING)
    material.set_editor_property("refraction_method", unreal.RefractionMode.RM_INDEX_OF_REFRACTION)
    uv = expression(material, unreal.MaterialExpressionTextureCoordinate, -760, 0)
    edge = expression(material, unreal.MaterialExpressionFresnel, -760, 150,
                      exponent=3.0, base_reflect_fraction=0.015)
    normal = expression(material, unreal.MaterialExpressionPixelNormalWS, -760, 355)
    body = rgb(material, tint, -760, 470)
    rim_tint = rgb(material, rim, -760, 580)

    opacity = custom(material, "Clear faces and denser cut edges", GLASS_OPACITY,
                     unreal.CustomMaterialOutputType.CMOT_FLOAT1, -235, -90, UV=uv, Edge=edge)
    emissive = custom(material, "Subtle color in the facets", GLASS_COLOR,
                      unreal.CustomMaterialOutputType.CMOT_FLOAT3, -235, 100,
                      UV=uv, Edge=edge, WorldNormal=normal, Tint=body, Rim=rim_tint)
    refraction = expression(material, unreal.MaterialExpressionLinearInterpolate, -235, 540,
                            const_a=1.003, const_b=1.085)
    if not EDIT.connect_material_expressions(edge, "", refraction, "Alpha"):
        raise RuntimeError("Could not connect glass refraction")
    connect(body, unreal.MaterialProperty.MP_BASE_COLOR)
    connect(opacity, unreal.MaterialProperty.MP_OPACITY)
    connect(emissive, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect(refraction, unreal.MaterialProperty.MP_REFRACTION)
    connect(scalar(material, 0.12, -250, 715), unreal.MaterialProperty.MP_ROUGHNESS)
    connect(scalar(material, 0.65, -250, 805), unreal.MaterialProperty.MP_SPECULAR)
    save(material)
    return material


def flow_material(side, tint):
    material, needs_graph = create_or_load(f"M_{side}CrystalFlow")
    if not needs_graph:
        return material
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    material.set_editor_property("two_sided", True)
    uv = expression(material, unreal.MaterialExpressionTextureCoordinate, -695, 0)
    clock = expression(material, unreal.MaterialExpressionTime, -695, 160)
    hue = rgb(material, tint, -695, 320)
    flow = custom(material, "Slow pulses along each vein", ENERGY_COLOR,
                  unreal.CustomMaterialOutputType.CMOT_FLOAT3, -310, 50,
                  UV=uv, Clock=clock, Tint=hue)
    connect(flow, unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    connect(scalar(material, 1.0, -270, 415), unreal.MaterialProperty.MP_OPACITY)
    save(material)
    return material


def flow_mesh():
    name = f"{ASSETS}/SM_CrystalFlowVeins"
    if unreal.EditorAssetLibrary.does_asset_exist(name):
        return unreal.EditorAssetLibrary.load_asset(name)

    # Curves follow the asymmetric centerline of SM_FacetedCrystal.
    vertices, uv0, indices = [], [], []
    sample_count = 37
    for vein_index, (radius, width, offset, turns) in enumerate((
        (33.0, 17.0, 0.0, 1.17), (27.0, 12.0, 2.65, 0.86), (19.0, 10.0, 4.45, 1.35)
    )):
        start = len(vertices)
        for i in range(sample_count):
            fraction = i / (sample_count - 1)
            z = 93.0 + fraction * 334.0
            center = max(0.0, (z - 105.0) * 38.0 / 255.0) if z <= 360.0 else 38.0 + (z - 360.0) * 62.0 / 160.0
            angle = offset + math.tau * (turns * fraction + 0.04 * math.sin(math.pi * fraction))
            taper = 0.58 + 0.42 * math.sin(math.pi * fraction)
            cx = center + taper * radius * math.cos(angle)
            cy = taper * radius * math.sin(angle)
            tangent_x = -math.sin(angle)
            tangent_y = math.cos(angle)
            for edge in range(2):
                signed_width = (edge - 0.5) * width * taper
                vertices.append(unreal.Vector(cx + tangent_x * signed_width, cy + tangent_y * signed_width, z))
                uv0.append(unreal.Vector2D(float(edge), fraction * 0.92 + vein_index * 0.037))
            if i:
                a = start + 2 * (i - 1)
                indices.extend((unreal.IntVector(a, a + 1, a + 2), unreal.IntVector(a + 1, a + 3, a + 2)))

    buffer = unreal.GeometryScriptSimpleMeshBuffers()
    buffer.set_editor_property("vertices", vertices)
    buffer.set_editor_property("uv0", uv0)
    buffer.set_editor_property("triangles", indices)
    dynamic = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dynamic, buffer)
    unreal.GeometryScript_Normals.set_per_face_normals(dynamic)
    options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.set_editor_property("enable_collision", False)
    asset, _outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(dynamic, name, options)
    if asset is None or not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        raise RuntimeError(f"Could not save {name}")
    return asset


def apply_crystal_look(actor_subsystem):
    actors = {actor.get_actor_label(): actor for actor in actor_subsystem.get_all_level_actors()}
    shells = {
        side: [actors[f"{side}_Crystal_Core"], *(actors[f"{side}_Crystal_Shard_{i}"] for i in range(1, 5))]
        for side in PALETTES
    }
    vein_mesh = flow_mesh()
    for side, (tint, rim, light) in PALETTES.items():
        glass = glass_material(side, tint, rim)
        flow = flow_material(side, light)
        for target in shells[side]:
            component = target.static_mesh_component
            component.set_material(0, glass)
            component.set_cast_shadow(False)
            component.set_editor_property("translucency_sort_priority", 2)

        core = shells[side][0]
        label = f"{side}_Crystal_InternalFlow"
        vein = actors.get(label)
        if vein is None:
            vein = actor_subsystem.spawn_actor_from_class(
                unreal.StaticMeshActor, core.get_actor_location(), core.get_actor_rotation()
            )
            vein.set_actor_label(label)
            vein.set_folder_path(core.get_folder_path())
        vein.set_actor_transform(core.get_actor_transform(), False, False)
        component = vein.static_mesh_component
        component.set_static_mesh(vein_mesh)
        component.set_material(0, flow)
        component.set_collision_profile_name("NoCollision")
        component.set_editor_property("can_ever_affect_navigation", False)
        component.set_cast_shadow(False)
        component.set_editor_property("translucency_sort_priority", 1)
        unreal.log(f"[Mojia Crystal] Applied translucent shells and internal flow on {side}.")


def main():
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = editor.get_editor_world()
    if world.get_path_name().split(".")[0] != MAP:
        raise RuntimeError(f"Open {MAP} before running this script.")
    apply_crystal_look(unreal.get_editor_subsystem(unreal.EditorActorSubsystem))
    if not unreal.EditorLoadingAndSavingUtils.save_map(world, MAP):
        raise RuntimeError(f"Could not save {MAP}")
    unreal.log(f"[Mojia Crystal] Saved {MAP}.")


if __name__ == "__main__":
    main()

