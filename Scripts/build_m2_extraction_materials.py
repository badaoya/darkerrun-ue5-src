"""Build the emissive brass circle and the additive extraction beacon."""

import unreal as ue

DESTINATION = "/Game/Extraction/FX"
TOOLS = ue.AssetToolsHelpers.get_asset_tools()
MATERIALS = ue.MaterialEditingLibrary
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)


def make_material(name, color, opacity=None):
    path = f"{DESTINATION}/{name}"
    material = ue.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if material:
        MATERIALS.delete_all_material_expressions(material)
    else:
        material = TOOLS.create_asset(name, DESTINATION, ue.Material, ue.MaterialFactoryNew())
    material.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
    if opacity is not None:
        material.set_editor_property("blend_mode", ue.BlendMode.BLEND_ADDITIVE)
    emission = MATERIALS.create_material_expression(material, ue.MaterialExpressionConstant3Vector, -370, 0)
    emission.set_editor_property("constant", ue.LinearColor(*color, 1.0))
    MATERIALS.connect_material_property(emission, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    if opacity is not None:
        falloff = MATERIALS.create_material_expression(material, ue.MaterialExpressionFresnel, -600, 110)
        falloff.set_editor_property("base_reflect_fraction", 0.18)
        ramp = MATERIALS.create_material_expression(material, ue.MaterialExpressionMultiply, -340, 110)
        ramp.set_editor_property("const_b", opacity)
        MATERIALS.connect_material_expressions(falloff, "", ramp, "A")
        MATERIALS.connect_material_property(ramp, "", ue.MaterialProperty.MP_OPACITY)
    MATERIALS.recompile_material(material)
    if not ASSETS.save_loaded_asset(material, False):
        raise RuntimeError(f"Failed to save {path}")


make_material("M_ExtractionRing", (2.4, 0.91, 0.21))
make_material("M_ExtractionBeacon", (2.3, 0.86, 0.20), 0.20)
ue.log("M2 EXTRACTION FX OK")
