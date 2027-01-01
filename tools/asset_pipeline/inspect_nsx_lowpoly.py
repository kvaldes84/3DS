#!/usr/bin/env python3
"""Inspect and render the candidate low-poly NSX OBJ without modifying source assets."""
import argparse, json, os, sys
import bpy
from mathutils import Vector

def main():
    argsv = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--source", required=True)
    parser.add_argument("--output-dir", required=True)
    args = parser.parse_args(argsv)
    source, out = os.path.abspath(args.source), os.path.abspath(args.output_dir)
    os.makedirs(out, exist_ok=True)
    if not os.path.isfile(source):
        raise FileNotFoundError(source)
    with open(source, "rb") as f:
        if b"git-lfs.github.com/spec" in f.read(256):
            raise RuntimeError("OBJ is still an LFS pointer; checkout did not download the object.")
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.wm.obj_import(filepath=source)
    scene = bpy.context.scene
    objects = [o for o in scene.objects if o.type == "MESH"]
    if not objects:
        raise RuntimeError("OBJ import produced no mesh objects.")
    depsgraph = bpy.context.evaluated_depsgraph_get()
    rows, points, mats = [], [], set()
    triangles = vertices = 0
    for obj in objects:
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        count = len(mesh.loop_triangles)
        triangles += count
        vertices += len(mesh.vertices)
        mats.update(m.name for m in mesh.materials if m)
        points.extend(obj.matrix_world @ Vector(c) for c in obj.bound_box)
        rows.append({"name":obj.name,"triangles":count,"vertices":len(mesh.vertices),
          "materials":[m.name if m else None for m in mesh.materials],
          "dimensions":[round(float(v),6) for v in obj.dimensions]})
        evaluated.to_mesh_clear()
    lo = Vector(tuple(min(p[i] for p in points) for i in range(3)))
    hi = Vector(tuple(max(p[i] for p in points) for i in range(3)))
    size, center = hi-lo, (hi+lo)*0.5
    report = {"source":os.path.basename(source),"file_bytes":os.path.getsize(source),
      "mesh_object_count":len(objects),"triangle_count":triangles,"vertex_count":vertices,
      "material_count":len(mats),"materials":sorted(mats),
      "bounds_min":[round(float(v),6) for v in lo],"bounds_max":[round(float(v),6) for v in hi],
      "dimensions":[round(float(v),6) for v in size],"objects":rows,
      "target_triangle_ceiling":6899,"within_triangle_ceiling":triangles<=6899}
    with open(os.path.join(out,"nsx-lowpoly-audit.json"),"w") as f:
        json.dump(report,f,indent=2)
    scene.render.engine="BLENDER_WORKBENCH"
    scene.render.resolution_x,scene.render.resolution_y=1200,900
    scene.render.image_settings.file_format="PNG"
    scene.display.shading.light="STUDIO"
    scene.display.shading.studio_light="paint.sl"
    scene.display.shading.color_type="MATERIAL"
    scene.display.shading.show_shadows=True
    scene.display.shading.show_cavity=True
    scene.display.shading.cavity_type="BOTH"
    scene.display.shading.curvature_ridge_factor=1.2
    scene.display.shading.curvature_valley_factor=0.8
    scene.display.shading.background_type="WORLD"
    if scene.world is None: scene.world=bpy.data.worlds.new("NSX Lowpoly Preview World")
    scene.world.color=(0.055,0.065,0.085)
    camdata=bpy.data.cameras.new("NSX Lowpoly Inspection Camera")
    cam=bpy.data.objects.new("NSX Lowpoly Inspection Camera",camdata)
    scene.collection.objects.link(cam)
    camdata.type="ORTHO"
    camdata.ortho_scale=max(size.x,size.y,size.z)*1.45
    scene.camera=cam
    views=[("front_three_quarter",Vector((1,1,.48))),("rear_three_quarter",Vector((1,-1,.48))),
      ("front",Vector((0,1,.18))),("side",Vector((1,0,.18))),("top",Vector((0,0,1)))]
    radius=max(size.length*1.35,3.0)
    for name,direction in views:
        cam.location=center+direction.normalized()*radius
        cam.rotation_euler=(center-cam.location).to_track_quat("-Z","Y").to_euler()
        scene.render.filepath=os.path.join(out,"NSX_lowpoly_"+name+".png")
        bpy.ops.render.render(write_still=True)
    print("NSX LOWPOLY AUDIT:",json.dumps(report,sort_keys=True))

if __name__=="__main__": main()
