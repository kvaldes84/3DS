#!/usr/bin/env python3
"""Generate the editable 1991 NSX Blender source, glTF export, and Citro3D C mesh.

Run:
  blender --background --factory-startup --python tools/blender/build_nsx.py -- \
    --output-dir build/assets --header source/nsx_asset.h

Vehicle coordinates in game space: X=left/right, Y=up, Z=forward.
Blender uses Z-up and Y-forward; conversion is performed when writing the C mesh.
"""
import argparse
import math
import os
import sys
from pathlib import Path

import bpy
from mathutils import Vector

MATERIAL_PAINT = 0
MATERIAL_GLASS = 1
MATERIAL_MATTE = 2

def args_after_separator():
    values = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    parser = argparse.ArgumentParser()
    parser.add_argument("--output-dir", default="build/assets")
    parser.add_argument("--header", default="source/nsx_asset.h")
    return parser.parse_args(values)

def clear_scene():
    bpy.ops.object.select_all(action="SELECT")
    bpy.ops.object.delete(use_global=False)
    for datablocks in (bpy.data.meshes, bpy.data.curves, bpy.data.materials):
        for block in list(datablocks):
            if block.users == 0:
                datablocks.remove(block)

def material(name, color, metallic=0.0, roughness=0.5):
    mat = bpy.data.materials.new(name)
    mat.diffuse_color = (*color, 1.0)
    mat.use_nodes = True
    bsdf = mat.node_tree.nodes.get("Principled BSDF")
    bsdf.inputs["Base Color"].default_value = (*color, 1.0)
    bsdf.inputs["Metallic"].default_value = metallic
    bsdf.inputs["Roughness"].default_value = roughness
    return mat

def game_to_blender(p):
    x, y, z = p
    return (x, z, y)

def make_mesh(name, vertices, faces, mat, smooth=True):
    mesh = bpy.data.meshes.new(name + "Mesh")
    mesh.from_pydata(vertices, [], faces)
    mesh.materials.append(mat)
    mesh.update()
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.collection.objects.link(obj)
    for poly in mesh.polygons:
        poly.use_smooth = smooth
    return obj

def apply_modifier(obj, modifier):
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.modifier_apply(modifier=modifier.name)

def add_bevel(obj, width=0.02, segments=3):
    mod = obj.modifiers.new("Manufactured edge radii", "BEVEL")
    mod.width = width
    mod.segments = segments
    mod.limit_method = "ANGLE"
    apply_modifier(obj, mod)
    normal = obj.modifiers.new("Weighted panel normals", "WEIGHTED_NORMAL")
    normal.keep_sharp = True
    normal.weight = 35
    apply_modifier(obj, normal)

