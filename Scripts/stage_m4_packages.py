"""Stage the M4 maps and weapon package closures without overwriting baseline assets."""

from pathlib import Path
import filecmp
import shutil

from stage_m3_axe_packages import package_closure


ROOT = Path(__file__).resolve().parents[1]
CONTENT = ROOT / "Content"
PARENT = ROOT.parent


def stage(source, files):
    destinations = [(source / relative, CONTENT / relative) for relative in sorted(files)]
    for original, target in destinations:
        if target.exists() and not filecmp.cmp(original, target, shallow=False):
            raise RuntimeError(f"Different package already at {target}")
    for original, target in destinations:
        if not target.exists():
            target.parent.mkdir(parents=True, exist_ok=True)
            shutil.copyfile(original, target)
    return len(destinations)


def main():
    maps = (
        (PARENT / "Multistory Dungeons/Content", Path("MultistoryDungeons"),
         Path("Scenes/First-Person_Demo_V2.umap")),
        (PARENT / "【5.1-5.4】Modular Prison/【5.1-5.4】Modular Prison", Path("Prison"),
         Path("L_level/L_prison.umap")),
    )
    suffixes = {".uasset", ".umap", ".uexp", ".ubulk", ".uptnl"}
    for source, mount, level in maps:
        if not (source / mount / level).is_file():
            raise RuntimeError(f"Missing map {source / mount / level}")
        files = [file.relative_to(source) for file in (source / mount).rglob("*")
                 if file.is_file() and file.suffix.lower() in suffixes]
        print(f"{level.stem}: staged {stage(source, files)} packages and sidecars")

    source = PARENT / "【5.1-向上兼容】Fantasy Weapons Pack/Content"
    selected = {
        "Dwarf_Shared": ("SM_Dwarf_Sword", "SM_Dwarf_Hammer"),
        "Giant_Shared": ("SM_Giant_PlankShield",),
        "Human_Shared": ("SM_Axe", "SM_Spear"),
    }
    packages = set()
    for family, names in selected.items():
        for name in names:
            packages.update(package_closure(source, Path(f"YI_NPC/Meshes/{family}/Weapons/{name}.uasset")))
    files = {package.with_suffix(suffix) for package in packages for suffix in suffixes
             if (source / package.with_suffix(suffix)).is_file()}
    print(f"M4 weapons: staged {stage(source, files)} packages and sidecars")


if __name__ == "__main__":
    main()
