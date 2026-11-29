"""Import M4 gameplay cues and any captured expedition thumbnails."""

from pathlib import Path
import unreal as ue


root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
stage = root / "Saved/M4/Audio/Cues"
assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
tools = ue.AssetToolsHelpers.get_asset_tools()


def import_asset(file, destination, kind):
    task = ue.AssetImportTask()
    task.set_editor_properties({"filename": str(file), "destination_path": destination,
                                "destination_name": file.stem, "automated": True,
                                "replace_existing": True, "save": False})
    tools.import_asset_tasks([task])
    asset = ue.load_asset(f"{destination}/{file.stem}")
    if not isinstance(asset, kind):
        raise RuntimeError(f"Import failed for {file}")
    return asset


if stage.exists():
    for wav in sorted(stage.glob("*.wav")):
        path = f"/Game/DuelAudio/SFX/{wav.stem}"
        if assets.does_asset_exist(path):
            continue
        cue = import_asset(wav, "/Game/DuelAudio/SFX", ue.SoundWave)
        if cue.get_editor_property("duration") <= 0:
            raise RuntimeError(f"No sound in {wav}")
        if not assets.save_loaded_asset(cue, False):
            raise RuntimeError(f"Could not save {wav.stem}")

for name in ("T_Multistory", "T_Prison"):
    file = root / "QA/M4/preview_sources" / f"{name}.png"
    if not file.exists():
        continue
    texture = import_asset(file, "/Game/Hideout/UI", ue.Texture2D)
    if texture.blueprint_get_size_x() * 9 != texture.blueprint_get_size_y() * 16:
        raise RuntimeError(f"Expected a 16:9 capture for {name}")
    texture.set_editor_properties({"mip_gen_settings": ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                                   "never_stream": True})
    if not assets.save_loaded_asset(texture, False):
        raise RuntimeError(f"Could not save {name}")

ring = ue.load_asset("/Game/Extraction/FX/M_ExtractionRing")
if not ring.get_editor_property("used_with_instanced_static_meshes"):
    ring.set_editor_property("used_with_instanced_static_meshes", True)
    ue.MaterialEditingLibrary.recompile_material(ring)
    if not assets.save_loaded_asset(ring, False):
        raise RuntimeError("Could not persist extraction ring instancing support")

troll = "/Game/DarkSample/CaveTroll"
warning = ue.load_asset(f"{troll}/M_TrollWarning") if assets.does_asset_exist(f"{troll}/M_TrollWarning") else None
if not warning:
    warning = tools.create_asset("M_TrollWarning", troll, ue.Material, ue.MaterialFactoryNew())
    warning.set_editor_properties({"shading_model": ue.MaterialShadingModel.MSM_UNLIT,
                                   "used_with_instanced_static_meshes": True})
    color = ue.MaterialEditingLibrary.create_material_expression(warning, ue.MaterialExpressionConstant3Vector, -200, 0)
    color.set_editor_property("constant", ue.LinearColor(2.1, 0.18, 0.045, 1.0))
    ue.MaterialEditingLibrary.connect_material_property(color, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    ue.MaterialEditingLibrary.recompile_material(warning)
    if not assets.save_loaded_asset(warning, False):
        raise RuntimeError("Could not save Troll telegraph material")

ue.log("M4 MEDIA IMPORT OK")
