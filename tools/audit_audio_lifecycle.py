#!/usr/bin/env python3
"""Static audit for race-audio events, buffers and shutdown ownership."""

from pathlib import Path

ROOT = Path(__file__).resolve().parents[1]
audio_c = (ROOT / "source/audio.c").read_text()
audio_h = (ROOT / "source/audio.h").read_text()
npc_c = (ROOT / "source/npc.c").read_text()
collision_c = (ROOT / "source/collision.c").read_text()
npc_h = (ROOT / "source/npc.h").read_text()
game_c = (ROOT / "source/game.c").read_text()

required_audio = (
    "AUDIO_ROAD_CHANNEL",
    "AUDIO_COLLISION_CHANNEL",
    "AUDIO_MUSIC_CHANNEL",
    "AUDIO_MENU_MUSIC_CHANNEL",
    "AUDIO_MUSIC_SAMPLES",
    "AUDIO_BUFFER_ROAD",
    "generate_road_loop",
    "generate_collision_sound",
    "generate_music_loop",
    "melody[3][32]",
    "roots[3][4]",
    "audio_prepare_race_theme",
    "generate_music_loop(music_samples, 0u)",
    "audio_start_menu",
    "audio_stop_menu",
    "allocate_collision_buffer",
    "allocate_music_buffer",
    "music_wave_buffer.looping = true",
    "DSP_FlushDataCache(music_samples,",
    "ndspChnWaveBufAdd(AUDIO_MUSIC_CHANNEL, &music_wave_buffer)",
    "collision_wave_buffer.looping = false",
    "ndspChnWaveBufAdd(AUDIO_COLLISION_CHANNEL, &collision_wave_buffer)",
    "NDSP_WBUF_DONE",
    "ndspChnSetPaused(channels[i], paused)",
    "ndspChnWaveBufClear(AUDIO_ROAD_CHANNEL)",
    "ndspChnWaveBufClear(AUDIO_COLLISION_CHANNEL)",
    "ndspChnWaveBufClear(AUDIO_MUSIC_CHANNEL)",
    "ndspChnWaveBufClear(AUDIO_MENU_MUSIC_CHANNEL)",
    "linearFree(collision_samples)",
    "linearFree(music_samples)",
    "track_get_road_width()",
    "track_get_length()",
    "void audio_play_collision(float intensity, float pan)",
)
for token in required_audio:
    if token not in audio_c:
        raise SystemExit(f"Audio lifecycle is missing: {token}")

if "audio_play_collision(float intensity, float pan);" not in audio_h:
    raise SystemExit("Collision sound API is missing from audio.h")
if "void audio_start_menu(void);" not in audio_h or \
   "void audio_stop_menu(void);" not in audio_h:
    raise SystemExit("Menu music API is missing from audio.h")
if "void audio_prepare_race_theme(unsigned theme_index);" not in audio_h:
    raise SystemExit("Race theme preparation API is missing from audio.h")
if "audio_prepare_race_theme(theme_index)" not in game_c or \
   "track_index + (unsigned)active_mode * 2u" not in game_c:
    raise SystemExit("Circuit/mode soundtrack selection is not connected to track loading")
prepare_start = audio_c.index("void audio_prepare_race_theme(")
prepare_end = audio_c.index("void audio_start_race(", prepare_start)
prepare = audio_c[prepare_start:prepare_end]
if "generate_music_loop(music_samples, theme_index % 3u)" not in prepare or \
   "DSP_FlushDataCache(music_samples," not in prepare:
    raise SystemExit("Race theme is not generated and cache-flushed before playback")

if "npc_apply_collision" not in npc_c or \
   "impact_lateral_speed" not in npc_h:
    raise SystemExit("NPC collision response API is missing")

for token in (
    "obb_overlap",
    "collision_update",
    "collision_consume_event",
    "vehicle_apply_collision",
    "npc_apply_collision",
    "barrier_contact_side",
):
    if token not in collision_c:
        raise SystemExit(f"Collision subsystem is missing: {token}")

if "collision_update(GAME_FIXED_STEP)" not in game_c or \
   "collision_consume_event(" not in game_c or \
   "audio_play_collision(collision_intensity, collision_pan)" not in game_c:
    raise SystemExit("The fixed-step game loop does not forward collision events to audio")
if not (game_c.index("audio_start_menu();") < game_c.index("menu_run(") <
        game_c.index("audio_stop_menu();")):
    raise SystemExit("Menu music does not start/stop around the menu lifecycle")

exit_start = audio_c.index("void audio_exit(void)")
ndsp_exit = audio_c.index("ndspExit()", exit_start)
collision_free = audio_c.index("linearFree(collision_samples)", exit_start)
music_free = audio_c.index("linearFree(music_samples)", exit_start)
if ndsp_exit > collision_free or ndsp_exit > music_free:
    raise SystemExit("PCM memory is freed before NDSP shuts down")

for function_name, next_name in (
    ("void audio_start_race(", "void audio_update("),
    ("void audio_set_paused(", "void audio_stop_race("),
    ("void audio_stop_race(", "void audio_exit("),
):
    start = audio_c.index(function_name)
    end = audio_c.index(next_name, start + len(function_name))
    if "AUDIO_MUSIC_CHANNEL" not in audio_c[start:end]:
        raise SystemExit(f"Music channel lifecycle missing in {function_name}")

update_start = audio_c.index("void audio_update(")
update_end = audio_c.index("void audio_play_collision(", update_start)
audio_update = audio_c[update_start:update_end]
if "linearAlloc(" in audio_update or "linearFree(" in audio_update:
    raise SystemExit("Audio update performs a forbidden per-frame allocation")

print("Audio lifecycle audit passed: three procedural music themes, circuit/mode selection, road loop, panned collision one-shot, pause/stop cleanup and NDSP buffer ownership.")
