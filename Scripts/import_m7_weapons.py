"""Import the staged weapon silhouettes and build the M7 weapon materials in UE 5.5."""

import json
import math
import os
from pathlib import Path

import unreal as ue


ROOT = Path(__file__).resolve().parents[1]
STAGING = ROOT / "Saved/M7/Weapons"
MESHES = "/Game/FantasyWeapons/Meshes"
MATERIALS = "/Game/FantasyWeapons/Materials"
STYLE = {
    "Heavy": ((.82, .48, .18), .72, .33),
    "Keen": ((.71, .85, 1.0), .74, .32),
    "Blood": ((1.55, .028, .075), 1.65, .57),
    "Frost": ((.075, .65, 1.45), 2.1, .72),
}
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
GRAPH = ue.MaterialEditingLibrary


def create(name, asset_type, factory, folder=MATERIALS):
    return ASSETS.load_asset(f"{folder}/{name}") if ASSETS.does_asset_exist(f"{folder}/{name}") else TOOLS.create_asset(
        name, folder, asset_type, factory())


def node(material, kind, x, y, **properties):
    result = GRAPH.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        result.set_editor_property(key, value)
    return result


def pbr_material():
    name = "M_M7WeaponSurface"
    material = create(name, ue.Material, ue.MaterialFactoryNew)
    GRAPH.delete_all_material_expressions(material)
    for index, (key, kind, value, output) in enumerate((
        ("FinishColor", ue.MaterialExpressionVectorParameter, ue.LinearColor(.30, .32, .39, 1), ue.MaterialProperty.MP_BASE_COLOR),
        ("Metalness", ue.MaterialExpressionScalarParameter, .96, ue.MaterialProperty.MP_METALLIC),
        ("SurfaceRoughness", ue.MaterialExpressionScalarParameter, .31, ue.MaterialProperty.MP_ROUGHNESS),
        ("InfusionEmission", ue.MaterialExpressionVectorParameter, ue.LinearColor(0, 0, 0, 1), ue.MaterialProperty.MP_EMISSIVE_COLOR),
    )):
        param = node(material, kind, -300, index * 120, parameter_name=key, default_value=value)
        GRAPH.connect_material_property(param, "", output)
    GRAPH.set_material_usage(material, ue.MaterialUsage.MATUSAGE_NANITE)
    GRAPH.recompile_material(material)
    ASSETS.save_loaded_asset(material)
    return material


def overlay_material():
    name = "M_M7InfusionRim"
    material = create(name, ue.Material, ue.MaterialFactoryNew)
    GRAPH.delete_all_material_expressions(material)
    material.set_editor_property("blend_mode", ue.BlendMode.BLEND_TRANSLUCENT)
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    color = node(material, ue.MaterialExpressionVectorParameter, -500, 0,
                 parameter_name="RimColor", default_value=ue.LinearColor(.8, .8, .8, 1.))
    fresnel = node(material, ue.MaterialExpressionFresnel, -500, 290, exponent=3.2, base_reflect_fraction=.20)
    for key, value, src, output, row in (
        ("Glow", .5, color, ue.MaterialProperty.MP_EMISSIVE_COLOR, 0),
        ("RimOpacity", .35, fresnel, ue.MaterialProperty.MP_OPACITY, 270),
    ):
        amount = node(material, ue.MaterialExpressionScalarParameter, -450, row + 140,
                      parameter_name=key, default_value=value)
        multiply = node(material, ue.MaterialExpressionMultiply, -170, row)
        GRAPH.connect_material_expressions(src, "", multiply, "A")
        GRAPH.connect_material_expressions(amount, "", multiply, "B")
        GRAPH.connect_material_property(multiply, "", output)
    GRAPH.recompile_material(material)
    ASSETS.save_loaded_asset(material)
    return material


