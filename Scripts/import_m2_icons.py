"""Import DarkerRun's eleven inventory PNGs as UI Texture2D assets."""

from pathlib import Path

import unreal as ue


def import_icons():
    root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_content_dir())) / "Items" / "Icons"
    destination = "/Game/Items/Icons"
    names = (
        "t1_iron_sword", "t1_round_shield", "t1_cloth_tunic", "reliquary_iron",
        "reliquary_silver", "sigil_hearth", "sigil_ward", "mat_iron_ore",
        "currency_gold", "cons_bandage", "treasure_silver_chalice",
    )
    tasks = []
    for name in names:
        source = root / f"{name}.png"
        if not source.is_file():
            raise RuntimeError(f"Missing inventory icon {source}")
        task = ue.AssetImportTask()
        task.set_editor_properties({
            "filename": str(source), "destination_path": destination, "destination_name": name,
            "automated": True, "replace_existing": True, "save": False,
        })
        tasks.append(task)
    ue.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    for name in names:
        icon = ue.load_asset(f"{destination}/{name}")
        if not isinstance(icon, ue.Texture2D):
            raise RuntimeError(f"Import did not create a Texture2D for {name}")
        icon.set_editor_properties({
            "compression_settings": ue.TextureCompressionSettings.TC_EDITOR_ICON,
            "mip_gen_settings": ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
            "never_stream": True,
        })
        if not assets.save_loaded_asset(icon, False):
            raise RuntimeError(f"Failed to save icon {name}")
    ue.log("M2 ICONS OK: 11 UI textures")


import_icons()
