#!/usr/bin/env python3
"""Ensure the 3D scene is not globally fogged while PICA fog depth is unverified."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")

if "C3D_FogGasMode(GPU_FOG" in source:
    raise SystemExit("Global PICA fog is still enabled in the race renderer")
if "FogLut_Exp(" in source or "C3D_FogLutBind(&scene_fog_lut)" in source:
    raise SystemExit("Unvalidated PICA fog LUT is still active")
if "C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false);" not in source:
    raise SystemExit("Explicit no-fog state is missing")
for token in (
    "RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)environment_vertex_count)",
    "RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, NSX_INDEX_COUNT",
    "RENDER_DRAW_ELEMENTS(GPU_TRIANGLES, NSX_LOD_INDEX_COUNT",
):
    if token not in source:
        raise SystemExit(f"Required world/car draw path is missing: {token}")

eye = source[source.index("static void render_draw_eye"):source.index("bool render_init")]
reset = source[source.index("static void render_restore_scene_state"):source.index("static void render_draw_eye")]
road = eye.find("RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)track_vertex_count)")
world = eye.find("RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)environment_vertex_count)")
reset_before_road = eye.find("render_restore_scene_state();")
reset_after_road = eye.find("render_restore_scene_state();", road)
if "C3D_FogGasMode(GPU_NO_FOG" not in reset or \
   "C3D_FogLutBind(NULL);" not in reset or \
   "C3D_FragOpMode(GPU_FRAGOPMODE_GL);" not in reset or \
   "C3D_CullFace(GPU_CULL_NONE);" not in reset or \
   reset_before_road < 0 or road < 0 or world < 0 or \
   reset_before_road > road or reset_after_road < road or reset_after_road > world:
    raise SystemExit("Explicit no-fog and clean PICA state are not established before world rendering")


# Laguna terrain must refine corridor-adjacent parcels instead of dropping
# every coarse cell. The 12 m stopping threshold yields roughly 9 m leaf cells
# from the existing 33–36 m grid and keeps the mesh within its fixed budget.
environment = (ROOT / "source/environment.c").read_text(encoding="utf-8")
if "static void add_adaptive_laguna_terrain_cell(" not in environment:
    raise SystemExit("Adaptive Laguna ground-cell refinement is missing")
if "add_adaptive_laguna_terrain_cell(\n                x0, z0, x1, z1, row * 37u + column);" not in environment:
    raise SystemExit("Laguna terrain does not use adaptive ground-cell refinement")
if "if (width <= 12.0f)" not in environment:
    raise SystemExit("Adaptive Laguna ground refinement threshold changed unexpectedly")
if "if (terrain_cell_near_track(x0, z0, x1, z1))\n                continue;" in environment:
    raise SystemExit("Laguna terrain still discards entire coarse corridor parcels")

if "#define STATIC_SHADOW_WIDTH 512u" not in source or \
   "#define STATIC_SHADOW_HEIGHT 512u" not in source:
    raise SystemExit("Static shadow bake is not using the 512x512 3DS-friendly map")


track = (ROOT / "source/track.c").read_text(encoding="utf-8")
for token in (
    "#define TRACK_GROUND_PROBE_COUNT 96u",
    "static bool ground_probe_cache_ready;",
    "if (!ground_probe_cache_ready)",
    "ground_probe_x[ground_probe_count] = pose.position[0];",
    "ground_probe_y[ground_probe_count] = pose.position[1] - 0.50f;",
    "ground_probe_z[ground_probe_count] = pose.position[2];",
):
    if token not in track:
        raise SystemExit(f"Laguna ground-height cache is missing: {token}")
if "for (unsigned i = 0; i < probes; i++)" in track:
    raise SystemExit("Laguna ground height still resamples the track for every query")
if "ground_probe_cache_ready = false;" not in track:
    raise SystemExit("Laguna ground-height cache is not reset between track lifecycles")


if "const float verge_inner = road_half + 3.5f;" not in environment:
    raise SystemExit("Grass verge still overlaps the paved shoulder")
if "const float inner = road_half + 3.5f;" not in environment:
    raise SystemExit("Gravel runoff still overlaps the paved shoulder")

print("Scene visibility audit passed: fog is disabled before all scene draws and environment/player/NPC draw paths remain present.")
