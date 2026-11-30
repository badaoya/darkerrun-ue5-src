"""Stage the standard weapon dependency closure and normalize five supplied OBJ meshes."""

import argparse
import json
from pathlib import Path
from statistics import median

from stage_m3_axe_packages import package_closure
from stage_m4_packages import ROOT, stage


STAGING = ROOT / "Saved/M7/Weapons"
PACK_WEAPONS = {
    "Human": ("SM_Axe", "SM_Hammer", "SM_Spear", "SM_Sword"),
    "Dwarf": ("SM_Dwarf_Sword", "SM_Dwarf_Hammer"),
    "Giant": ("SM_Giant_Bone_Mace", "SM_Giant_PlankShield", "SM_Giant_Spear"),
}
# OBJ, length (cm), blade-up sign, grip fraction / X, blade start and tip (fraction / X).
CURATED = {
    "SM_M7_BanditDagger": (6, 41, -1, (.86, 454.6), (.60, 454.9), (0., 454.9)),
    # Offset the straight sweep chord into the curve so the whole cutting edge stays inside its 4 cm radius.
    "SM_M7_BloodCurved": (17, 92, 1, (.21, 2030.5), (.375, 2048.27), (1., 2004.55)),
    "SM_M7_TombGreatsword": (19, 142, -1, (.82, 2371.), (.58, 2371.2), (0., 2371.18)),
    "SM_M7_GhostBlade": (24, 104, -1, (.91, 3112.), (.78, 3121.), (0., 3126.18)),
    "SM_M7_BloodScythe": (23, 155, 1, (.245, 2944.), (.81, 3027.), (1., 2950.38)),
}


def stage_obj(source, name, spec):
    index, length, sign, grip, base, tip = spec
    original = source / f"{index}.obj"
    source_lines = original.read_text(encoding="utf-8").splitlines()
    vertices = [tuple(map(float, line.split()[1:4])) for line in source_lines if line.startswith("v ")]
    low = min(p[1] for p in vertices)
    span = max(p[1] for p in vertices) - low
    scale = length / span
    origin_x = grip[1]
    origin_y = low + span * grip[0]
    origin_z = median(p[2] for p in vertices)
    # Interchange OBJ flips only the Y axis. Write Z-up coordinates in cm.
    normalized = [((x - origin_x) * scale, -sign * (z - origin_z) * scale,
                   sign * (y - origin_y) * scale) for x, y, z in vertices]
    output = [f"mtllib {name}.mtl", f"o {name}"]
    output += ["v {:.7f} {:.7f} {:.7f}".format(*v) for v in normalized]
    for line in source_lines:
        if line.startswith("vt "):
            output.append(" ".join(line.split()[:3]))
        elif line.startswith("vn "):
            x, y, z = map(float, line.split()[1:4])
            output.append(f"vn {x:.7f} {-sign * z:.7f} {sign * y:.7f}")
    blade_start_z = (base[0] - grip[0]) * sign * length
    blade_split = blade_start_z if index != 23 else length * .32
    sections = {"Blade": [], "Grip": []}
    for line in source_lines:
        if not line.startswith("f "):
            continue
        indices = [int(token.split("/")[0]) for token in line.split()[1:]]
        segment_z = sum(normalized[i - 1 if i > 0 else i][2] for i in indices) / len(indices)
        material = "Blade" if segment_z >= blade_split else "Grip"
        sections[material].append(line)
    for material, faces in sections.items():
        output.append(f"usemtl {material}")
        output.extend(faces)
    (STAGING / f"{name}.obj").write_text("\n".join(output) + "\n", encoding="utf-8")
    (STAGING / f"{name}.mtl").write_text(
        "newmtl Blade\nKd 0.36 0.39 0.43\nnewmtl Grip\nKd 0.12 0.06 0.03\n", encoding="utf-8")
    return {
        "source": original.name, "vertices": len(vertices), "heightCm": length,
        "min": [min(p[i] for p in normalized) for i in range(3)],
        "max": [max(p[i] for p in normalized) for i in range(3)],
        "bladeBaseLocal": [(base[1] - origin_x) * scale, 0.0, blade_start_z],
        "bladeTipLocal": [(tip[1] - origin_x) * scale, 0.0, (tip[0] - grip[0]) * sign * length],
    }


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--pilot", action="store_true")
    args = parser.parse_args()
    STAGING.mkdir(parents=True, exist_ok=True)
    if not args.pilot:
        pack = ROOT.parent / "【5.1-向上兼容】Fantasy Weapons Pack/Content"
        packages = set()
        for family, names in PACK_WEAPONS.items():
            for name in names:
                packages.update(package_closure(pack, Path(f"YI_NPC/Meshes/{family}_Shared/Weapons/{name}.uasset")))
        suffixes = (".uasset", ".uexp", ".ubulk", ".uptnl")
        files = {p.with_suffix(ext) for p in packages for ext in suffixes if (pack / p.with_suffix(ext)).is_file()}
        print(f"Weapon closure verified/staged: {stage(pack, files)} files")
    obj = ROOT.parent / "100 medieval sword 2/100 medieval sword 2/Sword"
    selected = [("SM_M7_BanditDagger", CURATED["SM_M7_BanditDagger"])] if args.pilot else CURATED.items()
    report = {name: stage_obj(obj, name, source) for name, source in selected}
    (STAGING / ("pilot-expected.json" if args.pilot else "expected.json")).write_text(
        json.dumps(report, indent=2), encoding="utf-8")


if __name__ == "__main__":
    main()
