from pathlib import Path

menu = Path("source/menu.c").read_text(encoding="utf-8")
menu_h = Path("source/menu.h").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
mode_h = Path("source/game_mode.h").read_text(encoding="utf-8")

for token in (
    "GAME_MODE_SINGLE_RACE",
    "GAME_MODE_SPRINT",
    "GAME_MODE_TIME_TRIAL",
    "GAME_MODE_CHAMPIONSHIP",
    "GAME_MODE_ELIMINATION",
    "GAME_MODE_DRIFT_CHALLENGE",
    "GAME_MODE_ENDLESS",
):
    if token not in mode_h:
        raise SystemExit(f"Mode enum is missing: {token}")
for label in ("SINGLE RACE", "SPRINT", "TIME TRIAL", "CHAMPIONSHIP", "ELIMINATION", "DRIFT CHALLENGE", "ENDLESS"):
    if f'"{label}"' not in menu:
        raise SystemExit(f"Mode menu is missing: {label}")
for token in (
    "MENU_PAGE_MODE",
    "mode_names[GAME_MODE_COUNT]",
    "mode_descriptions[GAME_MODE_COUNT]",
    "mode = (GameMode)(((unsigned)mode + 1u) % GAME_MODE_COUNT)",
    "*selected_mode = mode",
):
    if token not in menu:
        raise SystemExit(f"Mode selection flow is missing: {token}")
if "GameMode* selected_mode" not in menu_h:
    raise SystemExit("Menu API does not return the selected game mode")
if "race_init_mode(active_mode)" not in game:
    raise SystemExit("Game manager does not pass the selected mode to the race manager")
if "save_get_data()" not in menu or "BEST LAP" not in menu or \
   "BEST DISTANCE" not in menu or "saved->sprint[selected_circuit]" not in menu or \
   "saved->elimination[selected_circuit]" not in menu or \
   "saved->drift[selected_circuit]" not in menu:
    raise SystemExit("Mode selection does not display saved mode records")
print("Game mode menu audit passed: seven modes and mode-specific records flow into the game manager.")
