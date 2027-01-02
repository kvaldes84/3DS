from pathlib import Path

app = Path("source/app.c").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
header = Path("source/game.h").read_text(encoding="utf-8")
makefile = Path("Makefile").read_text(encoding="utf-8")

required_app = (
    "while (aptMainLoop() && game_is_running())",
    "hidScanInput()",
    "game_update(",
    "game_draw(",
    "game_exit()",
)
for token in required_app:
    if token not in app:
        raise SystemExit(f"Application loop is missing {token}")

for forbidden in ("vehicle_update(", "npc_update(", "render_draw(", "audio_update("):
    if forbidden in app:
        raise SystemExit(f"Gameplay implementation leaked into app.c: {forbidden}")

for token in (
    "GAME_STATE_MENU",
    "GAME_STATE_LOADING",
    "GAME_STATE_RACING",
    "GAME_STATE_PAUSED",
    "GAME_STATE_RESULTS",
    "GAME_STATE_EXITING",
    "game_init(",
    "game_update(",
    "game_draw(",
    "game_exit(",
    "audio_set_paused(",
    "hud_set_paused(",
):
    if token not in game + header:
        raise SystemExit(f"Game-state manager is missing {token}")

for forbidden in ("aptMainLoop(", "hidScanInput("):
    if forbidden in game:
        raise SystemExit(f"Main-loop ownership leaked into game.c: {forbidden}")

if "wildcard $(dir)/*.c" not in makefile:
    raise SystemExit("Makefile no longer discovers modular source/*.c files")

print("Game architecture audit passed: app loop, game states and subsystem ownership are separated.")
