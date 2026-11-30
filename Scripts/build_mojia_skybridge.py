"""Build the Skybridge variant from L_Mojia1v1 in the UE 5.9 editor.

Launch UnrealEditor with /Game/Assets/Maps/L_Mojia1v1 -RenderOffscreen
and run this script with py. The destination is saved after Recast is ready.
"""

import math
import os
import sys

import unreal

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from build_mojia_1v1_map import (  # noqa: E402
    MAT_FLOOR_SLATE, MAT_ROAD_BORDER, MAT_ROAD_STONE, MESH_CUBE,
    MESH_JUNGLE_PILLAR_1A, MESH_MOUNTAIN_ROCK_CLOSED, MESH_PLANE_5X5,
    MESH_ROCK_NORDIC_01, MESH_ROCK_NORDIC_02, MESH_RUINS_BUFF_UPPER, MESH_RUINS_DECO_FLOOR,
    MojiaMapBuilder, configure_blocking_no_raycast, configure_no_collision, rot, vec,
)
from mojia_crystal_materials import apply_crystal_look  # noqa: E402
from verify_mojia_skybridge import is_blocker_label, verify_in_editor  # noqa: E402

SOURCE_MAP = "/Game/Assets/Maps/L_Mojia1v1"
TARGET_MAP = "/Game/Assets/Maps/L_Mojia1v1_Skybridge"
ART_PATH = "/Game/Assets/Maps/MojiaSkybridge"
FOLDER = "09_Skybridge"
FOUNTAIN_Z = 240.0
BRIDGE_START = 5750.0
BRIDGE_END = 6900.0
BRIDGE_RUN = BRIDGE_END - BRIDGE_START
BRIDGE_LENGTH = math.hypot(BRIDGE_RUN, FOUNTAIN_Z)
BRIDGE_PITCH = math.degrees(math.atan2(FOUNTAIN_Z, BRIDGE_RUN))
CYLINDER = "/Engine/BasicShapes/Cylinder"
FACTIONS = (("Blue", -1, (0.18, 0.64, 1.0)), ("Red", 1, (1.0, 0.25, 0.07)))
CLOUD_TEXTURE = "/Game/Assets/Maps/ParagonProps/FX/Textures/Smoke/T_TilingClouds_01"
DAWN_SCONCE = "/Game/Assets/Maps/ParagonProps/Monolith/Dawn/Meshes/DawnSide_Sconce"
DUSK_SCONCE = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Meshes/Evil_Inhibitor_Gate_Sconce_A"


def color(rgb):
    return unreal.LinearColor(*rgb, 1.0)


def make_material(name, base, emission=0.0, cloud_texture=None):
    path = f"{ART_PATH}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return path

    material = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, ART_PATH, unreal.Material, unreal.MaterialFactoryNew()
    )
    if not material:
        raise RuntimeError(f"Failed to create {path}")

    edit = unreal.MaterialEditingLibrary
    pigment = edit.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -580, 0)
    pigment.set_editor_property("constant", color(base))
    if cloud_texture:
        material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
        uv = edit.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -900, 200)
        uv.set_editor_property("u_tiling", 8.0)
        uv.set_editor_property("v_tiling", 8.0)
        sample = edit.create_material_expression(material, unreal.MaterialExpressionTextureSample, -680, 220)
        sample.set_editor_property("texture", cloud_texture)
        edit.connect_material_expressions(uv, "", sample, "UVs")

        tint = edit.create_material_expression(material, unreal.MaterialExpressionConstant3Vector, -570, -200)
        tint.set_editor_property("constant", color((0.18, 0.26, 0.32)))
        blend = edit.create_material_expression(material, unreal.MaterialExpressionLinearInterpolate, -300, 0)
        edit.connect_material_expressions(pigment, "", blend, "A")
        edit.connect_material_expressions(tint, "", blend, "B")
        edit.connect_material_expressions(sample, "R", blend, "Alpha")
        edit.connect_material_property(blend, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    else:
        roughness = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -580, 170)
        roughness.set_editor_property("r", 0.31 if emission else 0.83)
        edit.connect_material_property(pigment, "", unreal.MaterialProperty.MP_BASE_COLOR)
        edit.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
        if emission:
            power = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -580, 310)
            power.set_editor_property("r", emission)
            glow = edit.create_material_expression(material, unreal.MaterialExpressionMultiply, -260, 240)
            edit.connect_material_expressions(pigment, "", glow, "A")
            edit.connect_material_expressions(power, "", glow, "B")
            edit.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    edit.recompile_material(material)
    if not unreal.EditorAssetLibrary.save_loaded_asset(material):
        raise RuntimeError(f"Failed to save {path}")
    return path


