from pathlib import Path

header = Path("source/environment_state.h").read_text(encoding="utf-8")
source = Path("source/environment_state.c").read_text(encoding="utf-8")
test = Path("tests/environment_state_test.c").read_text(encoding="utf-8")
workflow = Path(".github/workflows/build.yml").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")

for token in (
    "ENVIRONMENT_PRESET_CLEAR",
    "ENVIRONMENT_PRESET_OVERCAST",
    "ENVIRONMENT_PRESET_RAIN",
    "ENVIRONMENT_PRESET_DUSK",
    "ENVIRONMENT_PRESET_NIGHT",
    "EnvironmentState",
    "environment_state_init",
    "environment_state_reset",
    "environment_state_update",
    "environment_state_set_paused",
):
    if token not in header:
        raise SystemExit(f"Environment-state API is missing: {token}")

for token in (
    "ENVIRONMENT_DAY_CYCLE_SECONDS",
    "preset_definitions",
    "update_derived_colours",
    "isfinite(delta_seconds)",
    "environment_state.paused",
    "environment_state.elapsed_seconds",
):
    if token not in source:
        raise SystemExit(f"Environment-state implementation is missing: {token}")

for token in (
    "test_initialization_and_clear_preset",
    "test_deterministic_time_and_pause",
    "test_weather_presets",
    "test_large_delta_is_bounded",
):
    if token not in test:
        raise SystemExit(f"Environment-state test is missing: {token}")

if "Test production environment state" not in workflow:
    raise SystemExit("Environment-state host test is not wired into CI")

for token in (
    'environment_state_init(ENVIRONMENT_PRESET_CLEAR)',
    "environment_state_update(GAME_FIXED_STEP)",
    "environment_state_set_paused(pause)",
    "environment_state_reset()",
):
    if token not in game:
        raise SystemExit(f"Environment state is not integrated into game flow: {token}")

print("Environment-state audit passed.")
