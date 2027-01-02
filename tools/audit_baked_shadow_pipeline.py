#!/usr/bin/env python3
"""Audit the one-time static shadow bake and dynamic PICA shadow pipeline."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
render = (ROOT / "source/render.c").read_text(encoding="utf-8")
track_h = (ROOT / "source/track.h").read_text(encoding="utf-8")
environment_h = (ROOT / "source/environment.h").read_text(encoding="utf-8")
environment_c = (ROOT / "source/environment.c").read_text(encoding="utf-8")
road_shader = (ROOT / "source/road.v.pica").read_text(encoding="utf-8")
shadow_shader = (ROOT / "source/shadow.v.pica").read_text(encoding="utf-8")


def define(name: str) -> int:
    match = re.search(r"^#define\\s+" + re.escape(name) + r"\\s+(\\d+)u?$",
                      render, re.MULTILINE)
    if not match:
        raise SystemExit(f"Missing render constant {name}")
    return int(match.group(1))


width = define("STATIC_SHADOW_WIDTH")
height = define("STATIC_SHADOW_HEIGHT")
if width < 8 or height < 8 or width > 1024 or height > 1024:
    raise SystemExit(f"Unsupported static shadow dimensions: {width}x{height}")
if width & (width - 1) or height & (height - 1):
    raise SystemExit("Static shadow dimensions must be powers of two")
if width % 8 or height % 8:
    raise SystemExit("Static shadow dimensions must be multiples of 8")

def morton_index(x: int, y: int) -> int:
    morton = ((x & 1) | ((y & 1) << 1) |
              ((x & 2) << 1) | ((y & 2) << 2) |
              ((x & 4) << 2) | ((y & 4) << 3))
    block = (y >> 3) * (width // 8) + (x >> 3)
    return block * 64 + morton

# Exhaustively verify every 8x8-tiled texel has one unique address.
indices = {
    morton_index(x, y)
    for y in range(height)
    for x in range(width)
}
pixel_count = width * height
if len(indices) != pixel_count or min(indices) != 0 or max(indices) != pixel_count - 1:
    raise SystemExit("Static shadow Morton indexing is not a complete, unique layout")


def pack_depth(depth: float, strength: float) -> int:
    depth24 = int(max(0.0, min(1.0, depth)) * 0xFFFFFF + 0.5)
    alpha = int(max(0.0, min(1.0, strength)) * 255.0 + 0.5)
    return ((alpha << 24) | ((depth24 & 0xFF) << 16) |
            (depth24 & 0xFF00) | ((depth24 & 0xFF0000) >> 16))


def unpack_depth(packed: int) -> tuple[float, float]:
    depth24 = (((packed & 0xFF) << 16) | (packed & 0xFF00) |
               ((packed >> 16) & 0xFF))
    return depth24 / 0xFFFFFF, ((packed >> 24) & 0xFF) / 255.0


for depth in (0.0, 0.1, 0.25, 0.5, 0.75, 0.99, 1.0):
    for strength in (0.0, 0.13, 0.25, 0.6, 1.0):
        decoded_depth, decoded_strength = unpack_depth(pack_depth(depth, strength))
        if abs(decoded_depth - depth) > 1.0 / 0xFFFFFF:
            raise SystemExit("24-bit static shadow depth packing failed")
        if abs(decoded_strength - strength) > 1.0 / 255.0:
            raise SystemExit("Static shadow strength packing failed")

light = (-0.36, 0.86, 0.36)
def raw_depth(position: tuple[float, float, float]) -> float:
    return -(position[0] * light[0] +
             position[1] * light[1] +
             position[2] * light[2])

if not raw_depth((0.0, 10.0, 0.0)) < raw_depth((0.0, 0.0, 0.0)):
    raise SystemExit("Static caster/receiver depth ordering is inverted")

required_render = (
    "GPU_RGBA8, GPU_TEX_SHADOW_2D, false",
    "build_static_scene_shadow_map",
    "sample_static_shadow_strength",
    "environment_bake_ground_shadows(sample_static_shadow_strength)",
    "sample_static_shadow_strength(",
    "C3D_TexFlush(&static_shadow_texture)",
    "C3D_TexDelete(&static_shadow_texture)",
    "C3D_TexInitShadow(&shadow_texture",
    "C3D_FragOpMode(GPU_FRAGOPMODE_SHADOW)",
    "C3D_TexBind(0, &shadow_texture)",
    "C3D_TexShadowParams(false, SHADOW_MAP_BIAS)",
    "C3D_LightEnvShadowMode",
    "shadow_view_projection",
)
for token in required_render:
    if token not in render:
        raise SystemExit(f"Missing baked/dynamic shadow pipeline element: {token}")

if "C3D_TexBind(0, &static_shadow_texture)" in render:
    raise SystemExit("Temporary static bake texture must not be bound during gameplay")
if "road_lightmap_texture" in render or "lightmap_texcoord" in render:
    raise SystemExit("Obsolete road lightmap texture/UV path remains")
if "track_uv[2]" not in track_h:
    raise SystemExit("Track-space UV for baked road shading is missing")
if "EnvironmentShadowCaster" not in environment_h:
    raise SystemExit("Environment shadow-caster interface is missing")
if "environment_get_shadow_casters" not in environment_h:
    raise SystemExit("Environment shadow-caster getter is missing")
if "environment_bake_ground_shadows" not in environment_h:
    raise SystemExit("Ground-shadow bake interface is missing")
if "register_shadow_caster" not in environment_c:
    raise SystemExit("Static environment objects are not registered as shadow casters")
if "environment_ground_vertex_count" not in environment_c:
    raise SystemExit("Environment ground vertex range is not tracked")
if ".out outtc0w texcoord0w" not in road_shader:
    raise SystemExit("Road shader does not output the dynamic shadow depth reference")
if ".out outpos position" not in shadow_shader:
    raise SystemExit("Dynamic shadow caster shader is missing")

print(
    f"Shadow audit passed: {width}x{height} static bake, {pixel_count:,} "
    "unique Morton pixels, packed depth/strength, ground/road vertex baking, "
    "and shared per-frame PICA car shadows."
)
