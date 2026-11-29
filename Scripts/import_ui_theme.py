"""Import generated UI theme PNGs into /Game/Hideout/UI/Theme as crisp UI Texture2D assets."""
from pathlib import Path
import unreal as ue

SOURCE_DIR = Path(r"E:\NEW Darker\DarkerRun\Saved\UIThemeSource")
DEST_PATH = "/Game/Hideout/UI/Theme"


def main():
    asset_tools = ue.AssetToolsHelpers.get_asset_tools()
    tasks = []
    pngs = sorted(p for p in SOURCE_DIR.glob("T_UI_*.png"))
    if not pngs:
        raise RuntimeError(f"No T_UI_*.png files found in {SOURCE_DIR}")

    for p in pngs:
        task = ue.AssetImportTask()
        task.filename = str(p)
        task.destination_path = DEST_PATH
        task.destination_name = p.stem
        task.replace_existing = True
        task.automated = True
        task.save = True
        tasks.append(task)

    asset_tools.import_asset_tasks(tasks)

    lib = ue.EditorAssetLibrary
    imported = 0
    for p in pngs:
        obj_path = f"{DEST_PATH}/{p.stem}"
        tex = ue.load_asset(obj_path)
        if not isinstance(tex, ue.Texture2D):
            raise RuntimeError(f"Failed to import Texture2D: {obj_path}")
        tex.set_editor_property("compression_settings", ue.TextureCompressionSettings.TC_EDITOR_ICON)
        tex.set_editor_property("lod_group", ue.TextureGroup.TEXTUREGROUP_UI)
        tex.set_editor_property("srgb", True)
        tex.set_editor_property("mip_gen_settings", ue.TextureMipGenSettings.TMGS_NO_MIPMAPS)
        tex.set_editor_property("address_x", ue.TextureAddress.TA_CLAMP)
        tex.set_editor_property("address_y", ue.TextureAddress.TA_CLAMP)
        tex.modify()
        lib.save_asset(obj_path, only_if_is_dirty=False)
        imported += 1
    ue.log(f"Imported and saved {imported} UI theme Texture2D assets into {DEST_PATH}")


if __name__ == "__main__":
    main()
