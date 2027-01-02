from pathlib import Path

header = Path("source/multiplayer_protocol.h").read_text(encoding="utf-8")
source = Path("source/multiplayer_protocol.c").read_text(encoding="utf-8")
test = Path("tests/multiplayer_protocol_test.c").read_text(encoding="utf-8")
design = Path("docs/stage-11-multiplayer-feasibility.md").read_text(encoding="utf-8")

for token in (
    "MULTIPLAYER_PROTOCOL_VERSION",
    "MULTIPLAYER_MAX_RACERS 8u",
    "MULTIPLAYER_MAX_PACKET_SIZE 108u",
    "MultiplayerInputPacket",
    "MultiplayerSnapshotPacket",
    "multiplayer_encode_input",
    "multiplayer_decode_input",
    "multiplayer_encode_snapshot",
    "multiplayer_decode_snapshot",
    "multiplayer_sequence_is_newer",
):
    if token not in header:
        raise SystemExit(f"Multiplayer protocol contract is missing: {token}")

for token in (
    "input_is_valid",
    "snapshot_is_valid",
    "MULTIPLAYER_MAX_SPEED_CM_S",
    "MULTIPLAYER_MAX_DISTANCE_MM",
    "MULTIPLAYER_MAX_LATERAL_MM",
    "MULTIPLAYER_MAX_HEADING_MRAD",
    "difference < 0x80000000u",
):
    if token not in source:
        raise SystemExit(f"Multiplayer protocol validation is missing: {token}")

for token in (
    "test_input_round_trip",
    "test_input_rejects_invalid_packets",
    "test_eight_racer_snapshot_round_trip",
    "test_snapshot_rejects_invalid_data",
    "test_sequence_wraparound",
):
    if token not in test:
        raise SystemExit(f"Multiplayer protocol test is missing: {token}")

if "UDS_DATAFRAME_MAXSIZE" not in design or "host-authoritative" not in design:
    raise SystemExit("Multiplayer transport design is missing its UDS constraints")

if "malloc(" in source or "calloc(" in source or "realloc(" in source:
    raise SystemExit("Multiplayer packet protocol must remain allocation-free")

print("Multiplayer packet protocol audit passed.")
