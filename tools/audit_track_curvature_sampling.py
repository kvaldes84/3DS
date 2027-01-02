#!/usr/bin/env python3
"""Verify NPC steering queries only the track curvature it actually needs."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
track = (ROOT / "source/track.c").read_text(encoding="utf-8")
header = (ROOT / "source/track.h").read_text(encoding="utf-8")
npc = (ROOT / "source/npc.c").read_text(encoding="utf-8")


def body(source: str, start: str, end: str) -> str:
    a = source.find(start)
    b = source.find(end, a + len(start))
    if a < 0 or b < 0:
        raise SystemExit(f"Could not locate {start} or {end}")
    return source[a:b]


if "bool track_sample_curvature(float distance, float* curvature);" not in header:
    raise SystemExit("Curvature-only track API is not declared")

curvature = body(
    track,
    "bool track_sample_curvature(",
    "bool track_sample(float distance, float lateral_offset, TrackPose* pose)",
)
for forbidden in ("TrackPose", "sqrtf(", "track_sample(", "Mtx_", "strcmp("):
    if forbidden in curvature:
        raise SystemExit(f"Curvature-only query performs unnecessary work: {forbidden}")
for required in ("while (low + 1u < high)", "a->curvature", "b->curvature"):
    if required not in curvature:
        raise SystemExit(f"Curvature-only query is missing {required}")

npc_update = body(npc, "void npc_update(float delta_time)", "void npc_exit(void)")
if "track_sample_curvature(distance, &current_curvature)" not in npc_update:
    raise SystemExit("NPC update does not use curvature-only sampling")
profile = body(
    npc,
    "static NpcCornerProfile sample_corner_profile(",
    "static float calculate_racing_line_bias(",
)
if "track_sample_curvature(" not in profile:
    raise SystemExit("NPC lookahead profile does not use curvature-only sampling")
if "track_sample(" in npc_update or "TrackPose" in npc_update or \
   "track_sample(" in profile or "TrackPose" in profile:
    raise SystemExit("NPC update still constructs full track poses for curvature")

for required in (
    "static bool active_track_is_long_beach = false;",
    "static bool active_track_is_desert = false;",
    "static bool active_track_has_elevation = false;",
    "active_track_is_long_beach = active_track == &long_beach_circuit;",
    "active_track_is_desert = active_track == &mesa_run_circuit;",
    "active_track_has_elevation = active_track == &laguna_seca_circuit ||",
    "active_track_is_desert ||",
    "active_track == &silverpine_pass_circuit;",
):
    if required not in track:
        raise SystemExit(f"Cached track profile flag is missing: {required}")
if "strcmp(active_track->id, \"laguna_seca_1987\")" in track or \
   "strcmp(active_track->id, \"long_beach_1983\")" in track:
    raise SystemExit("Per-query track-name string comparisons remain")

print("Track sampling audit passed: NPC AI interpolates curvature without building unused pose vectors, and track profile checks are cached at selection.")
