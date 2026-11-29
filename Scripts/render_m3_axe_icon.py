"""Render the supplied equipped GreatAxe as an inventory icon in Blender."""

from pathlib import Path
import sys

import bpy
from mathutils import Vector


def point_at(obj, target):
    obj.rotation_euler = (target - obj.location).to_track_quat("-Z", "Y").to_euler()


def main():
    source, output = map(Path, sys.argv[sys.argv.index("--") + 1:])
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=str(source), import_pack_images=True)
    axe = bpy.data.objects.get("B-09")
    if not axe or axe.type != "MESH":
        raise RuntimeError("The reference has no GreatAxe mesh node")
    axe.parent = None
    axe.animation_data_clear()
    axe.location = (0., 0., 0.)
    axe.rotation_euler = (0., .53, -.15)
    axe.scale = (1., 1., 1.)
    for obj in tuple(bpy.context.scene.objects):
        if obj != axe:
            bpy.data.objects.remove(obj, do_unlink=True)
    bpy.context.view_layer.update()
    corners = [axe.matrix_world @ Vector(point) for point in axe.bound_box]
    center = sum(corners, Vector()) / len(corners)
    bpy.ops.object.camera_add(location=center + Vector((.05, -3., .02)))
    camera = bpy.context.object
    point_at(camera, center)
    camera.data.type = "ORTHO"
    camera.data.ortho_scale = 1.64
    scene = bpy.context.scene
    scene.camera = camera
    for position, power, size in [((-.8,-2.,1.2), 185, 2.), ((.7,-1.,-.55), 75, 1.6), ((.9,.9,1.5), 145, 1.5)]:
        bpy.ops.object.light_add(type="AREA", location=position)
        lamp = bpy.context.object
        lamp.data.energy = power
        lamp.data.shape = "DISK"
        lamp.data.size = size
        point_at(lamp, center)
    scene.render.engine = "CYCLES"
    scene.cycles.samples = 24
    scene.cycles.use_denoising = True
    scene.render.film_transparent = True
    scene.render.resolution_x = 256
    scene.render.resolution_y = 256
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    output.parent.mkdir(parents=True, exist_ok=True)
    scene.render.filepath = str(output)
    bpy.ops.render.render(write_still=True)


if __name__ == "__main__":
    main()
