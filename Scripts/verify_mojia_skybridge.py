"""Bake, validate and photograph the Skybridge in the UE editor."""

import json
import math
import os
import traceback

import unreal

SHOTS = (
    ("01_Overview", (0, -9950, 9700), (0, 0, -290)),
    ("02_Center", (-400, -3820, 3670), (0, 40, 0)),
    ("03_BlueCitadel", (-3890, -4090, 3270), (-6310, 0, 270)),
    ("04_RedCitadel", (3890, -4090, 3270), (6310, 0, 270)),
    ("05_BridgeProfile", (-6030, -3550, 730), (-6360, 30, -110)),
    ("06_HealPack", (-2690, -830, 920), (-3150, 0, 40)),
    ("07_BlueCrystal", (-3510, -1720, 1440), (-4650, 0, 525)),
    ("08_RedCrystal", (3510, -1720, 1440), (4650, 0, 525)),
)
FOUNTAIN_QA_SHOTS = tuple(
    (f"FountainQA_{side}_{i}", (sx * 7110, -735, 1240), (sx * 7750, 0, 250))
    for side, sx in (("Blue", -1), ("Red", 1))
    for i in range(1, 4)
)
CRYSTAL_GLASS_SHOTS = tuple(
    (f"CrystalGlass_{side}_{i}", camera, target)
    for side, camera, target in (
        ("Blue", SHOTS[-2][1], SHOTS[-2][2]), ("Red", SHOTS[-1][1], SHOTS[-1][2]),
    )
    for i in range(1, 4)
)
BRIDGE_SAMPLE_HEIGHTS = ((5680, 0), (5750, 0), (5990, 50.1), (6325, 120), (6660, 189.9), (6900, 240), (7010, 240))
NAV = unreal.NavigationSystemV1


def v(pos):
    return unreal.Vector(*pos)


def is_blocker_label(label):
    return (label.startswith(("Bound_", "Curb_", "Plaza_Plinth_", "Lane_Plinth_"))
            or "_NavBlocker" in label or "_Blocker_" in label)


