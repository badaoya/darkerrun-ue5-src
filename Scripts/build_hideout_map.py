"""Build /Game/Hideout/Maps/Hideout using UnrealEditor-Cmd -run=pythonscript.

Use -nullrhi -unattended -nop4 and the project's existing Medieval content.
Regeneration replaces only actors tagged DarkerRun.Hideout.Generated.
"""

import math
from pathlib import Path
import struct

import unreal as ue


MAP = "/Game/Hideout/Maps/Hideout"
ART = "/Game/Hideout/Art"
MEDIEVAL = "/Game/Medieval/Meshes"
PROPS = MEDIEVAL + "/Props"
GENERATED = ue.Name("DarkerRun.Hideout.Generated")
EV100 = 5.6
ACTORS = ue.get_editor_subsystem(ue.EditorActorSubsystem)
LEVELS = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
ASSETS = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
FACTORIES = ue.AssetToolsHelpers.get_asset_tools()
MATERIALS = ue.MaterialEditingLibrary


def load(path):
    asset = ue.load_asset(path)
    if asset is None:
        raise RuntimeError(f"Required asset could not be loaded: {path}")
    return asset


def spawn(actor_class, label, position, rotation=(0, 0, 0)):
    pitch, yaw, roll = rotation
    actor = ACTORS.spawn_actor_from_class(
        actor_class, ue.Vector(*position), ue.Rotator(pitch=pitch, yaw=yaw, roll=roll)
    )
    if actor is None:
        raise RuntimeError(f"Could not place {label}")
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [GENERATED])
    return actor


def mesh(label, asset, position, rotation=(0, 0, 0), scale=(1, 1, 1), solid=True, material=None):
    actor = spawn(ue.StaticMeshActor, label, position, rotation)
    component = actor.get_component_by_class(ue.StaticMeshComponent)
    component.set_static_mesh(asset)
    actor.set_actor_scale3d(ue.Vector(*scale))
    component.set_collision_profile_name(ue.Name("BlockAll" if solid else "NoCollision"))
    component.set_editor_property("generate_overlap_events", False)
    if material is not None:
        component.set_material(0, material)
    return actor


def flat_tile(label, asset, x, y, z, ceiling=False):
    bounds = asset.get_bounding_box()
    cx = (bounds.min.x + bounds.max.x) * 0.5
    cy = (bounds.min.y + bounds.max.y) * 0.5
    if ceiling:
        return mesh(label, asset, (x - cx, y + cy, z + bounds.max.z), (0, 0, 180), solid=False)
    return mesh(label, asset, (x - cx, y - cy, z - bounds.max.z), solid=False)


def wall(label, asset, x, y, yaw):
    bounds = asset.get_bounding_box()
    radians = math.radians(yaw)
    # The asset's long side runs along X, while protruding trim faces into +Y.
    cx = (bounds.min.x + bounds.max.x) * 0.5
    inside = bounds.max.y
    pivot = (
        x - cx * math.cos(radians) + inside * math.sin(radians),
        y - cx * math.sin(radians) - inside * math.cos(radians),
        -bounds.min.z * 400 / (bounds.max.z - bounds.min.z),
    )
    return mesh(label, asset, pivot, (0, yaw, 0), (400.05 / (bounds.max.x - bounds.min.x),
                1, 400 / (bounds.max.z - bounds.min.z)), solid=False)


def box(label, cube, center, dimensions, material, solid=True, rotation=(0, 0, 0)):
    return mesh(label, cube, center, rotation, tuple(v / 100 for v in dimensions), solid, material)


