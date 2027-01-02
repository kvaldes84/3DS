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
    "static void update_npc_car_transforms(void)",
    "static void update_player_car_transform(void)",
)
contact = function_body(
    "static void update_npc_contact_shadows(void)",
    "static void transform_npc_mesh(",
)

if transform.count("track_sample(") != 1:
    raise SystemExit("NPC car transform must sample exactly one pose per visible opponent")
if "npc_render_poses[npc_index]" not in transform:
    raise SystemExit("NPC car transform does not populate the shared pose cache")
if "npc_render_pose_valid[npc_index] = false;" not in transform or \
   "npc_render_pose_valid[npc_index] = true;" not in transform:
    raise SystemExit("NPC pose cache validity is not reset and set around sampling")
if "track_sample(" in contact:
    raise SystemExit("NPC contact shadows still repeat track_sample()")
if "npc_render_pose_valid[i]" not in contact or \
   "npc_render_poses[i]" not in contact:
    raise SystemExit("NPC contact shadows do not consume the cached pose")
if "update_npc_contact_shadows();" not in transform:
    raise SystemExit("NPC contact-shadow update is no longer paired with pose generation")

print("NPC render-pose cache audit passed: one pose lookup per visible opponent, shared by car and contact-shadow rendering.")
