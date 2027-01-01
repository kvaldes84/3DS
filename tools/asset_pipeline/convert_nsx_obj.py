#!/usr/bin/env python3
"""Convert the supplied 6,541-triangle NSX OBJ using the Blender master as its material library.

The OBJ is the authoritative runtime geometry. The original .blend is opened
read-only to recover its named materials and packed image textures. No source
file is modified, and no polygon reduction is performed.
"""
import argparse
import colorsys
import json
import math
import os
import re
import sys

import bpy
from mathutils import Vector

TARGET_TRIANGLES = 6899
PAINT_NAMES = {"material.011"}
GLASS_NAMES = {"material.006", "material.007", "material.019"}
PAINT, MATTE, GLASS = "paint", "matte", "glass"


def args_parse():
    values = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-obj", required=True)
    parser.add_argument("--source-blend", required=True)
    parser.add_argument("--header", required=True)
    parser.add_argument("--preview-dir", required=True)
    parser.add_argument("--report", required=True)
    return parser.parse_args(values)


def canonical_name(name):
    # Blender appends .001 when imported names collide with existing datablocks.
    match = re.match(r"^(.*)\.(\d{3})$", name)
    return match.group(1) if match else name


def parse_obj_material_usage(path):
    """Read original OBJ material labels and their per-object face usage."""
    objects = []
    current = {"name": "default", "materials": {}, "material_order": []}
    active = None
    with open(path, "r", encoding="utf-8", errors="replace") as stream:
        for line in stream:
            fields = line.strip().split()
            if not fields:
                continue
            if fields[0] in ("o", "g"):
                name = " ".join(fields[1:]).strip() or "default"
                if current["materials"] or current["material_order"]:
                    objects.append(current)
                current = {"name": name, "materials": {}, "material_order": []}
            elif fields[0] == "usemtl":
                active = " ".join(fields[1:]).strip() or "(empty)"
                if active not in current["material_order"]:
                    current["material_order"].append(active)
                current["materials"].setdefault(active, 0)
            elif fields[0] == "f" and active is not None:
                current["materials"][active] += 1
    if current["materials"] or current["material_order"]:
        objects.append(current)
    for item in objects:
        item["face_counts"] = dict(item.pop("materials"))
    return {
        "object_count": len(objects),
        "objects": objects,
        "unique_material_order": list(dict.fromkeys(
            material for item in objects for material in item["material_order"])),
    }


def material_node_graph(material):
    if not material.use_nodes or not material.node_tree:
        return []
    result = []
    for node in material.node_tree.nodes:
        item = {"name": node.name, "type": node.type, "label": node.label}
        if node.type == "TEX_IMAGE":
            item["image"] = node.image.name if node.image else None
            item["image_size"] = list(node.image.size) if node.image else None
        item["inputs"] = [
            {"name": socket.name, "linked": bool(socket.is_linked),
             "default": list(socket.default_value) if hasattr(socket.default_value, "__len__")
                        else (float(socket.default_value) if hasattr(socket, "default_value") else None)}
            for socket in node.inputs if hasattr(socket, "default_value")
        ]
        result.append(item)
    return result

def material_color(material):
    if material is None:
        return (0.42, 0.45, 0.50, 1.0)
    if material.use_nodes and material.node_tree:
        node = next((n for n in material.node_tree.nodes
                     if n.type == "BSDF_PRINCIPLED"), None)
        if node:
            socket = node.inputs.get("Base Color")
            if socket is not None and not socket.is_linked:
                return tuple(float(v) for v in socket.default_value)
    return tuple(float(v) for v in material.diffuse_color)


def material_image(material):
    if material is None or not material.use_nodes or not material.node_tree:
        return None
    node = next((n for n in material.node_tree.nodes
                 if n.type == "BSDF_PRINCIPLED"), None)
    if node is None:
        return None
    socket = node.inputs.get("Base Color")
    if socket is None or not socket.is_linked:
        return None
    for link in socket.links:
        source = link.from_node
        if source.type == "TEX_IMAGE" and source.image and source.image.size[0] > 0:
            return source.image
    return None


