from pathlib import Path

game = Path("source/game.c").read_text(encoding="utf-8")
hud = Path("source/hud.c").read_text(encoding="utf-8")
hud_h = Path("source/hud.h").read_text(encoding="utf-8")

for token in (
    "GAME_CHAMPIONSHIP_ROUNDS 4u",
    "game_track_ids[GAME_CHAMPIONSHIP_ROUNDS]",
    "championship_points_table[8]",
    "game_record_championship_heat(void)",
    "game_championship_points(standings[i].position)",
    "championship_heat + 1u < GAME_CHAMPIONSHIP_ROUNDS",
    "game_unload_track();",
    "game_load_track(game_track_ids[track_index])",
    'snprintf(active_track_id, sizeof(active_track_id), "%s",',
    "championship_racer_points[racer] +=",
    "hud_set_championship_summary(championship_points",
):
    if token not in game:
        raise SystemExit(f"Championship progression is missing: {token}")
if "hud_draw_championship_summary" not in hud or \
   "CHAMPIONSHIP COMPLETE" not in hud:
    raise SystemExit("Championship final results presentation is missing")
if "hud_set_championship_summary" not in hud_h:
    raise SystemExit("HUD championship summary API is missing")
print("Championship audit passed: four circuit rounds, points and final summary are integrated.")
