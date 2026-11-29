"""Report the actual supplied maps' starts, lighting, bounds and package dependencies."""

import json
import os
from collections import Counter
from pathlib import Path

import unreal as ue


MAPS = {
    "Multistory": "/Game/MultistoryDungeons/Scenes/First-Person_Demo_V2",
    "Prison": "/Game/Prison/L_level/L_prison",
}


def xyz(value):
    return [value.x, value.y, value.z]


def main():
    levels = ue.get_editor_subsystem(ue.LevelEditorSubsystem)
    actors = ue.get_editor_subsystem(ue.EditorActorSubsystem)
    registry = ue.AssetRegistryHelpers.get_asset_registry()
    asset_editor = ue.get_editor_subsystem(ue.EditorAssetSubsystem)
    report = {}
    for name, package in MAPS.items():
        if not levels.load_level(package):
            raise RuntimeError(f"Cannot open {package}")
        entries = []
        mesh_count = 0
        missing = []
        materials = Counter()
        grid = []
        if name == "Prison":
            world = ue.get_editor_subsystem(ue.UnrealEditorSubsystem).get_editor_world()
            for x_center, y_center in ((5160, 26000), (4500, 4550), (3775, 2630), (3250, 1670), (5650, 5000)):
                for x in range(x_center - 750, x_center + 751, 250):
                    for y in range(y_center - 750, y_center + 751, 250):
                        height = 900 if y_center > 20000 else 470
                        hit = ue.SystemLibrary.line_trace_single(world, ue.Vector(x, y, height), ue.Vector(x, y, -400),
                            ue.TraceTypeQuery.TRACE_TYPE_QUERY1, False, [], ue.DrawDebugTrace.NONE, True)
                        if hit:
                            blocking, penetration, _, _, _, impact, _, normal, _, hit_actor, *_ = hit.to_tuple()
                            if blocking and not penetration:
                                grid.append({"position": xyz(impact), "normal": xyz(normal),
                                             "actor": hit_actor.get_actor_label() if hit_actor else ""})
        for actor in actors.get_all_level_actors():
            class_name = actor.get_class().get_name()
            if isinstance(actor, (ue.PlayerStart, ue.Light, ue.PostProcessVolume)) or "Camera" in class_name:
                entries.append({"name": actor.get_actor_label(), "class": class_name,
                                "location": xyz(actor.get_actor_location()),
                                "yaw": actor.get_actor_rotation().yaw})
            for component in actor.get_components_by_class(ue.StaticMeshComponent):
                if not component.get_editor_property("static_mesh"):
                    continue
                mesh_count += 1
                if any(component.get_material(i) is None for i in range(component.get_num_materials())):
                    missing.append(actor.get_actor_label())
                for i in range(component.get_num_materials()):
                    if material := component.get_material(i):
                        materials[material.get_path_name()] += 1
        options = ue.AssetRegistryDependencyOptions()
        options.set_editor_properties({"include_hard_package_references": True,
                                       "include_soft_package_references": True})
        pending = [package]
        closure = set()
        unresolved = []
        while pending:
            dependency = pending.pop()
            if dependency in closure:
                continue
            closure.add(dependency)
            if dependency.startswith("/Game/") and not asset_editor.does_asset_exist(dependency):
                unresolved.append(dependency)
                continue
            pending.extend(str(item) for item in (registry.get_dependencies(dependency, options) or [])
                           if str(item).startswith("/Game/"))
        report[name] = {"package": package, "landmarks": entries, "mesh_components": mesh_count,
                        "missing_material_slots": missing, "package_count": len(closure),
                        "unresolved_packages": sorted(unresolved), "materials": materials, "ground_grid": grid}
    output = Path(os.environ["DARKERRUN_M4_MAP_AUDIT"])
    output.write_text(json.dumps(report, indent=2, ensure_ascii=False), encoding="utf-8")
    ue.log("M4 MAP AUDIT WRITTEN")


main()
