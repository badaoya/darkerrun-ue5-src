"""Export selected local UEFormat weapon clips with portable Blender 4.5."""

import argparse
import json
from pathlib import Path
import sys

import bpy


def main():
    parser = argparse.ArgumentParser(__doc__)
    parser.add_argument("--addon", type=Path, required=True, help="Parent of io_scene_ueformat")
    parser.add_argument("--skeleton", type=Path, required=True)
    parser.add_argument("--output", type=Path, required=True)
    parser.add_argument("clips", type=Path, nargs="+")
    args = parser.parse_args(sys.argv[sys.argv.index("--") + 1:])

    sys.path.insert(0, str(args.addon))
    from io_scene_ueformat.importer.import_context import UEFormatImport
    from io_scene_ueformat.options import UEAnimOptions, UEModelOptions

    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.unit_settings.system = "METRIC"
    scene.unit_settings.scale_length = 0.01
    # DarkSource_Skeleton stores metre-sized translations and Villager02 supplies
    # the model-to-world scale. Match the M2 AnimSequences at the FBX boundary.
    track_scale = 0.01
    armature = UEFormatImport(UEModelOptions(scale_factor=track_scale, import_sockets=False)).import_file(args.skeleton)
    if armature is None or armature.type != "ARMATURE" or "weapon_r" not in armature.pose.bones:
        raise RuntimeError("The supplied UEFormat skeleton has no weapon_r bone")
    armature.name = "Armature"  # Unreal's FBX importer removes this Blender object node.
    bpy.context.view_layer.objects.active = armature
    armature.select_set(True)
    exporter = UEFormatImport(UEAnimOptions(scale_factor=track_scale, import_curves=False, override_skeleton=armature))
    args.output.mkdir(parents=True, exist_ok=True)
    for source in args.clips:
        action, clip = exporter.import_file_with_dto(source)
        known_names = {bone.name.lower() for bone in armature.pose.bones}
        missing = sorted({track.name for track in clip.tracks if track.name.lower() not in known_names})
        if missing:
            raise RuntimeError(f"{source.stem} references unknown bones: {missing}")
        metadata = clip.metadata
        if metadata is None or metadata.num_frames < 2 or metadata.frames_per_second <= 0:
            raise RuntimeError(f"Invalid animation timing: {source}")
        scene.render.fps = round(metadata.frames_per_second)
        scene.render.fps_base = scene.render.fps / metadata.frames_per_second
        scene.frame_start = 0
        scene.frame_end = metadata.num_frames - 1
        armature.animation_data.action = action
        scene.frame_set(0)
        destination = args.output / f"{source.stem}.fbx"
        result = bpy.ops.export_scene.fbx(
            filepath=str(destination), use_selection=True, object_types={"ARMATURE"},
            add_leaf_bones=False, bake_anim=True, bake_anim_use_all_actions=False,
            bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0.0,
            axis_forward="-Y", axis_up="Z", primary_bone_axis="Y", secondary_bone_axis="X",
        )
        if "FINISHED" not in result:
            raise RuntimeError(f"FBX export failed: {source}")
        frames = sorted({0, metadata.num_frames // 4, metadata.num_frames // 2,
                         (metadata.num_frames * 3) // 4, metadata.num_frames - 1})
        expected = []
        for frame in frames:
            bones = {}
            for track in clip.tracks:
                components = {}
                for label, keys, signs in (
                    ("translation", track.position_keys, (1., -1., 1.)),
                    ("rotation", track.rotation_keys, (1., -1., 1., -1.)),
                    ("scale3d", track.scale_keys, (1., 1., 1.)),
                ):
                    key = keys[0] if len(keys) == 1 else next((key for key in keys if key.frame == frame), None)
                    if key is not None:
                        components[label] = [float(v * sign) for v, sign in zip(key.value, signs)]
                if components:
                    bones[track.name] = components
            expected.append({"time": frame / metadata.frames_per_second, "bones": bones})
        destination.with_suffix(".poses.json").write_text(json.dumps(expected), encoding="utf-8")
        print(f"M3 FBX: {source.stem}, {metadata.num_frames} frames at {metadata.frames_per_second} fps")


if __name__ == "__main__":
    main()
