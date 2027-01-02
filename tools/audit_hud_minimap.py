from pathlib import Path

hud = Path("source/hud.c").read_text(encoding="utf-8")
for token in (
    '#include "track.h"',
    "HUD_MINIMAP_POINT_COUNT 40u",
    "static bool hud_build_minimap(void)",
    "track_sample(distance, 0.0f, &pose)",
    "C2D_DrawLine(",
    "C2D_DrawCircleSolid(",
    "minimap_ready = hud_build_minimap();",
    "hud_draw_minimap();",
    "minimap_ready = false;",
):
    if token not in hud:
        raise SystemExit(f"HUD minimap integration missing: {token}")

draw_start = hud.index("void hud_draw(float slider)")
draw_end = hud.index("void hud_exit(void)", draw_start)
if "hud_draw_minimap();" not in hud[draw_start:draw_end]:
    raise SystemExit("Minimap is not drawn on the race HUD")
if "track_sample(opponents[i].distance" not in hud:
    raise SystemExit("Opponent markers do not use live track positions")
if "track_sample(player->distance" not in hud:
    raise SystemExit("Player marker does not use the live track position")
print("HUD minimap audit passed: generated route outline, live racer markers and cleanup.")
