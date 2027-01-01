#!/usr/bin/env python3
"""Convert the supplied Blender NSX master into a compact Citro3D C mesh.

The source .blend is opened read-only and is never saved over. Geometry is
transformed to the game's X-right/Y-up/Z-forward convention, reduced with
material-boundary-aware Decimate modifiers, and emitted as flat C vertex arrays.
Source material colors and image textures are sampled into per-corner colors;
the existing renderer supplies its low-cost paint/glass matcap response.
"""
import argparse
import bmesh
import colorsys
import json
import math
import os
import sys

import bpy
from mathutils import Vector

PAINT_MATERIAL_NAMES = {"material.011"}
GLASS_MATERIAL_NAMES = {"material.006", "material.007", "material.019"}
TARGET_TRIANGLES = 6899
MIN_OBJECT_TRIANGLES = 12
PAINT = "paint"
MATTE = "matte"
GLASS = "glass"


def parse_args():
    values = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True)
    parser.add_argument("--header", required=True)
    parser.add_argument("--preview-dir", required=True)
    parser.add_argument("--report", required=True)
    return parser.parse_args(values)


def color_from_material(material):
    if material is None:
        return (0.42, 0.45, 0.50, 1.0)
    if material.use_nodes and material.node_tree:
        principled = next((node for node in material.node_tree.nodes
                           if node.type == "BSDF_PRINCIPLED"), None)
        if principled:
            base = principled.inputs.get("Base Color")
            if base is not None and not base.is_linked:
                return tuple(float(value) for value in base.default_value)
    color = tuple(float(value) for value in material.diffuse_color)
    if len(color) < 4:
        color = (*color[:3], 1.0)
    return color


def material_image(material):
    if material is None or not material.use_nodes or material.node_tree is None:
        return None
    principled = next((node for node in material.node_tree.nodes
                       if node.type == "BSDF_PRINCIPLED"), None)
    if principled is None:
        return None
    base = principled.inputs.get("Base Color")
    if base is None or not base.is_linked:
        return None
    for link in base.links:
        node = link.from_node
        if node.type == "TEX_IMAGE" and node.image and node.image.size[0] > 0:
            return node.image
    return None


def classify_material(material):
    if material is None:
        return MATTE
    name = material.name.lower()
    alpha = float(material.diffuse_color[3])
    transmission = 0.0
    if material.use_nodes and material.node_tree:
        principled = next((node for node in material.node_tree.nodes
                           if node.type == "BSDF_PRINCIPLED"), None)
        if principled:
            socket = principled.inputs.get("Transmission Weight")
            if socket is None:
                socket = principled.inputs.get("Transmission")
            if socket is not None:
                transmission = float(socket.default_value)
            alpha_socket = principled.inputs.get("Alpha")
            if alpha_socket is not None:
                alpha = min(alpha, float(alpha_socket.default_value))
    if name in GLASS_MATERIAL_NAMES or any(
            token in name for token in ("glass", "window", "windshield", "glazing")):
        return GLASS
    if alpha < 0.96 or transmission > 0.25:
        return GLASS
    if name in PAINT_MATERIAL_NAMES or any(
            token in name for token in ("carpaint", "body_paint", "paint_body")):
        return PAINT
    return MATTE


def image_pixels(image, cache):
    if image.name not in cache:
        cache[image.name] = list(image.pixels[:])
    return cache[image.name]


def sample_image(image, uv, cache):
    """Bilinearly sample the packed source image with repeat addressing."""
    width, height = int(image.size[0]), int(image.size[1])
    if width <= 0 or height <= 0:
        return None
    pixels = image_pixels(image, cache)
    x = (float(uv[0]) % 1.0) * width - 0.5
    y = (1.0 - (float(uv[1]) % 1.0)) * height - 0.5
    x0, y0 = math.floor(x), math.floor(y)
    tx, ty = x - x0, y - y0

    def texel(px, py):
        px %= width
        py %= height
        index = (py * width + px) * 4
        return tuple(float(pixels[index + channel]) for channel in range(4))

    c00, c10 = texel(x0, y0), texel(x0 + 1, y0)
    c01, c11 = texel(x0, y0 + 1), texel(x0 + 1, y0 + 1)
    return tuple(
        (c00[i] * (1.0 - tx) + c10[i] * tx) * (1.0 - ty) +
        (c01[i] * (1.0 - tx) + c11[i] * tx) * ty
        for i in range(4)
    )