def classify(material):
    if material is None:
        return MATTE
    name = canonical_name(material.name).lower()
    if name.startswith("__nsx_source__"):
        name = name[len("__nsx_source__"):]
    if name in GLASS_NAMES or any(x in name for x in ("glass", "window", "windshield", "glazing")):
        return GLASS
    alpha = float(material.diffuse_color[3])
    if material.use_nodes and material.node_tree:
        node = next((n for n in material.node_tree.nodes
                     if n.type == "BSDF_PRINCIPLED"), None)
        if node:
            transmission = node.inputs.get("Transmission Weight")
            if transmission is None:
                transmission = node.inputs.get("Transmission")
            opacity = node.inputs.get("Alpha")
            if (transmission and float(transmission.default_value) > 0.25) or (
                    opacity and float(opacity.default_value) < 0.96):
                return GLASS
    if name in PAINT_NAMES or any(x in name for x in ("carpaint", "body_paint", "paint_body")):
        return PAINT
    return MATTE


def sample_texture(image, uv, cache):
    width, height = int(image.size[0]), int(image.size[1])
    if width <= 0 or height <= 0:
        return None
    if image.name not in cache:
        cache[image.name] = list(image.pixels[:])
    pixels = cache[image.name]
    x = (float(uv[0]) % 1.0) * width - 0.5
    y = (1.0 - (float(uv[1]) % 1.0)) * height - 0.5
    x0, y0 = math.floor(x), math.floor(y)
    tx, ty = x - x0, y - y0

    def texel(px, py):
        index = ((py % height) * width + (px % width)) * 4
        return tuple(float(pixels[index + c]) for c in range(4))

    c00, c10 = texel(x0, y0), texel(x0 + 1, y0)
    c01, c11 = texel(x0, y0 + 1), texel(x0 + 1, y0 + 1)
    return tuple((c00[i] * (1-tx) + c10[i] * tx) * (1-ty) +
                 (c01[i] * (1-tx) + c11[i] * tx) * ty for i in range(4))


def blue_paint(color):
    rgb = [min(1.0, max(0.0, float(v))) for v in color[:3]]
    _, saturation, value = colorsys.rgb_to_hsv(*rgb)
    if saturation < 0.12:
        return (*rgb, float(color[3]) if len(color) > 3 else 1.0)
    return (*colorsys.hsv_to_rgb(0.605, max(0.68, saturation), value),
            float(color[3]) if len(color) > 3 else 1.0)


def world_bounds(objects):
    points = []
    for obj in objects:
        points.extend(obj.matrix_world @ Vector(c) for c in obj.bound_box)
    if not points:
        raise RuntimeError("OBJ import produced no mesh geometry.")
    lo = Vector(tuple(min(p[i] for p in points) for i in range(3)))
    hi = Vector(tuple(max(p[i] for p in points) for i in range(3)))
    return lo, hi


def restore_source_materials(objects, source_materials, report):
    mapping, unmatched = {}, []
    for obj in objects:
        for slot in obj.material_slots:
            imported = slot.material
            if imported is None:
                continue
            raw = imported.name
            base = canonical_name(raw)
            source = source_materials.get(raw.lower()) or source_materials.get(base.lower())
            if source is not None:
                slot.material = source
                mapping[raw] = source.name[len("__NSX_SOURCE__"):] if source.name.startswith("__NSX_SOURCE__") else source.name
            else:
                unmatched.append({"object": obj.name, "material": raw})
    report["material_mapping"] = mapping
    report["unmatched_material_slots"] = unmatched
    report["source_materials_available"] = sorted(source_materials)
    report["material_mapping_coverage"] = (
        len(mapping) / max(1, len(set(mapping) | {x["material"] for x in unmatched}))
    )
    if not any(classify(slot.material) == PAINT
               for obj in objects for slot in obj.material_slots):
        raise RuntimeError("No OBJ material mapped to the NSX body-paint material.")
    if not any(classify(slot.material) == GLASS
               for obj in objects for slot in obj.material_slots):
        raise RuntimeError("No OBJ material mapped to an NSX glass material.")

    # The source materials were temporarily renamed before OBJ import so the
    # importer could create materials with the OBJ's exact original labels.
    # All imported slots now point at the authoritative source materials.
    for material in list(bpy.data.materials):
        if not material.name.startswith("__NSX_SOURCE__") and material.users == 0:
            bpy.data.materials.remove(material)
    for original_name, material in source_materials.items():
        material.name = original_name
    report["source_material_names_restored"] = True