def loft_body(paint):
    # Dimensioned longitudinal stations for the 4.405 m NA1 body.
    # Catmull-Rom interpolation creates continuous fender/hood/deck curvature.
    stations = [
        ( 2.2025, .70, .20, .29, .38, .39),
        ( 2.02,   .78, .20, .31, .46, .43),
        ( 1.72,   .84, .20, .34, .52, .46),
        ( 1.36,   .89, .20, .35, .56, .47),
        ( 0.98,   .89, .20, .35, .55, .49),
        ( 0.55,   .86, .20, .34, .53, .50),
        ( 0.10,   .86, .20, .34, .54, .51),
        (-0.38,   .88, .20, .35, .56, .52),
        (-0.82,   .90, .20, .36, .58, .53),
        (-1.25,   .905,.20, .36, .58, .53),
        (-1.66,   .87, .20, .34, .54, .49),
        (-1.98,   .80, .20, .31, .47, .44),
        (-2.2025, .69, .20, .27, .39, .38),
    ]

    def catmull(p0, p1, p2, p3, t):
        t2, t3 = t*t, t*t*t
        return .5 * ((2*p1) + (-p0+p2)*t +
                     (2*p0-5*p1+4*p2-p3)*t2 +
                     (-p0+3*p1-3*p2+p3)*t3)

    dense = []
    for i in range(len(stations)-1):
        p0 = stations[max(0, i-1)]
        p1 = stations[i]
        p2 = stations[i+1]
        p3 = stations[min(len(stations)-1, i+2)]
        for step in range(2):
            t = step * .5
            values = [p1[0] + (p2[0]-p1[0])*t]
            values.extend(catmull(p0[k],p1[k],p2[k],p3[k],t) for k in range(1,6))
            values[1] = max(.60, values[1])
            dense.append(tuple(values))
    dense.append(stations[-1])
    stations = dense

    # Closed cross-section: undertray, sill, shoulder, hood/deck crown.
    ring = [
        (0.00, 0.00), (.68, 0.00), (.92, .18), (1.00, .48),
        (.94, .78), (.72, .93), (0.00, 1.02),
        (-.72, .93), (-.94, .78), (-1.00, .48),
        (-.92, .18), (-.68, 0.00),
    ]
    verts = []
    for zlong, width, floor, sill, shoulder, crown in stations:
        for xfactor, hfactor in ring:
            if hfactor == 0.0:
                height = floor
            elif hfactor < .18:
                height = floor + (sill - floor) * (hfactor / .18)
            elif hfactor < .78:
                height = sill + (shoulder - sill) * ((hfactor - .18) / .60)
            else:
                height = shoulder + (crown - shoulder) * ((hfactor - .78) / .24)
            verts.append((xfactor * width, zlong, height))
    faces = []
    n = len(ring)
    for s in range(len(stations) - 1):
        for j in range(n):
            a = s*n+j
            b = s*n+(j+1)%n
            c = (s+1)*n+(j+1)%n
            d = (s+1)*n+j
            faces.append((a,b,c,d))
    faces.append(tuple(range(n-1,-1,-1)))
    faces.append(tuple((len(stations)-1)*n+j for j in range(n)))
    body = make_mesh("NSX_BODY_PAINT", verts, faces, paint)
    # True wheel-arch cutouts follow the factory tire radii closely.
    for axle_z, center_height, arch_radius in (
        (1.265, .293, .335), (-1.265, .316, .355)
    ):
        bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=arch_radius, depth=2.5,
            location=(0, axle_z, center_height), rotation=(0, math.pi/2, 0))
        cutter = bpy.context.object
        cutter.name = "temporary wheel arch cutter"
        mod = body.modifiers.new("Wheel arch opening", "BOOLEAN")
        mod.operation = "DIFFERENCE"
        mod.solver = "EXACT"
        mod.object = cutter
        apply_modifier(body, mod)
        bpy.data.objects.remove(cutter, do_unlink=True)
    add_bevel(body, .010, 2)
    return body

def add_curve_mesh(name, points, mat, bevel, cyclic=False):
    curve = bpy.data.curves.new(name + "Curve", "CURVE")
    curve.dimensions = "3D"
    curve.resolution_u = 1
    curve.bevel_depth = bevel
    curve.bevel_resolution = 1
    spline = curve.splines.new("POLY")
    spline.resolution_u = 1
    spline.points.add(len(points)-1)
    for point, co in zip(spline.points, points):
        point.co = (*co, 1.0)
    spline.use_cyclic_u = cyclic
    obj = bpy.data.objects.new(name, curve)
    bpy.context.collection.objects.link(obj)
    obj.data.materials.append(mat)
    bpy.ops.object.select_all(action="DESELECT")
    obj.select_set(True)
    bpy.context.view_layer.objects.active = obj
    bpy.ops.object.convert(target="MESH")
    obj = bpy.context.object
    obj.select_set(False)
    for p in obj.data.polygons:
        p.use_smooth = True
    return obj

def add_panel(name, points, mat):
    verts = [game_to_blender(p) for p in points]
    return make_mesh(name, verts, [tuple(range(len(verts)))], mat, smooth=False)

def add_panel_blender(name, points, mat):
    return make_mesh(name, points, [tuple(range(len(points)))], mat, smooth=False)

def add_box(name, location, dimensions, mat, bevel=.015):
    bpy.ops.mesh.primitive_cube_add(size=1, location=location)
    obj = bpy.context.object
    obj.name = name
    obj.dimensions = dimensions
    bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
    obj.data.materials.append(mat)
    if bevel:
        add_bevel(obj, bevel, 1)
    return obj