def convert_paint_to_blue(color):
    """Retain source luminance while remapping saturated paint to NSX blue."""
    red, green, blue = (min(1.0, max(0.0, float(v))) for v in color[:3])
    hue, saturation, value = colorsys.rgb_to_hsv(red, green, blue)
    if saturation < 0.12:
        return (red, green, blue, float(color[3]) if len(color) > 3 else 1.0)
    saturation = max(0.68, saturation)
    result = colorsys.hsv_to_rgb(0.605, saturation, value)
    return (*result, float(color[3]) if len(color) > 3 else 1.0)


def world_bounds(objects, depsgraph):
    points = []
    for obj in objects:
        if obj.type != "MESH" or obj.hide_render:
            continue
        evaluated = obj.evaluated_get(depsgraph)
        points.extend(evaluated.matrix_world @ Vector(corner)
                      for corner in evaluated.bound_box)
    if not points:
        raise RuntimeError("The source Blender scene contains no visible mesh geometry.")
    minimum = Vector(tuple(min(point[i] for point in points) for i in range(3)))
    maximum = Vector(tuple(max(point[i] for point in points) for i in range(3)))
    return minimum, maximum


def cleanup_source_meshes(objects, report):
    """Perform conservative topology cleanup before any polygon reduction.

    This is an in-memory operation on the opened Blender scene only. It welds
    near-identical vertices, removes zero-area/zero-length geometry, and
    deletes loose edges/vertices. The tolerance is deliberately microscopic
    relative to the 4.405 m vehicle length so visible shape is not altered.
    """
    cleanup = {}
    for obj in objects:
        if obj.type != "MESH" or obj.hide_render:
            continue
        mesh = obj.data
        before_vertices = len(mesh.vertices)
        before_polygons = len(mesh.polygons)
        bm = bmesh.new()
        try:
            bm.from_mesh(mesh)
            if bm.verts:
                bmesh.ops.remove_doubles(
                    bm, verts=list(bm.verts), dist=0.000001
                )
            if bm.edges:
                bmesh.ops.dissolve_degenerate(
                    bm, dist=0.0000001, edges=list(bm.edges)
                )
            loose_edges = [edge for edge in bm.edges if not edge.link_faces]
            if loose_edges:
                bmesh.ops.delete(bm, geom=loose_edges, context="EDGES")
            loose_verts = [vert for vert in bm.verts if not vert.link_edges]
            if loose_verts:
                bmesh.ops.delete(bm, geom=loose_verts, context="VERTS")
            bm.to_mesh(mesh)
            mesh.update()
        finally:
            bm.free()
        cleanup[obj.name] = {
            "vertices_before": before_vertices,
            "vertices_after": len(mesh.vertices),
            "polygons_before": before_polygons,
            "polygons_after": len(mesh.polygons),
            "vertices_removed": before_vertices - len(mesh.vertices),
            "polygons_removed": before_polygons - len(mesh.polygons),
        }
    report["topology_cleanup"] = cleanup
    report["topology_cleanup_method"] = (
        "BMesh merge-by-distance at 0.000001 m; dissolve degenerate geometry "
        "at 0.0000001 m; remove loose edges and vertices; source .blend is "
        "never saved"
    )


