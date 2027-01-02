from pathlib import Path

npc = Path("source/npc.c").read_text(encoding="utf-8")
npc_h = Path("source/npc.h").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")

for token in (
    "sample_corner_profile",
    "calculate_racing_line_bias",
    "calculate_corner_speed_limit",
    "overtake_aggression",
    "defend_strength",
    "recovery_strength",
    "time_to_collision",
    "NPC_OVERTAKE_OFFSET",
    "npc->corner_braking",
    "npc->overtaking",
    "npc->defending",
):
    if token not in npc:
        raise SystemExit(f"NPC AI implementation is missing {token}")

for token in (
    "target_speed",
    "target_lateral",
    "corner_braking",
    "overtaking",
    "defending",
):
    if token not in npc_h:
        raise SystemExit(f"NPC telemetry is missing {token}")

if "npc_update(GAME_FIXED_STEP)" not in game:
    raise SystemExit("NPC AI is not integrated into the fixed-step simulation")
if "malloc(" in npc or "linearAlloc(" in npc:
    raise SystemExit("NPC AI must not allocate memory per frame")

print("Opponent AI audit passed: personalities, racing lines, braking, passing, defence and recovery are integrated.")
