#!/usr/bin/env python3
"""Read-only audit of the supplied NSX source formats using Blender.

Run:
  blender --background --python tools/asset_pipeline/audit_nsx.py -- \
    --source-dir assets/source/vehicles/nsx \
    --output build/audit/nsx-source-audit.json
"""
import argparse
import json
import os
import sys
import traceback

import bpy
from mathutils import Vector


def parse_args():
    args = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--source-dir", required=True)
    parser.add_argument("--output", required=True)
    return parser.parse_args(args)


def reset_scene():
    bpy.ops.wm.read_factory_settings(use_empty=True)


def bounds_for_objects(objects):
    points = []
    for obj in objects:
        if obj.type != "MESH":
            continue
        try:
            points.extend(obj.matrix_world @ Vector(corner) for corner in obj.bound_box)
        except Exception:
            pass
    if not points:
        return None
    return {
        "min": [round(min(p[i] for p in points), 6) for i in range(3)],
        "max": [round(max(p[i] for p in points), 6) for i in range(3)],
        "size": [round(max(p[i] for p in points) - min(p[i] for p in points), 6)
                 for i in range(3)],
    }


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

        materials = {}
        for mat in bpy.data.materials:
            materials[mat.name] = {
                "uses_nodes": bool(mat.use_nodes),
                "diffuse_color": [round(float(v), 5) for v in mat.diffuse_color],
            }

        images = []
        for image in bpy.data.images:
            images.append({
                "name": image.name,
                "filepath": image.filepath,
                "packed": image.packed_file is not None,
                "width": int(image.size[0]),
                "height": int(image.size[1]),
            })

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
            "objects": [{
                "name": obj.name,
                "type": obj.type,
                "parent": obj.parent.name if obj.parent else None,
                "dimensions": [round(float(v), 6) for v in obj.dimensions],
                "vertex_count": len(obj.data.vertices) if obj.type == "MESH" else None,
                "polygon_count": len(obj.data.polygons) if obj.type == "MESH" else None,
                "material_slots": [
                    slot.material.name if slot.material else None
                    for slot in obj.material_slots
                ],
                "modifier_types": [mod.type for mod in obj.modifiers],
            } for obj in objects],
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
        "audit_version": 1,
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
            item.get("mesh_object_count", 0),
            item.get("vertex_count", 0),
            item.get("triangle_count", 0),
        ))
        if item.get("error"):
            print("  ERROR:", item["error"])

    if report["missing_files"]:
        print("Missing source files:", ", ".join(report["missing_files"]))


if __name__ == "__main__":
    main()
