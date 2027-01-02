#include "multiplayer_protocol.h"

#include <string.h>

#define MULTIPLAYER_PACKET_INPUT 1u
#define MULTIPLAYER_PACKET_SNAPSHOT 2u
#define MULTIPLAYER_MAX_SPEED_CM_S 10000u
#define MULTIPLAYER_MAX_DISTANCE_MM 100000000u
#define MULTIPLAYER_MAX_LATERAL_MM 20000
#define MULTIPLAYER_MAX_HEADING_MRAD 6284

static uint16_t read_u16(const uint8_t* input)
{
    return (uint16_t)((uint16_t)input[0] |
                      ((uint16_t)input[1] << 8u));
}

static uint32_t read_u32(const uint8_t* input)
{
    return (uint32_t)input[0] |
           ((uint32_t)input[1] << 8u) |
           ((uint32_t)input[2] << 16u) |
           ((uint32_t)input[3] << 24u);
}

static void write_u16(uint8_t* output, uint16_t value)
{
    output[0] = (uint8_t)(value & 0xFFu);
    output[1] = (uint8_t)(value >> 8u);
}

static void write_u32(uint8_t* output, uint32_t value)
{
    output[0] = (uint8_t)(value & 0xFFu);
    output[1] = (uint8_t)((value >> 8u) & 0xFFu);
    output[2] = (uint8_t)((value >> 16u) & 0xFFu);
    output[3] = (uint8_t)(value >> 24u);
}

static bool input_is_valid(const MultiplayerInputPacket* packet)
{
    return packet != NULL && packet->session_id != 0u &&
           packet->sender_id > 0u && packet->sender_id < 16u &&
           (packet->flags & (uint8_t)~(MULTIPLAYER_INPUT_BRAKE |
             MULTIPLAYER_INPUT_HANDBRAKE |
             MULTIPLAYER_INPUT_HEADLIGHTS)) == 0u;
}

bool multiplayer_encode_input(const MultiplayerInputPacket* packet,
                              uint8_t* output, size_t output_size)
{
    if (!input_is_valid(packet) || output == NULL ||
        output_size < MULTIPLAYER_INPUT_PACKET_SIZE)
        return false;

    output[0] = MULTIPLAYER_PROTOCOL_VERSION;
    output[1] = MULTIPLAYER_PACKET_INPUT;
    output[2] = packet->sender_id;
    output[3] = packet->flags;
    write_u32(&output[4], packet->session_id);
    write_u32(&output[8], packet->sequence);
    write_u16(&output[12], packet->tick);
    output[14] = (uint8_t)packet->steering;
    output[15] = packet->throttle;
    return true;
}

bool multiplayer_decode_input(const uint8_t* input, size_t input_size,
                              MultiplayerInputPacket* packet)
{
    if (input == NULL || packet == NULL ||
        input_size != MULTIPLAYER_INPUT_PACKET_SIZE ||
        input[0] != MULTIPLAYER_PROTOCOL_VERSION ||
        input[1] != MULTIPLAYER_PACKET_INPUT)
        return false;

    MultiplayerInputPacket candidate = {
        .sender_id = input[2],
        .flags = input[3],
        .session_id = read_u32(&input[4]),
        .sequence = read_u32(&input[8]),
        .tick = read_u16(&input[12]),
        .steering = (int8_t)input[14],
        .throttle = input[15]
    };
    if (!input_is_valid(&candidate))
        return false;

    *packet = candidate;
    return true;
}

static bool snapshot_is_valid(const MultiplayerSnapshotPacket* packet)
{
    if (packet == NULL || packet->session_id == 0u ||
        packet->racer_count == 0u ||
        packet->racer_count > MULTIPLAYER_MAX_RACERS)
        return false;

    uint16_t seen = 0u;
    for (unsigned i = 0u; i < packet->racer_count; i++)
    {
        const MultiplayerRacerState* racer = &packet->racers[i];
        if (racer->racer_id >= MULTIPLAYER_MAX_RACERS ||
            racer->speed_cm_s > MULTIPLAYER_MAX_SPEED_CM_S ||
            racer->distance_mm > MULTIPLAYER_MAX_DISTANCE_MM ||
            racer->lateral_mm < -MULTIPLAYER_MAX_LATERAL_MM ||
            racer->lateral_mm > MULTIPLAYER_MAX_LATERAL_MM ||
            racer->heading_mrad < -MULTIPLAYER_MAX_HEADING_MRAD ||
            racer->heading_mrad > MULTIPLAYER_MAX_HEADING_MRAD)
            return false;

        const uint16_t bit = (uint16_t)(1u << racer->racer_id);
        if ((seen & bit) != 0u)
            return false;
        seen |= bit;
    }
    return true;
}