def material(name, rgba=None, texture=None, emissive=None, roughness=0.78):
    path = ART + "/" + name
    if ASSETS.does_asset_exist(path):
        mat = load(path)
        MATERIALS.delete_all_material_expressions(mat)
    else:
        mat = FACTORIES.create_asset(name, ART, ue.Material, ue.MaterialFactoryNew())
    if emissive is not None:
        mat.set_editor_property("shading_model", ue.MaterialShadingModel.MSM_UNLIT)
        expression = MATERIALS.create_material_expression(mat, ue.MaterialExpressionConstant3Vector, -300, 0)
        expression.set_editor_property("constant", ue.LinearColor(*emissive, 1))
        MATERIALS.connect_material_property(expression, "", ue.MaterialProperty.MP_EMISSIVE_COLOR)
    elif texture is not None:
        expression = MATERIALS.create_material_expression(mat, ue.MaterialExpressionTextureSample, -300, 0)
        expression.set_editor_property("texture", texture)
        MATERIALS.connect_material_property(expression, "RGB", ue.MaterialProperty.MP_BASE_COLOR)
    else:
        expression = MATERIALS.create_material_expression(mat, ue.MaterialExpressionConstant3Vector, -300, 0)
        expression.set_editor_property("constant", ue.LinearColor(*rgba, 1))
        MATERIALS.connect_material_property(expression, "", ue.MaterialProperty.MP_BASE_COLOR)
    if emissive is None:
        matte = MATERIALS.create_material_expression(mat, ue.MaterialExpressionConstant, -300, 150)
        matte.set_editor_property("r", roughness)
        MATERIALS.connect_material_property(matte, "", ue.MaterialProperty.MP_ROUGHNESS)
    MATERIALS.recompile_material(mat)
    if not ASSETS.save_loaded_asset(mat, False):
        raise RuntimeError(f"Could not save {path}")
    return mat


def parchment():
    path = ART + "/T_RouteParchment"
    if ASSETS.does_asset_exist(path):
        return load(path)
    # A physical prop with engraved routes and landmarks, authored for this room.
    width, height = 512, 512
    pixels = bytearray()
    for y in range(height):
        for x in range(width):
            edge = min(x, y, width - 1 - x, height - 1 - y)
            grain = ((x * 43 ^ y * 71 ^ x * y * 11) % 19) - 9
            stain = math.sin(x * 0.019 + y * 0.011) * 7 + math.sin(y * 0.051 - x * 0.003) * 4
            age = max(0, 36 - edge) * 1.35
            tone = int(grain + stain - age)
            pixels.extend(max(0, min(255, channel + tone)) for channel in (124, 174, 218))

    def line(points, bgr, thickness=2):
        for (x0, y0), (x1, y1) in zip(points, points[1:]):
            count = max(abs(x1 - x0), abs(y1 - y0), 1)
            for step in range(count + 1):
                x = round(x0 + (x1 - x0) * step / count)
                y = round(y0 + (y1 - y0) * step / count)
                for yy in range(y - thickness, y + thickness + 1):
                    start = (yy * width + x - thickness) * 3
                    pixels[start:start + (2 * thickness + 1) * 3] = bytes(bgr) * (2 * thickness + 1)

    brown = (51, 74, 99)
    for margin in (18, 29):
        opposite = width - margin - 1
        line([(margin, margin), (opposite, margin), (opposite, opposite),
              (margin, opposite), (margin, margin)], brown, 1)
    line([(118, 427), (150, 373), (214, 352), (225, 300), (302, 269), (338, 212), (381, 192),
          (391, 128), (455, 77)], (104, 104, 66), 4)
    line([(96, 105), (161, 133), (191, 190), (265, 210), (296, 261), (356, 308), (411, 350)],
         (41, 62, 136), 2)
    for x, y in ((83, 105), (265, 210), (411, 350)):
        line([(x-15,y+12), (x-15,y-4), (x,y-18), (x+15,y-4), (x+15,y+12), (x-15,y+12)], brown)
    for x, y in ((111, 235), (132, 271), (170, 252), (349, 109), (380, 89), (412, 112), (310, 377)):
        line([(x-13,y+10), (x,y-13), (x+13,y+10)], brown, 1)
        line([(x-7,y), (x,y-4), (x+6,y)], brown, 1)
    x, y = 396, 403
    line([(x,y-42), (x+10,y-10), (x+42,y), (x+10,y+10), (x,y+42), (x-10,y+10),
          (x-42,y), (x-10,y-10), (x,y-42)], brown, 1)
    line([(x,y-42), (x,y+42)], brown, 1)
    line([(x-42,y), (x+42,y)], brown, 1)

    source = Path(ue.Paths.convert_relative_path_to_full(ue.Paths.project_saved_dir())) / "M1" / "RouteParchment.tga"
    source.parent.mkdir(parents=True, exist_ok=True)
    header = struct.pack("<BBBHHBHHHHBB", 0, 0, 2, 0, 0, 0, 0, 0, width, height, 24, 32)
    source.write_bytes(header + pixels)
    task = ue.AssetImportTask()
    task.set_editor_properties({"filename": str(source), "destination_path": ART,
                                "destination_name": "T_RouteParchment", "automated": True, "save": True})
    FACTORIES.import_asset_tasks([task])
    return load(path)