def make_crystal_mesh():
    path = f"{ART_PATH}/SM_FacetedCrystal"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        return path

    # Broad facets give the crystal a clear silhouette at the gameplay zoom.
    mesh = unreal.DynamicMesh()
    points = [vec(0, 0, 0)]
    sides = 5
    for radius, z, center_x in ((125, 105, 0), (98, 360, 38)):
        for i in range(sides):
            angle = math.tau * i / sides
            points.append(vec(center_x + radius * math.cos(angle), radius * math.sin(angle), z))
    points.append(vec(100, 0, 520))
    triangles = []
    for i in range(sides):
        a = 1 + i
        b = 1 + (i + 1) % sides
        c, d = a + sides, b + sides
        triangles.extend(((0, b, a), (a, b, c), (b, d, c), (d, 11, c)))

    buffers = unreal.GeometryScriptSimpleMeshBuffers()
    buffers.set_editor_property("vertices", points)
    buffers.set_editor_property("triangles", [unreal.IntVector(*t) for t in triangles])
    buffers.set_editor_property("uv0", [unreal.Vector2D((p.x + 130) / 300, p.z / 520) for p in points])
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    unreal.GeometryScript_Normals.set_per_face_normals(mesh)
    options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions()
    options.set_editor_property("enable_collision", False)
    asset, _outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, path, options)
    if not asset or not unreal.EditorAssetLibrary.save_loaded_asset(asset):
        raise RuntimeError(f"Failed to save {path}")
    return path


