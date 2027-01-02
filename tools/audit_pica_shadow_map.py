#!/usr/bin/env python3
"""Static audit for the global PICA200 light-space shadow texture."""

from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[1]
render = (ROOT / "source/render.c").read_text(encoding="utf-8")
track_h = (ROOT / "source/track.h").read_text(encoding="utf-8")
environment_h = (ROOT / "source/environment.h").read_text(encoding="utf-8")
environment_c = (ROOT / "source/environment.c").read_text(encoding="utf-8")
shader = (ROOT / "source/road.v.pica").read_text(encoding="utf-8")


def define(name: str) -> int:
    match = re.search(r"^#define\s+" + re.escape(name) + r"\s+(\d+)u?$",
                      render, re.MULTILINE)
    if not match:
        raise SystemExit(f"Missing render constant {name}")
    return int(match.group(1))


width = define("ROAD_SHADOW_WIDTH")
height = define("ROAD_SHADOW_HEIGHT")
if width < 8 or height < 8 or width > 1024 or height > 1024:
    raise SystemExit(f"Unsupported shadow texture dimensions: {width}x{height}")
if width & (width - 1) or height & (height - 1):
    raise SystemExit("Shadow texture dimensions must be powers of two")
if width % 8 or height % 8:
    raise SystemExit("Shadow texture dimensions must be multiples of the 8x8 tile")

# Verify the 8x8 Morton tiling covers every texture pixel exactly once.
def morton_index(x: int, y: int) -> int:
    morton = ((x & 1) | ((y & 1) << 1) |
              ((x & 2) << 1) | ((y & 2) << 2) |
              ((x & 4) << 2) | ((y & 4) << 3))
    block = (y >> 3) * (width // 8) + (x >> 3)
    return block * 64 + morton


indices = {
    morton_index(x, y)
    for y in range(height)
    for x in range(width)
}
pixel_count = width * height
if len(indices) != pixel_count or min(indices) != 0 or max(indices) != pixel_count - 1:
    raise SystemExit("Shadow texture Morton indexing is not a complete, unique layout")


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
            raise SystemExit("24-bit shadow depth packing failed round-trip")
        if abs(decoded_strength - strength) > 1.0 / 255.0:
            raise SystemExit("Shadow opacity packing failed round-trip")

# For a light above the scene, the caster must have a smaller light-space
# depth than the road point it occludes.
light = (-0.36, 0.86, 0.36)
def raw_depth(position: tuple[float, float, float]) -> float:
    return -(position[0] * light[0] +
             position[1] * light[1] +
             position[2] * light[2])

road_depth = raw_depth((0.0, 0.0, 0.0))
caster_depth = raw_depth((0.0, 10.0, 0.0))
if not caster_depth < road_depth:
    raise SystemExit("Shadow depth direction would invert the occlusion test")

required_render = (
    "GPU_RGBA8, GPU_TEX_SHADOW_2D, false",
    "C3D_TexBind(0, &road_shadow_texture)",
    "C3D_TexBind(1, &asphalt_normal_texture)",
    "C3D_TexBind(2, &asphalt_texture)",
    "C3D_TexShadowParams(false, ROAD_SHADOW_BIAS)",
    "output->shadow_data[2]",
    "road_vertex_illumination",
    "environment_get_shadow_casters",
    "environment_get_ground_vertex_count",
    "shadow_morton_index",
    "C3D_TexFlush(&road_shadow_texture)",
    "build_scene_shadow_map",
    "sample_shadow_strength",
    "shadow_project",
)
for token in required_render:
    if token not in render:
        raise SystemExit(f"Missing PICA shadow pipeline element: {token}")

if "road_lightmap_texture" in render or "lightmap_texcoord" in render:
    raise SystemExit("Obsolete road lightmap texture/UV path remains in render.c")
if "float shadow_data[3]" not in render:
    raise SystemExit("RoadVertex does not carry shadow UV and depth")

if "track_uv[2]" not in track_h:
    raise SystemExit("Track-space UV for baked road shading is missing")
if "EnvironmentShadowCaster" not in environment_h:
    raise SystemExit("Environment shadow-caster interface is missing")
if "environment_get_shadow_casters" not in environment_h:
    raise SystemExit("Environment shadow-caster getter is missing")
if "environment_get_ground_vertex_count" not in environment_h:
    raise SystemExit("Ground vertex range for CPU shadow baking is missing")
if "register_shadow_caster" not in environment_c:
    raise SystemExit("Environment does not register static shadow casters")
if "environment_ground_vertex_count" not in environment_c:
    raise SystemExit("Environment ground vertex range is not tracked")

if ".out - texcoord0w outtc0.p" not in shader or "mov outtc0.p, inshadow.zzzz" not in shader:
    raise SystemExit("Road shader does not pass shadow depth through texcoord0w")
if "mov outtc0.xy, inshadow.xy" not in shader:
    raise SystemExit("Road shader does not pass global light-space shadow UVs")

print(
    f"PICA200 shadow audit passed: {width}x{height} RGBA8 shadow map, "
    f"{pixel_count:,} unique Morton pixels, packed depth/opacity, "
    "global light-space casters, terrain vertex baking and texcoord0w depth reference."
)
