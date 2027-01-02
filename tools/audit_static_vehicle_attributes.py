#!/usr/bin/env python3
"""Ensure static vehicle colour/UV attributes are not rewritten every frame."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")


def function_body(name: str, next_name: str) -> str:
    start = source.find(name)
    end = source.find(next_name, start + len(name))
    if start < 0 or end < 0:
        raise SystemExit(f"Could not locate {name} or its boundary")
    return source[start:end]


for token in (
    "static bool npc_render_buffers_initialized = false;",
    "static bool player_vertex_attributes_dirty = true;",
    "static void initialize_npc_render_attributes(const NpcState* states)",
    "GSPGPU_FlushDataCache(\n        npc_vertex_buffer,",
    "GSPGPU_FlushDataCache(\n        npc_lod_vertex_buffer,",
):
    if token not in source:
        raise SystemExit(f"Missing static vehicle attribute cache: {token}")

npc_init = function_body(
    "static void initialize_npc_render_attributes(",
    "static void transform_npc_mesh(",
)
if npc_init.count("memcpy(") != 2:
    raise SystemExit("NPC full and LOD static attributes must each be initialized once")
if npc_init.count("nsx_is_lens_part(") != 2 or npc_init.count("*= 0.18f;") != 6:
    raise SystemExit("NPC headlight lenses are not initialized at their original dim level")

npc_transform = function_body(
    "static void transform_npc_mesh(",
    "static void update_npc_car_transforms(",
)
if "world->texcoord" in npc_transform or "world->color[3]" in npc_transform:
    raise SystemExit("NPC mesh transform still rewrites static UV/alpha attributes")
if "if ((flags & NPC_VERTEX_TAILLAMP) != 0u)" not in npc_transform:
    raise SystemExit("NPC brake-lamp brightness is no longer updated dynamically")

npc_update = function_body(
    "static void update_npc_car_transforms(",
    "static void update_player_car_transform(",
)
if "initialize_npc_render_attributes(states);" not in npc_update:
    raise SystemExit("NPC static attributes are not initialized before their first transform")

player_transform = function_body(
    "static void update_player_car_transform(",
    "static void effect_add_vertex(",
)
if "if (player_vertex_attributes_dirty)" not in player_transform:
    raise SystemExit("Player paint/UV data is not cached when selected colour changes")
if "memcpy(output->color, local->color, sizeof(output->color));" not in player_transform or \
   "memcpy(output->texcoord, local->texcoord, sizeof(output->texcoord));" not in player_transform:
    raise SystemExit("Player static colour/UV attributes are not initialized")
if "world->texcoord" in player_transform or "world->color[3]" in player_transform:
    raise SystemExit("Player transform still rewrites static UV/alpha attributes")
if "if (part_index == NSX_TAILLAMP || is_lens)" not in player_transform:
    raise SystemExit("Player brake lamps/headlight lenses are not updated dynamically")
if "memcpy(world->color" in player_transform or "memcpy(world->texcoord" in player_transform:
    raise SystemExit("Player shadow LOD still copies static attributes per frame")

setter = function_body("void render_set_player_color(", "void render_draw(")
if "player_vertex_attributes_dirty = true;" not in setter:
    raise SystemExit("Changing player paint does not invalidate cached vertex colours")
shutdown = source[source.find("void render_exit(void)"):]
if "npc_render_buffers_initialized = false;" not in shutdown or \
   "player_vertex_attributes_dirty = true;" not in shutdown:
    raise SystemExit("Static vehicle attribute caches are not reset during renderer shutdown")

print("Static vehicle attribute audit passed: paint, UVs and lens base colours are cached; only animated lamps and positions update during racing.")
