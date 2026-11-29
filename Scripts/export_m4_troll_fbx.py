"""Convert local 10817 Cave Troll UEFormat assets without rescaling centimetres."""

import argparse
import json
from pathlib import Path
import sys

import bpy


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--addon", type=Path, required=True)
    parser.add_argument("--model", type=Path, required=True)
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
    result, dto = UEFormatImport(UEModelOptions(
        scale_factor=1.0, import_sockets=False,
    )).import_file_with_dto(args.model)
    arms = [obj for obj in scene.objects if obj.type == "ARMATURE"]
    if len(arms) != 1:
        raise RuntimeError(f"Expected one source armature, found {len(arms)}")
    arm = arms[0]
    arm.name = "Armature"
    mesh = next((child for child in arm.children if child.type == "MESH"), None)
    args.output.mkdir(parents=True, exist_ok=True)
    options = dict(use_selection=True, add_leaf_bones=False,
                   axis_forward="-Y", axis_up="Z", primary_bone_axis="Y", secondary_bone_axis="X")
    bpy.ops.object.select_all(action="DESELECT")
    bpy.context.view_layer.objects.active = arm
    arm.select_set(True)
    if mesh:
        mesh.select_set(True)
        bpy.ops.export_scene.fbx(filepath=str(args.output / "CaveTroll.fbx"),
                                 object_types={"ARMATURE", "MESH"}, bake_anim=False, **options)
        mesh.select_set(False)

    bones = {bone.name: bone.parent.name if bone.parent else "" for bone in arm.data.bones}
    targets = tuple(bones)
    hammer_vertices = []
    if mesh and (hammer_group := mesh.vertex_groups.get("Bone001")):
        hammer_vertices = [vertex.index for vertex in mesh.data.vertices
                           if any(group.group == hammer_group.index and group.weight > .95
                                  for group in vertex.groups)]
    converter = UEFormatImport(UEAnimOptions(scale_factor=1.0, import_curves=False, override_skeleton=arm))
    for source in args.clips:
        action, clip = converter.import_file_with_dto(source)
        names = {name.lower() for name in bones}
        missing = sorted(track.name for track in clip.tracks if track.name.lower() not in names)
        if missing:
            raise RuntimeError(f"{source.name} has unknown bones: {missing}")
        timing = clip.metadata
        scene.render.fps = round(timing.frames_per_second)
        scene.render.fps_base = scene.render.fps / timing.frames_per_second
        scene.frame_start = 0
        scene.frame_end = timing.num_frames - 1
        arm.animation_data.action = action
        frames = []
        hammer_floor = []
        for frame in range(timing.num_frames):
            scene.frame_set(frame)
            frames.append({name: list(arm.pose.bones[name].head) for name in targets})
            if hammer_vertices:
                evaluated = mesh.evaluated_get(bpy.context.evaluated_depsgraph_get())
                hammer_floor.append(min((evaluated.matrix_world @ evaluated.data.vertices[i].co).z
                                        for i in hammer_vertices))
        scene.frame_set(0)
        bpy.ops.export_scene.fbx(
            filepath=str(args.output / f"{source.stem}.fbx"),
            object_types={"ARMATURE"}, bake_anim=True, bake_anim_use_all_actions=False,
            bake_anim_use_nla_strips=False, bake_anim_simplify_factor=0.0, **options,
        )
        (args.output / f"{source.stem}.source.json").write_text(json.dumps({
            "fps": timing.frames_per_second, "parents": bones, "frames": frames,
            "mesh_dimensions_cm": list(mesh.dimensions) if mesh else [],
            "source": source.name, "tracked_bones": len(clip.tracks),
            "hammer_lowest_cm": hammer_floor, "hammer_vertex_count": len(hammer_vertices),
        }, indent=2), encoding="utf-8")
        print(f"{source.name}: {len(bones)} bones, {len(frames)} frames, {len(hammer_vertices)} hammer vertices")


if __name__ == "__main__":
    main()
