from pathlib import Path

render = Path("source/render.c").read_text(encoding="utf-8")
start = render.index("static void transform_npc_mesh")
end = render.index("static void update_npc_car_transforms", start)
transform = render[start:end]

for token in (
    "NpcVertexAnimation",
    "npc_vertex_animation[NSX_VERTEX_COUNT]",
    "npc_lod_vertex_animation[NSX_LOD_VERTEX_COUNT]",
    "build_npc_vertex_animation_maps(void)",
    "memcpy(animation->pivot, part->pivot",
    "NPC_VERTEX_WHEEL",
    "NPC_VERTEX_FRONT_WHEEL",
    "NPC_VERTEX_POD",
    "NPC_VERTEX_TAILLAMP",
    "vertex_animation, vertex_count",
):
    if token not in render:
        raise SystemExit(f"NPC vertex-animation cache missing: {token}")
if "vertex_parts" in transform or "parts[part_index]" in transform:
    raise SystemExit("NPC transform still performs per-vertex part-map lookups")
if "part->flags" not in transform or "part->pivot" not in transform:
    raise SystemExit("NPC transform does not use cached animation metadata")
if "if (!build_npc_vertex_animation_maps())" not in render:
    raise SystemExit("NPC animation metadata is not validated during renderer initialization")
print("NPC vertex-animation cache audit passed.")
