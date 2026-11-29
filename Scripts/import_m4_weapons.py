"""Validate M4 weapon dependencies and reuse the M3 Dark skeleton importer."""

import json
import os
from pathlib import Path
import sys

import unreal as ue

sys.path.insert(0, str(Path(__file__).resolve().parent))
from import_m3_weapon_assets import import_sequence, require_asset


def main():
    stage = Path(os.environ["DARKERRUN_M4_WEAPONS"])
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    tools = ue.AssetToolsHelpers.get_asset_tools()
    skeleton = require_asset("/Game/Raw2/DarkSource_Skeleton", ue.Skeleton)
    preview = require_asset("/Game/SwordMotion/Villager02/Villager02", ue.SkeletalMesh)
    for fbx in sorted(stage.glob("AS_Spear_*.fbx")):
        import_sequence(assets, tools, skeleton, preview, "Spear", fbx)

    mounts = {
        "Dwarf_Shared": ("SM_Dwarf_Sword", "SM_Dwarf_Hammer"),
        "Human_Shared": ("SM_Spear", "SM_Axe"),
        "Giant_Shared": ("SM_Giant_PlankShield",),
    }
    report = {}
    for mount, names in mounts.items():
        for name in names:
            path = f"/Game/YI_NPC/Meshes/{mount}/Weapons/{name}"
            mesh = require_asset(path, ue.StaticMesh)
            slots = mesh.get_editor_property("static_materials")
            materials = [slot.material_interface for slot in slots]
            if not materials or any(not isinstance(mat, ue.MaterialInstanceConstant) for mat in materials):
                raise RuntimeError(f"Weapon material failed to load for {name}")
            bounds = mesh.get_bounding_box()
            report[name] = {
                "min": [bounds.min.x, bounds.min.y, bounds.min.z],
                "max": [bounds.max.x, bounds.max.y, bounds.max.z],
                "materials": [material.get_path_name() for material in materials],
            }
    (stage / "weapon-meshes.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    ue.log("M4 WEAPONS IMPORT OK")


main()
