#!/usr/bin/env python3
"""Audit renderer cleanup when Citro3D initialization fails partway through."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")

match = re.search(
    r"void render_exit\(void\)\s*\{(.*?)\n\}",
    source,
    re.S,
)
if not match:
    raise SystemExit("Could not locate render_exit()")

body = match.group(1)
top = re.search(r"if\s*\(citro3d_ready\)\s*\{([^}]+)\}", body, re.S)
if not top:
    raise SystemExit("GPU state cleanup is not guarded by citro3d_ready")

for call in (
    "C3D_FragOpMode(GPU_FRAGOPMODE_GL)",
    "C3D_LightEnvBind(NULL)",
    "C3D_TexShadowParams(false, 0.0f)",
):
    if call not in top.group(1):
        raise SystemExit(f"GPU cleanup call is outside the initialization guard: {call}")

tail = body[body.find("C3D_FogGasMode") - 100:]
if "if (citro3d_ready)" not in tail or "C3D_Fini();" not in tail:
    raise SystemExit("Fog reset and C3D_Fini are not protected by the readiness guard")

if body.count("C3D_Fini();") != 1:
    raise SystemExit("Renderer cleanup must finalize Citro3D exactly once")

print("Renderer lifecycle audit passed: failed early initialization cannot issue Citro3D state calls or finalize an uninitialized service.")
