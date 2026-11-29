"""Relocate GreatAxe dependencies and import selected M3 FBXs onto DarkSource_Skeleton."""

import json
import math
import os
from pathlib import Path

import unreal as ue


SKELETON = "/Game/Raw2/DarkSource_Skeleton"
AXE = "/Game/FantasyWeapons/Meshes/SM_GreatAxe"
SOURCE_MOUNT = "/Game/YI_NPC"


def require_asset(path, kind):
    asset = ue.load_asset(path)
    if not isinstance(asset, kind):
        raise RuntimeError(f"Expected {kind.__name__} at {path}")
    return asset


def relocate_axe(assets, tools):
    if not assets.does_asset_exist(AXE):
        registry = ue.AssetRegistryHelpers.get_asset_registry()
        registry.scan_paths_synchronous([SOURCE_MOUNT], True)
        staged = registry.get_assets_by_path(SOURCE_MOUNT, recursive=True)
        if not staged:
            raise RuntimeError("GreatAxe dependency packages must be staged first")
        moves = []
        for entry in staged:
            path = str(entry.package_path)
            name = str(entry.asset_name)
            relative = path.removeprefix(SOURCE_MOUNT)
            destination = "/Game/FantasyWeapons/Meshes" if name == "SM_GreatAxe" else f"/Game/FantasyWeapons/GreatAxe{relative}"
            if assets.does_asset_exist(f"{destination}/{name}"):
                raise RuntimeError(f"Relocating would overwrite {destination}/{name}")
            moves.append(ue.AssetRenameData(entry.get_asset(), destination, name))
        if not tools.rename_assets(moves):
            raise RuntimeError("UE Asset Tools failed to relocate the GreatAxe package closure")
        for move in moves:
            if not assets.save_asset(f"{move.new_package_path}/{move.new_name}", False):
                raise RuntimeError(f"Failed to save the relocated package {move.new_name}")
    axe = require_asset(AXE, ue.StaticMesh)
    materials = [slot.material_interface for slot in axe.get_editor_property("static_materials")]
    if not materials or any(not isinstance(material, ue.MaterialInstanceConstant) for material in materials):
        raise RuntimeError(f"GreatAxe material slots could not be resolved: {materials}")
    parameters = materials[0].get_editor_property("texture_parameter_values")
    textures = [parameter.get_editor_property("parameter_value") for parameter in parameters]
    texture_names = {texture.get_name() for texture in textures if texture}
    if not isinstance(materials[0].get_editor_property("parent"), ue.Material):
        raise RuntimeError("GreatAxe material parent could not be resolved")
    expected = {"T_GreatAxe_BC", "T_GreatAxe_N", "T_GreatAxe_AORM"}
    if not expected.issubset(texture_names):
        raise RuntimeError(f"GreatAxe material is missing textures {expected - texture_names}")
    ue.log(f"M3 AXE: {axe.get_path_name()}, bounds={axe.get_bounding_box()}, textures={sorted(expected)}")


