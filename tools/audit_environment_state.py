from pathlib import Path

header = Path("source/environment_state.h").read_text(encoding="utf-8")
source = Path("source/environment_state.c").read_text(encoding="utf-8")
test = Path("tests/environment_state_test.c").read_text(encoding="utf-8")
workflow = Path(".github/workflows/build.yml").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
renderer = Path("source/render.c").read_text(encoding="utf-8")
menu = Path("source/menu.c").read_text(encoding="utf-8")
menu_header = Path("source/menu.h").read_text(encoding="utf-8")
vehicle = Path("source/vehicle.c").read_text(encoding="utf-8")
npc = Path("source/npc.c").read_text(encoding="utf-8")
vehicle_test = Path("tests/vehicle_dynamics_test.c").read_text(encoding="utf-8")
npc_test = Path("tests/npc_ai_test.c").read_text(encoding="utf-8")
audio = Path("source/audio.c").read_text(encoding="utf-8")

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
    "environment_state_get_wet_grip_multiplier",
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
    "environment_state_get_wet_grip_multiplier",
):
    if token not in source:
        raise SystemExit(f"Environment-state implementation is missing: {token}")

for token in (
    "test_initialization_and_clear_preset",
    "test_deterministic_time_and_pause",
    "test_weather_presets",
    "test_large_delta_is_bounded",
    "environment_state_get_wet_grip_multiplier",
):
    if token not in test:
        raise SystemExit(f"Environment-state test is missing: {token}")

if "Test production environment state" not in workflow:
    raise SystemExit("Environment-state host test is not wired into CI")

for token in (
    "environment_state_init(active_environment_preset)",
    "environment_state_update(GAME_FIXED_STEP)",
    "environment_state_set_paused(pause)",
    "environment_state_reset()",
    "&selected_environment",
    "active_environment_preset = selected_environment",
):
    if token not in game:
        raise SystemExit(f"Environment state is not integrated into game flow: {token}")

for token in (
    "MENU_PAGE_WEATHER",
    "ENVIRONMENT_PRESET_COUNT",
    "*selected_environment = environment",
    "SELECT CONDITIONS",
):
    if token not in menu:
        raise SystemExit(f"Weather preset menu is missing: {token}")

if "EnvironmentPreset* selected_environment" not in menu_header:
    raise SystemExit("Menu API does not return the selected weather preset")

for token in (
    '#include "environment_state.h"',
    "update_sky_environment();",
    "sky_day_colors",
    "state->daylight",
    "state->cloud_cover",
    "render_environment_tint_colour",
    "GPU_CONSTANT",
    "C3D_TexEnvColor",
    "effect_add_weather_quad",
    "environment->rain_intensity",
):
    if token not in renderer:
        raise SystemExit(f"Renderer weather integration is missing: {token}")

if "C3D_RenderTargetCreate" in renderer[renderer.index("static void update_sky_environment"):renderer.index("void render_draw(float slider)")]:
    raise SystemExit("Weather sky update must not allocate a render target")

for token in (
    "AUDIO_BUFFER_RAIN",
    "generate_rain_loop",
    "AUDIO_RAIN_CHANNEL",
    "environment->rain_intensity",
):
    if token not in audio:
        raise SystemExit(f"Rain audio integration is missing: {token}")

for token in (
    "environment_state_get_wet_grip_multiplier()",
):
    if token not in vehicle:
        raise SystemExit("Player vehicle grip does not respond to rain")
    if token not in npc:
        raise SystemExit("NPC corner speed does not respond to rain")

if "test_rain_reduces_player_grip" not in vehicle_test:
    raise SystemExit("Player wet-grip regression test is missing")
if "test_rain_reduces_npc_corner_speed" not in npc_test:
    raise SystemExit("NPC wet-grip regression test is missing")
if "source/environment_state.c tests/vehicle_dynamics_test.c" not in workflow:
    raise SystemExit("Vehicle dynamics CI does not link environment state")
if "source/environment_state.c tests/npc_ai_test.c" not in workflow:
    raise SystemExit("NPC AI CI does not link environment state")

print("Environment-state, rendering, audio and wet-grip audit passed.")
