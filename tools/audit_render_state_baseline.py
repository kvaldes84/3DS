#!/usr/bin/env python3
"""Verify a complete PICA200 state baseline between HUD, shadow, road and world passes."""
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")

match = re.search(
    r"static void render_restore_scene_state\(void\)\s*\{(.*?)\n\}",
    source,
    re.S,
)
if not match:
    raise SystemExit("Could not locate render_restore_scene_state()")
body = match.group(1)

required = (
    "C3D_FragOpMode(GPU_FRAGOPMODE_GL)",
    "C3D_FragOpShadow(0.0f, 1.0f)",
    "C3D_DepthMap(true, -1.0f, 0.0f)",
    "C3D_DepthTest(true, GPU_GEQUAL, GPU_WRITE_ALL)",
    "C3D_EarlyDepthTest(false, GPU_EARLYDEPTH_GREATER, 0)",
    "C3D_CullFace(GPU_CULL_NONE)",
    "C3D_StencilTest(false, GPU_ALWAYS, 0, 0xFF, 0)",
    "C3D_StencilOp(GPU_STENCIL_KEEP, GPU_STENCIL_KEEP, GPU_STENCIL_KEEP)",
    "C3D_AlphaTest(false, GPU_ALWAYS, 0)",
    "C3D_AlphaBlend(GPU_BLEND_ADD, GPU_BLEND_ADD,",
    "C3D_FogGasMode(GPU_NO_FOG, GPU_PLAIN_DENSITY, false)",
    "C3D_FogLutBind(NULL)",
    "C3D_LightEnvBind(NULL)",
    "C3D_TexShadowParams(false, 0.0f)",
    "C3D_TexEnvInit(C3D_GetTexEnv(stage))",
)
for token in required:
    if token not in body:
        raise SystemExit(f"Renderer state baseline is missing: {token}")

if not re.search(r"for\s*\(int\s+stage\s*=\s*0;\s*stage\s*<\s*6;", body):
    raise SystemExit("All six PICA texture-environment stages are not reset")

eye_start = source.index("static void render_draw_eye")
init_start = source.index("bool render_init")
eye = source[eye_start:init_start]
road = eye.find("RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)track_vertex_count)")
world = eye.find("RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)environment_vertex_count)")
if road < 0 or world < 0 or world < road:
    raise SystemExit("Expected road-before-world opaque draw order was not found")
reset_before_road = eye.find("render_restore_scene_state();")
reset_after_road = eye.find("render_restore_scene_state();", road)
if reset_before_road < 0 or reset_before_road > road:
    raise SystemExit("PICA state is not reset before the road pass")
if reset_after_road < road or reset_after_road > world:
    raise SystemExit("PICA state is not reset between road and world passes")

rebind = eye.find("C3D_BindProgram(&shader_program);", road)
projection = eye.find("C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, projection_location,", road)
model_view = eye.find("C3D_FVUnifMtx4x4(GPU_VERTEX_SHADER, model_view_location,", road)
if min(rebind, projection, model_view) < 0 or not (rebind < projection < model_view < world):
    raise SystemExit("World program camera uniforms are not reasserted after the road program bind")

print("PICA scene-state audit passed: depth, culling, stencil, alpha, fragment, lighting, shadow, fog and all six TEV stages are restored before world draws.")
