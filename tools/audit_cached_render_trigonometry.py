#!/usr/bin/env python3
"""Verify repeated NPC shadow and pop-up-headlight trigonometry is cached."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")


def body(start: str, end: str) -> str:
    a = source.find(start)
    b = source.find(end, a + len(start))
    if a < 0 or b < 0:
        raise SystemExit(f"Could not locate {start} or {end}")
    return source[a:b]


for token in (
    "static float npc_shadow_ring_cos[NPC_SHADOW_SEGMENTS];",
    "static float npc_shadow_ring_sin[NPC_SHADOW_SEGMENTS];",
    "static float nsx_pod_down_cos = 1.0f;",
    "static float nsx_pod_down_sin = 0.0f;",
    "initialize_cached_render_trig();",
):
    if token not in source:
        raise SystemExit(f"Cached render trigonometry is missing: {token}")

shadow_quad = body("static void npc_shadow_quad(", "static void update_npc_contact_shadows(")
if "cosf(" in shadow_quad or "sinf(" in shadow_quad:
    raise SystemExit("NPC contact shadows still calculate ring trigonometry per segment")
if "npc_shadow_ring_cos[segment]" not in shadow_quad or \
   "npc_shadow_ring_sin[segment]" not in shadow_quad:
    raise SystemExit("NPC contact shadows do not consume the precomputed ring")

initializer = body("static void initialize_cached_render_trig(", "static float static_shadow_dot3(")
if "cosf(angle)" not in initializer or "sinf(angle)" not in initializer or \
   "cosf(NSX_POD_DOWN_RAD)" not in initializer or \
   "sinf(NSX_POD_DOWN_RAD)" not in initializer:
    raise SystemExit("Render trigonometry is not initialized once")

npc_update = body("static void update_npc_car_transforms(", "static void update_player_car_transform(")
if "nsx_pod_down_cos" not in npc_update or "nsx_pod_down_sin" not in npc_update:
    raise SystemExit("NPC pop-up headlights still calculate fixed pod angles per frame")

player_update = body("static void update_player_car_transform(", "static void effect_add_vertex(")
if "cosf(pod_angle)" in player_update or "sinf(pod_angle)" in player_update:
    raise SystemExit("Player pop-up headlights still calculate fixed pod angles per frame")
player_build = body("static bool build_player_car(", "static void build_npc_color_variants(")
if "player_car_pod_down_cos = nsx_pod_down_cos" not in player_build or \
   "player_car_pod_down_sin = nsx_pod_down_sin" not in player_build:
    raise SystemExit("Selected player model does not initialize its cached pod rotation")
if "headlights_on ? 1.0f : player_car_pod_down_cos" not in player_update or \
   "headlights_on ? 0.0f : player_car_pod_down_sin" not in player_update:
    raise SystemExit("Player pop-up headlights do not use model-specific cached rotation values")

print("Cached render trigonometry audit passed: NPC shadow rings and fixed pop-up-headlight rotations are calculated once.")
