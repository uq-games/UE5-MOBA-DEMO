"""
Build a symmetric 1v1 MOBA lane map inspired by 王者荣耀·墨家机关道 at:
  /Game/Assets/Maps/L_Mojia1v1

Playable layout along the X axis (wide MOBA proportions, unified non-flicker carved stone):
  - Blue (Dawn) side: -X   |   Red (Dusk) side: +X
  - Fountain Dais:    X in [+-6900, +-8600], Y in [-1300, +1300], Z = +36.0 cm (Fountain X = +-7750)
  - Wide Sky Bridge:  X in [+-5750, +-6900], Y in [-800, +800], Z: 0.0 -> +36.0 cm (16m wide)
  - Crystal Octagon:  X in [+-3650, +-5750], Y in [-1650, +1650], Z = 0.0 cm (Crystal X = +-4650, scale 1.55)
  - Heal pads:        X = +-3200 cm, Y = 0.0 cm, Z = 0.0 cm
  - Outer turrets:    X = +-2350 cm, Y = 0.0 cm, Z = 0.0 cm (Lane Y in [-1300, +1300], 26m wide)
  - Center plaza:     X in [-1650, +1650], Y in [-1650, +1650], Z = 0.0 cm (33m wide)
  - Symmetric bushes: Top (+Y) x2, Bottom (-Y) x2 along plaza edges (X = +-820, Y = +-1320)

Usage (UnrealEditor-Cmd):
  UnrealEditor-Cmd.exe "<Project>.uproject" -ExecutePythonScript="Scripts/build_mojia_1v1_map.py" -nop4 -unattended -nosplash -NullRHI
"""

import math
import unreal

TARGET_MAP_PATH = "/Game/Assets/Maps/L_Mojia1v1"

# ---------------------------------------------------------------------------
# Verified Asset Paths (from MobaDemo/Content)
# ---------------------------------------------------------------------------
MESH_CUBE = "/Engine/BasicShapes/Cube"
MESH_SKY_SPHERE = "/Engine/EngineSky/SM_SkySphere"
MESH_PLANE_5X5 = "/Game/Assets/Maps/ParagonProps/Ground/Meshes/SM_Plane_5x5m"

MESH_CORE_FLOOR_RING_3 = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Core_Floor_Ring_3"
MESH_BASE_SPAWN_PAD = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Base_Spawn_Pad"
MESH_INHIBITOR_BASE = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Inhibitor_Base"
MESH_TOWER_BASE = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Tower_Base"
MESH_FLOATING_PILLAR = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Floating_Pillar_B_Single"
MESH_FLOATING_BASE_B = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Floating_Pillar_Base_B"
MESH_TERMINUS_PILLAR_D = "/Game/Assets/Maps/ParagonProps/Agora/Props/Meshes/Terminus_Pillar_D"

MESH_DAWN_GATE = "/Game/Assets/Maps/ParagonProps/Monolith/Dawn/Meshes/Dawn_Gate"
MESH_DAWN_TURRET_RING = "/Game/Assets/Maps/ParagonProps/Monolith/Dawn/Meshes/Dawn_Turret_Ring"
MESH_DAWN_WALL_ELAB = "/Game/Assets/Maps/ParagonProps/Monolith/Dawn/Meshes/Dawn_Wall_Elaborate_Straight_A"
MESH_DAWN_PILLAR = "/Game/Assets/Maps/ParagonProps/Monolith/Dawn/Meshes/DawnSide_Pillar"

MESH_DUSK_GATE_A = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Meshes/Evil_Gate_Piece_A"
MESH_DUSK_GATE_B = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Meshes/Evil_Gate_Piece_B"
MESH_DUSK_TURRET_RING = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Meshes/Dusk_Turret_Ring"
MESH_DUSK_WALL_STRAIGHT = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Meshes/Dusk_WallA_Strait01"
MESH_DUSK_PILLAR = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Meshes/Evil_Stair_Pillar"

MESH_RUINS_DECO_FLOOR = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/Ruins_DecoFloor"
MESH_RUINS_BUFF_UPPER = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/Ruins_Buff_Floor_Upper"
MESH_RUINS_GREEN_BUFF = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/Ruins_GreenBuffFloor"
MESH_RUINS_PEDESTAL_INNER = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/Ruins_Player_Pedestal_Inner"
MESH_RUINS_TRIM_D = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/Ruins_TrimStone_D"
MESH_JUNGLE_TRIM_250 = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/JungleTrim01_250"
MESH_JUNGLE_PILLAR_1A = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/JunglePillarBlock_01A"
MESH_MONO_STATUE = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/MonoStatue"
MESH_MONO_STATUE_BASE = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Meshes/MonoStatueBase"

MESH_MOUNTAIN_ROCK_CLOSED = "/Game/Assets/Maps/KiteDemo/Environments/Rocks/Mountain_RockFace_002/SM_MountainRock_Closed"
MESH_ROCK_NORDIC_01 = "/Game/Assets/Maps/ParagonProps/Monolith/Rocks/Meshes/SM_RockNordic_01"
MESH_ROCK_NORDIC_02 = "/Game/Assets/Maps/ParagonProps/Monolith/Rocks/Meshes/SM_RockNordic_02"

MESH_BUSH_01 = "/Game/Assets/Maps/KiteDemo/Environments/Foliage/BogMyrtleBush_01/BogMyrtleBush_01"
MESH_BUSH_02 = "/Game/Assets/Maps/KiteDemo/Environments/Foliage/BogMyrtleBush_02/BogMyrtleBush_02"
MESH_FERN_01 = "/Game/Assets/Maps/KiteDemo/Environments/Foliage/Ferns/SM_Fern_01"
MESH_FERN_02 = "/Game/Assets/Maps/KiteDemo/Environments/Foliage/Ferns/SM_Fern_02"
MESH_GRASS_01 = "/Game/Assets/Maps/KiteDemo/Environments/Foliage/Grass/FieldGrass/SM_FieldGrass_01"

SKEL_TURRET_LIGHT = "/Game/Assets/Maps/ParagonProps/Turrets/Turrets_inhibitors/Meshes/Turret_Light_GDC"
SKEL_TURRET_DARK = "/Game/Assets/Maps/ParagonProps/Turrets/Turrets_inhibitors/Meshes/Turret_Dark_GDC"
SKEL_INHIB_LIGHT = "/Game/Assets/Maps/ParagonProps/Turrets/Turrets_inhibitors/Meshes/Turret_Inhib_Light_GDC"
SKEL_INHIB_DARK = "/Game/Assets/Maps/ParagonProps/Turrets/Turrets_inhibitors/Meshes/Turret_Inhib_Dark_GDC"

# Non-moss stone & bronze materials verified in render swatch (zero PixelDepthOffset bleed)
MAT_ROAD_STONE = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Materials/MI_Ruins_BuffFloorB"
MAT_ROAD_BORDER = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Materials/M_Jungle_Metal_Floor"
MAT_DECK_SIDE = "/Game/Assets/Maps/SampleMap/Materials/M_Dawn_StairsBlack"
MAT_FLOOR_SLATE = "/Game/Assets/Maps/ParagonProps/Monolith/Ruins/Materials/MI_Ruins_DecoFloor"
MAT_FLOOR_METAL = "/Game/Assets/Maps/ParagonProps/Agora/Props/Materials/M_FloorMetal_MetalOnly"
MAT_COURTYARD_FILL = "/Game/Assets/Maps/ParagonProps/Monolith/Dusk/Materials/MI_Dusk_Spawner_Platform"
MAT_SKY = "/Game/Assets/Maps/Lighting/M_Sky_Inst"
TEX_HDR_SKY = "/Game/Assets/Maps/Lighting/HDR_ParagonSample"

FX_CORE_RECALL = "/Game/Assets/Maps/ParagonProps/FX/Particles/Core/P_Core_CharacterRecall"
FX_CORE_AOE = "/Game/Assets/Maps/ParagonProps/FX/Particles/Core/P_Core_AOE"
FX_TETRA_CORE = "/Game/Assets/Maps/ParagonProps/FX/Particles/Core/P_Tetra_CoreFX"


class AssetCache:
    def __init__(self):
        self._cache = {}

    def get(self, path):
        if path not in self._cache:
            obj = unreal.EditorAssetLibrary.load_asset(path)
            if obj is None:
                raise RuntimeError(f"Missing required asset: {path}")
            self._cache[path] = obj
        return self._cache[path]


def vec(x, y, z):
    return unreal.Vector(float(x), float(y), float(z))


def rot(pitch, yaw, roll):
    return unreal.Rotator(pitch=float(pitch), yaw=float(yaw), roll=float(roll))


def configure_no_collision(comp):
    comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    comp.set_collision_profile_name("NoCollision")
    comp.set_editor_property("can_ever_affect_navigation", False)


