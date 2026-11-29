"""Import the two map photographs made by verify_m1.ps1 -CapturePreviewSources."""

from pathlib import Path

import unreal as ue


def import_previews():
    root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    source = root / "QA" / "M1" / "preview_sources"
    destination = "/Game/Hideout/UI"
    names = ("T_DepthsBelow", "T_ChurchVillage")
    tasks = []
    for name in names:
        path = source / f"{name}.png"
        if not path.is_file():
            raise RuntimeError(f"Expected a GPU preview capture at {path}")
        task = ue.AssetImportTask()
        task.set_editor_properties({"filename": str(path), "destination_path": destination,
                                    "destination_name": name, "automated": True,
                                    "replace_existing": True, "save": False})
        tasks.append(task)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    for name in names:
        texture = ue.load_asset(f"{destination}/{name}")
        if not isinstance(texture, ue.Texture2D) or texture.blueprint_get_size_x() != 960 or texture.blueprint_get_size_y() != 320:
            raise RuntimeError(f"Invalid expedition preview at {destination}/{name}")
        texture.set_editor_properties({
            "compression_settings": ue.TextureCompressionSettings.TC_DEFAULT,
            "mip_gen_settings": ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            "never_stream": True,
        })
        if not assets.save_loaded_asset(texture, False):
            raise RuntimeError(f"Could not save expedition preview {name}")
    ue.log("M1 PREVIEWS OK: GPU images imported for DepthsBelow and ChurchVillage")


import_previews()
