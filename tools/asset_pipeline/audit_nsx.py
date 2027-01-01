#!/usr/bin/env python3
"""Read-only audit of supplied NSX source formats using Blender."""
import argparse
import json
import os
import sys
import traceback

import bpy
from mathutils import Vector


def parse_args():
    values = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-dir", required=True)
    parser.add_argument("--output", required=True)
    return parser.parse_args(values)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def rounded(values):
    return [round(float(value), 6) for value in values]


def bounds_for_objects(objects):
    points = []
    for obj in objects:
        if obj.type == "MESH":
            points.extend(obj.matrix_world @ Vector(corner) for corner in obj.bound_box)
    if not points:
        return None
    return {
        "min": rounded(min(p[i] for p in points) for i in range(3)),
        "max": rounded(max(p[i] for p in points) for i in range(3)),
        "size": rounded(max(p[i] for p in points) - min(p[i] for p in points)
                        for i in range(3)),
    }


def material_report(material):
    item = {
        "name": material.name,
        "diffuse_color": rounded(material.diffuse_color),
        "roughness": round(float(material.roughness), 5),
        "metallic": round(float(material.metallic), 5),
        "use_nodes": bool(material.use_nodes),
        "images": [],
        "principled": {},
    }
    if not material.use_nodes or material.node_tree is None:
        return item
    for node in material.node_tree.nodes:
        if node.type == "TEX_IMAGE" and node.image:
            image = node.image
            item["images"].append({
                "name": image.name,
                "width": int(image.size[0]),
                "height": int(image.size[1]),
                "packed": image.packed_file is not None,
            })
        elif node.type == "BSDF_PRINCIPLED":
            for key in ("Base Color", "Metallic", "Roughness", "Alpha",
                        "Transmission Weight", "Coat Weight"):
                socket = node.inputs.get(key)
                if socket is not None and not socket.is_linked:
                    value = socket.default_value
                    if hasattr(value, "__len__"):
                        value = rounded(value)
                    else:
                        value = round(float(value), 5)
                    item["principled"][key] = value
    return item


def inspect_scene(label, filepath):
    result = {
        "label": label,
        "file": os.path.basename(filepath),
        "file_size_bytes": os.path.getsize(filepath),
        "load_success": False,
    }
    try:
        if label == "BLEND":
            bpy.ops.wm.open_mainfile(filepath=filepath)
        else:
            reset_scene()
            if label == "GLB":
                bpy.ops.import_scene.gltf(filepath=filepath)
            elif label == "FBX":
                bpy.ops.import_scene.fbx(filepath=filepath)
            elif label == "OBJ":
                if hasattr(bpy.ops.wm, "obj_import"):
                    bpy.ops.wm.obj_import(filepath=filepath)
                else:
                    bpy.ops.import_scene.obj(filepath=filepath)
            else:
                raise RuntimeError("Unsupported source format")

        objects = list(bpy.context.scene.objects)
        mesh_objects = [obj for obj in objects if obj.type == "MESH"]
        total_vertices = sum(len(obj.data.vertices) for obj in mesh_objects)
        total_polygons = sum(len(obj.data.polygons) for obj in mesh_objects)
        total_triangles = 0
        for obj in mesh_objects:
            obj.data.calc_loop_triangles()
            total_triangles += len(obj.data.loop_triangles)

        materials = [material_report(mat) for mat in bpy.data.materials]
        images = [{
            "name": image.name,
            "filepath": image.filepath,
            "packed": image.packed_file is not None,
            "width": int(image.size[0]),
            "height": int(image.size[1]),
        } for image in bpy.data.images]

        object_rows = []
        for obj in objects:
            row = {
                "name": obj.name,
                "type": obj.type,
                "parent": obj.parent.name if obj.parent else None,
                "location": rounded(obj.matrix_world.translation),
                "rotation_euler": rounded(obj.rotation_euler),
                "scale": rounded(obj.scale),
                "dimensions": rounded(obj.dimensions),
                "vertex_count": None,
                "polygon_count": None,
                "triangle_count": None,
                "uv_layers": [],
                "material_slots": [],
                "material_triangle_counts": {},
                "modifier_types": [mod.type for mod in obj.modifiers],
            }
            if obj.type == "MESH":
                mesh = obj.data
                mesh.calc_loop_triangles()
                row["vertex_count"] = len(mesh.vertices)
                row["polygon_count"] = len(mesh.polygons)
                row["triangle_count"] = len(mesh.loop_triangles)
                row["uv_layers"] = [layer.name for layer in mesh.uv_layers]
                row["material_slots"] = [
                    slot.material.name if slot.material else None
                    for slot in obj.material_slots
                ]
                counts = {}
                for polygon in mesh.polygons:
                    index = polygon.material_index
                    material_name = (obj.material_slots[index].material.name
                                     if index < len(obj.material_slots) and
                                     obj.material_slots[index].material else "NONE")
                    counts[material_name] = counts.get(material_name, 0) + max(
                        1, len(polygon.vertices) - 2)
                row["material_triangle_counts"] = counts
            object_rows.append(row)

        result.update({
            "load_success": True,
            "object_count": len(objects),
            "mesh_object_count": len(mesh_objects),
            "vertex_count": total_vertices,
            "polygon_count": total_polygons,
            "triangle_count": total_triangles,
            "bounds": bounds_for_objects(objects),
            "materials": materials,
            "images": images,
            "objects": object_rows,
            "armature_count": sum(1 for obj in objects if obj.type == "ARMATURE"),
            "action_names": sorted(action.name for action in bpy.data.actions),
        })
    except Exception as exc:
        result["error"] = str(exc)
        result["traceback"] = traceback.format_exc(limit=8)
    return result


def main():
    args = parse_args()
    source_dir = os.path.abspath(args.source_dir)
    files = [
        ("BLEND", os.path.join(source_dir, "nsx.blend")),
        ("GLB", os.path.join(source_dir, ".glb.glb")),
        ("FBX", os.path.join(source_dir, "fbx.fbx")),
        ("OBJ", os.path.join(source_dir, "obj.obj")),
    ]
    report = {
        "audit_version": 2,
        "blender_version": bpy.app.version_string,
        "source_directory": source_dir,
        "formats": [],
        "missing_files": [],
    }
    for label, filepath in files:
        if not os.path.isfile(filepath):
            report["missing_files"].append(os.path.basename(filepath))
            continue
        report["formats"].append(inspect_scene(label, filepath))

    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    with open(args.output, "w", encoding="utf-8") as output:
        json.dump(report, output, indent=2, sort_keys=True)
    print("NSX source audit written to:", args.output)
    for item in report["formats"]:
        print("{}: loaded={}, meshes={}, vertices={}, triangles={}".format(
            item["label"], item["load_success"],
            item.get("mesh_object_count", 0), item.get("vertex_count", 0),
            item.get("triangle_count", 0)))
        if item.get("error"):
            print("  ERROR:", item["error"])
    if report["missing_files"]:
        print("Missing source files:", ", ".join(report["missing_files"]))


if __name__ == "__main__":
    main()