bool multiplayer_encode_snapshot(const MultiplayerSnapshotPacket* packet,
                                 uint8_t* output, size_t output_size,
                                 size_t* written_size)
{
    if (!snapshot_is_valid(packet) || output == NULL ||
        written_size == NULL)
        return false;

    const size_t required = MULTIPLAYER_SNAPSHOT_HEADER_SIZE +
        (size_t)packet->racer_count * MULTIPLAYER_RACER_STATE_SIZE;
    if (required > output_size || required > MULTIPLAYER_MAX_PACKET_SIZE)
        return false;

    output[0] = MULTIPLAYER_PROTOCOL_VERSION;
    output[1] = MULTIPLAYER_PACKET_SNAPSHOT;
    output[2] = packet->racer_count;
    output[3] = 0u;
    write_u32(&output[4], packet->session_id);
    write_u32(&output[8], packet->host_tick);

    for (unsigned i = 0u; i < packet->racer_count; i++)
    {
        const MultiplayerRacerState* racer = &packet->racers[i];
        uint8_t* destination = &output[MULTIPLAYER_SNAPSHOT_HEADER_SIZE +
            (size_t)i * MULTIPLAYER_RACER_STATE_SIZE];
        destination[0] = racer->racer_id;
        destination[1] = racer->flags;
        write_u16(&destination[2], racer->speed_cm_s);
        write_u32(&destination[4], racer->distance_mm);
        write_u16(&destination[8], (uint16_t)racer->lateral_mm);
        write_u16(&destination[10], (uint16_t)racer->heading_mrad);
    }

    *written_size = required;
    return true;
}

bool multiplayer_decode_snapshot(const uint8_t* input, size_t input_size,
                                 MultiplayerSnapshotPacket* packet)
{
    if (input == NULL || packet == NULL ||
        input_size < MULTIPLAYER_SNAPSHOT_HEADER_SIZE ||
        input[0] != MULTIPLAYER_PROTOCOL_VERSION ||
        input[1] != MULTIPLAYER_PACKET_SNAPSHOT || input[3] != 0u)
        return false;

    const uint8_t racer_count = input[2];
    if (racer_count == 0u || racer_count > MULTIPLAYER_MAX_RACERS)
        return false;

    const size_t expected = MULTIPLAYER_SNAPSHOT_HEADER_SIZE +
        (size_t)racer_count * MULTIPLAYER_RACER_STATE_SIZE;
    if (input_size != expected || expected > MULTIPLAYER_MAX_PACKET_SIZE)
        return false;

    MultiplayerSnapshotPacket candidate;
    memset(&candidate, 0, sizeof(candidate));
    candidate.session_id = read_u32(&input[4]);
    candidate.host_tick = read_u32(&input[8]);
    candidate.racer_count = racer_count;

    for (unsigned i = 0u; i < racer_count; i++)
    {
        const uint8_t* source = &input[MULTIPLAYER_SNAPSHOT_HEADER_SIZE +
            (size_t)i * MULTIPLAYER_RACER_STATE_SIZE];
        MultiplayerRacerState* racer = &candidate.racers[i];
        racer->racer_id = source[0];
        racer->flags = source[1];
        racer->speed_cm_s = read_u16(&source[2]);
        racer->distance_mm = read_u32(&source[4]);
        racer->lateral_mm = (int16_t)read_u16(&source[8]);
        racer->heading_mrad = (int16_t)read_u16(&source[10]);
    }

    if (!snapshot_is_valid(&candidate))
        return false;

    *packet = candidate;
    return true;
}

bool multiplayer_sequence_is_newer(uint32_t candidate, uint32_t current)
{
    const uint32_t difference = candidate - current;
    return difference != 0u && difference < 0x80000000u;
}