def add_wheel(label, x, zlong, radius, tire_width, center_height, tire, alloy, dark):
    # Separate wheel objects and origins are preserved in the .blend for later rotation.
    center = (x, zlong, center_height)
    wheel_components = []
    bpy.ops.mesh.primitive_torus_add(major_segments=17, minor_segments=6,
        location=center, major_radius=radius-tire_width*.5, minor_radius=tire_width*.5,
        rotation=(0, math.pi/2, 0))
    tyre = bpy.context.object
    tyre.name = "WHEEL_" + label + "_TIRE"
    tyre.data.materials.append(tire)
    wheel_components.append(tyre)
    for p in tyre.data.polygons: p.use_smooth = True

    bpy.ops.mesh.primitive_cylinder_add(vertices=12, radius=radius*.68,
        depth=.065, location=center, rotation=(0, math.pi/2, 0))
    rim = bpy.context.object
    rim.name = "WHEEL_" + label + "_RIM"
    rim.data.materials.append(alloy)
    add_bevel(rim, .008, 2)
    wheel_components.append(rim)

    # Five broad spokes, built as separate geometry around the wheel axis.
    for i in range(5):
        angle = i * math.tau / 5.0
        r0, r1 = radius*.13, radius*.60
        p0 = (x + (0.043 if x > 0 else -0.043),
              zlong + math.sin(angle)*r0,
              center_height + math.cos(angle)*r0)
        p1 = (x + (0.043 if x > 0 else -0.043),
              zlong + math.sin(angle)*r1,
              center_height + math.cos(angle)*r1)
        # Narrow tapered spoke extruded across the wheel face.
        width = radius*.11
        tangent = (math.cos(angle)*width, -math.sin(angle)*width)
        pts = [
            (p0[0], p0[1]+tangent[0], p0[2]+tangent[1]),
            (p1[0], p1[1]+tangent[0], p1[2]+tangent[1]),
            (p1[0], p1[1]-tangent[0], p1[2]-tangent[1]),
            (p0[0], p0[1]-tangent[0], p0[2]-tangent[1]),
        ]
        spoke = add_panel_blender("WHEEL_" + label + "_SPOKE_" + str(i), pts, alloy)
        wheel_components.append(spoke)
    hub = add_box("WHEEL_" + label + "_HUB",
        (x + (0.048 if x > 0 else -0.048), zlong, center_height),
        (.025, radius*.20, radius*.20), alloy, .012)
    wheel_components.append(hub)

    # One pivot at the axle center controls the complete wheel assembly.
    root = bpy.data.objects.new("WHEEL_" + label + "_ROOT", None)
    root.empty_display_type = "PLAIN_AXES"
    root.location = center
    bpy.context.collection.objects.link(root)
    bpy.context.view_layer.update()
    inverse = root.matrix_world.inverted()
    for component in wheel_components:
        component.parent = root
        component.matrix_parent_inverse = inverse

