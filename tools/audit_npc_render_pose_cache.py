#!/usr/bin/env python3
"""Ensure NPC car and contact-shadow rendering share one sampled track pose."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
source = (ROOT / "source/render.c").read_text(encoding="utf-8")


def function_body(name: str, next_name: str) -> str:
    start = source.find(name)
    end = source.find(next_name, start + len(name))
    if start < 0 or end < 0:
        raise SystemExit(f"Could not locate {name} or its boundary")
    return source[start:end]


required = (
    "static TrackPose npc_render_poses[NPC_OPPONENT_COUNT];",
    "static bool npc_render_pose_valid[NPC_OPPONENT_COUNT];",
)
for token in required:
    if token not in source:
        raise SystemExit(f"Missing render-pose cache declaration: {token}")

transform = function_body(
    "static void update_npc_car_transforms(",
    "static void update_player_car_transform(const TrackPose* pose)",
)
contact = function_body(
    "static void update_npc_contact_shadows(void)",
    "static void transform_npc_mesh(",
)

if transform.count("track_sample(") != 1:
    raise SystemExit("NPC car transform must sample exactly one pose per visible opponent")
if "npc_render_poses[npc_index]" not in transform:
    raise SystemExit("NPC car transform does not populate the shared pose cache")
mesh_transform = function_body(
    "static void transform_npc_mesh(",
    "static void update_npc_car_transforms(",
)
if any(token in mesh_transform for token in ("fmodf(", "cosf(", "sinf(")):
    raise SystemExit("NPC mesh animation trigonometry is still repeated inside each mesh transform")
if "const NpcMeshTransform animation" not in transform or \
   transform.count("&animation") != 2:
    raise SystemExit("Full and shadow LOD meshes do not share one NPC animation transform")
if "if (!use_lod && distance_from_player <= SHADOW_CAR_RANGE)" not in transform:
    raise SystemExit("Distant full-detail opponents still receive unnecessary shadow-LOD transforms")
if "npc_render_pose_valid[i] = false;" not in transform or \
   "npc_render_pose_valid[npc_index] = true;" not in transform:
    raise SystemExit("NPC pose cache validity is not reset and set around sampling")
if "render_visibility_npc(player_pose, pose, relative_distance)" not in transform:
    raise SystemExit("NPC track poses are not culled against the chase-camera frustum")
if "track_sample(" in contact:
    raise SystemExit("NPC contact shadows still repeat track_sample()")
if "npc_render_pose_valid[i]" not in contact or \
   "npc_render_poses[i]" not in contact:
    raise SystemExit("NPC contact shadows do not consume the cached pose")
if "update_npc_contact_shadows();" not in transform:
    raise SystemExit("NPC contact-shadow update is no longer paired with pose generation")

player_transform = function_body(
    "static void update_player_car_transform(",
    "static void update_speed_effects(",
)
eye = function_body(
    "static void render_draw_eye(",
    "void render_draw(float slider)",
)
draw = function_body("void render_draw(float slider)", "void render_exit(void)")

if "vehicle_get_track_pose(" in player_transform:
    raise SystemExit("Player car transform still performs a duplicate track-pose lookup")
if "pose." in player_transform:
    raise SystemExit("Shared player TrackPose pointer contains a value-style member access")
if "vehicle_get_track_pose(" in eye:
    raise SystemExit("Stereo eye rendering still performs a duplicate track-pose lookup")
reset = function_body(
    "static void render_restore_scene_state(void)",
    "static void render_draw_eye(",
)
if "C3D_TexShadowParams(false, 0.0f);" not in reset or \
   "render_restore_scene_state();" not in eye:
    raise SystemExit("PICA shadow comparison is not reset before world rendering")
road_draw = eye.find("RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)track_vertex_count)")
world_draw = eye.find("RENDER_DRAW_ARRAYS(GPU_TRIANGLES, 0, (int)environment_vertex_count)")
reset_after_road = eye.find("render_restore_scene_state();", road_draw)
if road_draw < 0 or world_draw < 0 or reset_after_road < road_draw or reset_after_road > world_draw:
    raise SystemExit("PICA scene state is not restored between road and world draws")
if "npc_render_pose_valid[i]" not in eye:
    raise SystemExit("Stereo rendering does not use the cached NPC visibility result")
if draw.count("vehicle_get_track_pose(") != 1:
    raise SystemExit("The player track pose must be sampled exactly once per rendered frame")
if "update_player_car_transform(player_pose_valid ? &player_pose : NULL);" not in draw:
    raise SystemExit("Player transform does not consume the shared frame pose")
if "render_draw_eye(target_left, -iod," not in draw or \
   "render_draw_eye(target_right, iod," not in draw:
    raise SystemExit("Stereo eyes do not receive the shared player pose")

shutdown_start = source.find("void render_exit(void)")
if shutdown_start < 0 or "C3D_TexShadowParams(false, 0.0f);" not in source[shutdown_start:]:
    raise SystemExit("PICA shadow comparison is not reset during renderer shutdown")

print("NPC/player render-pose cache audit passed: one NPC pose lookup per visible opponent, one player pose lookup per frame, shared across transforms, shadows and stereo eyes.")
