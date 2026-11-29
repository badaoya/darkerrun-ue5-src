"""Import the M4 item icons and validate every inventory icon in UE."""

from pathlib import Path
import re

import unreal as ue


def import_icons():
    root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    catalog = (root / "Source/DarkerRun/Items/DarkerItemCatalog.cpp").read_text(encoding="utf-8")
    names = re.findall(r'\bAdd\(TEXT\("([a-z0-9_]+)"\)', catalog)
    if not names or len(names) != len(set(names)):
        raise RuntimeError("Could not resolve unique item IDs from DarkerItemCatalog.cpp")

    content = root / "Content/Items/Icons"
    destination = "/Game/Items/Icons"
    tools = ue.AssetToolsHelpers.get_asset_tools()
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    imported = 0
    for name in names:
        path = f"{destination}/{name}.{name}"
        package = content / f"{name}.uasset"
        needs_import = not package.is_file()
        if needs_import:
            source = content / f"{name}.png"
            if not source.is_file():
                raise RuntimeError(f"Missing icon package and source PNG for {name}")
            task = ue.AssetImportTask()
            task.set_editor_properties({
                "filename": str(source), "destination_path": destination, "destination_name": name,
                "automated": True, "replace_existing": False, "save": False,
            })
            tools.import_asset_tasks([task])
        texture = ue.load_asset(path)
        if not isinstance(texture, ue.Texture2D) or min(texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) < 1:
            raise RuntimeError(f"Expected a non-empty Texture2D at {path}")
        if needs_import:
            texture.set_editor_properties({
                "compression_settings": ue.TextureCompressionSettings.TC_EDITOR_ICON,
                "mip_gen_settings": ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
                "never_stream": True,
            })
            if not assets.save_loaded_asset(texture, False) or not package.is_file():
                raise RuntimeError(f"Failed to save {path}")
            imported += 1
        ue.log(f"M4 item icon verified: {path} {texture.blueprint_get_size_x()}x{texture.blueprint_get_size_y()}")
    ue.log(f"M4 ICONS OK: {len(names)} Texture2D assets, {imported} imported")


import_icons()
