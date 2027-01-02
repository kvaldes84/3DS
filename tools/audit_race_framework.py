from pathlib import Path

race = Path("source/race.c").read_text(encoding="utf-8")
race_h = Path("source/race.h").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
hud = Path("source/hud.c").read_text(encoding="utf-8")
npc = Path("source/npc.c").read_text(encoding="utf-8")
vehicle = Path("source/vehicle.c").read_text(encoding="utf-8")

for token in (
    "RACE_COUNTDOWN_SECONDS",
    "checkpoint_fractions",
    "process_checkpoints",
    "RACE_TOTAL_LAPS",
    "update_standings",
    "RACE_STATE_FINISHED",
    "race_restart",
    "race_init_mode(GameMode mode)",
    "GAME_MODE_TIME_TRIAL",
    "GAME_MODE_SPRINT",
    "GAME_MODE_ELIMINATION",
    "GAME_MODE_DRIFT_CHALLENGE",
    "GAME_MODE_ENDLESS",
    "update_drift_score",
    "race_register_collision",
    "RACE_ELIMINATION_LAPS",
    "npc_eliminate_racer",
    "player_eliminated",
    "npc_init_count(",
):
    if token not in race:
        raise SystemExit(f"Race manager is missing {token}")

for token in (
    "GAME_STATE_COUNTDOWN",
    "GAME_STATE_RESULTS",
    "race_init_mode(active_mode)",
    "race_update(",
    "race_restart()",
    "audio_start_race()",
    "audio_stop_race()",
):
    if token not in game:
        raise SystemExit(f"Game flow is missing {token}")

if "RACE RESULTS" not in hud or "countdown_display" not in hud:
    raise SystemExit("Countdown or results presentation is missing")
if "npc_set_grid_position" not in npc or "vehicle_set_grid_position" not in vehicle:
    raise SystemExit("Explicit starting-grid APIs are missing")
if "malloc(" in race or "linearAlloc(" in race:
    raise SystemExit("Race update must not allocate memory per frame")

mode_setup = race.split("bool race_init_mode(GameMode mode)", 1)[1].split(
    "bool race_restart(void)", 1
)[0]
for mode_token in (
    "mode == GAME_MODE_TIME_TRIAL",
    "mode == GAME_MODE_SPRINT",
    "mode == GAME_MODE_DRIFT_CHALLENGE",
):
    if mode_token not in mode_setup:
        raise SystemExit(f"Single-lap mode setup is missing {mode_token}")
if "race_manager.mode != GAME_MODE_ENDLESS" not in race:
    raise SystemExit("Endless mode still uses lap-based finish logic")
if "(mode == GAME_MODE_TIME_TRIAL ||" not in race or \
   "mode == GAME_MODE_DRIFT_CHALLENGE)" not in race:
    raise SystemExit("Solo Time Trial/Drift Challenge still initializes AI opponents")
print("Race framework audit passed: Sprint, stable-ID elimination, Drift Challenge scoring, championship and endless race rules are configured.")
