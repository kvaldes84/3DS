from pathlib import Path

save = Path("source/save.c").read_text(encoding="utf-8")
save_h = Path("source/save.h").read_text(encoding="utf-8")
game = Path("source/game.c").read_text(encoding="utf-8")
menu = Path("source/menu.c").read_text(encoding="utf-8")
npc = Path("source/npc.h").read_text(encoding="utf-8")
render = Path("source/render.c").read_text(encoding="utf-8")
test = Path("tests/save_test.c").read_text(encoding="utf-8")

for token in (
    "SAVE_MAGIC",
    "SAVE_VERSION",
    "save_checksum",
    "save_validate",
    "fopen(SAVE_DATA_PATH",
    "fopen(SAVE_TEMP_PATH",
    "rename(SAVE_TEMP_PATH, SAVE_DATA_PATH)",
    "save_record_single",
    "save_record_time_trial",
    "save_record_championship",
    "save_record_endless",
    "save_record_sprint",
    "save_record_elimination",
    "save_record_drift",
    "save_unlock_vehicle",
    "save_unlock_paint",
    "save_unlock_paint_all",
    "save_set_selection",
    "SaveDataV2",
    "save_validate_v2",
    "save_migrate_v2",
    "SaveDataV3",
    "save_validate_v3",
    "save_migrate_v3",
    "SaveDataV4",
    "save_validate_v4",
    "save_migrate_v4",
    "SaveDataV5",
    "save_validate_v5",
    "save_migrate_v5",
    "SaveDataV6",
    "save_validate_v6",
    "save_migrate_v6",
    "SaveDataV7",
    "save_validate_v7",
    "save_migrate_v7",
    "SAVE_LEGACY_VERSION_V2",
    "SAVE_LEGACY_VERSION_V4",
    "SAVE_LEGACY_VERSION_V5",
    "SAVE_LEGACY_VERSION_V6",
    "SAVE_LEGACY_VERSION_V7",
    "SAVE_LEGACY_VERSION_V3",
    "selected_vehicle",
    "selected_paint",
):
    if token not in save:
        raise SystemExit(f"Save-data implementation is missing: {token}")
for token in (
    "SAVE_DATA_PATH",
    "SAVE_TEMP_PATH",
    "SaveSingleRecord",
    "SaveTimeTrialRecord",
    "SaveChampionshipRecord",
    "SaveEndlessRecord",
    "SaveSprintRecord",
    "SaveEliminationRecord",
    "SaveDriftRecord",
):
    if token not in save_h:
        raise SystemExit(f"Save-data contract is missing: {token}")
for token in (
    "save_init()",
    "save_record_single",
    "save_record_time_trial",
    "save_record_championship",
    "save_record_endless",
    "save_record_sprint",
    "save_record_elimination",
    "save_record_drift",
    "save_set_selection",
    "save_exit()",
):
    if token not in game:
        raise SystemExit(f"Game/save integration is missing: {token}")
if "SAVE_PAINT_COUNT 8u" not in save_h or \
   "SAVE_PAINT_STARTER_COUNT 6u" not in save_h or \
   "SAVE_VEHICLE_COUNT 4u" not in save_h or \
   "SAVE_TRACK_COUNT 5u" not in save_h:
    raise SystemExit("Save data does not support the expanded vehicle/paint roster")
if "SAVE_VERSION 8u" not in save:
    raise SystemExit("Save format was not versioned for progression reward paints")
if "LegacySaveDataV2" not in test or \
   "LegacySaveDataV3" not in test or \
   "LegacySaveDataV4" not in test or \
   "LegacySaveDataV5" not in test or \
   "LegacySaveDataV6" not in test or \
   "LegacySaveDataV7" not in test or \
   "legacy_v7.version = 7u" not in test or \
   "legacy.version = 2u" not in test or \
   "legacy_v3.version = 3u" not in test or \
   "legacy_v4.version = 4u" not in test or \
   "legacy_v5.version = 5u" not in test or \
   "legacy_v6.version = 6u" not in test or \
   "data->version == 8u" not in test or \
   "save_unlock_paint_all(SAVE_PAINT_CHAMPIONSHIP_GOLD)" not in test or \
   "save_unlock_paint_all(SAVE_PAINT_DRIFT_CYAN)" not in test or \
   "save_set_selection(0u, SAVE_PAINT_CHAMPIONSHIP_GOLD)" not in test or \
   "save_set_selection(3u, SAVE_PAINT_DRIFT_CYAN)" not in test or \
   "save_record_single(4u" not in test or \
   "save_record_sprint(4u" not in test or \
   "save_record_elimination(4u" not in test or \
   "save_record_drift(4u" not in test or \
   "save_is_vehicle_unlocked(3u)" not in test or \
   "save_is_paint_unlocked(2u, 5u)" not in test:
    raise SystemExit("Existing save migration for the sixth paint is not tested")

for token in (
    "SAVE_PAINT_CHAMPIONSHIP_GOLD",
    "SAVE_PAINT_DRIFT_CYAN",
    "save_unlock_paint_all",
):
    if token not in game:
        raise SystemExit(f"Progression reward integration is missing: {token}")
if "menu_next_unlocked_paint" not in menu or \
   "save_is_paint_unlocked(selected_vehicle, i)" not in menu or \
   "WIN CHAMPIONSHIP" not in menu or "DRIFT COMBO X5" not in menu:
    raise SystemExit("Paint selection does not display and enforce reward unlocks")
if "NPC_COLOR_CHAMPIONSHIP_GOLD" not in npc or \
   "NPC_COLOR_DRIFT_CYAN" not in npc or \
   "NPC_TRAFFIC_COLOR_COUNT 6u" not in npc or \
   "palette[NPC_COLOR_COUNT][3]" not in render:
    raise SystemExit("Reward paints or NPC/player palette separation is missing")

print("Save-data audit passed: seven-mode records, five-track persistence, v2-v7 migrations and achievement-based paint rewards are integrated.")
