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
    "C3D_DrawArrays(GPU_TRIANGLES, 0, (int)environment_vertex_count)",
    "C3D_DrawElements(GPU_TRIANGLES, NSX_INDEX_COUNT",
    "C3D_DrawElements(GPU_TRIANGLES, NSX_LOD_INDEX_COUNT",
):
    if token not in source:
        raise SystemExit(f"Required world/car draw path is missing: {token}")

eye = source[source.index("static void render_draw_eye"):source.index("bool render_init")]
no_fog = eye.find("C3D_FogGasMode(GPU_NO_FOG")
road = eye.find("C3D_DrawArrays(GPU_TRIANGLES, 0, (int)track_vertex_count)")
world = eye.find("C3D_DrawArrays(GPU_TRIANGLES, 0, (int)environment_vertex_count)")
if no_fog < 0 or road < 0 or world < 0 or no_fog > road or no_fog > world:
    raise SystemExit("No-fog state is not established before road and world rendering")

print("Scene visibility audit passed: fog is disabled before all scene draws and environment/player/NPC draw paths remain present.")
