"""Import and verify the M6 item and skill textures in Unreal Editor."""
import hashlib
import json
import re
from pathlib import Path

import unreal as ue


def main():
    root = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_dir()))
    sources = sorted((root.parent / "UIPreview/assets/icons").glob("*.png"))
    catalog = (root / "Source/DarkerRun/Items/DarkerItemCatalog.cpp").read_text(encoding="utf-8-sig")
    names = set(re.findall(r'\bAdd\(TEXT\("([a-z0-9_]+)"\)', catalog))
    if len(names) != 77 or {source.stem for source in sources} != names | {"skill_blade"}:
        raise RuntimeError(f"Expected one PNG per catalog item plus skill_blade, got {len(sources)} PNGs")
    receipt = root / "Saved/M6/icon-import.json"
    previous = json.loads(receipt.read_text(encoding="utf-8")) if receipt.is_file() else {}
    verified = {}
    imported = 0
    errors = 0
    destination = "/Game/Items/Icons"
    tools = ue.AssetToolsHelpers.get_asset_tools()
    assets = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    settings = {
        "compression_settings": ue.TextureCompressionSettings.TC_EDITOR_ICON,
        "lod_group": ue.TextureGroup.TEXTUREGROUP_UI,
        "srgb": True,
        "mip_gen_settings": ue.TextureMipGenSettings.TMGS_NO_MIPMAPS,
        "never_stream": True,
        "address_x": ue.TextureAddress.TA_CLAMP,
        "address_y": ue.TextureAddress.TA_CLAMP,
    }
    for source in sources:
        name = source.stem
        path = f"{destination}/{name}.{name}"
        package = root / f"Content/Items/Icons/{name}.uasset"
        try:
            png = source.read_bytes()
            digest = hashlib.sha256(png).hexdigest()
            existing = previous.get(name, {})
            changed = not package.is_file() or existing != {
                "source": digest, "package": hashlib.sha256(package.read_bytes()).hexdigest()
            }
            if changed:
                task = ue.AssetImportTask()
                task.set_editor_properties({
                    "filename": str(source), "destination_path": destination,
                    "destination_name": name, "automated": True, "replace_existing": True,
                    "replace_existing_settings": True, "save": False,
                })
                tools.import_asset_tasks([task])
                if not task.get_objects():
                    raise RuntimeError("Import produced no texture")
            texture = ue.load_asset(path)
            if not isinstance(texture, ue.Texture2D):
                raise RuntimeError("Expected Texture2D")
            if changed or any(texture.get_editor_property(key) != value for key, value in settings.items()):
                texture.set_editor_properties(settings)
                if not assets.save_loaded_asset(texture, False):
                    raise RuntimeError("Package save failed")
            width = int.from_bytes(png[16:20], "big")
            height = int.from_bytes(png[20:24], "big")

            if (texture.blueprint_get_size_x(), texture.blueprint_get_size_y()) != (width, height):
                raise RuntimeError(f"Texture dimensions differ from PNG ({width}x{height})")
            if any(texture.get_editor_property(key) != value for key, value in settings.items()):
                raise RuntimeError("Texture settings did not persist")
            verified[name] = {"source": digest, "package": hashlib.sha256(package.read_bytes()).hexdigest()}
            imported += int(changed)
            ue.log(f"M6 icon verified: {path} {width}x{height}")
        except Exception as error:
            errors += 1
            ue.log_error(f"M6 icon {name}: {error}")
    receipt.parent.mkdir(parents=True, exist_ok=True)
    receipt.write_text(json.dumps(verified, indent=2) + "\n", encoding="utf-8")
    ue.log(f"M6 ICONS: {len(verified)}/78 verified, {imported} imported, {errors} errors")
    if errors:
        raise RuntimeError("M6 icon verification failed")


main()

