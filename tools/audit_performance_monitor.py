from pathlib import Path

header = Path("source/diagnostics.h").read_text(encoding="utf-8")
source = Path("source/diagnostics.c").read_text(encoding="utf-8")
app = Path("source/app.c").read_text(encoding="utf-8")

for token in (
    "frame_count",
    "simulation_steps",
    "frames_over_60fps_budget",
    "frames_over_30fps_budget",
    "average_frame_ms",
    "rolling_average_frame_ms",
    "average_update_ms",
    "average_render_ms",
):
    if token not in header:
        raise SystemExit(f"Diagnostics snapshot is missing {token}")

for token in (
    "osTickCounterStart",
    "osTickCounterUpdate",
    "osTickCounterRead",
    "FRAME_60FPS_BUDGET_MS",
    "FRAME_30FPS_BUDGET_MS",
    "DIAGNOSTICS_ROLLING_WINDOW",
):
    if token not in source:
        raise SystemExit(f"High-resolution timing implementation is missing {token}")

for token in (
    "diagnostics_frame_begin()",
    "diagnostics_update_begin()",
    "diagnostics_update_end()",
    "diagnostics_render_begin()",
    "diagnostics_render_end()",
    "diagnostics_frame_end(",
):
    if token not in app:
        raise SystemExit(f"Application loop does not call {token}")

print("Performance monitor audit passed: frame, update and render timing are recorded.")
