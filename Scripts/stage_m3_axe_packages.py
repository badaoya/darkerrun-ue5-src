"""Stage the supplied GreatAxe's package closure under its original mount path."""

import argparse
from pathlib import Path
import re
import shutil


def package_closure(source: Path, relative: Path) -> set[Path]:
    pending = [relative]
    found = set()
    while pending:
        package = pending.pop()
        if package in found:
            continue
        found.add(package)
        data = (source / package).read_bytes()
        for match in re.findall(rb"/Game/YI_NPC/[A-Za-z0-9_/]+", data):
            reference = Path(match.decode("ascii").removeprefix("/Game/") + ".uasset")
            if reference not in found:
                pending.append(reference)
    return found


def main():
    parser = argparse.ArgumentParser(__doc__)
    parser.add_argument("source", type=Path, help="Asset pack Content directory")
    args = parser.parse_args()
    content = Path(__file__).resolve().parents[1] / "Content"
    mesh = Path("YI_NPC/Meshes/Human_Shared/Weapons/SM_GreatAxe.uasset")
    packages = package_closure(args.source, mesh)
    for relative in sorted(packages):
        for suffix in (".uasset", ".uexp", ".ubulk", ".uptnl"):
            source = args.source / relative.with_suffix(suffix)
            if not source.is_file():
                continue
            target = content / relative.with_suffix(suffix)
            if target.exists() and target.read_bytes() != source.read_bytes():
                raise RuntimeError(f"Staging would overwrite an existing package: {target}")
            if not target.exists():
                target.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source, target)
    print(f"M3 staged {len(packages)} GreatAxe packages for UE relocation")


if __name__ == "__main__":
    main()