def build_scene():
    clear_scene()
    paint = material("PAINT_BLUE", (.018, .075, .48), .72, .24)
    glass = material("GLASS_TINT", (.012, .035, .075), .42, .16)
    greenhouse = material("GREENHOUSE_BLACK", (.008, .012, .020), .08, .34)
    matte = material("MATTE_TRIM", (.025, .032, .045), .08, .48)
    tire = material("TIRE_RUBBER", (.018, .020, .024), .0, .82)
    alloy = material("ALLOY_SILVER", (.48, .54, .62), .82, .24)
    red = material("TAIL_LAMP_RED", (.62, .018, .025), .15, .28)
    amber = material("INDICATOR_AMBER", (.95, .28, .025), .1, .3)
    black = material("GRILLE_BLACK", (.008, .012, .018), .0, .7)

    loft_body(paint)

    # Cabin is forward-set with a low roof and long rear deck.
    cabin_verts = []
    cabin_stations = [
        (.96, .62, .60, .58), (.82, .62, .82, .57),
        (.60, .60, 1.08, .55), (.34, .59, 1.125, .55),
        (-.24, .58, 1.125, .54), (-.52, .59, 1.08, .54),
        (-.78, .61, .82, .56), (-.96, .63, .60, .59)
    ]
    for zlong, basew, roofz, roofw in cabin_stations:
        cabin_verts.extend([
            (-basew, zlong, .57), (-basew*.98, zlong, roofz*.88),
            (-roofw, zlong, roofz), (roofw, zlong, roofz),
            (basew*.98, zlong, roofz*.88), (basew, zlong, .57)
        ])
    faces=[]
    for s in range(len(cabin_stations)-1):
        for j in range(5):
            faces.append((s*6+j,s*6+j+1,(s+1)*6+j+1,(s+1)*6+j))
    faces.extend([
        tuple(range(5,-1,-1)),
        tuple(range((len(cabin_stations)-1)*6, len(cabin_stations)*6))
    ])
    cabin=make_mesh("NSX_GREENHOUSE_BLACK",cabin_verts,faces,greenhouse)
    smooth_cabin = cabin.modifiers.new("Canopy surface smoothing", "SUBSURF")
    smooth_cabin.levels = 1
    smooth_cabin.render_levels = 1
    apply_modifier(cabin, smooth_cabin)
    add_bevel(cabin,.008,1)

    # Glazing is split into individual windshield, rear hatch and side windows.
    add_panel("NSX_WINDSHIELD",[
        (-.565,.625,.91),(.565,.625,.91),(.525,1.055,.59),(-.525,1.055,.59)],glass)
    add_panel("NSX_REAR_HATCH_GLASS",[
        (-.53,1.055,-.43),(.53,1.055,-.43),(.575,.64,-.91),(-.575,.64,-.91)],glass)
    for side in (-1,1):
        add_panel("NSX_SIDE_GLASS",[
            (side*.635,.66,.76),(side*.585,1.035,.51),
            (side*.57,1.035,-.34),(side*.625,.68,-.77)],glass)
        # A/B/C pillars and side-window frames.
        add_curve_mesh("NSX_A_PILLAR",[
            (side*.65,.94,.58),(side*.58,.59,1.10)],greenhouse,.035)
        add_curve_mesh("NSX_B_PILLAR",[
            (side*.61,.15,.68),(side*.58,.10,1.12)],greenhouse,.026)
        add_curve_mesh("NSX_C_PILLAR",[
            (side*.63,-.78,.61),(side*.57,-.43,1.10)],greenhouse,.038)
        # NSX side intake, sculpted as a recessed dark opening with a painted rim.
        add_panel("NSX_SIDE_INTAKE",[
            (side*.884,.36,-.78),(side*.884,.36,-.28),
            (side*.86,.48,-.20),(side*.86,.49,-.70)],black)
        add_curve_mesh("NSX_INTAKE_RIM",[
            (side*.89,-.80,.35),(side*.89,-.25,.35),
            (side*.87,-.16,.49),(side*.87,-.74,.50)],paint,.018)
        # Door handles sit at the leading edge of the black B-pillar.
        add_box("NSX_DOOR_HANDLE",(side*.884,.12,.68),(.025,.16,.035),matte,.012)
        # Mirrors sit on the forward window corners.
        add_box("NSX_MIRROR_STEM",(side*.77,.76,.70),(.075,.16,.055),matte,.018)
        add_box("NSX_MIRROR_HOUSING",(side*.84,.78,.74),(.19,.22,.13),paint,.045)

    # Front/rear wheel openings and independent wheel assemblies.
    for side in (-1,1):
        add_wheel("FRONT_L" if side<0 else "FRONT_R",
                  side*.755,1.265,.293,.205,.293,tire,alloy,matte)
        add_wheel("REAR_L" if side<0 else "REAR_R",
                  side*.765,-1.265,.316,.225,.316,tire,alloy,matte)
        for zlong, center_height, radius in (
            (1.265,.293,.335),(-1.265,.316,.355)
        ):
            arch=[]
            for i in range(15):
                a=math.pi*i/14
                arch.append((side*.895,zlong+math.cos(a)*radius,
                             center_height+math.sin(a)*radius))
            add_curve_mesh("NSX_WHEEL_ARCH_LIP",arch,paint,.018)

    # Rear fascia: full-width lamp signature, dark grille and deep bumper.
    # Integrated tail spoiler and its high-mounted stop lamp follow the factory body description.
    add_box("NSX_REAR_SPOILER",(0,-2.075,.505),(1.38,.12,.055),paint,.025)
    add_box("NSX_HIGH_MOUNT_STOP_LAMP",(0,-2.14,.535),(.31,.022,.018),red,.008)
    add_box("NSX_REAR_LAMP_BAR",(0,-2.12,.43),(1.18,.045,.105),red,.018)
    for side in (-1,1):
        add_box("NSX_REAR_CORNER_LAMP",(side*.61,-2.09,.42),(.13,.06,.13),red,.025)
        add_box("NSX_REAR_INDICATOR",(side*.68,-2.08,.40),(.07,.055,.08),amber,.012)
    add_box("NSX_REAR_GRILLE",(0,-2.145,.285),(1.16,.055,.115),black,.018)
    add_box("NSX_REAR_BUMPER",(0,-2.16,.20),(1.34,.13,.10),paint,.025)
    add_box("NSX_LICENSE_RECESS",(0,-2.19,.34),(.34,.035,.105),matte,.01)
    for side in (-1,1):
        add_box("NSX_EXHAUST",(side*.48,-2.18,.18),(.12,.10,.07),alloy,.02)
        add_box("NSX_DECK_VENT",(side*.38,-1.52,.555),(.24,.34,.018),matte,.025)
        for i in range(5):
            add_box("NSX_VENT_SLAT",(side*.38,-1.52+i*.0,.568+i*.0),(.20,.018,.012),alloy,.004)

    # Front fascia and closed pop-up headlamp covers.
    add_box("NSX_FRONT_GRILLE",(0,2.12,.285),(.86,.055,.09),black,.018)
    for side in (-1,1):
        add_box("NSX_FRONT_SIDE_INTAKE",(side*.57,2.105,.285),(.18,.05,.075),black,.014)
    add_box("NSX_FRONT_LIP",(0,2.16,.205),(1.35,.12,.055),matte,.018)
    for side in (-1,1):
        add_box("NSX_POPUP_HEADLAMP",(side*.57,1.83,.455),(.39,.30,.035),paint,.035)
        add_box("NSX_FRONT_INDICATOR",(side*.72,2.00,.35),(.12,.06,.055),amber,.012)

    # Small authentic finishing pieces.
    add_box("NSX_REAR_BADGE",(0,-2.205,.48),(.12,.018,.035),alloy,.008)
    add_box("NSX_ROOF_ANTENNA",(0,-.58,1.145),(.025,.10,.025),matte,.01)

    # Ensure every curve was converted to mesh and every mesh has triangulatable normals.
    for obj in list(bpy.context.scene.objects):
        if obj.type == "CURVE":
            bpy.context.view_layer.objects.active = obj
            obj.select_set(True)
            bpy.ops.object.convert(target="MESH")
            obj.select_set(False)
        if obj.type == "MESH":
            obj.data.update()
            for poly in obj.data.polygons:
                poly.use_smooth = True

    # Set the vehicle's origin at its ground-plane center and leave wheel objects separate.
    bpy.context.scene.unit_settings.system = "METRIC"
    bpy.context.scene.render.engine = "BLENDER_WORKBENCH"
    bpy.context.scene.world.color = (.055,.055,.055)
    bpy.ops.object.select_all(action="DESELECT")