def navigation_report(world):
    actors = {actor.get_actor_label(): actor for actor in
              unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()}
    report = {
        "world": world.get_path_name(),
        "markers": {},
        "paths": {},
        "floor_traces": {},
        "collision": {},
        "bush_alignment": {},
    }

    def path(label, start, end):
        extent = v((55, 55, 185))
        a = NAV.project_point_to_navigation(world, start, None, None, extent)
        b = NAV.project_point_to_navigation(world, end, None, None, extent)
        distance = math.dist(a.to_tuple(), start.to_tuple()) if a else None
        target_distance = math.dist(b.to_tuple(), end.to_tuple()) if b else None
        route = NAV.find_path_to_location_synchronously(world, a, b, None, None) if a is not None and b is not None else None
        valid = bool(route and route.is_valid())
        partial = bool(route and route.is_partial())
        report["paths"][label] = {
            "valid": valid, "partial": partial,
            "projected_start_distance": distance, "projected_end_distance": target_distance,
            "points": len(route.path_points) if valid else 0,
        }

    blue = actors["PlayerStart_Blue"].get_actor_location()
    red = actors["PlayerStart_Red"].get_actor_location()
    mid = actors["LaneWaypoint_Center"].get_actor_location()
    path("Blue_To_Red_Fountain", blue, red)
    path("Red_To_Blue_Fountain", red, blue)
    for side, sx in (("Blue", -1), ("Red", 1)):
        names = [f"{kind}_{side}" for kind in ("PlayerStart", "MinionSpawn", "TurretSpot", "Trigger_HealPack")]
        for name in names:
            actor = actors[name]
            report["markers"][name] = {
                "location": list(actor.get_actor_location().to_tuple()),
                "tags": [str(tag) for tag in actor.tags],
            }
            if isinstance(actor, unreal.PlayerStart):
                report["markers"][name]["player_start_tag"] = str(actor.get_editor_property("player_start_tag"))
        path(f"{side}_Minion_To_Center", actors[f"MinionSpawn_{side}"].get_actor_location(), mid)
        path(f"{side}_Center_To_HealPack", mid, actors[f"Trigger_HealPack_{side}"].get_actor_location())
        for edge, sy in (("Top", 1), ("Bot", -1)):
            bush = actors[f"Trigger_Bush_{edge}{side}"]
            p = bush.get_actor_location()
            extent = bush.collision_component.get_unscaled_box_extent()
            report["markers"][bush.get_actor_label()] = {
                "location": list(p.to_tuple()), "extent": list(extent.to_tuple()),
                "tags": [str(tag) for tag in bush.tags],
            }
            pad = actors[f"Bush_{edge}{side}_BasePad"]
            center, size = pad.get_actor_bounds(False)
            report["bush_alignment"][f"{edge}{side}"] = (
                abs(center.x - p.x) <= 1 and abs(center.y - p.y) <= 1
                and abs(size.x - extent.x) <= 1 and abs(size.y - extent.y) <= 1
            )
            inside, outside = v((p.x, p.y, 20)), v((p.x, p.y - sy * 230, 20))
            path(f"{edge}{side}_Enter_Bush", outside, inside)
            path(f"{edge}{side}_Leave_Bush", inside, outside)
            path(f"{side}_Turret_{edge}_Bypass", v((sx * 2110, sy * 620, 20)), v((sx * 2710, sy * 620, 20)))
            path(f"{side}_Crystal_{edge}_Bypass", v((sx * 4160, sy * 680, 20)), v((sx * 5380, sy * 680, 20)))
            path(f"{side}_Bridge_{edge}_Bypass", v((sx * 5680, sy * 650, 20)), v((sx * 7040, sy * 650, 260)))

        points = [(x, y, z) for x, z in BRIDGE_SAMPLE_HEIGHTS for y in (-650, 0, 650)]
        points.extend(((2350, 0, 0), (4650, 0, 0), (7750, 0, 240), (820, -1320, 0), (820, 1320, 0)))
        for x, y, z in points:
            hit = unreal.SystemLibrary.line_trace_single(
                world, v((sx * x, y, 3400)), v((sx * x, y, z - 90)),
                unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [],
                unreal.DrawDebugTrace.NONE, True,
            )
            height, hit_label = None, None
            if hit is not None:
                fields = hit.to_dict()
                height = fields["impact_point"].z
                hit_actor = fields["hit_actor"]
                hit_label = hit_actor.get_actor_label() if hit_actor is not None else None
            report["floor_traces"][f"{side}_{x}_{y}"] = {
                "hit_z": height, "expected_z": z, "hit_actor": hit_label,
                "valid": height is not None and abs(height - z) < 5.0,
            }

    report["markers"]["LaneWaypoint_Center"] = {"location": list(mid.to_tuple())}
    for label, actor in actors.items():
        if not is_blocker_label(label):
            continue
        c = actor.static_mesh_component
        report["collision"][label] = {
            channel.name: c.get_collision_response_to_channel(channel).name
            for channel in (unreal.CollisionChannel.ECC_PAWN, unreal.CollisionChannel.ECC_VISIBILITY,
                            unreal.CollisionChannel.ECC_CAMERA)
        }
        report["collision"][label]["navigation"] = c.get_editor_property("can_ever_affect_navigation")

    paired_labels = ("PlayerStart_{}", "MinionSpawn_{}", "TurretSpot_{}", "Trigger_HealPack_{}",
                     "Trigger_Bush_Top{}", "Trigger_Bush_Bot{}")
    report["mirrored_markers"] = {}
    for pattern in paired_labels:
        left = report["markers"][pattern.format("Blue")]["location"]
        right = report["markers"][pattern.format("Red")]["location"]
        report["mirrored_markers"][pattern.format("Blue/Red")] = math.dist(
            (-left[0], left[1], left[2]), right) < 0.5

    report["recast_actors"] = [label for label, actor in actors.items() if isinstance(actor, unreal.RecastNavMesh)]
    report["passed"] = (
        bool(report["recast_actors"])
        and all(report["bush_alignment"].values())
        and all(report["mirrored_markers"].values())
        and all(item["valid"] and not item["partial"] for item in report["paths"].values())
        and all(item["valid"] for item in report["floor_traces"].values())
        and all(item == {"ECC_PAWN": "ECR_BLOCK", "ECC_VISIBILITY": "ECR_IGNORE",
                         "ECC_CAMERA": "ECR_IGNORE", "navigation": True} for item in report["collision"].values())
    )
    return report