def set_decimation(objects, depsgraph, report):
    """Reduce geometry in two measured stages, then enforce the final budget.

    Planar cleanup is deliberately conservative and preserves UV seams,
    material borders, and sharp edges. Component collapse ratios are computed
    from the post-cleanup triangle counts, not the original counts.
    """
    source_counts = {}
    priorities = {}
    minimums = {}
    wheel_flags = {}
    texture_sensitive = {}
    material_boundaries = {}
    total = 0

    for obj in objects:
        if obj.type != "MESH" or obj.hide_render:
            continue
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        count = len(mesh.loop_triangles)
        used_material_indices = {poly.material_index for poly in mesh.polygons}
        material_boundaries[obj.name] = len(used_material_indices) > 1
        evaluated.to_mesh_clear()
        if not count:
            continue

        source_counts[obj.name] = count
        total += count
        dimensions = sorted(float(value) for value in obj.dimensions)
        thin, middle, long_axis = dimensions
        wheel_like = (
            count >= 500 and middle > 0.12 and long_axis < 0.65 and
            long_axis / max(middle, 0.0001) < 1.28 and
            middle / max(thin, 0.0001) > 1.65
        )
        wheel_flags[obj.name] = wheel_like
        texture_sensitive[obj.name] = any(
            material_image(slot.material) is not None
            for slot in obj.material_slots if slot.material is not None
        )
        if wheel_like:
            priorities[obj.name] = 7.0
            minimums[obj.name] = min(480, count)
        elif count >= 100000:
            priorities[obj.name] = 3.2
            minimums[obj.name] = 1400
        elif count >= 10000:
            priorities[obj.name] = 1.10
            minimums[obj.name] = 72
        else:
            priorities[obj.name] = 0.55
            minimums[obj.name] = min(20, count)

    if total == 0:
        raise RuntimeError("No source triangles were found.")

    minimum_total = sum(minimums.values())
    if minimum_total >= TARGET_TRIANGLES:
        raise RuntimeError("Component minimums exceed the hard NSX export ceiling.")

    weights = {
        name: (count ** 0.55) * priorities[name]
        for name, count in source_counts.items()
    }
    available = TARGET_TRIANGLES - minimum_total
    weight_total = sum(weights.values())
    exact = {
        name: minimums[name] + available * weights[name] / weight_total
        for name in source_counts
    }
    targets = {
        name: min(source_counts[name], int(math.floor(exact[name])))
        for name in source_counts
    }
    remainder = TARGET_TRIANGLES - sum(targets.values())
    for name in sorted(source_counts,
                       key=lambda key: exact[key] - math.floor(exact[key]),
                       reverse=True):
        if remainder <= 0:
            break
        if targets[name] < source_counts[name]:
            targets[name] += 1
            remainder -= 1

    planar_modifiers = {}
    for obj in objects:
        if obj.name not in source_counts:
            continue
        # Decimate requires more than three input faces. Tiny source pieces
        # are already below any useful reduction threshold; leave them intact.
        if source_counts[obj.name] <= 3:
            continue
        planar = obj.modifiers.new("3DS conservative planar cleanup", "DECIMATE")
        planar.decimate_type = "DISSOLVE"
        planar.angle_limit = math.radians(
            0.75 if wheel_flags[obj.name] else 0.25
        )
        # UV seams are only hard constraints on objects whose source image is
        # actually baked. Untextured geometry keeps material and sharp borders.
        if texture_sensitive[obj.name]:
            planar.delimit = {"MATERIAL", "SEAM", "SHARP", "UV"}
        elif material_boundaries[obj.name]:
            planar.delimit = {"MATERIAL", "SHARP"}
        elif wheel_flags[obj.name] or source_counts[obj.name] >= 100000:
            planar.delimit = {"SHARP"}
        else:
            # A single-material, untextured object has no material boundary
            # to protect; allowing dissolve across coplanar edges is safe.
            planar.delimit = set()
        planar_modifiers[obj.name] = planar

    bpy.context.view_layer.update()
    planar_depsgraph = bpy.context.evaluated_depsgraph_get()
    planar_counts = {}
    for obj in objects:
        if obj.name not in source_counts:
            continue
        evaluated = obj.evaluated_get(planar_depsgraph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        planar_counts[obj.name] = len(mesh.loop_triangles)
        evaluated.to_mesh_clear()

    collapse_modifiers = {}
    for obj in objects:
        if obj.name not in source_counts:
            continue
        available_triangles = planar_counts[obj.name]
        if source_counts[obj.name] <= 3:
            continue
        collapse = obj.modifiers.new("3DS weighted component budget", "DECIMATE")
        collapse.decimate_type = "COLLAPSE"
        collapse.ratio = (
            1.0 if available_triangles <= targets[obj.name]
            else max(0.0001, targets[obj.name] / float(available_triangles))
        )
        collapse.use_collapse_triangulate = True
        if texture_sensitive[obj.name]:
            collapse.delimit = {"MATERIAL", "SEAM", "SHARP", "UV"}
        elif material_boundaries[obj.name]:
            collapse.delimit = {"MATERIAL", "SHARP"}
        elif wheel_flags[obj.name] or source_counts[obj.name] >= 100000:
            collapse.delimit = {"SHARP"}
        else:
            # No texture or material split exists on this object, so allowing
            # collapses across material boundaries cannot mix finishes.
            collapse.delimit = set()
        collapse_modifiers[obj.name] = collapse

    def evaluated_triangle_counts():
        bpy.context.view_layer.update()
        current_depsgraph = bpy.context.evaluated_depsgraph_get()
        counts = {}
        for obj in objects:
            if obj.name not in source_counts:
                continue
            evaluated = obj.evaluated_get(current_depsgraph)
            mesh = evaluated.to_mesh()
            mesh.calc_loop_triangles()
            counts[obj.name] = len(mesh.loop_triangles)
            evaluated.to_mesh_clear()
        return counts, sum(counts.values())

    actual_counts, actual_total = evaluated_triangle_counts()
    adjustment_passes = 0
    # First protect wheel candidates and spend down low-importance detail.
    # Escalate to the main body only if the remaining geometry still exceeds
    # the hard cap. The final fallback may trim wheel parts slightly, but never
    # silently exceed the selected asset target.
    priority_stages = (0.8, 1.2, 3.0, 5.0, 7.0)
    for priority_limit in priority_stages:
        while actual_total > TARGET_TRIANGLES and adjustment_passes < 48:
            candidates = [
                name for name in source_counts
                if priorities[name] <= priority_limit and actual_counts[name] > 0
                and (not wheel_flags[name] or priority_limit >= 5.0)
            ]
            if not candidates:
                break
            for name in candidates:
                modifier = collapse_modifiers[name]
                modifier.ratio = max(0.0001, modifier.ratio * 0.88)
            actual_counts, actual_total = evaluated_triangle_counts()
            adjustment_passes += 1
        if actual_total <= TARGET_TRIANGLES:
            break

    if actual_total > TARGET_TRIANGLES:
        over_budget = {
            name: {"triangles": actual_counts[name], "allocation": targets[name]}
            for name in source_counts if actual_counts[name] > targets[name]
        }
        print("NSX triangle budget diagnostics:", json.dumps({
            "actual_total": actual_total,
            "limit": TARGET_TRIANGLES,
            "over_budget_components": over_budget,
        }, sort_keys=True))
        raise RuntimeError(
            "Final evaluated model exceeds the hard asset ceiling: {} > {}".format(
                actual_total, TARGET_TRIANGLES
            )
        )

    for obj in objects:
        if obj.name not in source_counts:
            continue
        report["objects"][obj.name] = {
            "source_triangles": source_counts[obj.name],
            "planar_triangles": planar_counts[obj.name],
            "allocated_triangles": targets[obj.name],
            "evaluated_triangles": actual_counts[obj.name],
            "component_priority": priorities[obj.name],
            "wheel_component_candidate": wheel_flags[obj.name],
            "texture_sensitive": texture_sensitive[obj.name],
            "multiple_used_materials": material_boundaries[obj.name],
            "source_materials": [
                slot.material.name if slot.material else None
                for slot in obj.material_slots
            ],
            "source_dimensions": [
                round(float(value), 6) for value in obj.dimensions
            ],
            "world_location": [
                round(float(value), 6)
                for value in obj.matrix_world.translation
            ],
        }

    report["source_triangle_count"] = total
    report["target_triangle_limit"] = TARGET_TRIANGLES
    report["evaluated_triangle_count"] = actual_total
    report["budget_adjustment_passes"] = adjustment_passes
    report["reduction_method"] = (
        "component-weighted collapse with 0.25-degree body/detail planar dissolve "
        "and 0.75-degree wheel-part planar dissolve; preserve material, seam, sharp "
        "and UV boundaries; over-budget components are corrected independently; wheel assemblies receive priority 7.0 and a 480-triangle minimum; major body mesh receives priority 3.2 and a 1,400-triangle minimum"
    )


def export_header(objects, depsgraph, bounds, header_path, report):
    minimum, maximum = bounds
    source_width = maximum.x - minimum.x
    source_length = maximum.y - minimum.y
    source_height = maximum.z - minimum.z
    if min(source_width, source_length, source_height) <= 0.0001:
        raise RuntimeError("Source model has invalid dimensions.")
    # Match the official 1991 NSX factory dimensions used by the game.
    scale_x = 1.810 / source_width
    scale_y = 1.170 / source_height
    scale_z = 4.405 / source_length
    center_x = (minimum.x + maximum.x) * 0.5
    center_y = (minimum.y + maximum.y) * 0.5
    groups = {PAINT: [], MATTE: [], GLASS: []}
    pixel_cache = {}
    output_triangles = 0

    for obj in objects:
        if obj.type != "MESH" or obj.hide_render:
            continue
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        matrix = evaluated.matrix_world
        normal_matrix = matrix.to_3x3().inverted().transposed()
        uv_data = mesh.uv_layers.active.data if mesh.uv_layers.active else None

        for triangle in mesh.loop_triangles:
            material = (mesh.materials[triangle.material_index]
                        if triangle.material_index < len(mesh.materials) else None)
            category = classify_material(material)
            base_color = color_from_material(material)
            image = material_image(material)
            for loop_index in triangle.loops:
                loop = mesh.loops[loop_index]
                world = matrix @ mesh.vertices[loop.vertex_index].co
                normal = normal_matrix @ loop.normal
                if normal.length > 0.00001:
                    normal.normalize()
                position = (
                    (world.x - center_x) * scale_x,
                    (world.z - minimum.z) * scale_y,
                    -(world.y - center_y) * scale_z,
                )
                normal_game = (normal.x, normal.z, -normal.y)
                color = base_color
                if image is not None and uv_data is not None:
                    sampled = sample_image(image, uv_data[loop_index].uv, pixel_cache)
                    if sampled is not None:
                        color = sampled
                if category == PAINT:
                    color = convert_paint_to_blue(color)
                groups[category].append((position, normal_game, color))
            output_triangles += 1
        evaluated.to_mesh_clear()

    total_vertices = sum(len(vertices) for vertices in groups.values())
    if total_vertices == 0:
        raise RuntimeError("Conversion produced no vertex data.")
    if total_vertices > 60000:
        raise RuntimeError(
            "Converted model exceeds safe initial budget (60,000 vertices): {}".format(
                total_vertices))

    os.makedirs(os.path.dirname(os.path.abspath(header_path)), exist_ok=True)
    with open(header_path, "w", encoding="utf-8") as output:
        output.write("/* Generated from the supplied NSX Blender master. Do not edit. */\n")
        output.write("#ifndef ARCADRACER_NSX_ASSET_H\n#define ARCADRACER_NSX_ASSET_H\n")
        output.write("typedef struct { float position[3]; float normal[3]; float color[3]; } NsxAssetVertex;\n")
        for category in (PAINT, MATTE, GLASS):
            vertices = groups[category]
            output.write("static const NsxAssetVertex nsx_{}_vertices[] = {{\n".format(category))
            for position, normal, color in vertices:
                position_values = ",".join("{:.6f}f".format(value) for value in position)
                normal_values = ",".join("{:.6f}f".format(value) for value in normal)
                color_values = ",".join("{:.6f}f".format(value) for value in color[:3])
                output.write("{{" + position_values + "},{" + normal_values +
                             "},{" + color_values + "}},\n")
            output.write("};\n")
            output.write("#define NSX_{}_VERTEX_COUNT {}u\n".format(
                category.upper(), len(vertices)))
        output.write("#endif\n")
    if output_triangles > TARGET_TRIANGLES:
        raise RuntimeError(
            "Exported triangle count exceeds the hard asset ceiling: {} > {}".format(
                output_triangles, TARGET_TRIANGLES
            )
        )
    report["output_triangle_count"] = output_triangles
    report["output_vertex_count"] = total_vertices
    report["estimated_runtime_vertex_bytes"] = total_vertices * 36
    report["paint_color_transform"] = "saturated paint texels remapped to cobalt blue (HSV hue 0.605), luminance retained"
    report["texture_bake"] = "packed source image bilinearly sampled into per-corner vertex colors; no runtime image decoder required"
    report["groups"] = {name: len(vertices) for name, vertices in groups.items()}
    report["normalization"] = {
        "source_bounds_min": [round(float(v), 6) for v in minimum],
        "source_bounds_max": [round(float(v), 6) for v in maximum],
        "source_dimensions": [round(float(maximum[i] - minimum[i]), 6) for i in range(3)],
        "target_dimensions_m": {
            "width": 1.810,
            "height": 1.170,
            "length": 4.405,
        },
        "axis_scales": {
            "width": round(scale_x, 7),
            "height": round(scale_y, 7),
            "length": round(scale_z, 7),
        },
        "source_forward_axis": "-Y",
        "game_forward_axis": "+Z",
    }


def render_preview(scene, bounds, output_dir):
    os.makedirs(output_dir, exist_ok=True)
    minimum, maximum = bounds
    # Workbench uses diffuse_color rather than the Principled base-color socket.
    # Mirror the source's simple Principled colors for a useful converted preview.
    for material in bpy.data.materials:
        if classify_material(material) == PAINT:
            material.diffuse_color = (0.025, 0.12, 0.62, 1.0)
        elif material.use_nodes and material.node_tree:
            principled = next((node for node in material.node_tree.nodes
                               if node.type == "BSDF_PRINCIPLED"), None)
            if principled:
                base = principled.inputs.get("Base Color")
                if base is not None and not base.is_linked:
                    material.diffuse_color = base.default_value
    center = (minimum + maximum) * 0.5
    size = maximum - minimum
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x = 960
    scene.render.resolution_y = 720
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.studio_light = "paint.sl"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.display.shading.cavity_type = "BOTH"
    scene.display.shading.background_type = "WORLD"
    if scene.world is None:
        scene.world = bpy.data.worlds.new("NSX Converted Preview World")
    scene.world.color = (0.055, 0.065, 0.085)

    camera_data = bpy.data.cameras.new("NSX Converted Preview Camera")
    camera = bpy.data.objects.new("NSX Converted Preview Camera", camera_data)
    scene.collection.objects.link(camera)
    camera_data.type = "ORTHO"
    camera_data.ortho_scale = max(size.x, size.y, size.z) * 1.42
    scene.camera = camera
    radius = max(size.length * 1.15, 3.0)
    views = [
        ("front_three_quarter", Vector((1.0, -1.0, 0.52))),
        ("rear_three_quarter", Vector((1.0, 1.0, 0.52))),
        ("side", Vector((1.0, 0.0, 0.20))),
    ]
    for name, direction in views:
        camera.location = center + direction.normalized() * radius
        camera.rotation_euler = (center - camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(output_dir, "NSX_3DS_" + name + ".png")
        bpy.ops.render.render(write_still=True)


def main():
    args = parse_args()
    source = os.path.abspath(args.source)
    if not os.path.isfile(source):
        raise FileNotFoundError("NSX Blender master not found: " + source)
    bpy.ops.wm.open_mainfile(filepath=source)
    scene = bpy.context.scene
    objects = list(scene.objects)
    depsgraph = bpy.context.evaluated_depsgraph_get()
    minimum, maximum = world_bounds(objects, depsgraph)
    report = {
        "converter_version": 1,
        "blender_version": bpy.app.version_string,
        "source": source,
        "objects": {},
    }
    cleanup_source_meshes(objects, report)
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    set_decimation(objects, depsgraph, report)
    bpy.context.view_layer.update()
    depsgraph = bpy.context.evaluated_depsgraph_get()
    bounds = world_bounds(objects, depsgraph)
    export_header(objects, depsgraph, bounds, args.header, report)
    render_preview(scene, bounds, args.preview_dir)
    report["preview_files"] = sorted(
        name for name in os.listdir(args.preview_dir) if name.endswith(".png"))
    os.makedirs(os.path.dirname(os.path.abspath(args.report)), exist_ok=True)
    with open(args.report, "w", encoding="utf-8") as output:
        json.dump(report, output, indent=2, sort_keys=True)
    print("NSX conversion complete:", report["output_vertex_count"], "vertices /",
          report["output_triangle_count"], "triangles (limit:", TARGET_TRIANGLES, ")")
    print("Material groups:", report["groups"])
    print("C header:", os.path.abspath(args.header))


if __name__ == "__main__":
    main()