def write_header(path):
    depsgraph = bpy.context.evaluated_depsgraph_get()
    groups = {MATERIAL_PAINT: [], MATERIAL_GLASS: [], MATERIAL_MATTE: []}
    object_vertex_counts = {}
    for obj in bpy.context.scene.objects:
        if obj.type != "MESH":
            continue
        name = obj.name.upper()
        if "GLASS" in name or "WINDSHIELD" in name or "HATCH_GLASS" in name or "SIDE_GLASS" in name:
            category = MATERIAL_GLASS
        elif "GREENHOUSE" in name or "PILLAR" in name:
            category = MATERIAL_MATTE
        elif "PAINT" in name or "MIRROR_HOUSING" in name or "WHEEL_ARCH" in name or "BUMPER" in name or "HEADLAMP" in name:
            category = MATERIAL_PAINT
        else:
            category = MATERIAL_MATTE
        evaluated = obj.evaluated_get(depsgraph)
        mesh = evaluated.to_mesh()
        mesh.calc_loop_triangles()
        material = mesh.materials[0] if mesh.materials else None
        if material:
            color = material.diffuse_color[:3]
        else:
            color = (.5,.5,.5)
        matrix = evaluated.matrix_world
        for tri in mesh.loop_triangles:
            vertices = []
            for loop_index in tri.loops:
                loop = mesh.loops[loop_index]
                local = mesh.vertices[loop.vertex_index].co
                world = matrix @ local
                normal = matrix.to_3x3() @ loop.normal
                normal.normalize()
                # Blender (X,Y-forward,Z-up) -> game (X,Y-up,Z-forward).
                vertices.append(((world.x, world.z, -world.y),
                                 (normal.x, normal.z, -normal.y)))
            groups[category].append((vertices, color))
            object_vertex_counts[obj.name] = object_vertex_counts.get(obj.name, 0) + 3
        evaluated.to_mesh_clear()

    os.makedirs(os.path.dirname(path) or ".", exist_ok=True)
    with open(path, "w", encoding="utf-8") as out:
        out.write("/* Generated from tools/blender/build_nsx.py. Do not edit by hand. */\n")
        out.write("#ifndef ARCADRACER_NSX_ASSET_H\n#define ARCADRACER_NSX_ASSET_H\n")
        out.write("typedef struct { float position[3]; float normal[3]; float color[3]; } NsxAssetVertex;\n")
        for category, label in ((MATERIAL_PAINT,"paint"),(MATERIAL_GLASS,"glass"),(MATERIAL_MATTE,"matte")):
            triangles = groups[category]
            out.write("static const NsxAssetVertex nsx_%s_vertices[] = {\n" % label)
            for vertices, color in triangles:
                for position, normal in vertices:
                    values = (*position, *normal, *color)
                    out.write("{" + ",".join("%.6ff" % v for v in values) + "},\n")
            out.write("};\n")
            out.write("#define NSX_%s_VERTEX_COUNT %du\n" % (label.upper(), len(triangles)*3))
        out.write("#endif\n")
    counts = {name: len(groups[key])*3 for key,name in
              ((MATERIAL_PAINT,"paint"),(MATERIAL_GLASS,"glass"),(MATERIAL_MATTE,"matte"))}
    total = sum(counts.values())
    print("Generated NSX mesh: %d vertices (%s)" % (total, counts))
    print("Largest mesh objects: %s" % sorted(
        object_vertex_counts.items(), key=lambda item: item[1], reverse=True)[:16])
    if total == 0 or total % 3:
        raise RuntimeError("NSX export produced an invalid triangle vertex count")
    if total > 22000:
        raise RuntimeError("NSX export exceeds the 22,000-vertex vehicle budget: %d" % total)

