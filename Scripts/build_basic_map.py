"""
Build a clean UE 5.9 Basic level at /Game/Assets/Maps/L_Basic from Engine Template_Default.

Usage (UnrealEditor-Cmd):
  UnrealEditor-Cmd.exe "<Project>.uproject" -ExecutePythonScript="Scripts/build_basic_map.py" -nop4 -unattended -nosplash -NullRHI
"""

import unreal

TARGET_MAP_PATH = "/Game/Assets/Maps/L_Basic"
TEMPLATE_MAP_PATH = "/Engine/Maps/Templates/Template_Default"


def build_basic_map():
    if unreal.EditorAssetLibrary.does_asset_exist(TARGET_MAP_PATH):
        unreal.log(f"[MobaDemo] Replacing existing Basic map: {TARGET_MAP_PATH}")
    world = unreal.EditorLoadingAndSavingUtils.load_map(TEMPLATE_MAP_PATH)
    if world is None:
        raise RuntimeError(f"Failed to load template map {TEMPLATE_MAP_PATH}")

    saved = unreal.EditorLoadingAndSavingUtils.save_map(world, TARGET_MAP_PATH)
    if not saved:
        raise RuntimeError(f"Failed to save level {TARGET_MAP_PATH}")

    unreal.log(f"[MobaDemo] Successfully built and saved Basic map: {TARGET_MAP_PATH}")


if __name__ == "__main__":
    build_basic_map()
