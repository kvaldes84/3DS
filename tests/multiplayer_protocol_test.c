#include "multiplayer_protocol.h"

#include <assert.h>
#include <stdio.h>
#include <string.h>

static void test_input_round_trip(void)
{
    const MultiplayerInputPacket source = {
        .session_id = 0x1234ABCDu,
        .sequence = 0xFFFFFFFEu,
        .tick = 4095u,
        .sender_id = 7u,
        .flags = MULTIPLAYER_INPUT_BRAKE | MULTIPLAYER_INPUT_HANDBRAKE,
        .steering = -91,
        .throttle = 203u
    };
    uint8_t bytes[MULTIPLAYER_INPUT_PACKET_SIZE];
    MultiplayerInputPacket decoded;
    memset(&decoded, 0, sizeof(decoded));

    assert(multiplayer_encode_input(&source, bytes, sizeof(bytes)));
    assert(multiplayer_decode_input(bytes, sizeof(bytes), &decoded));
    assert(decoded.session_id == source.session_id);
    assert(decoded.sequence == source.sequence);
    assert(decoded.tick == source.tick);
    assert(decoded.sender_id == source.sender_id);
    assert(decoded.flags == source.flags);
    assert(decoded.steering == source.steering);
    assert(decoded.throttle == source.throttle);
}

static void test_input_rejects_invalid_packets(void)
{
    MultiplayerInputPacket packet = {
        .session_id = 1u, .sequence = 1u, .sender_id = 1u
    };
    uint8_t bytes[MULTIPLAYER_INPUT_PACKET_SIZE];

    packet.session_id = 0u;
    assert(!multiplayer_encode_input(&packet, bytes, sizeof(bytes)));
    packet.session_id = 1u;
    packet.sender_id = 0u;
    assert(!multiplayer_encode_input(&packet, bytes, sizeof(bytes)));
    packet.sender_id = 1u;
    packet.flags = 0x80u;
    assert(!multiplayer_encode_input(&packet, bytes, sizeof(bytes)));
    packet.flags = 0u;
    assert(!multiplayer_encode_input(&packet, bytes, 15u));

    assert(multiplayer_encode_input(&packet, bytes, sizeof(bytes)));
    bytes[0] = 2u;
    assert(!multiplayer_decode_input(bytes, sizeof(bytes), &packet));
    bytes[0] = MULTIPLAYER_PROTOCOL_VERSION;
    bytes[1] = 9u;
    assert(!multiplayer_decode_input(bytes, sizeof(bytes), &packet));
}

static void test_eight_racer_snapshot_round_trip(void)
{
    MultiplayerSnapshotPacket source;
    memset(&source, 0, sizeof(source));
    source.session_id = 0x10203040u;
    source.host_tick = 123456u;
    source.racer_count = MULTIPLAYER_MAX_RACERS;
    for (unsigned i = 0u; i < MULTIPLAYER_MAX_RACERS; i++)
    {
        source.racers[i].racer_id = (uint8_t)i;
        source.racers[i].flags = (uint8_t)(i & 1u);
        source.racers[i].speed_cm_s = (uint16_t)(3200u + i * 10u);
        source.racers[i].distance_mm = 123456u + i * 1000u;
        source.racers[i].lateral_mm = (int16_t)(-1200 + (int)i * 300);
        source.racers[i].heading_mrad = (int16_t)(-1800 + (int)i * 400);
    }

    uint8_t bytes[MULTIPLAYER_MAX_PACKET_SIZE];
    size_t written = 0u;
    MultiplayerSnapshotPacket decoded;
    memset(&decoded, 0, sizeof(decoded));

    assert(multiplayer_encode_snapshot(&source, bytes, sizeof(bytes),
                                       &written));
    assert(written == MULTIPLAYER_MAX_PACKET_SIZE);
    assert(multiplayer_decode_snapshot(bytes, written, &decoded));
    assert(decoded.session_id == source.session_id);
    assert(decoded.host_tick == source.host_tick);
    assert(decoded.racer_count == MULTIPLAYER_MAX_RACERS);
    for (unsigned i = 0u; i < MULTIPLAYER_MAX_RACERS; i++)
    {
        assert(decoded.racers[i].racer_id == source.racers[i].racer_id);
        assert(decoded.racers[i].speed_cm_s ==
               source.racers[i].speed_cm_s);
        assert(decoded.racers[i].distance_mm ==
               source.racers[i].distance_mm);
        assert(decoded.racers[i].lateral_mm ==
               source.racers[i].lateral_mm);
        assert(decoded.racers[i].heading_mrad ==
               source.racers[i].heading_mrad);
    }
}

static void test_snapshot_rejects_invalid_data(void)
{
    MultiplayerSnapshotPacket packet;
    memset(&packet, 0, sizeof(packet));
    packet.session_id = 1u;
    packet.racer_count = 2u;
    packet.racers[0].racer_id = 0u;
    packet.racers[1].racer_id = 0u;
    uint8_t bytes[MULTIPLAYER_MAX_PACKET_SIZE];
    size_t written = 0u;

    assert(!multiplayer_encode_snapshot(&packet, bytes, sizeof(bytes),
                                        &written));
    packet.racers[1].racer_id = 1u;
    packet.racers[1].speed_cm_s = 10001u;
    assert(!multiplayer_encode_snapshot(&packet, bytes, sizeof(bytes),
                                        &written));
    packet.racers[1].speed_cm_s = 0u;
    packet.racer_count = MULTIPLAYER_MAX_RACERS + 1u;
    assert(!multiplayer_encode_snapshot(&packet, bytes, sizeof(bytes),
                                        &written));

    packet.racer_count = 1u;
    assert(multiplayer_encode_snapshot(&packet, bytes, sizeof(bytes),
                                       &written));
    assert(!multiplayer_decode_snapshot(bytes, written - 1u, &packet));
    bytes[3] = 1u;
    assert(!multiplayer_decode_snapshot(bytes, written, &packet));
}

static void test_sequence_wraparound(void)
{
    assert(multiplayer_sequence_is_newer(11u, 10u));
    assert(!multiplayer_sequence_is_newer(10u, 10u));
    assert(!multiplayer_sequence_is_newer(9u, 10u));
    assert(multiplayer_sequence_is_newer(1u, 0xFFFFFFFEu));
}

int main(void)
{
    test_input_round_trip();
    test_input_rejects_invalid_packets();
    test_eight_racer_snapshot_round_trip();
    test_snapshot_rejects_invalid_data();
    test_sequence_wraparound();
    puts("Multiplayer protocol tests passed.");
    return 0;
}