def render_previews(output_dir):
    scene = bpy.context.scene
    ground = material("PREVIEW_GROUND", (.105, .12, .14), 0.0, 0.9)
    bpy.ops.mesh.primitive_plane_add(size=200.0, location=(0.0, 0.0, 0.0))
    floor = bpy.context.object
    floor.name = "PREVIEW_ONLY_GROUND"
    floor.data.materials.append(ground)

    scene.render.engine = "BLENDER_WORKBENCH"
    scene.display.shading.light = "STUDIO"
    scene.display.shading.color_type = "MATERIAL"
    scene.display.shading.show_shadows = True
    scene.display.shading.show_cavity = True
    scene.display.shading.cavity_type = "BOTH"
    scene.display.shading.curvature_ridge_factor = 1.2
    scene.display.shading.curvature_valley_factor = 1.0
    scene.display.shading.background_type = "WORLD"
    scene.render.resolution_x = 800
    scene.render.resolution_y = 600
    scene.render.resolution_percentage = 100
    scene.render.image_settings.file_format = "PNG"

    camera_data = bpy.data.cameras.new("NSX Preview Camera")
    camera = bpy.data.objects.new("NSX Preview Camera", camera_data)
    bpy.context.collection.objects.link(camera)
    camera_data.type = "ORTHO"
    scene.camera = camera
    target = Vector((0.0, 0.0, .62))
    views = [
        ("rear", (0.0, -7.0, 1.65), 3.15),
        ("front", (0.0, 7.0, 1.65), 3.15),
        ("side", (7.0, 0.0, 1.55), 5.25),
        ("rear_three_quarter", (4.7, -6.2, 2.65), 5.1),
    ]
    for name, location, scale in views:
        camera.location = location
        direction = target - camera.location
        camera.rotation_euler = direction.to_track_quat("-Z", "Y").to_euler()
        camera_data.ortho_scale = scale
        scene.render.filepath = os.path.join(output_dir, "NSX_preview_" + name + ".png")
        bpy.ops.render.render(write_still=True)

def main():
    args = args_after_separator()
    output_dir = os.path.abspath(args.output_dir)
    os.makedirs(output_dir, exist_ok=True)
    build_scene()
    blend_path = os.path.join(output_dir, "NSX_1991.blend")
    glb_path = os.path.join(output_dir, "NSX_1991.glb")
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    bpy.ops.export_scene.gltf(filepath=glb_path, export_format="GLB",
        export_apply=True, export_yup=True, export_materials="EXPORT",
        export_normals=True, export_texcoords=True)
    write_header(os.path.abspath(args.header))
    render_previews(output_dir)
    bpy.ops.wm.save_as_mainfile(filepath=blend_path)
    print("Blender source: " + blend_path)
    print("glTF export: " + glb_path)

if __name__ == "__main__":
    main()
