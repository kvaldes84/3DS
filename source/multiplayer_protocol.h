#ifndef ARCADERACER_MULTIPLAYER_PROTOCOL_H
#define ARCADERACER_MULTIPLAYER_PROTOCOL_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#define MULTIPLAYER_PROTOCOL_VERSION 1u
#define MULTIPLAYER_MAX_RACERS 8u
#define MULTIPLAYER_MAX_PACKET_SIZE 108u
#define MULTIPLAYER_INPUT_PACKET_SIZE 16u
#define MULTIPLAYER_SNAPSHOT_HEADER_SIZE 12u
#define MULTIPLAYER_RACER_STATE_SIZE 12u

#define MULTIPLAYER_INPUT_BRAKE 0x01u
#define MULTIPLAYER_INPUT_HANDBRAKE 0x02u
#define MULTIPLAYER_INPUT_HEADLIGHTS 0x04u

typedef struct
{
    uint32_t session_id;
    uint32_t sequence;
    uint16_t tick;
    uint8_t sender_id;
    uint8_t flags;
    int8_t steering;
    uint8_t throttle;
} MultiplayerInputPacket;

typedef struct
{
    uint8_t racer_id;
    uint8_t flags;
    uint16_t speed_cm_s;
    uint32_t distance_mm;
    int16_t lateral_mm;
    int16_t heading_mrad;
} MultiplayerRacerState;

typedef struct
{
    uint32_t session_id;
    uint32_t host_tick;
    uint8_t racer_count;
    MultiplayerRacerState racers[MULTIPLAYER_MAX_RACERS];
} MultiplayerSnapshotPacket;

bool multiplayer_encode_input(const MultiplayerInputPacket* packet,
                              uint8_t* output, size_t output_size);
bool multiplayer_decode_input(const uint8_t* input, size_t input_size,
                              MultiplayerInputPacket* packet);
bool multiplayer_encode_snapshot(const MultiplayerSnapshotPacket* packet,
                                 uint8_t* output, size_t output_size,
                                 size_t* written_size);
bool multiplayer_decode_snapshot(const uint8_t* input, size_t input_size,
                                 MultiplayerSnapshotPacket* packet);
bool multiplayer_sequence_is_newer(uint32_t candidate, uint32_t current);

#endif
