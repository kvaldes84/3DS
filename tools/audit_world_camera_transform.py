#!/usr/bin/env python3
"""Check that world geometry uses the same separate view/projection path as the road."""
from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
render = (ROOT / "source/render.c").read_text(encoding="utf-8")
shader = (ROOT / "source/vshader.v.pica").read_text(encoding="utf-8")

if "viewProjection" in shader or "view_projection_location" in render:
    raise SystemExit("Combined view-projection world shader path must not return")
for token in (
    ".fvec projection[4], modelView[4]",
    ".in inpos v0",
    ".in inclr v1",
    ".in intex v2",
    "mov outclr, inclr",
    "mov outtc0, intex",
    "dp4 r1.x, modelView[0], r0",
    "dp4 r1.y, modelView[1], r0",
    "dp4 r1.z, modelView[2], r0",
    "dp4 r1.w, modelView[3], r0",
    "dp4 outpos.x, projection[0], r1",
    "dp4 outpos.y, projection[1], r1",
    "dp4 outpos.z, projection[2], r1",
    "dp4 outpos.w, projection[3], r1",
):
    if token not in shader:
        raise SystemExit(f"World shader is missing separate matrix operation: {token}")
for token in (
    'shaderInstanceGetUniformLocation(\n        shader_program.vertexShader, "projection")',
    'shaderInstanceGetUniformLocation(\n        shader_program.vertexShader, "modelView")',
    "GPU_VERTEX_SHADER, projection_location, &projection",
    "GPU_VERTEX_SHADER, model_view_location, &view",
):
    if token not in render:
        raise SystemExit(f"Renderer is missing matrix uniform binding: {token}")
if "Mtx_Multiply(&view_projection" in render:
    raise SystemExit("Renderer still pre-combines the camera matrices for world geometry")

print("World transform audit passed: world, cars and scenery use separate view and projection matrices.")