def configure_blocking_no_raycast(comp):
    """Block Pawns & NavMesh, but ignore Visibility/Camera so MOBA click-to-move never snags."""
    comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    comp.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_STATIC)
    comp.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_BLOCK)
    comp.set_collision_response_to_channel(unreal.CollisionChannel.ECC_VISIBILITY, unreal.CollisionResponseType.ECR_IGNORE)
    comp.set_collision_response_to_channel(unreal.CollisionChannel.ECC_CAMERA, unreal.CollisionResponseType.ECR_IGNORE)
    comp.set_editor_property("can_ever_affect_navigation", True)


def configure_walkable_deck(comp):
    comp.set_collision_enabled(unreal.CollisionEnabled.QUERY_AND_PHYSICS)
    comp.set_collision_object_type(unreal.CollisionChannel.ECC_WORLD_STATIC)
    comp.set_collision_response_to_all_channels(unreal.CollisionResponseType.ECR_BLOCK)
    comp.set_editor_property("can_ever_affect_navigation", True)


class MojiaMapBuilder:
    def __init__(self):
        self.actor_sub = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
        self.assets = AssetCache()
        self.spawn_count = 0
        self._nav_vol = None

    def spawn_static_mesh(
        self,
        mesh_path,
        location,
        rotation=(0.0, 0.0, 0.0),
        scale=(1.0, 1.0, 1.0),
        label="",
        folder="",
        materials=None,
        collision_mode="default",
        hidden_in_game=False,
        visible=True,
        cast_shadow=True,
    ):
        actor = self.actor_sub.spawn_actor_from_class(
            unreal.StaticMeshActor, vec(*location), rot(*rotation)
        )
        comp = actor.static_mesh_component
        comp.set_static_mesh(self.assets.get(mesh_path))
        actor.set_actor_scale3d(vec(*scale))

        if materials:
            for idx, mat_path in enumerate(materials):
                if mat_path:
                    comp.set_material(idx, self.assets.get(mat_path))

        if collision_mode == "none":
            configure_no_collision(comp)
        elif collision_mode == "walkable":
            configure_walkable_deck(comp)
        elif collision_mode == "blocker_no_raycast":
            configure_blocking_no_raycast(comp)

        comp.set_cast_shadow(cast_shadow)
        if not visible:
            comp.set_visibility(False)
        if hidden_in_game:
            actor.set_actor_hidden_in_game(True)

        if label:
            actor.set_actor_label(label)
        if folder:
            actor.set_folder_path(folder)

        self.spawn_count += 1
        return actor

    def spawn_skeletal_mesh(
        self,
        mesh_path,
        location,
        rotation=(0.0, 0.0, 0.0),
        scale=(1.0, 1.0, 1.0),
        label="",
        folder="",
    ):
        actor = self.actor_sub.spawn_actor_from_class(
            unreal.SkeletalMeshActor, vec(*location), rot(*rotation)
        )
        comp = actor.skeletal_mesh_component
        skel = self.assets.get(mesh_path)
        if hasattr(comp, "set_skeletal_mesh_asset"):
            comp.set_skeletal_mesh_asset(skel)
        else:
            comp.set_skeletal_mesh(skel)
        actor.set_actor_scale3d(vec(*scale))
        if label:
            actor.set_actor_label(label)
        if folder:
            actor.set_folder_path(folder)
        self.spawn_count += 1
        return actor

    def spawn_point_light(self, location, color_rgb, intensity, radius, label, folder, cast_shadows=False):
        actor = self.actor_sub.spawn_actor_from_class(
            unreal.PointLight, vec(*location), rot(0.0, 0.0, 0.0)
        )
        c = actor.light_component
        c.set_mobility(unreal.ComponentMobility.MOVABLE)
        c.set_intensity(float(intensity))
        c.set_attenuation_radius(float(radius))
        c.set_light_color(unreal.LinearColor(color_rgb[0], color_rgb[1], color_rgb[2], 1.0))
        c.set_cast_shadows(cast_shadows)
        actor.set_actor_label(label)
        actor.set_folder_path(folder)
        self.spawn_count += 1
        return actor

    def spawn_emitter(self, ps_path, location, scale=(1.0, 1.0, 1.0), label="", folder=""):
        actor = self.actor_sub.spawn_actor_from_class(
            unreal.Emitter, vec(*location), rot(0.0, 0.0, 0.0)
        )
        comp = actor.particle_system_component
        comp.set_template(self.assets.get(ps_path))
        actor.set_actor_scale3d(vec(*scale))
        if label:
            actor.set_actor_label(label)
        if folder:
            actor.set_folder_path(folder)
        self.spawn_count += 1
        return actor

    # -----------------------------------------------------------------------
    # Build Stages
    # -----------------------------------------------------------------------
    def build_lighting(self):
        folder = "01_Lighting"

        dir_light = self.actor_sub.spawn_actor_from_class(
            unreal.DirectionalLight, vec(0.0, 0.0, 1400.0), rot(-48.0, -35.0, 0.0)
        )
        dc = dir_light.light_component
        dc.set_mobility(unreal.ComponentMobility.MOVABLE)
        dc.set_intensity(2.45)
        dc.set_editor_property("use_temperature", True)
        dc.set_editor_property("temperature", 5850.0)
        dc.set_cast_shadows(True)
        dc.set_editor_property("atmosphere_sun_light", True)
        dir_light.set_actor_label("Sun_DirectionalLight")
        dir_light.set_folder_path(folder)

        sky_light = self.actor_sub.spawn_actor_from_class(
            unreal.SkyLight, vec(0.0, 0.0, 1500.0), rot(0.0, 0.0, 0.0)
        )
        sc = sky_light.light_component
        sc.set_mobility(unreal.ComponentMobility.MOVABLE)
        sc.set_editor_property("source_type", unreal.SkyLightSourceType.SLS_SPECIFIED_CUBEMAP)
        sc.set_editor_property("cubemap", self.assets.get(TEX_HDR_SKY))
        sc.set_intensity(1.45)
        sc.set_cast_shadows(False)
        sky_light.set_actor_label("Ambient_SkyLight")
        sky_light.set_folder_path(folder)

        sky_atmo = self.actor_sub.spawn_actor_from_class(
            unreal.SkyAtmosphere, vec(0.0, 0.0, -6000.0), rot(0.0, 0.0, 0.0)
        )
        sky_atmo.set_actor_label("SkyAtmosphere")
        sky_atmo.set_folder_path(folder)

        fog = self.actor_sub.spawn_actor_from_class(
            unreal.ExponentialHeightFog, vec(0.0, 0.0, -750.0), rot(0.0, 0.0, 0.0)
        )
        fc = fog.component
        fc.set_fog_density(0.004)
        fc.set_fog_height_falloff(0.85)
        fog.set_actor_label("Chasm_HeightFog")
        fog.set_folder_path(folder)

        self.spawn_static_mesh(
            MESH_SKY_SPHERE,
            (0.0, 0.0, 0.0),
            rotation=(0.0, 120.0, 0.0),
            scale=(80.0, 80.0, 80.0),
            label="SkyDome_Sphere",
            folder=folder,
            materials=[MAT_SKY],
            collision_mode="none",
            cast_shadow=False,
        )

        pp = self.actor_sub.spawn_actor_from_class(
            unreal.PostProcessVolume, vec(0.0, 0.0, 300.0), rot(0.0, 0.0, 0.0)
        )
        pp.set_editor_property("unbound", True)
        settings = pp.get_editor_property("settings")
        settings.set_editor_property("override_auto_exposure_bias", True)
        settings.set_editor_property("auto_exposure_bias", -0.35)
        settings.set_editor_property("override_auto_exposure_min_brightness", True)
        settings.set_editor_property("auto_exposure_min_brightness", 0.35)
        settings.set_editor_property("override_auto_exposure_max_brightness", True)
        settings.set_editor_property("auto_exposure_max_brightness", 2.0)
        settings.set_editor_property("override_bloom_intensity", True)
        settings.set_editor_property("bloom_intensity", 0.22)
        pp.set_editor_property("settings", settings)
        pp.set_actor_label("Global_PostProcessVolume")
        pp.set_folder_path(folder)

    def build_walkable_ground(self):
        folder = "02_Walkable_Ground"

        # 1. Continuous invisible collision decks (Cube top flush at Z = 0.0 -> exact raycast + NavMesh)
        deck_spans = [
            ("Deck_Core_MidPlaza", (0.0, 0.0, -200.0), (33.0, 33.0, 4.0)),
            ("Deck_Core_BlueLane", (-2650.0, 0.0, -200.0), (20.0, 26.0, 4.0)),
            ("Deck_Core_RedLane", (2650.0, 0.0, -200.0), (20.0, 26.0, 4.0)),
        ]
        for label, loc, scl in deck_spans:
            self.spawn_static_mesh(
                MESH_CUBE,
                loc,
                scale=scl,
                label=label,
                folder=folder,
                collision_mode="walkable",
                hidden_in_game=True,
                visible=False,
                cast_shadow=False,
            )

        # Solid invisible collision slabs under Octagonal Crystal Arena (X in [+-3650, +-5750])
        for side, sx in (("Blue", -1.0), ("Red", 1.0)):
            for lbl, x_c, scl_xy in (
                ("Throat", sx * 3825.0, (3.5, 26.0, 4.0)),
                ("Main", sx * 4450.0, (9.0, 33.0, 4.0)),
                ("Rear", sx * 5325.0, (8.5, 16.0, 4.0)),
            ):
                self.spawn_static_mesh(
                    MESH_CUBE,
                    (x_c, 0.0, -200.0),
                    scale=scl_xy,
                    label=f"Deck_Core_{side}Crystal_{lbl}",
                    folder=folder,
                    collision_mode="walkable",
                    hidden_in_game=True,
                    visible=False,
                    cast_shadow=False,
                )

        # Visual bridge under-chassis beams (top at Z = -3.0 so tiles at Z = 0.0 never z-fight)
        chassis_spans = [
            ("Bridge_Chassis_MidPlaza", (0.0, 0.0, -203.0), (33.0, 33.0, 4.0)),
            ("Bridge_Chassis_BlueLane", (-2650.0, 0.0, -203.0), (20.0, 26.0, 4.0)),
            ("Bridge_Chassis_RedLane", (2650.0, 0.0, -203.0), (20.0, 26.0, 4.0)),
            ("Bridge_Chassis_BlueCrystal_Throat", (-3825.0, 0.0, -203.0), (3.5, 26.0, 4.0)),
            ("Bridge_Chassis_RedCrystal_Throat", (3825.0, 0.0, -203.0), (3.5, 26.0, 4.0)),
            ("Bridge_Chassis_BlueCrystal_Main", (-4450.0, 0.0, -203.0), (9.0, 33.0, 4.0)),
            ("Bridge_Chassis_RedCrystal_Main", (4450.0, 0.0, -203.0), (9.0, 33.0, 4.0)),
            ("Bridge_Chassis_BlueCrystal_Rear", (-5325.0, 0.0, -203.0), (8.5, 16.0, 4.0)),
            ("Bridge_Chassis_RedCrystal_Rear", (5325.0, 0.0, -203.0), (8.5, 16.0, 4.0)),
        ]
        for label, loc, scl in chassis_spans:
            self.spawn_static_mesh(
                MESH_CUBE,
                loc,
                scale=scl,
                label=label,
                folder=folder,
                materials=[MAT_DECK_SIDE],
                collision_mode="none",
            )

        # Diagonal 45-degree chamfer wedges: Mid->Lane (+-1650..+-2000), Lane->Crystal (+-3650..+-4000), Crystal->Bridge (+-4900..+-5750)
        chamfer_specs = [
            ("MidLane", 1650.0, 1300.0, 4.95),
            ("LaneCrystal", 4000.0, 1300.0, 4.95),
            ("CrystalBridge", 4900.0, 800.0, 12.02),
        ]
        for c_tag, cx_abs, cy_abs, sq_scl in chamfer_specs:
            pl_scl = sq_scl / 5.0
            for sx in (-1.0, 1.0):
                for sy in (-1.0, 1.0):
                    tag = f"{'Blue' if sx < 0 else 'Red'}_{'Top' if sy > 0 else 'Bot'}"
                    self.spawn_static_mesh(
                        MESH_CUBE,
                        (sx * cx_abs, sy * cy_abs, -200.0),
                        rotation=(0.0, 45.0, 0.0),
                        scale=(sq_scl, sq_scl, 4.0),
                        label=f"Deck_Chamfer_{c_tag}_{tag}",
                        folder=folder,
                        collision_mode="walkable",
                        hidden_in_game=True,
                        visible=False,
                        cast_shadow=False,
                    )
                    self.spawn_static_mesh(
                        MESH_CUBE,
                        (sx * cx_abs, sy * cy_abs, -203.0),
                        rotation=(0.0, 45.0, 0.0),
                        scale=(sq_scl, sq_scl, 4.0),
                        label=f"Bridge_Chamfer_{c_tag}_{tag}",
                        folder=folder,
                        materials=[MAT_DECK_SIDE],
                        collision_mode="none",
                    )
                    # Visual corner stone plane tucked 0.3cm beneath Z=0.0 straight tiles -> fills diagonal triangle with zero overlap Z-fight
                    self.spawn_static_mesh(
                        MESH_PLANE_5X5,
                        (sx * cx_abs, sy * cy_abs, -0.3),
                        rotation=(0.0, 45.0, 0.0),
                        scale=(pl_scl, pl_scl, 1.0),
                        label=f"Tile_Chamfer_{c_tag}_{tag}",
                        folder=folder,
                        materials=[MAT_ROAD_BORDER],
                        collision_mode="none",
                        cast_shadow=False,
                    )

        # 2. Visual Tiled Carved Stone & Bronze Deck Panels at Z = 0.0 (non-overlapping, collision on invisible Decks above)
        # Outer Lane segments: X in [+-1650, +-3650] (4 cols x 500), Y in [-1300, +1300] (5 rows x 520)
        outer_x_centers = [-3400.0, -2900.0, -2400.0, -1900.0, 1900.0, 2400.0, 2900.0, 3400.0]
        outer_y_rows = [
            (-1040.0, MAT_ROAD_BORDER),
            (-520.0, MAT_ROAD_STONE),
            (0.0, MAT_ROAD_STONE),
            (520.0, MAT_ROAD_STONE),
            (1040.0, MAT_ROAD_BORDER),
        ]
        for xi, cx in enumerate(outer_x_centers):
            for yi, (cy, mat) in enumerate(outer_y_rows):
                self.spawn_static_mesh(
                    MESH_PLANE_5X5,
                    (cx, cy, 0.0),
                    scale=(1.00, 1.04, 1.0),
                    label=f"Tile_Lane_{xi}_{yi}",
                    folder=folder,
                    materials=[mat],
                    collision_mode="walkable",
                    cast_shadow=False,
                )

        # Central duel plaza: X in [-1650, +1650] (6 cols x 550), Y in [-1650, +1650] (6 rows x 550)
        mid_x_centers = [-1375.0, -825.0, -275.0, 275.0, 825.0, 1375.0]
        mid_y_rows = [
            (-1375.0, MAT_ROAD_BORDER),
            (-825.0, MAT_ROAD_STONE),
            (-275.0, MAT_ROAD_STONE),
            (275.0, MAT_ROAD_STONE),
            (825.0, MAT_ROAD_STONE),
            (1375.0, MAT_ROAD_BORDER),
        ]
        for xi, cx in enumerate(mid_x_centers):
            for yi, (cy, mat) in enumerate(mid_y_rows):
                self.spawn_static_mesh(
                    MESH_PLANE_5X5,
                    (cx, cy, 0.0),
                    scale=(1.10, 1.10, 1.0),
                    label=f"Tile_Mid_{xi}_{yi}",
                    folder=folder,
                    materials=[mat],
                    collision_mode="walkable",
                    cast_shadow=False,
                )

        # Center carved two-tier battle medallion at X=0, Y=0
        self.spawn_static_mesh(
            MESH_RUINS_DECO_FLOOR,
            (0.0, 0.0, -47.0),
            scale=(1.25, 1.25, 1.0),
            label="Center_Arena_OuterDisc",
            folder=folder,
            collision_mode="none",
            cast_shadow=False,
        )
        self.spawn_static_mesh(
            MESH_RUINS_BUFF_UPPER,
            (0.0, 0.0, -10.4),
            scale=(1.28, 1.28, 0.15),
            label="Center_Arena_Medallion",
            folder=folder,
            collision_mode="none",
            cast_shadow=False,
        )

        # -------------------------------------------------------------------
        # Platform A: Unified Stone Octagonal Crystal Arena (X_crystal = +-4650, Z = 0.0)
        # Uses exact same carved stone + bronze material palette as Lane & Mid Plaza
        # -------------------------------------------------------------------
        for side, sx, yaw in (("Blue", -1.0, 0.0), ("Red", 1.0, 180.0)):
            # Front Throat: X in [+-3650, +-4000] (350), Y in [-1300, +1300] (5 rows x 520)
            for yi, (cy, mat) in enumerate(outer_y_rows):
                self.spawn_static_mesh(
                    MESH_PLANE_5X5,
                    (sx * 3825.0, cy, 0.0),
                    scale=(0.70, 1.04, 1.0),
                    label=f"Tile_{side}_CrystalThroat_{yi}",
                    folder=folder,
                    materials=[mat],
                    collision_mode="none",
                    cast_shadow=False,
                )
            # Wide Octagon Core: X in [+-4000, +-4900] (2 cols x 450), Y in [-1650, +1650] (6 rows x 550)
            for xi, x_off in enumerate((4225.0, 4675.0)):
                for yi, (cy, mat) in enumerate(mid_y_rows):
                    self.spawn_static_mesh(
                        MESH_PLANE_5X5,
                        (sx * x_off, cy, 0.0),
                        scale=(0.90, 1.10, 1.0),
                        label=f"Tile_{side}_CrystalMain_{xi}_{yi}",
                        folder=folder,
                        materials=[mat],
                        collision_mode="none",
                        cast_shadow=False,
                    )
            # Rear Funnel: X in [+-4900, +-5750] (2 cols x 425), Y in [-800, +800] (4 rows x 400)
            rear_y_rows = [
                (-600.0, MAT_ROAD_BORDER),
                (-200.0, MAT_ROAD_STONE),
                (200.0, MAT_ROAD_STONE),
                (600.0, MAT_ROAD_BORDER),
            ]
            for xi, x_off in enumerate((5112.5, 5537.5)):
                for yi, (cy, mat) in enumerate(rear_y_rows):
                    self.spawn_static_mesh(
                        MESH_PLANE_5X5,
                        (sx * x_off, cy, 0.0),
                        scale=(0.85, 0.80, 1.0),
                        label=f"Tile_{side}_CrystalRear_{xi}_{yi}",
                        folder=folder,
                        materials=[mat],
                        collision_mode="none",
                        cast_shadow=False,
                    )
            # Carved stone altar medallion underneath Crystal Base (coherent with Center Arena)
            cx = sx * 4650.0
            self.spawn_static_mesh(
                MESH_RUINS_DECO_FLOOR,
                (cx, 0.0, -37.2),
                rotation=(0.0, yaw, 0.0),
                scale=(1.40, 1.40, 0.80),
                label=f"{side}_Crystal_AltarDisc",
                folder=folder,
                collision_mode="none",
                cast_shadow=False,
            )
            self.spawn_static_mesh(
                MESH_RUINS_BUFF_UPPER,
                (cx, 0.0, -10.4),
                rotation=(0.0, yaw, 0.0),
                scale=(1.35, 1.35, 0.15),
                label=f"{side}_Crystal_AltarRing",
                folder=folder,
                collision_mode="none",
                cast_shadow=False,
            )

        # -------------------------------------------------------------------
        # Wide Sky-Bridge Causeway (X in [+-5750, +-6900], Y in [-800, +800], 16m wide, Z: 0 -> +36)
        # -------------------------------------------------------------------
        bridge_dx = 1150.0
        bridge_dz = 36.0
        bridge_len = math.hypot(bridge_dx, bridge_dz)
        for side, sx in (("Blue", -1.0), ("Red", 1.0)):
            src = (sx * 5750.0, 0.0, 0.0)
            dst = (sx * 6900.0, 0.0, 36.0)
            lr = unreal.MathLibrary.find_look_at_rotation(vec(*src), vec(*dst))
            b_rot = (lr.pitch, lr.yaw, lr.roll)
            ux = sx * bridge_dx / bridge_len
            uz = bridge_dz / bridge_len
            nx = -sx * bridge_dz / bridge_len
            nz = bridge_dx / bridge_len
            mid_x = sx * 6325.0
            mid_z = 18.0

            self.spawn_static_mesh(
                MESH_CUBE,
                (mid_x - 60.0 * nx, 0.0, mid_z - 60.0 * nz),
                rotation=b_rot,
                scale=(bridge_len / 100.0, 16.0, 1.2),
                label=f"Deck_Bridge_{side}",
                folder=folder,
                collision_mode="walkable",
                hidden_in_game=True,
                visible=False,
                cast_shadow=False,
            )
            self.spawn_static_mesh(
                MESH_CUBE,
                (mid_x - 163.0 * nx, 0.0, mid_z - 163.0 * nz),
                rotation=b_rot,
                scale=(bridge_len / 100.0, 16.0, 3.2),
                label=f"Bridge_Chassis_{side}Gap",
                folder=folder,
                materials=[MAT_DECK_SIDE],
                collision_mode="none",
            )
            # Non-flicker carved stone bridge surface: wide dark border rails + stone center road
            bridge_rows = [
                (-600.0, MAT_ROAD_BORDER),
                (-200.0, MAT_ROAD_STONE),
                (200.0, MAT_ROAD_STONE),
                (600.0, MAT_ROAD_BORDER),
            ]
            for yi, (cy, mat) in enumerate(bridge_rows):
                self.spawn_static_mesh(
                    MESH_PLANE_5X5,
                    (mid_x, cy, mid_z),
                    rotation=b_rot,
                    scale=(bridge_len / 500.0, 0.80, 1.0),
                    label=f"Tile_{side}_Bridge_{yi}",
                    folder=folder,
                    materials=[mat],
                    collision_mode="none",
                    cast_shadow=False,
                )
            for side_y, sy in (("Top", 1.0), ("Bot", -1.0)):
                for idx, dist_d in enumerate((0.0, 230.0, 460.0, 690.0, 910.0)):
                    self.spawn_static_mesh(
                        MESH_JUNGLE_TRIM_250,
                        (sx * 5750.0 + dist_d * ux, sy * 815.0, dist_d * uz),
                        rotation=b_rot,
                        label=f"Curb_{side}_Bridge_{side_y}_{idx}",
                        folder="03_Lane_Structure_Curbs",
                        collision_mode="blocker_no_raycast",
                    )

        # -------------------------------------------------------------------
        # Platform B: Wide Elevated Fountain Sanctuary (X in [+-6900, +-8600], Y in [-1300, +1300], Z = +36.0)
        # Anti-flicker build: hidden collision Deck at Z=36.0, Chassis top at Z=34.0 (-2cm gap), non-shiny stone tiles
        # -------------------------------------------------------------------
        for side, sx in (("Blue", -1.0), ("Red", 1.0)):
            fx = sx * 7750.0
            self.spawn_static_mesh(
                MESH_CUBE,
                (fx, 0.0, -164.0),
                scale=(17.0, 26.0, 4.0),
                label=f"Deck_Core_{side}Fountain",
                folder=folder,
                collision_mode="walkable",
                hidden_in_game=True,
                visible=False,
                cast_shadow=False,
            )
            self.spawn_static_mesh(
                MESH_CUBE,
                (fx, 0.0, -146.0),
                scale=(17.0, 26.0, 3.6),
                label=f"{side}_Fountain_DaisSlab",
                folder=folder,
                materials=[MAT_DECK_SIDE],
                collision_mode="none",
            )
            self.spawn_static_mesh(
                MESH_CUBE,
                (fx, 0.0, -172.0),
                scale=(18.2, 27.2, 3.6),
                label=f"{side}_Fountain_PlinthApron",
                folder=folder,
                materials=[MAT_DECK_SIDE],
                collision_mode="none",
            )
            # Matte carved dark border + inner stone court at exact Z = +36.0 (2.0cm above chassis -> zero flicker)
            f_x_offsets = (-566.67, 0.0, 566.67)
            f_y_offsets = (-975.0, -325.0, 325.0, 975.0)
            for xi, dx in enumerate(f_x_offsets):
                is_rear_col = (sx < 0 and xi == 0) or (sx > 0 and xi == 2)
                for yi, dy in enumerate(f_y_offsets):
                    is_border = is_rear_col or yi in (0, 3)
                    mat = MAT_ROAD_BORDER if is_border else MAT_ROAD_STONE
                    self.spawn_static_mesh(
                        MESH_PLANE_5X5,
                        (fx + dx, dy, 36.0),
                        scale=(1.1333, 1.30, 1.0),
                        label=f"Tile_{side}_Fountain_{xi}_{yi}",
                        folder=folder,
                        materials=[mat],
                        collision_mode="none",
                        cast_shadow=False,
                    )
            # Stone parapet curbs along front shoulders (outside bridge Y in [-800, +800]) & N/S rims
            for sy in (-1.0, 1.0):
                side_y = "Top" if sy > 0 else "Bot"
                y_start = 825.0 if sy > 0 else -1300.0
                for ci in range(2):
                    self.spawn_static_mesh(
                        MESH_JUNGLE_TRIM_250,
                        (sx * 6900.0, y_start + ci * 240.0, 36.0),
                        rotation=(0.0, 90.0, 0.0),
                        scale=(0.96, 1.0, 1.1),
                        label=f"Curb_{side}_FountainFront_{side_y}_{ci}",
                        folder="03_Lane_Structure_Curbs",
                        collision_mode="blocker_no_raycast",
                    )
                for ci in range(7):
                    self.spawn_static_mesh(
                        MESH_JUNGLE_TRIM_250,
                        (sx * 6900.0 + sx * ci * 240.0, sy * 1300.0, 36.0),
                        rotation=(0.0, 0.0 if sx > 0 else 180.0, 0.0),
                        scale=(0.98, 1.0, 1.1),
                        label=f"Curb_{side}_FountainSide_{side_y}_{ci}",
                        folder="03_Lane_Structure_Curbs",
                        collision_mode="blocker_no_raycast",
                    )

    def build_curbs_and_lanterns(self):
        folder = "03_Lane_Structure_Curbs"

        def spawn_curb_segment(prefix, p0, p1, count):
            seg_dx = p1[0] - p0[0]
            seg_dy = p1[1] - p0[1]
            total_len = math.hypot(seg_dx, seg_dy)
            step_len = total_len / float(count)
            lr = unreal.MathLibrary.find_look_at_rotation(vec(*p0), vec(*p1))
            ux = seg_dx / total_len
            uy = seg_dy / total_len
            trim_scale_x = step_len / 250.0
            for idx in range(count):
                cx = p0[0] + ux * (idx * step_len)
                cy = p0[1] + uy * (idx * step_len)
                self.spawn_static_mesh(
                    MESH_JUNGLE_TRIM_250,
                    (cx, cy, p0[2]),
                    rotation=(lr.pitch, lr.yaw, lr.roll),
                    scale=(trim_scale_x, 1.0, 1.0),
                    label=f"Curb_{prefix}_{idx:02d}",
                    folder=folder,
                    collision_mode="blocker_no_raycast",
                )

        for side_y, sy in (("Top", 1.0), ("Bot", -1.0)):
            # Straight curbs tracing Mid Plaza (33m wide), Outer Lanes (26m wide), and Octagonal Crystal Arena (33m wide)
            spawn_curb_segment(f"Mid_{side_y}", (-1650.0, sy * 1650.0, 0.0), (1650.0, sy * 1650.0, 0.0), 14)
            spawn_curb_segment(f"BlueLane_{side_y}", (-3650.0, sy * 1300.0, 0.0), (-2000.0, sy * 1300.0, 0.0), 7)
            spawn_curb_segment(f"RedLane_{side_y}", (2000.0, sy * 1300.0, 0.0), (3650.0, sy * 1300.0, 0.0), 7)

            # Diagonal chamfers & octagon edges
            for side, sx in (("Blue", -1.0), ("Red", 1.0)):
                spawn_curb_segment(
                    f"DiagMid_{side}_{side_y}",
                    (sx * 1650.0, sy * 1650.0, 0.0),
                    (sx * 2000.0, sy * 1300.0, 0.0),
                    2,
                )
                spawn_curb_segment(
                    f"DiagCrystalIn_{side}_{side_y}",
                    (sx * 3650.0, sy * 1300.0, 0.0),
                    (sx * 4000.0, sy * 1650.0, 0.0),
                    2,
                )
                spawn_curb_segment(
                    f"CrystalSide_{side}_{side_y}",
                    (sx * 4000.0, sy * 1650.0, 0.0),
                    (sx * 4900.0, sy * 1650.0, 0.0),
                    4,
                )
                spawn_curb_segment(
                    f"DiagCrystalOut_{side}_{side_y}",
                    (sx * 4900.0, sy * 1650.0, 0.0),
                    (sx * 5750.0, sy * 800.0, 0.0),
                    5,
                )

        # Roadside mechanized stone plinths + unified Dawn/Dusk pylons (no mossy drums) + accent lights
        for sy in (-1.0, 1.0):
            side_y = "Top" if sy > 0 else "Bot"
            for px in (-1650.0, 0.0, 1650.0):
                self.spawn_static_mesh(
                    MESH_JUNGLE_PILLAR_1A,
                    (px, sy * 1690.0, 80.0),
                    scale=(0.60, 0.60, 0.72),
                    label=f"Plaza_Plinth_{side_y}_{int(px)}",
                    folder=folder,
                    collision_mode="blocker_no_raycast",
                )
            for px in (-3500.0, -2350.0, 2350.0, 3500.0):
                self.spawn_static_mesh(
                    MESH_JUNGLE_PILLAR_1A,
                    (px, sy * 1345.0, 80.0),
                    scale=(0.60, 0.60, 0.75),
                    label=f"Lane_Plinth_{side_y}_{int(px)}",
                    folder=folder,
                    collision_mode="blocker_no_raycast",
                )
                if px < 0:
                    self.spawn_static_mesh(
                        MESH_DAWN_PILLAR,
                        (px, sy * 1345.0, 145.0),
                        rotation=(0.0, 0.0 if sy > 0 else 180.0, 0.0),
                        scale=(0.14, 0.14, 0.10),
                        label=f"Blue_Pylon_{side_y}_{int(abs(px))}",
                        folder=folder,
                        collision_mode="none",
                    )
                    self.spawn_point_light(
                        (px, sy * 1180.0, 520.0),
                        (0.35, 0.75, 1.0),
                        280.0,
                        950.0,
                        f"Light_LaneBlue_{side_y}_{int(abs(px))}",
                        folder,
                    )
                else:
                    self.spawn_static_mesh(
                        MESH_DUSK_PILLAR,
                        (px, sy * 1345.0, 185.0),
                        rotation=(0.0, 90.0 if sy < 0 else -90.0, 0.0),
                        scale=(0.65, 0.65, 0.62),
                        label=f"Red_Pylon_{side_y}_{int(px)}",
                        folder=folder,
                        collision_mode="none",
                    )
                    self.spawn_point_light(
                        (px, sy * 1180.0, 520.0),
                        (1.0, 0.42, 0.18),
                        280.0,
                        950.0,
                        f"Light_LaneRed_{side_y}_{int(px)}",
                        folder,
                    )

    def _build_faction_side(self, is_blue):
        side = "Blue" if is_blue else "Red"
        sx = -1.0 if is_blue else 1.0
        face_yaw = 0.0 if is_blue else 180.0
        folder = "04_Blue_Dawn_Base" if is_blue else "05_Red_Dusk_Base"
        team_tag = "Team_Blue" if is_blue else "Team_Red"
        accent_color = (0.30, 0.72, 1.0) if is_blue else (1.0, 0.34, 0.18)

        # 1. Outer Turret (X = +-2350)
        tx = sx * 2350.0
        self.spawn_static_mesh(
            MESH_TOWER_BASE,
            (tx, 0.0, -43.0),
            rotation=(0.0, face_yaw, 0.0),
            scale=(0.68, 0.68, 0.68),
            label=f"{side}_Turret_Base",
            folder=folder,
            collision_mode="walkable",
        )
        self.spawn_static_mesh(
            MESH_DAWN_TURRET_RING if is_blue else MESH_DUSK_TURRET_RING,
            (tx, 0.0, -56.0),
            rotation=(0.0, face_yaw, 0.0),
            scale=(0.84, 0.84, 0.84),
            label=f"{side}_Turret_Ring",
            folder=folder,
            collision_mode="none",
        )
        self.spawn_skeletal_mesh(
            SKEL_TURRET_LIGHT if is_blue else SKEL_TURRET_DARK,
            (tx, 0.0, 1.5),
            rotation=(0.0, face_yaw, 0.0),
            scale=(0.90, 0.90, 0.90),
            label=f"{side}_Outer_Turret",
            folder=folder,
        )
        self.spawn_static_mesh(
            MESH_CUBE,
            (tx, 0.0, 260.0),
            scale=(4.0, 4.0, 5.5),
            label=f"{side}_Turret_NavBlocker",
            folder=folder,
            collision_mode="blocker_no_raycast",
            hidden_in_game=True,
            visible=False,
            cast_shadow=False,
        )
        self.spawn_point_light(
            (tx, 0.0, 580.0), accent_color, 460.0, 1050.0, f"{side}_Turret_Glow", folder
        )

        # 2. Heal Pack Pad (X = +-3200)
        hx = sx * 3200.0
        self.spawn_static_mesh(
            MESH_RUINS_GREEN_BUFF,
            (hx, 0.0, -18.2),
            scale=(0.25, 0.25, 0.25),
            label=f"{side}_HealPack_Pad",
            folder=folder,
            collision_mode="none",
            cast_shadow=False,
        )
        self.spawn_static_mesh(
            MESH_RUINS_PEDESTAL_INNER,
            (hx, 0.0, -11.5),
            scale=(0.90, 0.90, 0.80),
            label=f"{side}_HealPack_Core",
            folder=folder,
            collision_mode="none",
            cast_shadow=False,
        )
        self.spawn_emitter(
            FX_CORE_AOE, (hx, 0.0, 18.0), scale=(0.35, 0.35, 0.35), label=f"{side}_HealPack_FX", folder=folder
        )
        self.spawn_point_light(
            (hx, 0.0, 180.0), (0.25, 1.0, 0.45), 240.0, 520.0, f"{side}_HealPack_Light", folder
        )

        # 3. Enlarged Crystal Core (X = +-4650, center of wide stone Crystal Octagon)
        cx = sx * 4650.0
        self.spawn_static_mesh(
            MESH_INHIBITOR_BASE,
            (cx, 0.0, -60.0),
            rotation=(0.0, face_yaw, 0.0),
            scale=(1.20, 1.20, 1.08),
            label=f"{side}_Crystal_Base",
            folder=folder,
            collision_mode="walkable",
        )
        self.spawn_skeletal_mesh(
            SKEL_INHIB_LIGHT if is_blue else SKEL_INHIB_DARK,
            (cx, 0.0, 2.0),
            rotation=(0.0, face_yaw, 0.0),
            scale=(1.55, 1.55, 1.55),
            label=f"{side}_Crystal_Core",
            folder=folder,
        )
        self.spawn_static_mesh(
            MESH_CUBE,
            (cx, 0.0, 410.0),
            scale=(6.8, 6.8, 8.2),
            label=f"{side}_Crystal_NavBlocker",
            folder=folder,
            collision_mode="blocker_no_raycast",
            hidden_in_game=True,
            visible=False,
            cast_shadow=False,
        )
        self.spawn_emitter(
            FX_TETRA_CORE, (cx, 0.0, 440.0), scale=(1.30, 1.30, 1.30), label=f"{side}_Crystal_FX", folder=folder
        )
        self.spawn_point_light(
            (cx, 0.0, 980.0), accent_color, 850.0, 1800.0, f"{side}_Crystal_Glow", folder
        )

        # 4. Wide Elevated Fountain Spawn Pad (X = +-7750, Z = +36.0 dais -> Pad top +49.2)
        fx = sx * 7750.0
        self.spawn_static_mesh(
            MESH_BASE_SPAWN_PAD,
            (fx, 0.0, 10.0),
            rotation=(0.0, face_yaw, 0.0),
            scale=(0.64, 0.64, 0.56),
            label=f"{side}_Fountain_Pad",
            folder=folder,
            collision_mode="walkable",
        )
        self.spawn_emitter(
            FX_CORE_RECALL, (fx, 0.0, 58.0), scale=(0.95, 0.95, 0.95), label=f"{side}_Fountain_FX", folder=folder
        )
        self.spawn_point_light(
            (fx, 0.0, 500.0), accent_color, 580.0, 1450.0, f"{side}_Fountain_Glow", folder
        )
        self.spawn_point_light(
            (sx * 6325.0, 0.0, 460.0), accent_color, 400.0, 1200.0, f"{side}_Bridge_Glow", folder
        )

        # 5. Crystal Octagon Vertex Pillars, Bridge Thresholds & Wide Fountain Sanctuary Walls
        if is_blue:
            for p_lbl, px_val, py_val, pz_val, pscl in (
                ("Blue_LaneGate_Pillar", -3650.0, 1300.0, -10.0, (0.18, 0.18, 0.14)),
                ("Blue_CrystalFront_Pillar", -4000.0, 1650.0, -10.0, (0.17, 0.17, 0.13)),
                ("Blue_CrystalRear_Pillar", -4900.0, 1650.0, -10.0, (0.17, 0.17, 0.13)),
                ("Blue_BridgeEntry_Pillar", -5750.0, 815.0, -10.0, (0.17, 0.17, 0.14)),
                ("Blue_BridgeFountain_Pillar", -6900.0, 825.0, 26.0, (0.18, 0.18, 0.15)),
            ):
                for sy in (-1.0, 1.0):
                    self.spawn_static_mesh(
                        MESH_DAWN_PILLAR,
                        (px_val, sy * py_val, pz_val),
                        rotation=(0.0, 0.0 if sy > 0 else 180.0, 0.0),
                        scale=pscl,
                        label=f"{p_lbl}_{'Top' if sy > 0 else 'Bot'}",
                        folder=folder,
                        collision_mode="blocker_no_raycast",
                    )

            self.spawn_static_mesh(
                MESH_DAWN_GATE,
                (-8560.0, 0.0, -44.0),
                rotation=(0.0, 90.0, 0.0),
                scale=(1.05, 0.90, 0.92),
                label="Blue_Sanctuary_Gate",
                folder=folder,
                collision_mode="blocker_no_raycast",
            )
            wall_specs = [
                ("Blue_Wall_N1", (-8250.0, 1160.0, -14.0), (0.0, 28.0, 0.0), (0.95, 0.85, 0.72)),
                ("Blue_Wall_S1", (-8250.0, -1160.0, -14.0), (0.0, -28.0, 0.0), (0.95, 0.85, 0.72)),
                ("Blue_Wall_N2", (-7390.0, 1340.0, -14.0), (0.0, 0.0, 0.0), (0.98, 0.85, 0.68)),
                ("Blue_Wall_S2", (-7390.0, -1340.0, -14.0), (0.0, 0.0, 0.0), (0.98, 0.85, 0.68)),
            ]
            for lbl, wloc, wrot, wscl in wall_specs:
                self.spawn_static_mesh(
                    MESH_DAWN_WALL_ELAB,
                    wloc,
                    rotation=wrot,
                    scale=wscl,
                    label=lbl,
                    folder=folder,
                    collision_mode="blocker_no_raycast",
                )
        else:
            for p_lbl, px_val, py_val, pz_val, pscl in (
                ("Red_LaneGate_Pillar", 3650.0, 1300.0, -6.0, (1.05, 1.05, 1.15)),
                ("Red_CrystalFront_Pillar", 4000.0, 1650.0, -6.0, (1.00, 1.00, 1.08)),
                ("Red_CrystalRear_Pillar", 4900.0, 1650.0, -6.0, (1.00, 1.00, 1.08)),
                ("Red_BridgeEntry_Pillar", 5750.0, 815.0, -6.0, (1.00, 1.00, 1.15)),
                ("Red_BridgeFountain_Pillar", 6900.0, 825.0, 30.0, (1.05, 1.05, 1.22)),
            ):
                for sy in (-1.0, 1.0):
                    self.spawn_static_mesh(
                        MESH_DUSK_PILLAR,
                        (px_val, sy * py_val, pz_val),
                        scale=pscl,
                        label=f"{p_lbl}_{'Top' if sy > 0 else 'Bot'}",
                        folder=folder,
                        collision_mode="blocker_no_raycast",
                    )

            self.spawn_static_mesh(
                MESH_DUSK_GATE_A,
                (8560.0, 0.0, 6.0),
                rotation=(0.0, -90.0, 0.0),
                scale=(1.22, 1.05, 1.10),
                label="Red_Spire_Gate_A",
                folder=folder,
                collision_mode="blocker_no_raycast",
            )
            self.spawn_static_mesh(
                MESH_DUSK_GATE_B,
                (8600.0, 0.0, 745.0),
                rotation=(0.0, -90.0, 0.0),
                scale=(1.12, 1.00, 1.05),
                label="Red_Spire_Gate_B",
                folder=folder,
                collision_mode="none",
            )
            red_walls = [
                ("Red_Wall_N1", (8670.0, 936.0, 6.0), (0.0, 152.0, 0.0), (0.95, 0.85, 0.80)),
                ("Red_Wall_S1", (7831.0, -1382.0, 6.0), (0.0, 28.0, 0.0), (0.95, 0.85, 0.80)),
                ("Red_Wall_N2", (7890.0, 1340.0, 6.0), (0.0, 180.0, 0.0), (1.00, 0.85, 0.76)),
                ("Red_Wall_S2", (6890.0, -1340.0, 6.0), (0.0, 0.0, 0.0), (1.00, 0.85, 0.76)),
            ]
            for lbl, wloc, wrot, wscl in red_walls:
                self.spawn_static_mesh(
                    MESH_DUSK_WALL_STRAIGHT,
                    wloc,
                    rotation=wrot,
                    scale=wscl,
                    label=lbl,
                    folder=folder,
                    collision_mode="blocker_no_raycast",
                )

        # Gameplay Markers for this side
        m_folder = "07_Gameplay_Markers"
        ps = self.actor_sub.spawn_actor_from_class(
            unreal.PlayerStart, vec(fx, 0.0, 150.0), rot(0.0, face_yaw, 0.0)
        )
        ps.set_editor_property("player_start_tag", unreal.Name(team_tag))
        ps.set_actor_label(f"PlayerStart_{side}")
        ps.set_folder_path(m_folder)

        minion_tp = self.actor_sub.spawn_actor_from_class(
            unreal.TargetPoint, vec(sx * 3800.0, 0.0, 20.0), rot(0.0, face_yaw, 0.0)
        )
        minion_tp.set_editor_property("tags", [unreal.Name("MinionSpawn"), unreal.Name(team_tag)])
        minion_tp.set_actor_label(f"MinionSpawn_{side}")
        minion_tp.set_folder_path(m_folder)

        tower_tp = self.actor_sub.spawn_actor_from_class(
            unreal.TargetPoint, vec(tx, 0.0, 20.0), rot(0.0, face_yaw, 0.0)
        )
        tower_tp.set_editor_property("tags", [unreal.Name("TurretSpot"), unreal.Name(team_tag)])
        tower_tp.set_actor_label(f"TurretSpot_{side}")
        tower_tp.set_folder_path(m_folder)

        heal_trig = self.actor_sub.spawn_actor_from_class(
            unreal.TriggerBox, vec(hx, 0.0, 80.0), rot(0.0, 0.0, 0.0)
        )
        heal_trig.collision_component.set_box_extent(vec(140.0, 140.0, 100.0))
        heal_trig.set_editor_property("tags", [unreal.Name("HealPack"), unreal.Name(team_tag)])
        heal_trig.set_actor_label(f"Trigger_HealPack_{side}")
        heal_trig.set_folder_path(m_folder)

    def build_bushes(self):
        folder = "06_Bushes_Stealth"
        m_folder = "07_Gameplay_Markers"

        bush_zones = [
            ("Bush_TopBlue", -820.0, 1320.0),
            ("Bush_TopRed", 820.0, 1320.0),
            ("Bush_BotBlue", -820.0, -1320.0),
            ("Bush_BotRed", 820.0, -1320.0),
        ]

        cluster_pattern = [
            (-265.0, -70.0, 15.0, 1.70, MESH_BUSH_02),
            (-165.0, 55.0, 80.0, 1.85, MESH_BUSH_01),
            (-75.0, -50.0, 145.0, 1.65, MESH_BUSH_02),
            (0.0, 65.0, 210.0, 1.80, MESH_BUSH_02),
            (95.0, -60.0, 35.0, 1.90, MESH_BUSH_01),
            (185.0, 50.0, 120.0, 1.70, MESH_BUSH_02),
            (265.0, -45.0, 260.0, 1.80, MESH_BUSH_01),
            (-210.0, 5.0, 50.0, 1.75, MESH_BUSH_01),
            (-15.0, 0.0, 175.0, 1.80, MESH_BUSH_01),
            (145.0, 10.0, 300.0, 1.70, MESH_BUSH_02),
            (-295.0, 25.0, 90.0, 1.00, MESH_FERN_01),
            (-105.0, 90.0, 200.0, 1.00, MESH_FERN_02),
            (50.0, -95.0, 40.0, 1.00, MESH_FERN_01),
            (295.0, 20.0, 160.0, 1.00, MESH_FERN_02),
            (-175.0, -95.0, 25.0, 1.50, MESH_GRASS_01),
            (195.0, -95.0, 110.0, 1.50, MESH_GRASS_01),
        ]

        for zone_name, cx, cy in bush_zones:
            self.spawn_static_mesh(
                MESH_PLANE_5X5,
                (cx, cy, 0.25),
                scale=(1.36, 0.52, 1.0),
                label=f"{zone_name}_BasePad",
                folder=folder,
                materials=[MAT_FLOOR_SLATE],
                collision_mode="none",
                cast_shadow=False,
            )

            for end_dx in (-345.0, 345.0):
                self.spawn_static_mesh(
                    MESH_RUINS_TRIM_D,
                    (cx + end_dx, cy, 0.0),
                    rotation=(0.0, 90.0, 0.0),
                    scale=(2.2, 0.8, 0.7),
                    label=f"{zone_name}_Trim_{'L' if end_dx < 0 else 'R'}",
                    folder=folder,
                    collision_mode="none",
                    cast_shadow=False,
                )

            for idx, (dx, dy, yaw, scl, mesh_path) in enumerate(cluster_pattern):
                self.spawn_static_mesh(
                    mesh_path,
                    (cx + dx, cy + dy, 0.0),
                    rotation=(0.0, yaw, 0.0),
                    scale=(scl, scl, scl),
                    label=f"{zone_name}_Foliage_{idx:02d}",
                    folder=folder,
                    collision_mode="none",
                    cast_shadow=True,
                )

            trig = self.actor_sub.spawn_actor_from_class(
                unreal.TriggerBox, vec(cx, cy, 90.0), rot(0.0, 0.0, 0.0)
            )
            trig.collision_component.set_box_extent(vec(340.0, 130.0, 110.0))
            trig.set_editor_property("tags", [unreal.Name("Bush"), unreal.Name(zone_name)])
            trig.set_actor_label(f"Trigger_{zone_name}")
            trig.set_folder_path(m_folder)

    def build_gameplay_bounds_and_navmesh(self):
        m_folder = "07_Gameplay_Markers"
        b_folder = "08_Vista_Bounds"

        center_tp = self.actor_sub.spawn_actor_from_class(
            unreal.TargetPoint, vec(0.0, 0.0, 20.0), rot(0.0, 0.0, 0.0)
        )
        center_tp.set_editor_property("tags", [unreal.Name("LaneWaypoint"), unreal.Name("Center")])
        center_tp.set_actor_label("LaneWaypoint_Center")
        center_tp.set_folder_path(m_folder)

        nav_vol = self.actor_sub.spawn_actor_from_class(
            unreal.NavMeshBoundsVolume, vec(0.0, 0.0, 150.0), rot(0.0, 0.0, 0.0)
        )
        nav_vol.set_actor_scale3d(vec(94.0, 22.0, 6.0))
        nav_vol.set_actor_label("NavMeshBounds_Mojia1v1")
        nav_vol.set_folder_path(m_folder)
        self._nav_vol = nav_vol

        edge_walls = [
            ("Bound_MidTop", (0.0, 1665.0, 150.0), (0.0, 0.0, 0.0), (33.0, 0.8, 4.0)),
            ("Bound_MidBot", (0.0, -1665.0, 150.0), (0.0, 0.0, 0.0), (33.0, 0.8, 4.0)),
            ("Bound_BlueLaneTop", (-2825.0, 1315.0, 150.0), (0.0, 0.0, 0.0), (17.0, 0.8, 4.0)),
            ("Bound_BlueLaneBot", (-2825.0, -1315.0, 150.0), (0.0, 0.0, 0.0), (17.0, 0.8, 4.0)),
            ("Bound_RedLaneTop", (2825.0, 1315.0, 150.0), (0.0, 0.0, 0.0), (17.0, 0.8, 4.0)),
            ("Bound_RedLaneBot", (2825.0, -1315.0, 150.0), (0.0, 0.0, 0.0), (17.0, 0.8, 4.0)),
            ("Bound_DiagMid_BlueTop", (-1825.0, 1475.0, 150.0), (0.0, 45.0, 0.0), (5.2, 0.8, 4.0)),
            ("Bound_DiagMid_BlueBot", (-1825.0, -1475.0, 150.0), (0.0, -45.0, 0.0), (5.2, 0.8, 4.0)),
            ("Bound_DiagMid_RedTop", (1825.0, 1475.0, 150.0), (0.0, -45.0, 0.0), (5.2, 0.8, 4.0)),
            ("Bound_DiagMid_RedBot", (1825.0, -1475.0, 150.0), (0.0, 45.0, 0.0), (5.2, 0.8, 4.0)),
        ]

        for side, sx in (("Blue", -1.0), ("Red", 1.0)):
            for side_y, sy in (("Top", 1.0), ("Bot", -1.0)):
                # Octagonal Crystal Arena front bevel, straight side, rear bevel -> Bridge
                edge_walls.append(
                    (f"Bound_{side}CrystalIn_{side_y}", (sx * 3825.0, sy * 1475.0, 150.0), (0.0, -sx * sy * 45.0, 0.0), (5.2, 0.8, 4.0))
                )
                edge_walls.append(
                    (f"Bound_{side}CrystalSide_{side_y}", (sx * 4450.0, sy * 1665.0, 150.0), (0.0, 0.0, 0.0), (9.4, 0.8, 4.0))
                )
                edge_walls.append(
                    (f"Bound_{side}CrystalOut_{side_y}", (sx * 5325.0, sy * 1225.0, 150.0), (0.0, sx * sy * 45.0, 0.0), (12.4, 0.8, 4.0))
                )
                # Bridge side parapet blockers (Y = +-825)
                edge_walls.append(
                    (f"Bound_{side}Bridge_{side_y}", (sx * 6325.0, sy * 825.0, 168.0), (0.0, 0.0, 0.0), (12.0, 0.8, 4.0))
                )
                # Fountain Sanctuary sides + front shoulders (leaving Y in [-800, +800] open to Bridge)
                edge_walls.append(
                    (f"Bound_{side}Fountain_{side_y}", (sx * 7750.0, sy * 1325.0, 186.0), (0.0, 0.0, 0.0), (17.4, 0.8, 4.0))
                )
                edge_walls.append(
                    (f"Bound_{side}FountainFront_{side_y}", (sx * 6885.0, sy * 1065.0, 186.0), (0.0, 0.0, 0.0), (0.8, 5.4, 4.0))
                )

            edge_walls.append(
                (f"Bound_{side}FountainRear", (sx * 8625.0, 0.0, 186.0), (0.0, 0.0, 0.0), (0.8, 27.0, 4.0))
            )

        for lbl, loc, r, scl in edge_walls:
            self.spawn_static_mesh(
                MESH_CUBE,
                loc,
                rotation=r,
                scale=scl,
                label=lbl,
                folder=b_folder,
                collision_mode="blocker_no_raycast",
                hidden_in_game=True,
                visible=False,
                cast_shadow=False,
            )

    def build_vista_and_supports(self):
        folder = "08_Vista_Bounds"

        # 1. Supporting bridge piers underneath the wider roadway, crystal octagon, bridge & fountain
        pier_specs = [
            (-7750.0, 920.0, 1.45),
            (-6325.0, 560.0, 1.25),
            (-4550.0, 1050.0, 1.65),
            (-3200.0, 920.0, 1.45),
            (-2000.0, 920.0, 1.45),
            (-700.0, 1020.0, 1.45),
            (700.0, 1020.0, 1.45),
            (2000.0, 920.0, 1.45),
            (3200.0, 920.0, 1.45),
            (4550.0, 1050.0, 1.65),
            (6325.0, 560.0, 1.25),
            (7750.0, 920.0, 1.45),
        ]
        for px, py_off, pscl in pier_specs:
            for y_pos in (-py_off, py_off):
                tag = "T" if y_pos > 0 else "B"
                self.spawn_static_mesh(
                    MESH_TERMINUS_PILLAR_D,
                    (px, y_pos, -2400.0),
                    scale=(pscl, pscl, 1.65),
                    label=f"Bridge_Pier_{int(px)}_{tag}",
                    folder=folder,
                    collision_mode="none",
                )

        # 2. Iconic flanking Monolith Statues overlooking the 33m center duel plaza
        for sy in (-1.0, 1.0):
            side_y = "Top" if sy > 0 else "Bot"
            face_yaw = -90.0 if sy > 0 else 90.0
            self.spawn_static_mesh(
                MESH_JUNGLE_PILLAR_1A,
                (0.0, sy * 2180.0, -250.0),
                scale=(2.3, 2.3, 2.2),
                label=f"Center_Statue_Dais_{side_y}",
                folder=folder,
                collision_mode="none",
            )
            self.spawn_static_mesh(
                MESH_MONO_STATUE_BASE,
                (0.0, sy * 2180.0, 20.0),
                rotation=(0.0, face_yaw - 90.0, 0.0),
                scale=(2.1, 2.1, 2.1),
                label=f"Center_Statue_Pedestal_{side_y}",
                folder=folder,
                collision_mode="none",
            )
            self.spawn_static_mesh(
                MESH_MONO_STATUE,
                (0.0, sy * 2180.0, 150.0),
                rotation=(0.0, face_yaw - 90.0, 0.0),
                scale=(2.1, 2.1, 2.1),
                label=f"Center_Guardian_Statue_{side_y}",
                folder=folder,
                collision_mode="none",
            )

        # 3. Clean distant rock crag pillars flanking the canyon (no mossy floating drums near lane)
        for idx, (fx, fy, fz, fscl) in enumerate([
            (-3200.0, 2650.0, -1050.0, 2.4),
            (-1300.0, 2950.0, -900.0, 2.2),
            (1300.0, 2950.0, -900.0, 2.2),
            (3200.0, 2650.0, -1050.0, 2.4),
            (-3200.0, -2650.0, -1050.0, 2.4),
            (-1300.0, -2950.0, -900.0, 2.2),
            (1300.0, -2950.0, -900.0, 2.2),
            (3200.0, -2650.0, -1050.0, 2.4),
        ]):
            self.spawn_static_mesh(
                MESH_ROCK_NORDIC_01 if idx % 2 == 0 else MESH_ROCK_NORDIC_02,
                (fx, fy, fz),
                rotation=(0.0, idx * 47.0, 0.0),
                scale=(fscl, fscl, fscl),
                label=f"Vista_AbyssCrag_{idx:02d}",
                folder=folder,
                collision_mode="none",
            )

        # 4. Solid 360-degree gorge cliffs & boulders below the widened bridge
        gorge_rocks = [
            (-7600.0, 3250.0, -1450.0, 40.0, (2.4, 2.4, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (-4700.0, 3350.0, -1400.0, 15.0, (2.5, 2.5, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (-1700.0, 3550.0, -1500.0, 80.0, (2.6, 2.6, 2.0), MESH_MOUNTAIN_ROCK_CLOSED),
            (1700.0, 3550.0, -1500.0, 165.0, (2.6, 2.6, 2.0), MESH_MOUNTAIN_ROCK_CLOSED),
            (4700.0, 3350.0, -1400.0, 230.0, (2.5, 2.5, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (7600.0, 3250.0, -1450.0, 290.0, (2.4, 2.4, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (-7600.0, -3250.0, -1450.0, 140.0, (2.4, 2.4, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (-4700.0, -3350.0, -1400.0, 195.0, (2.5, 2.5, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (-1700.0, -3550.0, -1500.0, 260.0, (2.6, 2.6, 2.0), MESH_MOUNTAIN_ROCK_CLOSED),
            (1700.0, -3550.0, -1500.0, 345.0, (2.6, 2.6, 2.0), MESH_MOUNTAIN_ROCK_CLOSED),
            (4700.0, -3350.0, -1400.0, 50.0, (2.5, 2.5, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
            (7600.0, -3250.0, -1450.0, 110.0, (2.4, 2.4, 1.9), MESH_MOUNTAIN_ROCK_CLOSED),
        ]
        for idx, (rx, ry, rz, ryaw, rscl, rmesh) in enumerate(gorge_rocks):
            self.spawn_static_mesh(
                rmesh,
                (rx, ry, rz),
                rotation=(0.0, ryaw, 0.0),
                scale=rscl,
                label=f"Vista_GorgeMountain_{idx:02d}",
                folder=folder,
                collision_mode="none",
            )

        for idx, rx in enumerate((-7500.0, -5600.0, -3400.0, -1300.0, 0.0, 1300.0, 3400.0, 5600.0, 7500.0)):
            for sy in (-1.0, 1.0):
                self.spawn_static_mesh(
                    MESH_ROCK_NORDIC_01 if idx % 2 == 0 else MESH_ROCK_NORDIC_02,
                    (rx, sy * 2350.0, -1200.0),
                    rotation=(0.0, idx * 55.0, 0.0),
                    scale=(2.3, 2.3, 1.9),
                    label=f"Vista_GorgeRock_{idx}_{'T' if sy > 0 else 'B'}",
                    folder=folder,
                    collision_mode="none",
                )

    def build_navigation(self, world):
        nav_sys = unreal.NavigationSystemV1.get_navigation_system(world)
        if nav_sys is not None and self._nav_vol is not None:
            if hasattr(nav_sys, "on_navigation_bounds_updated"):
                nav_sys.on_navigation_bounds_updated(self._nav_vol)
        unreal.SystemLibrary.execute_console_command(world, "RebuildNavigation")
        unreal.log("[MobaDemo] Triggered RebuildNavigation.")

    def run(self):
        if self.actor_sub is None:
            raise RuntimeError("EditorActorSubsystem unavailable. Launch with -ExecutePythonScript.")

        world = unreal.EditorLoadingAndSavingUtils.new_blank_map(False)
        if world is None:
            ue_sub = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
            world = ue_sub.get_editor_world() if ue_sub else None
        if world is None:
            raise RuntimeError("Failed to create blank level in editor.")

        self.build_lighting()
        self.build_walkable_ground()
        self.build_curbs_and_lanterns()
        self._build_faction_side(is_blue=True)
        self._build_faction_side(is_blue=False)
        self.build_bushes()
        self.build_gameplay_bounds_and_navmesh()
        self.build_vista_and_supports()
        self.build_navigation(world)

        if not unreal.EditorLoadingAndSavingUtils.save_map(world, TARGET_MAP_PATH):
            raise RuntimeError(f"Failed to save level {TARGET_MAP_PATH}")

        unreal.log(f"[MobaDemo] Built {TARGET_MAP_PATH} cleanly ({self.spawn_count} actors spawned).")


if __name__ == "__main__":
    MojiaMapBuilder().run()
