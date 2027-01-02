from pathlib import Path

render = Path("source/render.c").read_text(encoding="utf-8")
visibility = Path("source/render_visibility.c").read_text(encoding="utf-8")

required_render = (
    '#include "render_visibility.h"',
    "update_npc_car_transforms(const TrackPose* player_pose)",
    "render_visibility_npc(player_pose, pose, relative_distance)",
    "npc_render_pose_valid[i]",
    "update_npc_car_transforms(player_pose_valid ? &player_pose : NULL)",
)
for token in required_render:
    if token not in render:
        raise SystemExit(f"Renderer frustum integration missing: {token}")
if "npc_is_visible(" in render:
    raise SystemExit("Legacy distance-only NPC visibility checks remain")
for token in (
    "CAMERA_REAR_OFFSET",
    "CAMERA_HORIZONTAL_TANGENT",
    "CAMERA_FRUSTUM_MARGIN",
    "CAMERA_NEAR_DEPTH",
    "CAMERA_FAR_DEPTH",
):
    if token not in visibility:
        raise SystemExit(f"Camera-space culling rule missing: {token}")
print("NPC camera-frustum integration audit passed.")
