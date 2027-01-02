#ifndef ARCADERACER_MULTIPLAYER_TRANSPORT_H
#define ARCADERACER_MULTIPLAYER_TRANSPORT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#include <3ds.h>
#include <3ds/services/uds.h>

#define MULTIPLAYER_TRANSPORT_DATA_CHANNEL 1u

bool multiplayer_transport_init(const char* username);
bool multiplayer_transport_host(void);
bool multiplayer_transport_scan(udsNetworkStruct* network_out);
bool multiplayer_transport_join(const udsNetworkStruct* network);
bool multiplayer_transport_send(uint16_t destination,
                                const void* data, size_t size);
bool multiplayer_transport_receive(void* data, size_t capacity,
                                   size_t* received_size,
                                   uint16_t* sender_node);
bool multiplayer_transport_get_status(udsConnectionStatus* status);
bool multiplayer_transport_is_active(void);
void multiplayer_transport_stop(void);

#endif