def export_mesh(objects, bounds, header_path, report):
    lo, hi = bounds
    dims = hi - lo
    width, length, height = float(dims.x), float(dims.y), float(dims.z)
    if min(width, length, height) <= 0.0001:
        raise RuntimeError("Imported OBJ has invalid dimensions.")
    sx, sy, sz = 1.810 / width, 1.170 / height, 4.405 / length
    center_x, center_y = (lo.x + hi.x) * 0.5, (lo.y + hi.y) * 0.5
    groups = {PAINT: [], MATTE: [], GLASS: []}
    cache, tri_total = {}, 0
    material_triangles = {}

    for obj in objects:
        evaluated = obj.evaluated_get(bpy.context.evaluated_depsgraph_get())
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        matrix = evaluated.matrix_world
        normal_matrix = matrix.to_3x3().inverted().transposed()
        uv_data = mesh.uv_layers.active.data if mesh.uv_layers.active else None
        for tri in mesh.loop_triangles:
            material = (mesh.materials[tri.material_index]
                        if tri.material_index < len(mesh.materials) else None)
            category = classify(material)
            base = material_color(material)
            image = material_image(material)
            material_name = material.name if material else "(none)"
            material_triangles[material_name] = material_triangles.get(material_name, 0) + 1
            for loop_index in tri.loops:
                loop = mesh.loops[loop_index]
                world = matrix @ mesh.vertices[loop.vertex_index].co
                normal = normal_matrix @ loop.normal
                if normal.length > 0.00001:
                    normal.normalize()
                position = ((world.x - center_x) * sx,
                            (world.z - lo.z) * sy,
                            -(world.y - center_y) * sz)
                game_normal = (normal.x, normal.z, -normal.y)
                color = base
                if image is not None and uv_data is not None:
                    sampled = sample_texture(image, uv_data[loop_index].uv, cache)
                    if sampled is not None:
                        color = sampled
                if category == PAINT:
                    color = blue_paint(color)
                elif category == GLASS:
                    # Preserve source glass tint while keeping it visibly darker
                    # than body paint in the renderer's opaque vertex-color path.
                    color = (color[0] * 0.48, color[1] * 0.62,
                             min(1.0, color[2] * 0.82), color[3])
                groups[category].append((position, game_normal, color))
            tri_total += 1
        evaluated.to_mesh_clear()

    if tri_total > TARGET_TRIANGLES:
        raise RuntimeError("OBJ exceeds hard triangle ceiling: {} > {}".format(
            tri_total, TARGET_TRIANGLES))
    vertex_total = sum(len(v) for v in groups.values())
    if vertex_total != tri_total * 3:
        raise RuntimeError("Exported vertex count does not equal triangle count × 3.")
    if len(groups[PAINT]) < 3000 or len(groups[GLASS]) < 30:
        raise RuntimeError("Material grouping is incomplete: {}".format(
            {k: len(v)//3 for k, v in groups.items()}))

    os.makedirs(os.path.dirname(os.path.abspath(header_path)), exist_ok=True)
    with open(header_path, "w", encoding="utf-8") as out:
        out.write("/* Generated from supplied low-poly NSX OBJ; do not edit. */\n")
        out.write("#ifndef ARCADRACER_NSX_ASSET_H\n#define ARCADRACER_NSX_ASSET_H\n")
        out.write("typedef struct { float position[3]; float normal[3]; float color[3]; } NsxAssetVertex;\n")
        for category in (PAINT, MATTE, GLASS):
            vertices = groups[category]
            out.write("static const NsxAssetVertex nsx_{}_vertices[] = {{\n".format(category))
            for p, n, c in vertices:
                pv = ",".join("{:.6f}f".format(v) for v in p)
                nv = ",".join("{:.6f}f".format(v) for v in n)
                cv = ",".join("{:.6f}f".format(v) for v in c[:3])
                out.write("{{" + pv + "},{" + nv + "},{" + cv + "}},\n")
            out.write("};\n#define NSX_{}_VERTEX_COUNT {}u\n".format(
                category.upper(), len(vertices)))
        out.write("#endif\n")

    report.update({
        "source_triangle_count": tri_total,
        "output_triangle_count": tri_total,
        "output_vertex_count": vertex_total,
        "estimated_runtime_vertex_bytes": vertex_total * 36,
        "target_triangle_limit": TARGET_TRIANGLES,
        "triangle_headroom": TARGET_TRIANGLES - tri_total,
        "material_triangle_counts": material_triangles,
        "groups": {k: len(v)//3 for k, v in groups.items()},
        "normalization": {
            "source_dimensions": [round(v, 6) for v in (width, height, length)],
            "target_dimensions_m": {"width": 1.810, "height": 1.170, "length": 4.405},
            "source_forward_axis": "-Y",
            "game_forward_axis": "+Z",
            "scale": [round(sx, 7), round(sy, 7), round(sz, 7)]
        },
        "texture_bake": "source Blender material image sampled per OBJ UV corner into vertex colors",
        "geometry_reduction": "none; supplied OBJ already satisfies 6,899-triangle ceiling"
    })
    return groups


def render_preview(objects, bounds, out_dir):
    os.makedirs(out_dir, exist_ok=True)
    lo, hi = bounds
    center, size = (lo + hi) * 0.5, hi - lo
    scene = bpy.context.scene
    # Preview the actual imported OBJ with source material colors.
    for obj in bpy.context.scene.objects:
        if obj.type == "MESH" and obj not in objects:
            obj.hide_render = True
    for mat in bpy.data.materials:
        if classify(mat) == PAINT:
            mat.diffuse_color = (0.025, 0.12, 0.62, 1.0)
        elif classify(mat) == GLASS:
            mat.diffuse_color = (0.055, 0.16, 0.30, 1.0)
        else:
            mat.diffuse_color = material_color(mat)
    scene.render.engine = "BLENDER_WORKBENCH"
    scene.render.resolution_x, scene.render.resolution_y = 960, 720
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
        scene.world = bpy.data.worlds.new("NSX OBJ Preview World")
    scene.world.color = (0.055, 0.065, 0.085)
    cam_data = bpy.data.cameras.new("NSX OBJ Preview Camera")
    camera = bpy.data.objects.new("NSX OBJ Preview Camera", cam_data)
    scene.collection.objects.link(camera)
    cam_data.type = "ORTHO"
    cam_data.ortho_scale = max(size.x, size.y, size.z) * 1.42
    scene.camera = camera
    radius = max(size.length * 1.15, 3.0)
    for name, direction in (
        ("front_three_quarter", Vector((1, -1, 0.52))),
        ("rear_three_quarter", Vector((1, 1, 0.52))),
        ("side", Vector((1, 0, 0.20))),
    ):
        camera.location = center + direction.normalized() * radius
        camera.rotation_euler = (center-camera.location).to_track_quat("-Z", "Y").to_euler()
        scene.render.filepath = os.path.join(out_dir, "NSX_3DS_" + name + ".png")
        bpy.ops.render.render(write_still=True)


def main():
    args = args_parse()
    obj_path, blend_path = map(os.path.abspath, (args.source_obj, args.source_blend))
    for path in (obj_path, blend_path):
        if not os.path.isfile(path):
            raise FileNotFoundError(path)
    with open(obj_path, "rb") as stream:
        if b"git-lfs.github.com/spec" in stream.read(256):
            raise RuntimeError("Low-poly OBJ is an LFS pointer, not the downloaded source object.")

    bpy.ops.wm.open_mainfile(filepath=blend_path)
    source_materials = {mat.name.lower(): mat for mat in bpy.data.materials}
    # Avoid Blender's .001/.002 collision renaming during OBJ import. Keep
    # the original names as dictionary keys, then restore them after remapping.
    for material in source_materials.values():
        material.name = "__NSX_SOURCE__" + material.name
    source_meshes = [o for o in bpy.context.scene.objects if o.type == "MESH"]
    for obj in source_meshes:
        obj.hide_render = True
    before = set(bpy.context.scene.objects)
    bpy.ops.wm.obj_import(filepath=obj_path)
    objects = [o for o in bpy.context.scene.objects
               if o.type == "MESH" and o not in before]
    if not objects:
        raise RuntimeError("OBJ import produced no new mesh objects.")

    report = {
        "converter_version": 1,
        "blender_version": bpy.app.version_string,
        "source_obj": obj_path,
        "material_library": blend_path,
        "imported_object_count": len(objects),
        "imported_uv_mesh_count": sum(1 for o in objects if o.data.uv_layers),
        "source_material_count": len(source_materials),
    }
    imported_names = sorted({slot.material.name for obj in objects for slot in obj.material_slots if slot.material})
    obj_material_usage = parse_obj_material_usage(obj_path)
    report["diagnostic_material_inventory"] = {
        "obj_material_names": imported_names,
        "obj_source_usage": obj_material_usage,
        "blender_material_names": sorted(mat.name for mat in bpy.data.materials
                                         if mat.name.lower() in source_materials),
        "packed_images": [
            {"name": image.name, "size": list(image.size),
             "packed": bool(image.packed_file), "filepath": image.filepath,
             "users": image.users}
            for image in bpy.data.images
        ],
        "blend_material_details": [
            {"name": mat.name, "diffuse_color": list(mat.diffuse_color),
             "image": material_image(mat).name if material_image(mat) else None,
             "image_size": list(material_image(mat).size) if material_image(mat) else None,
             "node_graph": material_node_graph(mat)}
            for mat in bpy.data.materials if mat.name.lower() in source_materials
        ],
        "obj_slot_usage": [
            {"object": obj.name, "slots": [
                {"name": slot.material.name if slot.material else None,
                 "triangles": sum(1 for poly in obj.data.polygons
                                  if poly.material_index == index)}
                for index, slot in enumerate(obj.material_slots)
            ]}
            for obj in objects
        ],
    }
    print("NSX MATERIAL DIAGNOSTICS:", json.dumps(report["diagnostic_material_inventory"], sort_keys=True))
    restore_source_materials(objects, source_materials, report)
    bounds = world_bounds(objects)
    report["source_bounds_min"] = [round(float(v), 6) for v in bounds[0]]
    report["source_bounds_max"] = [round(float(v), 6) for v in bounds[1]]
    report["source_dimensions_xyz"] = [round(float(v), 6) for v in (bounds[1]-bounds[0])]
    groups = export_mesh(objects, bounds, args.header, report)
    render_preview(objects, bounds, args.preview_dir)
    report["preview_files"] = sorted(
        f for f in os.listdir(args.preview_dir) if f.endswith(".png"))
    report["source_material_usage"] = {
        category: sorted({slot.material.name for obj in objects
                          for slot in obj.material_slots if slot.material and
                          classify(slot.material) == category})
        for category in (PAINT, MATTE, GLASS)
    }
    os.makedirs(os.path.dirname(os.path.abspath(args.report)), exist_ok=True)
    with open(args.report, "w", encoding="utf-8") as stream:
        json.dump(report, stream, indent=2, sort_keys=True)
    print("NSX OBJ conversion:", report["output_triangle_count"], "triangles /",
          report["output_vertex_count"], "vertices")
    print("Material groups:", {k: len(v)//3 for k, v in groups.items()})
    print("Unmatched material slots:", len(report["unmatched_material_slots"]))
    print("Generated:", os.path.abspath(args.header))


if __name__ == "__main__":
    main()
