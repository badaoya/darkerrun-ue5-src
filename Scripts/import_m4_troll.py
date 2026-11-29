"""Import and audit 10817 Cave Troll asset poses in Unreal Editor."""

import json
import math
import os
from pathlib import Path

import unreal as ue


ROOT = "/Game/DarkSample/CaveTroll"
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
TOOLS = ue.AssetToolsHelpers.get_asset_tools()


def fbx(source, folder, name, skeleton=None):
    options = ue.FbxImportUI()
    animation_only = skeleton is not None
    kind = ue.FBXImportType.FBXIT_ANIMATION if animation_only else ue.FBXImportType.FBXIT_SKELETAL_MESH
    options.set_editor_properties({
        "automated_import_should_detect_type": False, "mesh_type_to_import": kind,
        "original_import_type": kind, "import_mesh": not animation_only,
        "import_animations": animation_only, "skeleton": skeleton,
        "import_as_skeletal": True, "import_materials": False, "import_textures": False,
        "create_physics_asset": False,
    })
    options.anim_sequence_import_data.set_editor_properties({
        "use_default_sample_rate": False, "remove_redundant_keys": False,
        "convert_scene": True, "convert_scene_unit": True,
    })
    task = ue.AssetImportTask()
    task.set_editor_properties({
        "filename": str(source), "destination_path": folder, "destination_name": name,
        "automated": True, "replace_existing": False, "save": False, "options": options,
    })
    TOOLS.import_asset_tasks([task])
    cls = ue.AnimSequence if animation_only else ue.SkeletalMesh
    return next(obj for obj in task.get_objects() if isinstance(obj, cls))


def hierarchy(mesh):
    component = ue.SkeletalMeshComponent()
    component.set_skeletal_mesh_asset(mesh)
    names = [component.get_bone_name(index) for index in range(component.get_num_bones())]
    return {str(bone): str(component.get_parent_bone(bone)).replace("None", "") for bone in names}


def measure(clip, mesh, source):
    options = ue.AnimPoseEvaluationOptions()
    options.set_editor_properties({"optional_skeletal_mesh": mesh, "should_retarget": False})
    frames = []
    for index in range(len(source["frames"])):
        pose = ue.AnimPoseExtensions.get_anim_pose_at_time(
            clip, min(index / source["fps"], clip.get_play_length()), options)
        frame = {}
        for name in source["parents"]:
            point = ue.AnimPoseExtensions.get_bone_pose(pose, name, ue.AnimPoseSpaces.WORLD).translation
            frame[name] = [point.x, point.y, point.z]
        frames.append(frame)
    return frames


def bounds(mesh):
    box = mesh.get_bounds().box_extent
    return [box.x * 2, box.y * 2, box.z * 2]


def save(asset):
    if not ASSETS.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")


def main():
    work = Path(os.environ["DARKERRUN_M4_TROLL_FBX"])
    manifest = json.loads((work / "import.json").read_text(encoding="utf-8-sig"))
    old = ue.load_asset(f"{ROOT}/CaveTroll_Idle")
    mesh_path = f"{ROOT}/CaveTroll_10817"
    mesh = ue.load_asset(mesh_path) if ASSETS.does_asset_exist(mesh_path) else fbx(
        work / "CaveTroll.fbx", ROOT, "CaveTroll_10817")
    skeleton = mesh.get_editor_property("skeleton")
    parents = hierarchy(mesh)
    old_parents = hierarchy(old)
    old_materials = {str(slot.material_slot_name).lower(): slot.material_interface
                     for slot in old.get_editor_property("materials")}
    slots = mesh.get_editor_property("materials")
    for slot in slots:
        key = str(slot.material_slot_name).lower()
        kind = next((part for part in ("armor", "hammer", "body") if part in key), None)
        material = old_materials.get(key)
        if not material and kind:
            matches = {value for name, value in old_materials.items() if kind in name}
            if len(matches) == 1:
                material = matches.pop()
        if not material:
            raise RuntimeError(f"Cannot map Troll material {key}. Existing slots: {list(old_materials)}")
        slot.material_interface = material
    mesh.set_editor_property("materials", slots)
    for name, stem in manifest.items():
        path = f"{ROOT}/Animations/{name}"
        clip = ue.load_asset(path) if ASSETS.does_asset_exist(path) else fbx(
            work / f"{stem}.fbx", f"{ROOT}/Animations", name, skeleton)
        source = json.loads((work / f"{stem}.source.json").read_text(encoding="utf-8"))
        measured = measure(clip, mesh, source)
        expected_seconds = (len(source["frames"]) - 1) / source["fps"]
        mismatch = {bone: (parent, parents.get(bone)) for bone, parent in source["parents"].items()
                    if parents.get(bone) != parent}
        differences = [math.dist(value, (after[bone][0], -after[bone][1], after[bone][2]))
                       for before, after in zip(source["frames"], measured) for bone, value in before.items()]
        report = {
            "source": stem, "bone_count": len(parents), "source_frame_count": len(measured),
            "parent_mismatches": mismatch, "legacy_bone_count": len(old_parents),
            "legacy_parent_mismatches": [name for name in source["parents"]
                                         if old_parents.get(name) != source["parents"][name]],
            "legacy_mesh_dimensions_cm": bounds(old),
            "imported_mesh_dimensions_cm": bounds(mesh),
            "source_mesh_dimensions_cm": source["mesh_dimensions_cm"],
            "source_duration_seconds": expected_seconds, "imported_duration_seconds": clip.get_play_length(),
            "largest_pose_difference_cm": max(differences),
            "source_root_movement_cm": max(math.dist(frame["root"], source["frames"][0]["root"])
                                           for frame in source["frames"]),
            "imported_root_movement_cm": max(math.dist(frame["root"], measured[0]["root"]) for frame in measured),
            "material_slots": {str(slot.material_slot_name): slot.material_interface.get_path_name() for slot in slots},
        }
        if name == "Attack_Ground":
            report["hammer_near_floor"] = sorted(enumerate(source["hammer_lowest_cm"]),
                                                 key=lambda frame: abs(frame[1]))[:12]
            report["hammer_vertex_count"] = source["hammer_vertex_count"]
        (work / f"{name}.ue.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
        if (mismatch or len(parents) != len(source["parents"])
                or abs(clip.get_play_length() - expected_seconds) > .034
                or report["largest_pose_difference_cm"] > 2.0):
            raise RuntimeError(f"Source pose differs after FBX: {report}")
        save(clip)
    save(mesh)
    save(skeleton)
    ue.log("M4 TROLL IMPORT OK")


main()