def import_sequence(assets, tools, skeleton, preview, family, source):
    folder = f"/Game/SwordMotion/Original/{family}"
    options = ue.FbxImportUI()
    options.set_editor_properties({
        "automated_import_should_detect_type": False,
        "mesh_type_to_import": ue.FBXImportType.FBXIT_ANIMATION,
        "original_import_type": ue.FBXImportType.FBXIT_ANIMATION,
        "import_mesh": False, "import_animations": True, "skeleton": skeleton,
        "import_textures": False, "import_materials": False,
    })
    options.anim_sequence_import_data.set_editor_properties({
        "use_default_sample_rate": False, "remove_redundant_keys": False,
        "convert_scene": True, "convert_scene_unit": True,
    })
    task = ue.AssetImportTask()
    task.set_editor_properties({
        "filename": str(source), "destination_path": folder, "destination_name": source.stem,
        "automated": True, "replace_existing": True, "save": False, "options": options,
    })
    tools.import_asset_tasks([task])
    clips = [obj for obj in task.get_objects() if isinstance(obj, ue.AnimSequence)]
    if len(clips) != 1 or clips[0].get_editor_property("skeleton") != skeleton:
        raise RuntimeError(f"FBX import failed or skeleton mismatch for {source.name}")
    clip = clips[0]
    if clip.get_name() != source.stem or not assets.save_loaded_asset(clip, False):
        raise RuntimeError(f"Unexpected name or unsaved animation: {clip.get_path_name()}")
    expected = json.loads(source.with_suffix(".poses.json").read_text(encoding="utf-8"))
    errors = {"translation": 0., "scale3d": 0., "rotation": 0.}
    worst = {}
    checks = 0
    omitted = set()
    options = ue.AnimPoseEvaluationOptions()
    options.set_editor_property("optional_skeletal_mesh", preview)
    required = {"root", "pelvis", "spine_01", "hand_r", "hand_l", "weapon_r", "weapon_l",
                "ik_hand_r", "ik_hand_l", "camera", "foot_l", "foot_r"}
    for sample in expected:
        time = min(sample["time"], clip.get_play_length())
        pose = ue.AnimPoseExtensions.get_anim_pose_at_time(clip, time, options)
        target_names = {str(bone).lower() for bone in ue.AnimPoseExtensions.get_bone_names(pose)}
        if not required.issubset(target_names):
            raise RuntimeError(f"Target pose is missing required bones: {sorted(required - target_names)}")
        for bone, components in sample["bones"].items():
            if bone.lower() not in target_names:
                omitted.add(bone)
                continue
            actual = ue.AnimPoseExtensions.get_bone_pose(pose, bone, ue.AnimPoseSpaces.LOCAL)
            for component, source_value in components.items():
                value = getattr(actual, component)
                target = [value.x, value.y, value.z]
                if component == "rotation":
                    target.append(value.w)
                    length = math.sqrt(sum(a * a for a in target) * sum(b * b for b in source_value))
                    cosine = abs(sum(a * b for a, b in zip(target, source_value))) / length
                    delta = math.degrees(2. * math.acos(min(1., cosine)))
                else:
                    delta = math.dist(target, source_value)
                if delta > errors[component]:
                    errors[component] = delta
                    worst[component] = (bone, time, source_value, target)
                checks += 1
    ue.log(f"M3 IMPORT: {clip.get_path_name()}, {clip.get_play_length():.6f}s, {checks} transform checks, errors={errors}, omitted={sorted(omitted)}")
    if not checks or errors["translation"] > .002 or errors["scale3d"] > .01 or errors["rotation"] > .5:
        raise RuntimeError(f"FBX transform differs from supplied source: {clip.get_path_name()}, {errors}, {worst}")


def import_audio(assets, tools, source_folder):
    for sound in ("two_swing1", "two_swing2", "two_swing3", "two_block1", "two_block2", "two_block3"):
        matches = list(source_folder.rglob(f"{sound}.wav"))
        if len(matches) != 1:
            raise RuntimeError(f"Expected one M3 WAV for {sound}, found {len(matches)}")
        task = ue.AssetImportTask()
        task.set_editor_properties({
            "filename": str(matches[0]), "destination_path": "/Game/DuelAudio",
            "destination_name": sound, "automated": True, "replace_existing": False, "save": True,
        })
        if not assets.does_asset_exist(f"/Game/DuelAudio/{sound}"):
            tools.import_asset_tasks([task])
        wave = require_asset(f"/Game/DuelAudio/{sound}", ue.SoundWave)
        seconds = wave.get_editor_property("duration")
        if seconds <= 0.:
            raise RuntimeError(f"No playable audio duration for {sound}")
        ue.log(f"M3 AUDIO: {sound}, {seconds:.3f}s")


def import_icon(assets, tools, source):
    task = ue.AssetImportTask()
    task.set_editor_properties({
        "filename": str(source), "destination_path": "/Game/Items/Icons",
        "destination_name": "t2_battle_axe", "automated": True, "replace_existing": True, "save": False,
    })
    tools.import_asset_tasks([task])
    icon = require_asset("/Game/Items/Icons/t2_battle_axe", ue.Texture2D)
    icon.set_editor_properties({
        "compression_settings": ue.TextureCompressionSettings.TC_EDITOR_ICON,
        "mip_gen_settings": ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        "never_stream": True,
    })
    if not assets.save_loaded_asset(icon, False):
        raise RuntimeError("Failed to save the battle axe icon")


def main():
    tools = ue.AssetToolsHelpers.get_asset_tools()
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    skeleton = require_asset(SKELETON, ue.Skeleton)
    preview = require_asset("/Game/SwordMotion/Villager02/Villager02", ue.SkeletalMesh)
    relocate_axe(assets, tools)
    manifest = Path(os.environ["DARKERRUN_M3_FBX_MANIFEST"])
    for sequence in json.loads(manifest.read_text(encoding="utf-8-sig")):
        import_sequence(assets, tools, skeleton, preview, sequence["family"], manifest.parent / sequence["fbx"])
    if audio := os.environ.get("DARKERRUN_M3_AUDIO_SOURCE"):
        import_audio(assets, tools, Path(audio))
    if icon := os.environ.get("DARKERRUN_M3_AXE_ICON"):
        import_icon(assets, tools, Path(icon))
    ue.log("M3 ASSET IMPORT OK")


if __name__ == "__main__":
    main()
