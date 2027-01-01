#!/usr/bin/env python3
"""Render inspection views of the supplied NSX Blender source without modifying it.

Run:
  blender --background --factory-startup --python tools/asset_pipeline/preview_nsx_source.py -- \
    --source assets/source/vehicles/nsx/nsx.blend \
    --output-dir build/nsx-source-preview
"""
import argparse
import os
import sys

import bpy
from mathutils import Vector


def parse_args():
    values = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True)
    parser.add_argument("--output-dir", required=True)
    return parser.parse_args(values)


def scene_bounds():
    points = []
    for obj in bpy.context.scene.objects:
        if obj.type != "MESH" or obj.hide_render:
            continue
        points.extend(obj.matrix_world @ Vector(corner) for corner in obj.bound_box)
    if not points:
        raise RuntimeError("The supplied Blender scene contains no renderable mesh objects.")
    minimum = Vector(tuple(min(point[i] for point in points) for i in range(3)))
    maximum = Vector(tuple(max(point[i] for point in points) for i in range(3)))
    return minimum, maximum


def main():
    args = parse_args()
    source = os.path.abspath(args.source)
    output_dir = os.path.abspath(args.output_dir)
    if not os.path.isfile(source):
        raise FileNotFoundError("NSX source model not found: " + source)
    os.makedirs(output_dir, exist_ok=True)

    bpy.ops.wm.open_mainfile(filepath=source)
    scene = bpy.context.scene
    minimum, maximum = scene_bounds()
    center = (minimum + maximum) * 0.5
    size = maximum - minimum
    radius = max(size.length * 1.15, 3.0)

    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x = 960
    scene.render.resolution_y = 720
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.render.image_settings.color_mode = "RGBA"
    scene.render.film_transparent = False
    scene.display.shading.light = "STUDIO"
    scene.display.shading.studio_light = "paint.sl"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.display.shading.cavity_type = "BOTH"
    scene.display.shading.curvature_ridge_factor = 1.25
    scene.display.shading.curvature_valley_factor = 1.0
    scene.display.shading.show_specular_highlight = True
    scene.display.shading.background_type = "WORLD"
    if scene.world is None:
        scene.world = bpy.data.worlds.new("NSX Preview World")
    scene.world.color = (0.055, 0.065, 0.085)

    camera_data = bpy.data.cameras.new("NSX Source Preview Camera")
    camera = bpy.data.objects.new("NSX Source Preview Camera", camera_data)
    scene.collection.objects.link(camera)
    camera_data.type = "ORTHO"
    camera_data.ortho_scale = max(size.x, size.y, size.z) * 1.42
    scene.camera = camera

    views = [
        ("front_three_quarter", Vector((1.0, 1.0, 0.52))),
        ("rear_three_quarter", Vector((1.0, -1.0, 0.52))),
        ("front", Vector((0.0, 1.0, 0.20))),
        ("side", Vector((1.0, 0.0, 0.20))),
        ("top", Vector((0.0, 0.0, 1.0))),
    ]

    for name, direction in views:
        camera.location = center + direction.normalized() * radius
        camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(output_dir, "NSX_source_" + name + ".png")
        bpy.ops.render.render(write_still=True)
        print("Rendered source preview:", scene.render.filepath)

    print("Source preview complete; original Blender file was not saved or modified.")


if __name__ == "__main__":
    main()
