from pathlib import Path

collision = Path("source/collision.c").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
npc = Path("source/npc.c").read_text(encoding="utf-8")
vehicle = Path("source/vehicle.c").read_text(encoding="utf-8")

for token in (
    "obb_overlap",
    "minimum_overlap",
    "COLLISION_RESTITUTION",
    "COLLISION_POSITION_STRENGTH",
    "resolve_road_edge",
    "COLLISION_BARRIER_RECOVERY_GAIN",
    "collision_consume_event",
):
    if token not in collision:
        raise SystemExit(f"Collision implementation is missing {token}")

if "vehicle_apply_collision" not in vehicle:
    raise SystemExit("Player vehicle impact response is missing")
if "npc_apply_collision" not in npc or "impact_lateral_speed" not in npc:
    raise SystemExit("Opponent impact response is missing")

vehicle_step = game.find("vehicle_update(input_get_state(), GAME_FIXED_STEP)")
npc_step = game.find("npc_update(GAME_FIXED_STEP)")
collision_step = game.find("collision_update(GAME_FIXED_STEP)")
if min(vehicle_step, npc_step, collision_step) < 0 or not (
    vehicle_step < npc_step < collision_step
):
    raise SystemExit("Collision resolution must run after player and NPC movement")

if "npc_consume_player_collision_event" in npc:
    raise SystemExit("Legacy NPC-owned collision event path remains")
if "linearAlloc(" in collision or "malloc(" in collision:
    raise SystemExit("Collision update must not allocate memory per frame")

print("Collision audit passed: SAT contact, impact response, barrier recovery and fixed-step ownership are integrated.")