def telegraph_material():
    name = "M_M7Telegraph"
    if ASSETS.does_asset_exist(f"{MATERIALS}/{name}"):
        material = ASSETS.load_asset(f"{MATERIALS}/{name}")
        GRAPH.set_material_usage(material, ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
        ASSETS.save_loaded_asset(material)
        return material
    material = create(name, ue.Material, ue.MaterialFactoryNew)
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    param = node(material, ue.MaterialExpressionVectorParameter, -280, 0,
                 parameter_name="SignalColor", default_value=ue.LinearColor(1.4, .6, .15, 1.))
    GRAPH.connect_material_property(param, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    GRAPH.set_material_usage(material, ue.MaterialUsage.MATUSAGE_INSTANCED_STATIC_MESHES)
    GRAPH.recompile_material(material)
    ASSETS.save_loaded_asset(material)
    return material


def instance(name, parent, scalars, colors):
    material = create(name, ue.MaterialInstanceConstant, ue.MaterialInstanceConstantFactoryNew)
    GRAPH.set_material_instance_parent(material, parent)
    for key, value in colors.items():
        GRAPH.set_material_instance_vector_parameter_value(material, key, ue.LinearColor(*value, 1.))
        actual = GRAPH.get_material_instance_vector_parameter_value(material, key)
        if any(not math.isclose(a, b, abs_tol=1e-5) for a, b in zip((actual.r, actual.g, actual.b), value)):
            raise RuntimeError(f"{name} did not retain {key}")
    for key, value in scalars.items():
        GRAPH.set_material_instance_scalar_parameter_value(material, key, value)
        if not math.isclose(GRAPH.get_material_instance_scalar_parameter_value(material, key), value, abs_tol=1e-5):
            raise RuntimeError(f"{name} did not retain {key}")
    GRAPH.update_material_instance(material)
    ASSETS.save_loaded_asset(material)
    return material


def mesh_asset(name, spec, blade, grip):
    package = f"{MESHES}/{name}"
    reimport = os.environ.get("DARKERRUN_M7_REIMPORT") == "1"
    if ASSETS.does_asset_exist(package) and not reimport:
        mesh = ASSETS.load_asset(package)
    else:
        task = ue.AssetImportTask()
        for key, value in {
            "filename": str(STAGING / f"{name}.obj"),
            "destination_path": MESHES,
            "destination_name": name,
            "automated": True,
            "replace_existing": reimport,
            "replace_existing_settings": reimport,
            "save": False,
        }.items():
            task.set_editor_property(key, value)
        TOOLS.import_asset_tasks([task])
        results = [a for a in task.get_objects() if isinstance(a, ue.StaticMesh)]
        if len(results) != 1 or results[0].get_path_name() != f"{package}.{name}":
            raise RuntimeError(f"{name} import returned {results}")
        mesh = results[0]
    bounds = mesh.get_bounding_box()
    if max(abs(bounds.min.z - spec["min"][2]), abs(bounds.max.z - spec["max"][2])) > .05:
        raise RuntimeError(f"{name} bounds differ from normalized OBJ: {bounds}")
    slots = mesh.get_editor_property("static_materials")
    seen = set()
    for index, slot in enumerate(slots):
        key = str(slot.get_editor_property("material_slot_name"))
        if key not in ("Blade", "Grip"):
            raise RuntimeError(f"{name} unexpected material slot {key}")
        mesh.set_material(index, blade if key == "Blade" else grip)
        seen.add(key)
    if seen != {"Blade", "Grip"}:
        raise RuntimeError(f"{name} needs both material slots, found {seen}")
    materials = [mesh.get_material(index) for index in range(len(slots))]
    if any(material not in (blade, grip) for material in materials):
        raise RuntimeError(f"{name} failed to retain its assigned PBR materials")
    if not ASSETS.save_loaded_asset(mesh):
        raise RuntimeError(f"{name} was not saved")
    return {
        **spec, "package": mesh.get_path_name(),
        "ueBoundsMin": [bounds.min.x, bounds.min.y, bounds.min.z],
        "ueBoundsMax": [bounds.max.x, bounds.max.y, bounds.max.z],
        "materials": [material.get_path_name() for material in materials],
    }


def audit_pack():
    paths = {
        "Sword": f"{MESHES}/SM_Sword",
        "GreatAxe": f"{MESHES}/SM_GreatAxe",
        "Shield": f"{MESHES}/SM_Shield",
    }
    for family, names in {
        "Human": ("Sword", "Axe", "Hammer", "Spear"),
        "Dwarf": ("Dwarf_Sword", "Dwarf_Hammer"),
        "Giant": ("Giant_Bone_Mace", "Giant_Spear", "Giant_PlankShield"),
    }.items():
        for name in names:
            paths[f"{family}_{name}"] = f"/Game/YI_NPC/Meshes/{family}_Shared/Weapons/SM_{name}"
    for name in ("ellipse", "guard", "square"):
        paths[f"MedievalShield_{name}"] = f"/Game/ModularMedievalNPC/CharacterParts/Meshes/SM_shield_{name}_01"
    report = {}
    for key, path in paths.items():
        mesh = ASSETS.load_asset(path)
        if not isinstance(mesh, ue.StaticMesh):
            raise RuntimeError(f"Unresolved pack asset: {path}")
        material_count = len(mesh.get_editor_property("static_materials"))
        materials = [mesh.get_material(index) for index in range(material_count)]
        if not materials or any(not material or "DefaultMaterial" in material.get_name() for material in materials):
            raise RuntimeError(f"Default or missing weapon materials: {path}")
        bounds = mesh.get_bounding_box()
        report[key] = {
            "package": mesh.get_path_name(),
            "min": [bounds.min.x, bounds.min.y, bounds.min.z],
            "max": [bounds.max.x, bounds.max.y, bounds.max.z],
            "materials": [material.get_path_name() for material in materials],
        }
    (STAGING / "pack-verified.json").write_text(json.dumps(report, indent=2), encoding="utf-8")
    ue.log(f"M7 PACK AUDIT OK: {len(report)} meshes")


def main():
    if os.environ.get("DARKERRUN_M7_ASSET_PHASE") == "audit":
        audit_pack()
        return
    pilot = os.environ.get("DARKERRUN_M7_ASSET_PHASE") == "pilot"
    source = "pilot-expected.json" if pilot else "expected.json"
    selected = json.loads((STAGING / source).read_text(encoding="utf-8"))
    base = pbr_material()
    blade = instance("MI_M7ForgedSteel", base, {"Metalness": .96, "SurfaceRoughness": .28},
                     {"FinishColor": (.29, .33, .40)})
    grip = instance("MI_M7WeatheredGrip", base, {"Metalness": .1, "SurfaceRoughness": .67},
                    {"FinishColor": (.13, .067, .033)})
    imported = {name: mesh_asset(name, spec, blade, grip) for name, spec in selected.items()}
    if not pilot:
        rim = overlay_material()
        for key, (color, strength, opacity) in STYLE.items():
            instance(f"MI_M7Infusion_{key}", rim, {"Glow": strength, "RimOpacity": opacity}, {"RimColor": color})
        telegraph_material()
    path = STAGING / ("pilot-imported.json" if pilot else "imported.json")
    path.write_text(json.dumps(imported, indent=2), encoding="utf-8")
    ue.log(f"M7 WEAPON IMPORT OK: {len(imported)} meshes")


main()