def verify_in_editor(world, save_as=None):
    output = os.path.join(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()),
                          "MojiaSkybridgeReview")
    os.makedirs(output, exist_ok=True)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    level = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    frame = 0
    screenshot_start = None
    report_filename = "Navigation_Bake.json" if save_as else "Navigation_Reload.json"
    if os.environ.get("MOJIA_FOUNTAIN_QA") == "1":
        shot_list = SHOTS + FOUNTAIN_QA_SHOTS if save_as else FOUNTAIN_QA_SHOTS
    elif os.environ.get("MOJIA_CRYSTAL_GLASS_QA") == "1":
        shot_list = CRYSTAL_GLASS_SHOTS
    else:
        shot_list = SHOTS if os.environ.get("MOJIA_SKIP_SHOTS") != "1" else ()

    def console(command):
        unreal.SystemLibrary.execute_console_command(world, command)

    def stop():
        unreal.unregister_slate_post_tick_callback(handle)
        if os.environ.get("MOJIA_QUIT") == "1":
            console("QUIT_EDITOR")

    def tick(_delta):
        nonlocal frame, screenshot_start
        frame += 1
        try:
            if frame == 111:
                level.editor_set_game_view(True)
                if save_as:
                    console("RebuildNavigation")
                    unreal.log("[Mojia Skybridge] RebuildNavigation requested at Slate frame 111.")

            if screenshot_start is None and frame >= 231 and frame % 20 == 11:
                if NAV.is_navigation_being_built_or_locked(world):
                    if frame > 1200:
                        raise RuntimeError("Recast did not finish within 1200 Slate ticks.")
                    return
                report = navigation_report(world)
                with open(os.path.join(output, report_filename), "w", encoding="utf-8") as stream:
                    json.dump(report, stream, indent=2)
                failed_paths = [key for key, item in report["paths"].items() if not item["valid"] or item["partial"]]
                failed_traces = [key for key, item in report["floor_traces"].items() if not item["valid"]]
                unreal.log(f"[Mojia Skybridge] {len(report['paths'])} paths and "
                           f"{len(report['floor_traces'])} traces. Failed paths: {failed_paths}. Failed traces: {failed_traces}.")
                if not report["passed"]:
                    raise RuntimeError(f"Verification failed. See {report_filename}.")
                if save_as:
                    _, position, target = SHOTS[0]
                    location = v(position)
                    editor.set_level_viewport_camera_info(
                        location, unreal.MathLibrary.find_look_at_rotation(location, v(target)))
                    if not unreal.EditorLoadingAndSavingUtils.save_map(world, save_as):
                        raise RuntimeError(f"Failed to save map {save_as}")
                    unreal.log(f"[Mojia Skybridge] Saved {save_as} after navigation verification.")
                screenshot_start = frame

            if screenshot_start is not None:
                relative_frame = frame - screenshot_start
                for i, (name, pos, target) in enumerate(shot_list):
                    if relative_frame == 1 + i * 70:
                        location = v(pos)
                        editor.set_level_viewport_camera_info(
                            location, unreal.MathLibrary.find_look_at_rotation(location, v(target)))
                    if relative_frame == 60 + i * 70:
                        image_path = os.path.join(output, f"{name}.png").replace(os.sep, "/")
                        console(f'HighResShot 1920x1080 filename="{image_path}"')
                if relative_frame >= 70 * len(shot_list) + 15:
                    unreal.log("[Mojia Skybridge] Review complete.")
                    stop()
        except Exception:
            unreal.log_error(traceback.format_exc())
            stop()

    handle = unreal.register_slate_post_tick_callback(tick)


if __name__ == "__main__":
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    verify_in_editor(editor.get_editor_world())