def movable_light(actor_class, label, position, lumens, kelvin, radius, rotation=(0, 0, 0)):
    actor = spawn(actor_class, label, position, rotation)
    component = actor.get_component_by_class(ue.LightComponent)
    component.set_editor_properties({
        "mobility": ue.ComponentMobility.MOVABLE,
        "intensity_units": ue.LightUnits.LUMENS,
        "intensity": lumens,
        "temperature": kelvin,
        "use_temperature": True,
        "attenuation_radius": radius,
    })
    return actor, component


def hide_initially(group):
    for actor in group:
        actor.set_actor_hidden_in_game(True)
        actor.set_actor_enable_collision(False)
        light = actor.get_component_by_class(ue.LightComponent)
        if light:
            light.set_visibility(False)


def build():
    floor = load(MEDIEVAL + "/Modular/Floor/SM_Kit_Tile_Floor_Stone_B_4x4")
    straight = load(MEDIEVAL + "/Modular/Wall/SM_Kit_Wall_A_4x4")
    window = load(MEDIEVAL + "/Modular/Wall/SM_Kit_Wall_A_Window_Arch_4x4")
    ceiling = load(MEDIEVAL + "/Modular/Roof/SM_Kit_Roof_Wood_A_4x4")
    cube = load("/Engine/BasicShapes/Cube")
    sphere = load("/Engine/BasicShapes/Sphere")
    manager_class = ue.load_class(None, "/Script/DarkerRun.HideoutManagerActor")
    mode_class = ue.load_class(None, "/Script/DarkerRun.DarkerGameMode")
    if not manager_class or not mode_class:
        raise RuntimeError("Build DarkerRunEditor before generating Hideout")

    if ASSETS.does_asset_exist(MAP):
        if not LEVELS.load_level(MAP):
            raise RuntimeError(f"Cannot load {MAP}")
        for actor in ACTORS.get_all_level_actors():
            if GENERATED in actor.tags:
                ACTORS.destroy_actor(actor)
    elif not LEVELS.new_level(MAP):
        raise RuntimeError(f"Cannot create {MAP}")

    world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
    world.get_world_settings().set_editor_property("default_game_mode", mode_class)
    black_stone = material("M_BlackStone", rgba=(0.018, 0.022, 0.028))
    night = material("M_NightBackdrop", emissive=(0.048, 0.10, 0.20))
    flame = material("M_CandleFlame", emissive=(18, 6, 0.65))
    ember = material("M_CoalEmber", emissive=(4.8, 0.70, 0.11))
    chart = material("M_RouteParchment", texture=parchment())

    for x in (-200, 200):
        for y in (-200, 200):
            flat_tile(f"Stone floor {x} {y}", floor, x, y, 0)
            flat_tile(f"Timber ceiling {x} {y}", ceiling, x, y, 400, ceiling=True)
    # Flat kit panels have no structural thickness. A separate solid envelope
    # keeps the room sealed and the character capsule on a continuous surface.
    box("Stone subfloor", cube, (0, 0, -11), (840, 840, 20), black_stone)
    box("Roof light seal", cube, (0, 0, 410), (920, 920, 18), black_stone)
    for half in (-200, 200):
        wall(f"Rear wall {half}", straight, -400, half, -90)
        wall(f"Front wall {half}", straight, 400, half, 90)
        wall(f"Right wall {half}", straight, half, 400, 180)
        wall(f"Left wall {half}", window if half == 200 else straight, half, -400, 0)
    roof_wood = ceiling.get_material(0)
    for x in (-210, 80, 315):
        box(f"Timber crossbeam {x}", cube, (x, 0, 383), (30, 836, 35), roof_wood, False)
    for x in (-414, 414):
        for y in (-414, 414):
            box(f"Timber corner post {x} {y}", cube, (x, y, 200), (58, 58, 400), roof_wood)

    box("Front light seal", cube, (465, 0, 200), (18, 930, 400), black_stone)
    box("Rear light seal", cube, (-465, 0, 200), (18, 930, 400), black_stone)
    box("Right light seal", cube, (0, 465, 200), (930, 18, 400), black_stone)
    box("Left light seal A", cube, (-174, -465, 200), (582, 18, 400), black_stone)
    box("Left light seal B", cube, (373, -465, 200), (184, 18, 400), black_stone)
    box("Left window sill seal", cube, (200, -465, 44), (164, 18, 88), black_stone)
    box("Left window head seal", cube, (200, -465, 382), (164, 18, 36), black_stone)
    box("Window dark sky", cube, (451, -683, 215), (1250, 18, 510), night)
    mesh("Window rocks", load(MEDIEVAL + "/Nature/Rocks/SM_Rock_3"), (492, -607, -55),
         (0, 24, 0), (0.48, 0.48, 0.48), False)
    # Small rail hides the window's collision barrier from eye level.
    box("Window recess collision", cube, (200, -464, 199), (166, 8, 228), black_stone).get_component_by_class(
        ue.StaticMeshComponent).set_visibility(False)

    def prop(label, path, position, rotation=(0, 0, 0), scale=(1, 1, 1), solid=True):
        return mesh(label, load(PROPS + "/" + path), position, rotation, scale, solid)

    spawn(ue.PlayerStart, "Hideout entry", (-300, 0, 98))
    prop("Permanent stash", "Box/SM_Prop_Wood_Box_A1", (175, -235, 0), (0, 90, 0))
    bench = prop("Forge workbench", "Table_Chair/SM_Prop_Table_Chair_A_Worktable1",
                 (235, 0, 0), (0, 90, 0), (.73, 1, 1))
    prop("Expedition stone table", "Table_Chair/SM_Prop_Stone_Table_A",
         (175, 235, 0), (0, 90, 0), (.82, .90, 1))
    timber = bench.get_component_by_class(ue.StaticMeshComponent).get_material(0)
    box("Oak map board", cube, (174, 222, 108), (91, 113, 6), timber, False, (24, 0, 0))
    mesh("Parchment map", load("/Engine/BasicShapes/Plane"), (173, 222, 111.7), (24, 0, 0),
         (.83, 1.05, 1), False, chart)
    prop("Map table tall candle", "Fire/SM_Prop_Table_Metal_Candle1", (166, 299, 87), solid=False)
    prop("Workbench candle", "Fire/SM_Prop_Table_Metal_Candle2", (224, -88, 99), solid=False)
    mesh("Map candle flame", sphere, (166, 299, 123), scale=(.025, .025, .050), solid=False, material=flame)
    mesh("Forge candle flame", sphere, (224, -86, 129), scale=(.021, .021, .042), solid=False, material=flame)

    one = [prop("Lv1 spare cask", "Barrel_Bucket_Box/SM_Prop_Wood_Barrel_A1",
                (290, -322, 0), scale=(.78, .78, .78))]
    two = [
        prop("Lv2 enlarged chest", "Box/SM_Prop_Wood_Box_B1", (305, -300, 0), (0, 90, 0)),
        prop("Lv2 stone furnace", "Other/SM_Prop_Furnace", (357, 16, 0), (0, 90, 0), (.74, .77, .86)),
        prop("Lv2 sword ledge", "Other/SM_Prop_Shelf", (380, -228, 99), (0, 90, 0), (1.0, 1.1, 1.1)),
        prop("Lv2 woven carpet", "Other/SM_Prop_Carpet", (-16, 0, 1), scale=(.82, .72, 1), solid=False),
        mesh("Lv2 displayed sword", load("/Game/FantasyWeapons/Meshes/SM_Sword"),
             (356, -271, 132), (0, 0, -55), (.89, .89, .89), False),
        prop("Lv2 furnace coals", "Fire/SM_Prop_Floor_Wood_Fire", (323, 16, 10),
             (0, 90, 0), (.60, .54, .55), False),
    ]
    for y, z in ((6, 21), (24, 17), (-7, 18)):
        two.append(mesh("Lv2 glowing coal", sphere, (321, y, z),
                        scale=(.086, .085, .050), solid=False, material=ember))
    three = [
        mesh("Lv3 displayed shield", load("/Game/FantasyWeapons/Meshes/SM_Shield"), (337, 237, 106),
             (0, 95, -9), (.88, .88, .88), False),
        prop("Lv3 suspended chandelier", "Fire/SM_Prop_Chandelier_Tavern",
             (203, 3, 404), (0, 17, 0), (.64, .64, .52), False),
        prop("Lv3 left iron wall torch", "Fire/SM_Prop_Wall_Metal_Fire1",
             (391, -117, 240), (0, 90, 0), solid=False),
        prop("Lv3 right iron wall torch", "Fire/SM_Prop_Wall_Metal_Fire1",
             (391, 134, 240), (0, 90, 0), solid=False),
        prop("Lv3 ritual stone plinth", "Stones/SM_Prop_Ground_Stone_A",
             (329, 239, 4), (0, 88, 0), (.35, .35, .40), False),
    ]
    for y in (-117, 134):
        three.append(mesh("Lv3 torch flame", sphere, (357, y, 274),
                          scale=(.040, .042, .085), solid=False, material=flame))
    for dx, dy in ((0, -65), (52, 40), (-55, 28)):
        three.append(mesh("Lv3 chandelier flame", sphere, (203 + dx, 3 + dy, 275),
                          scale=(.028, .028, .049), solid=False, material=flame))

    _, moon = movable_light(ue.RectLight, "Moonlight through arched window", (213, -555, 236),
                            1850, 7500, 890, (-18, 103, 0))
    moon.set_editor_properties({"source_width": 66, "source_height": 104,
                                "light_color": ue.Color(r=177, g=206, b=255, a=255)})
    for label, position, intensity, kelvin, radius in (
        ("Expedition candle light", (114, 268, 175), 860, 2300, 475),
        ("Workbench amber light", (144, -86, 181), 910, 2300, 495),
        ("Entrance reflected light", (-173, -27, 240), 440, 4900, 620),
    ):
        _, point = movable_light(ue.PointLight, label, position, intensity, kelvin, radius)
        point.set_editor_property("source_radius", 18)
    two.append(movable_light(ue.PointLight, "Lv2 furnace light", (261, 19, 102), 870, 2300, 360)[0])
    three.append(movable_light(ue.PointLight, "Lv3 chandelier light", (197, 0, 240), 825, 2300, 455)[0])
    three.append(movable_light(ue.PointLight, "Lv3 altar light", (272, 236, 230), 805, 2550, 340)[0])

    pp = spawn(ue.PostProcessVolume, "Fixed exposure across all tiers", (0, 0, 0))
    pp.set_editor_property("unbound", True)
    settings = pp.get_editor_property("settings")
    settings.set_editor_properties({
        "override_auto_exposure_min_brightness": True,
        "override_auto_exposure_max_brightness": True,
        "override_auto_exposure_bias": True,
        "auto_exposure_min_brightness": EV100,
        "auto_exposure_max_brightness": EV100,
        "auto_exposure_bias": 0.0,
    })
    pp.set_editor_property("settings", settings)

    manager = spawn(manager_class, "Hideout station and tier manager", (0, 0, 0))
    manager.set_editor_properties({"tier_one_only": one, "tier_two_plus": two, "tier_three": three})
    hide_initially(two + three)
    if not LEVELS.save_current_level():
        raise RuntimeError(f"Cannot save {MAP}")
    ue.log(f"M1 BUILD OK {MAP} with tiers {len(one)}/{len(two)}/{len(three)}; EV100 {EV100}")


build()