class SkybridgeBuilder(MojiaMapBuilder):
    def __init__(self, world):
        super().__init__()
        self.world = world
        self.by_label = {actor.get_actor_label(): actor for actor in self.actor_sub.get_all_level_actors()}
        self.dark_stone = make_material("M_WeatheredBasalt", (0.075, 0.077, 0.073))
        self.patina = make_material("M_PatinatedBronze", (0.12, 0.085, 0.044))
        self.grass_bed = make_material("M_BushBed", (0.055, 0.095, 0.043))
        self.cloud = make_material("M_CloudSea", (0.075, 0.12, 0.19), cloud_texture=self.assets.get(CLOUD_TEXTURE))
        self.crystal = make_crystal_mesh()
        self.jade = make_material("M_HealingJade", (0.025, 0.32, 0.094), 0.75)
        self.blue = make_material("M_DawnCrystal", (0.028, 0.30, 0.64), 1.25)
        self.red = make_material("M_DuskCrystal", (0.66, 0.115, 0.021), 1.0)

    def move(self, label, x=None, y=None, z=None, dz=0.0):
        actor = self.by_label[label]
        loc = actor.get_actor_location()
        actor.set_actor_location(vec(loc.x if x is None else x, loc.y if y is None else y,
                                     loc.z + dz if z is None else z), False, False)
        return actor

    def set_material(self, actor, path):
        actor.static_mesh_component.set_material(0, self.assets.get(path))

    def place_bounds(self, actor, x, y, bottom):
        center, extent = actor.get_actor_bounds(False)
        loc = actor.get_actor_location()
        actor.set_actor_location(vec(loc.x + x - center.x, loc.y + y - center.y,
                                     loc.z + bottom - (center.z - extent.z)), False, False)

    def set_top(self, actor, z):
        center, extent = actor.get_actor_bounds(False)
        loc = actor.get_actor_location()
        actor.set_actor_location(vec(loc.x, loc.y, loc.z + z - center.z - extent.z), False, False)

    def extend_below(self, actor, bottom):
        center, extent = actor.get_actor_bounds(False)
        top = center.z + extent.z
        if center.z - extent.z <= bottom:
            return
        scale = actor.get_actor_scale3d()
        actor.set_actor_scale3d(vec(scale.x, scale.y, scale.z * (top - bottom) / (2 * extent.z)))
        self.set_top(actor, top)

    def remove(self, labels):
        self.actor_sub.destroy_actors([self.by_label.pop(label) for label in labels])

    def beam(self, label, start, end, width, height, material, group, blocker=False):
        source, target = vec(*start), vec(*end)
        direction = unreal.MathLibrary.find_look_at_rotation(source, target)
        midpoint = tuple((a + b) * 0.5 for a, b in zip(start, end))
        return self.spawn_static_mesh(
            MESH_CUBE, midpoint, rotation=(direction.pitch, direction.yaw, direction.roll),
            scale=(math.dist(start, end) / 100, width / 100, height / 100),
            label=label, folder=f"{FOLDER}/{group}", materials=[material],
            collision_mode="blocker_no_raycast" if blocker else "none",
        )

    def band(self, label, x, y, z, radius, width, sides, material, group, inset=False):
        points = [
            (x + radius * math.cos(math.tau * (i + 0.5) / sides),
             y + radius * math.sin(math.tau * (i + 0.5) / sides), z)
            for i in range(sides)
        ]
        for i in range(sides):
            start, end = points[i - 1], points[i]
            # Overlap-free miters keep these inlays stable from the top-down camera.
            if inset:
                ratio = width / (math.dist(start, end) * 2)
                start, end = (
                    tuple(a + (b - a) * ratio for a, b in zip(start, end)),
                    tuple(b + (a - b) * ratio for a, b in zip(start, end)),
                )
            self.beam(f"{label}_{i:02d}", start, end, width, 3, material, group)

    def shape(self, mesh, label, location, scale, material, group, yaw=0):
        return self.spawn_static_mesh(
            mesh, location, rotation=(0, yaw, 0), scale=scale, label=label,
            folder=f"{FOLDER}/{group}", materials=[material], collision_mode="none",
        )

    def build_structure(self):
        drop = FOUNTAIN_Z - 36
        for label, actor in self.by_label.items():
            if label.startswith("Tile_"):
                configure_no_collision(actor.static_mesh_component)
                if label.startswith("Tile_Chamfer"):
                    self.move(label, z=-2.5)
            if label.startswith(("Bridge_Chassis_", "Bridge_Chamfer_")):
                self.set_material(actor, self.dark_stone)
                if label.startswith("Bridge_Chamfer_"):
                    self.move(label, z=-205)

        for side, sx, _ in FACTIONS:
            deck = self.by_label[f"Deck_Core_{side}Fountain"]
            slab = self.by_label[f"{side}_Fountain_DaisSlab"]
            apron = self.by_label[f"{side}_Fountain_PlinthApron"]
            self.set_top(deck, FOUNTAIN_Z)
            self.set_top(slab, FOUNTAIN_Z - 3)
            self.set_top(apron, FOUNTAIN_Z - 83)
            self.set_material(slab, self.dark_stone)
            self.set_material(apron, self.dark_stone)

            for label in self.by_label:
                if label.startswith((
                    f"Tile_{side}_Fountain_", f"Curb_{side}_Fountain",
                    f"Bound_{side}Fountain", f"{side}_BridgeFountain_Pillar",
                    f"{side}_Wall_", f"{side}_Sanctuary_Gate", f"{side}_Spire_Gate",
                    f"{side}_Fountain_Pad", f"{side}_Fountain_Glow",
                    f"PlayerStart_{side}",
                )):
                    self.move(label, dz=drop)

            # A constant-width ramp meets the two collision slabs with a short overlap.
            midpoint = (BRIDGE_END + BRIDGE_START) / 2 * sx
            rotation = rot(BRIDGE_PITCH, 180 if sx < 0 else 0, 0)
            nx = -sx * FOUNTAIN_Z / BRIDGE_LENGTH
            nz = BRIDGE_RUN / BRIDGE_LENGTH
            for label, depth, thick, length in [
                (f"Deck_Bridge_{side}", 60.0, 1.2, BRIDGE_LENGTH + 16),
                (f"Bridge_Chassis_{side}Gap", 163.0, 3.2, BRIDGE_LENGTH),
            ]:
                actor = self.move(label, x=midpoint - depth * nx, z=FOUNTAIN_Z / 2 - depth * nz)
                actor.set_actor_rotation(rotation, False)
                actor.set_actor_scale3d(vec(length / 100, 16, thick))

            for row in range(4):
                tile = self.move(f"Tile_{side}_Bridge_{row}", z=FOUNTAIN_Z / 2)
                tile.set_actor_rotation(rotation, False)
                tile.set_actor_scale3d(vec(BRIDGE_LENGTH / 500, 0.8, 1))
                if row in (0, 3):
                    self.set_material(tile, MAT_FLOOR_SLATE)

            for edge, sy in (("Top", 1), ("Bot", -1)):
                for i in range(5):
                    actor = self.move(f"Curb_{side}_Bridge_{edge}_{i}",
                                      x=sx * (BRIDGE_START + 230 * i), z=FOUNTAIN_Z * i / 5)
                    actor.set_actor_rotation(rotation, False)
                self.move(f"Bound_{side}Bridge_{edge}", z=FOUNTAIN_Z / 2 + 150)
                self.beam(f"{side}_SlopingCornice_{edge}",
                          (sx * BRIDGE_START, sy * 817, -59),
                          (sx * BRIDGE_END, sy * 817, FOUNTAIN_Z - 59),
                          42, 39, MAT_FLOOR_SLATE, "BridgeMasonry")

            # Tie the ramp and the two fighting platforms together below the decks.
            for edge, sy in (("Top", 1), ("Bot", -1)):
                y = sy * 645
                profile = ((5580, -1120), (5815, -690), (6120, -403),
                           (6470, -329), (6730, -484), (7110, -850))
                for i, ((ax, az), (bx, bz)) in enumerate(zip(profile, profile[1:])):
                    self.beam(f"{side}_Arch_{edge}_{i}", (sx * ax, y, az), (sx * bx, y, bz),
                              195, 160, MAT_FLOOR_SLATE, "BridgeMasonry")
                for name, x, top, bottom in (
                    ("Crystal", 5580, -300, -1220), ("Fountain", 7110, -95, -960),
                ):
                    self.shape(MESH_CUBE, f"{side}_ArchAbutment_{name}_{edge}",
                               (sx * x, y, (top + bottom) / 2),
                               (2.85, 2.7, (top - bottom) / 100),
                               MAT_FLOOR_SLATE, "BridgeMasonry")
                for i, distance in enumerate((5890, 6210, 6540, 6810)):
                    height = (distance - BRIDGE_START) * FOUNTAIN_Z / BRIDGE_RUN
                    self.beam(f"{side}_BridgeRib_{edge}_{i}", (sx * distance, sy * 822, height - 65),
                              (sx * distance, sy * 580, height - 465),
                              108, 130, self.dark_stone, "BridgeMasonry")

    def build_center(self):
        for label in ("Center_Arena_OuterDisc", "Center_Arena_Medallion"):
            self.set_top(self.by_label[label], 3.2 if label.endswith("OuterDisc") else 6.3)
        self.band("Clockwork_Outer", 0, 0, 3.5, 887, 24, 8, self.dark_stone, "Clockwork", True)
        self.band("Clockwork_Inner", 0, 0, 6.5, 477, 14, 8, self.patina, "Clockwork", True)
        for i in range(16):
            angle = math.tau * (i + 0.5) / 16
            radius = 772 if i % 2 else 797
            self.shape(MESH_CUBE, f"Clockwork_Tooth_{i:02d}",
                       (radius * math.cos(angle), radius * math.sin(angle), 5.5),
                       (0.89, 0.21, 0.045), self.patina, "Clockwork", math.degrees(angle))

        for edge, sy in (("Top", 1), ("Bot", -1)):
            dais = self.by_label[f"Center_Statue_Dais_{edge}"]
            pedestal = self.by_label[f"Center_Statue_Pedestal_{edge}"]
            guardian = self.by_label[f"Center_Guardian_Statue_{edge}"]
            dais.set_actor_scale3d(vec(3.35, 3.8, 3.0))
            self.move(dais.get_actor_label(), y=sy * 2170)
            self.set_top(dais, 61)
            pedestal.set_actor_scale3d(vec(2.65, 2.65, 2.25))
            self.place_bounds(pedestal, 0, sy * 2130, 54)
            guardian.set_actor_scale3d(vec(2.85, 2.85, 2.85))
            self.place_bounds(guardian, 0, sy * 2110, 193)
            self.beam(f"Statue_Corbel_{edge}", (0, sy * 1370, -280), (0, sy * 2280, -357),
                      595, 210, self.dark_stone, "BridgeMasonry")
            self.beam(f"Statue_Buttress_{edge}", (0, sy * 1510, -770), (0, sy * 2190, -440),
                      355, 185, MAT_FLOOR_SLATE, "BridgeMasonry")

        # Match the visible green beds and their foliage to each box.
        for zone, sx, sy in (("TopBlue", -1, 1), ("TopRed", 1, 1),
                             ("BotBlue", -1, -1), ("BotRed", 1, -1)):
            label = f"Bush_{zone}"
            pad = self.move(f"{label}_BasePad", z=3.2)
            self.set_material(pad, self.grass_bed)
            cx, cy = 820 * sx, 1320 * sy
            for n in (0, 1):
                self.beam(f"{label}_Edge_{n}", (cx - 337, cy + 127 * (-1 if n == 0 else 1), 4),
                          (cx + 337, cy + 127 * (-1 if n == 0 else 1), 4),
                          9, 4, self.patina, "Clockwork")
            for actor_label in self.by_label:
                if not actor_label.startswith(f"{label}_Foliage_"):
                    continue
                actor = self.by_label[actor_label]
                loc = actor.get_actor_location()
                scale = actor.get_actor_scale3d()
                self.move(actor_label, x=cx + sx * (loc.x - cx) * 0.82,
                          y=cy + sy * (loc.y - cy) * 0.66, z=2.5)
                actor.set_actor_scale3d(vec(scale.x * 1.17, scale.y * 1.08, scale.z * 1.65))
                center, extent = actor.get_actor_bounds(False)
                limit_x, limit_y = max(340 - extent.x, 0), max(130 - extent.y, 0)
                loc = actor.get_actor_location()
                dx, dy = center.x - cx, center.y - cy
                self.move(actor_label, x=loc.x + min(limit_x, max(-limit_x, dx)) - dx,
                          y=loc.y + min(limit_y, max(-limit_y, dy)) - dy)

    def build_factions(self):
        self.remove([label for label in self.by_label if label.startswith(("Lane_Plinth_", "Plaza_Plinth_"))
                     and label.endswith(("_3500", "_-3500", "_1650", "_-1650"))])
        self.remove([label for label in self.by_label if label.endswith("_3500")
                     and ("_Pylon_" in label or label.startswith("Light_Lane"))])
        for side, sx, accent in FACTIONS:
            group = f"{side}Citadel"
            gem = self.blue if sx < 0 else self.red
            yaw = 0 if sx < 0 else 180
            self.remove([f"{side}_{stem}" for stem in (
                "Crystal_Core", "Crystal_FX", "HealPack_FX", "Fountain_FX",
                "LaneGate_Pillar_Top", "LaneGate_Pillar_Bot",
                "CrystalFront_Pillar_Top", "CrystalFront_Pillar_Bot",
            )])
            for stem in ("Turret_Base", "Fountain_Pad"):
                configure_no_collision(self.by_label[f"{side}_{stem}"].static_mesh_component)
            configure_no_collision(self.by_label[f"{side}_Outer_Turret"].skeletal_mesh_component)

            base = self.by_label[f"{side}_Crystal_Base"]
            configure_no_collision(base.static_mesh_component)
            base.set_actor_scale3d(vec(1.5, 1.5, 1.18))
            self.set_top(base, 41)
            blocker = self.by_label[f"{side}_Crystal_NavBlocker"]
            blocker.static_mesh_component.set_static_mesh(self.assets.get(CYLINDER))
            blocker.set_actor_scale3d(vec(11.1, 11.1, 9.0))
            for name, height in (("Disc", 3.5), ("Ring", 6.5)):
                self.set_top(self.by_label[f"{side}_Crystal_Altar{name}"], height)
            self.band(f"{side}_Crystal_StoneRing", sx * 4650, 0, 5, 1000, 33, 8, self.patina, group, True)
            self.build_crystal_cluster(side, sx, gem, group, yaw)

            self.set_top(self.by_label[f"{side}_HealPack_Pad"], 4)
            self.set_top(self.by_label[f"{side}_HealPack_Core"], 8)
            self.shape(self.crystal, f"{side}_HealPack_Jade", (sx * 3200, 0, 12),
                       (0.24, 0.24, 0.29), self.jade, group, yaw)
            self.band(f"{side}_HealPack_Marker", sx * 3200, 0, 5, 124, 12, 8, self.patina, group, True)
            pad = self.by_label[f"{side}_Fountain_Pad"]
            component = pad.static_mesh_component
            component.set_static_mesh(self.assets.get(MESH_RUINS_DECO_FLOOR))
            for index in range(component.get_num_materials()):
                component.set_material(index, self.assets.get(MAT_FLOOR_SLATE))
            pad.set_actor_scale3d(vec(0.69, 0.69, 0.22))
            self.set_top(pad, FOUNTAIN_Z + 5.5)
            center_seal = self.shape(MESH_RUINS_BUFF_UPPER, f"{side}_Fountain_CenterSeal",
                                     (sx * 7750, 0, FOUNTAIN_Z), (0.45, 0.45, 0.08),
                                     self.patina, group, yaw)
            self.set_top(center_seal, FOUNTAIN_Z + 8.5)
            self.band(f"{side}_Fountain_Seal", sx * 7750, 0, FOUNTAIN_Z + 4, 545, 23,
                      8, gem, group, True)
            self.band(f"{side}_Fountain_SealOuter", sx * 7750, 0, FOUNTAIN_Z + 3, 600, 17,
                      8, self.patina, group, True)
            self.shape(MESH_CUBE, f"{side}_Sanctuary_RearFoundation",
                       (sx * 8530, 0, FOUNTAIN_Z - 143),
                       (5.1, 24.5, 2.8), self.dark_stone, "BridgeMasonry")

            for edge, sy in (("Top", 1), ("Bot", -1)):
                lane_plinth = self.by_label[f"Lane_Plinth_{edge}_{sx * 2350}"]
                lane_pylon = self.by_label[f"{side}_Pylon_{edge}_2350"]
                top, extent = lane_plinth.get_actor_bounds(False)
                self.place_bounds(lane_pylon, sx * 2350, sy * 1345, top.z + extent.z - 18)
                for name, distance, flank, bottom in (
                    ("BridgeEntry", 5750, 865, -14),
                    ("BridgeFountain", 6920, 875, FOUNTAIN_Z - 27),
                    ("CrystalRear", 4900, 1680, -9),
                ):
                    pillar = self.by_label[f"{side}_{name}_Pillar_{edge}"]
                    configure_no_collision(pillar.static_mesh_component)
                    self.place_bounds(pillar, sx * distance, sy * flank, bottom)
                    footing_z = FOUNTAIN_Z if name == "BridgeFountain" else 0
                    footing_y = flank - 150
                    self.beam(f"{side}_{name}_Footing_{edge}",
                              (sx * distance, sy * footing_y, footing_z - 37),
                              (sx * distance, sy * (flank + 127), footing_z - 37),
                              234, 83, MAT_FLOOR_SLATE, "BridgeMasonry")
                    self.beam(f"{side}_{name}_Blocker_{edge}", (sx * (distance - 72), sy * flank, bottom + 150),
                              (sx * (distance + 72), sy * flank, bottom + 150), 144, 330,
                              self.dark_stone, group, blocker=True).static_mesh_component.set_visibility(False)
                for distance, y, z in ((7020, 935, FOUNTAIN_Z + 170), (8375, 1015, FOUNTAIN_Z + 392)):
                    sconce = self.spawn_static_mesh(
                        DAWN_SCONCE if sx < 0 else DUSK_SCONCE, (sx * distance, sy * y, z),
                        rotation=(0, yaw, 0), label=f"{side}_Sconce_{distance}_{edge}",
                        folder=f"{FOLDER}/{group}", collision_mode="none",
                    )
                    extent = sconce.get_actor_bounds(False)[1]
                    factor = min(1.1, 145 / max(extent.x, extent.y, extent.z))
                    sconce.set_actor_scale3d(vec(factor, factor, factor))
                    self.place_bounds(sconce, sx * distance, sy * y, z)
                    self.spawn_point_light((sx * distance, sy * y, z + 120), accent, 33, 340,
                                           f"{side}_SconceGlow_{distance}_{edge}", f"{FOLDER}/{group}")

            if sx > 0:
                self.move("Red_Spire_Gate_A", x=8560)
                self.move("Red_Spire_Gate_B", x=8570)
                for edge, sy in (("Top", 1), ("Bot", -1)):
                    anchor = self.spawn_static_mesh(
                        MESH_JUNGLE_PILLAR_1A, (sx * 8540, sy * 750, FOUNTAIN_Z),
                        scale=(1.35, 1.4, 2.15),
                        label=f"Red_Gate_Footing_{edge}", folder=f"{FOLDER}/{group}",
                        materials=[self.dark_stone], collision_mode="none",
                    )
                    self.place_bounds(anchor, sx * 8610, sy * 685, FOUNTAIN_Z - 145)
            for label, actor in self.by_label.items():
                if label.startswith((f"{side}_Wall_", f"{side}_Spire_Gate", f"{side}_Sanctuary_Gate")):
                    configure_no_collision(actor.static_mesh_component)

    def build_crystal_cluster(self, side, sx, accent, group, yaw):
        prefix = f"{side}_Crystal"
        x = sx * 4650
        self.shape(CYLINDER, f"{prefix}_Socket", (x, 0, 83), (8.3, 8.3, 1.1), self.dark_stone, group)
        self.band(f"{prefix}_SocketBronze", x, 0, 140, 418, 23, 8, self.patina, group, True)
        self.band(f"{prefix}_SocketInlay", x, 0, 141, 293, 12, 8, accent, group, True)
        self.shape(self.crystal, f"{prefix}_Core", (x, 0, 114), (1.94, 1.94, 2.10), accent, group, yaw)

        satellites = (
            (119, -333, 0.98),
            (-306, -196, 0.78),
            (-304, 213, 1.17),
            (203, 293, 0.84),
        )
        for i, (dx, dy, height) in enumerate(satellites):
            dx *= sx
            radius = math.hypot(dx, dy)
            ux, uy = dx / radius, dy / radius
            angle = math.degrees(math.atan2(uy, ux))
            label = f"{prefix}_Shard_{i + 1}"
            self.shape(CYLINDER, f"{label}_Setting", (x + dx, dy, 151),
                       (2.06, 2.06, 0.38), self.patina, group)
            self.shape(self.crystal, label, (x + dx, dy, 147),
                       (0.65, 0.65, height), accent, group, angle)

            heel = (x + 530 * ux, 530 * uy, 63)
            knee = (x + 429 * ux, 429 * uy, 141)
            tip = (x + 383 * ux, 383 * uy, 241 + 45 * height)
            self.beam(f"{label}_ClawBase", heel, knee, 104, 71, self.dark_stone, group)
            self.beam(f"{label}_Claw", knee, tip, 69, 53, self.patina, group)
            self.beam(f"{label}_ClawInlay", (heel[0] + 24 * ux, heel[1] + 24 * uy, heel[2] + 31),
                      (knee[0] + 24 * ux, knee[1] + 24 * uy, knee[2] + 31), 17, 10, accent, group)

        for i in range(8):
            angle = math.tau * (i + 0.5) / 8
            ux, uy = math.cos(angle), math.sin(angle)
            self.beam(f"{prefix}_AltarSpoke_{i}", (x + 875 * ux, 875 * uy, 7),
                      (x + 929 * ux, 929 * uy, 7), 32, 3, self.patina, group)

    def build_canyon(self):
        for label, actor in self.by_label.items():
            if label.startswith(("Vista_GorgeMountain_", "Vista_GorgeRock_", "Vista_AbyssCrag_")):
                loc = actor.get_actor_location()
                shift = 850 if label.startswith("Vista_GorgeMountain") else 510
                self.move(label, y=loc.y + math.copysign(shift, loc.y), dz=-320)
                self.extend_below(actor, -5350)
            if label.startswith("Bridge_Pier_"):
                loc = actor.get_actor_location()
                raised = 190 if abs(loc.x) > 7000 else 112 if abs(loc.x) > 6000 else 0
                scale = actor.get_actor_scale3d()
                actor.set_actor_scale3d(vec(scale.x * 0.86, scale.y * 0.86, scale.z))
                self.set_top(actor, -300 + raised)
                self.extend_below(actor, -5300)

        for i, (x, y, z, sx, sy, sz, yaw) in enumerate([
            (10500, 4400, -2350, 5.2, 4.2, 7.0, 125), (7750, 6150, -2370, 5.7, 4.0, 4.8, 166),
            (4450, 6950, -2450, 5.0, 4.5, 5.5, 72), (1600, 6100, -2550, 4.7, 4.2, 4.4, 109),
            (880, 4660, -2580, 3.5, 3.1, 4.4, 21), (10300, 8430, -3150, 8.7, 6.6, 6.8, 68),
            (4300, 10050, -4150, 8.5, 6.7, 10.0, 183), (2550, 8250, -3680, 5.6, 4.6, 6.1, 125),
        ]):
            for side, sign, _ in FACTIONS:
                for edge, edge_sign in (("Top", 1), ("Bot", -1)):
                    cliff = self.spawn_static_mesh(
                        MESH_MOUNTAIN_ROCK_CLOSED, (sign * x, edge_sign * y, z),
                        rotation=(0, sign * edge_sign * yaw, 0), scale=(sx, sy, sz),
                        label=f"Chasm_{side}_{edge}_{i:02d}", folder=f"{FOLDER}/Canyon",
                        collision_mode="none",
                    )
                    self.extend_below(cliff, -5700)
        for i, (x, y, z, size) in enumerate(((1100, 2640, -570, 0.45), (3930, 2880, -1010, 0.7),
                                               (5530, 2600, -770, 0.53), (7180, 3190, -870, 0.68))):
            for side, sx, _ in FACTIONS:
                for edge, sy in (("Top", 1), ("Bot", -1)):
                    self.spawn_static_mesh(
                        MESH_ROCK_NORDIC_01 if i % 2 == 0 else MESH_ROCK_NORDIC_02,
                        (sx * x, sy * y, z), rotation=(13, i * 73, 14), scale=(size, size, size * 1.35),
                        label=f"Chasm_Debris_{side}_{edge}_{i}", folder=f"{FOLDER}/Canyon",
                        collision_mode="none",
                    )
        sea = self.shape(MESH_PLANE_5X5, "Chasm_CloudSea", (0, 0, -5100), (540, 540, 1),
                         self.cloud, "Canyon")
        sea.static_mesh_component.set_cast_shadow(False)

    def tune_lighting(self):
        self.by_label["Sun_DirectionalLight"].light_component.set_intensity(3.15)
        self.by_label["Ambient_SkyLight"].light_component.set_intensity(1.6)
        fog = self.move("Chasm_HeightFog", z=-1250).component
        fog.set_fog_density(0.028)
        fog.set_fog_height_falloff(0.53)
        fog.set_fog_inscattering_color(color((0.23, 0.37, 0.51)))
        fog.set_fog_max_opacity(0.96)
        secondary = unreal.ExponentialHeightFogData()
        secondary.set_editor_property("fog_density", 0.125)
        secondary.set_editor_property("fog_height_falloff", 0.40)
        secondary.set_editor_property("fog_height_offset", -1650)
        fog.set_second_fog_data(secondary)
        for label, actor in self.by_label.items():
            if not isinstance(actor, unreal.PointLight):
                continue
            component = actor.light_component
            if label.endswith("_HealPack_Light"):
                component.set_intensity(16.0)
                component.set_attenuation_radius(275)
            elif label.endswith("_Crystal_Glow"):
                component.set_intensity(235.0)
                component.set_attenuation_radius(1230)
            elif label.endswith("_Fountain_Glow"):
                component.set_intensity(135.0)
            elif label.endswith("_Bridge_Glow"):
                component.set_intensity(55.0)
            elif label.endswith("_Turret_Glow"):
                component.set_intensity(115.0)
            elif label.startswith("Light_Lane"):
                component.set_intensity(125.0)
        pp = self.by_label["Global_PostProcessVolume"]
        settings = pp.get_editor_property("settings")
        settings.set_editor_property("auto_exposure_bias", -0.15)
        settings.set_editor_property("auto_exposure_min_brightness", 0.75)
        settings.set_editor_property("auto_exposure_max_brightness", 0.75)
        settings.set_editor_property("bloom_intensity", 0.18)
        pp.set_editor_property("settings", settings)

    def run(self):
        self.build_structure()
        self.build_center()
        self.build_factions()
        apply_crystal_look(self.actor_sub)
        self.build_canyon()
        self.tune_lighting()
        # A named preset rebuilds its channel responses when the component is loaded.
        for actor in self.actor_sub.get_all_level_actors():
            if is_blocker_label(actor.get_actor_label()):
                component = actor.static_mesh_component
                component.set_collision_profile_name("Custom")
                configure_blocking_no_raycast(component)
        unreal.log(f"[Mojia Skybridge] Staged {self.spawn_count} new actors for {TARGET_MAP}.")
        verify_in_editor(self.world, save_as=TARGET_MAP)


def main():
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    world = editor.get_editor_world()
    if world.get_path_name().split(".")[0] != SOURCE_MAP:
        raise RuntimeError(f"Launch the editor with {SOURCE_MAP} before building the variant.")
    if unreal.EditorAssetLibrary.does_asset_exist(TARGET_MAP) and os.environ.get("MOJIA_REBUILD") != "1":
        raise RuntimeError(f"{TARGET_MAP} exists. Set MOJIA_REBUILD=1 only to regenerate the variant.")
    template = f"{SOURCE_MAP}.{SOURCE_MAP.rsplit('/', 1)[-1]}"
    copy = unreal.EditorLoadingAndSavingUtils.new_map_from_template(template, False)
    if not copy or copy.get_path_name().split(".")[0] == SOURCE_MAP:
        raise RuntimeError(f"Failed to open an independent editor copy of {SOURCE_MAP}.")
    SkybridgeBuilder(copy).run()


if __name__ == "__main__":
    main()

