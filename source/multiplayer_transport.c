#include "multiplayer_transport.h"

#include <stdlib.h>
#include <string.h>

#include <3ds.h>

#define MULTIPLAYER_WLANCOMM_ID 0x41524352u /* "ARCR" */
#define MULTIPLAYER_NETWORK_ID8 1u
#define MULTIPLAYER_MAX_NODES 8u
#define MULTIPLAYER_SCAN_BUFFER_SIZE 0x4000u

static const char multiplayer_passphrase[] = "ArcadeRacer-3DS-v1";
static udsBindContext multiplayer_bind_context;
static bool multiplayer_uds_initialized;
static bool multiplayer_bind_ready;
static bool multiplayer_hosting;
static bool multiplayer_active;

bool multiplayer_transport_init(const char* username)
{
    if (multiplayer_uds_initialized)
        return true;
    if (username != NULL && strlen(username) > 10u)
        return false;

    const Result result = udsInit(0x3000u, username);
    if (R_FAILED(result))
        return false;

    memset(&multiplayer_bind_context, 0, sizeof(multiplayer_bind_context));
    multiplayer_uds_initialized = true;
    return true;
}

bool multiplayer_transport_host(void)
{
    if (!multiplayer_uds_initialized || multiplayer_active)
        return false;

    udsNetworkStruct network;
    udsGenerateDefaultNetworkStruct(
        &network, MULTIPLAYER_WLANCOMM_ID,
        MULTIPLAYER_NETWORK_ID8, MULTIPLAYER_MAX_NODES);

    const Result result = udsCreateNetwork(
        &network, multiplayer_passphrase,
        sizeof(multiplayer_passphrase), &multiplayer_bind_context,
        MULTIPLAYER_TRANSPORT_DATA_CHANNEL, UDS_DEFAULT_RECVBUFSIZE);
    if (R_FAILED(result))
        return false;

    multiplayer_bind_ready = true;
    multiplayer_hosting = true;
    multiplayer_active = true;
    return true;
}

bool multiplayer_transport_scan(udsNetworkStruct* network_out)
{
    if (!multiplayer_uds_initialized || multiplayer_active ||
        network_out == NULL)
        return false;

    void* scan_buffer = malloc(MULTIPLAYER_SCAN_BUFFER_SIZE);
    if (scan_buffer == NULL)
        return false;

    udsNetworkScanInfo* networks = NULL;
    size_t total_networks = 0u;
    const Result result = udsScanBeacons(
        scan_buffer, MULTIPLAYER_SCAN_BUFFER_SIZE,
        &networks, &total_networks,
        MULTIPLAYER_WLANCOMM_ID, MULTIPLAYER_NETWORK_ID8,
        NULL, false);
    free(scan_buffer);

    if (R_FAILED(result) || networks == NULL || total_networks == 0u)
    {
        free(networks);
        return false;
    }

    bool found = false;
    for (size_t i = 0u; i < total_networks; i++)
    {
        if (networks[i].network.wlancommID == MULTIPLAYER_WLANCOMM_ID &&
            networks[i].network.id8 == MULTIPLAYER_NETWORK_ID8 &&
            networks[i].network.max_nodes >= 2u &&
            networks[i].network.max_nodes <= MULTIPLAYER_MAX_NODES)
        {
            *network_out = networks[i].network;
            found = true;
            break;
        }
    }

    free(networks);
    return found;
}

bool multiplayer_transport_join(const udsNetworkStruct* network)
{
    if (!multiplayer_uds_initialized || multiplayer_active ||
        network == NULL ||
        network->wlancommID != MULTIPLAYER_WLANCOMM_ID ||
        network->id8 != MULTIPLAYER_NETWORK_ID8 ||
        network->max_nodes < (u16)2u ||
        network->max_nodes > (u16)MULTIPLAYER_MAX_NODES)
        return false;

    const Result result = udsConnectNetwork(
        network, multiplayer_passphrase,
        sizeof(multiplayer_passphrase), &multiplayer_bind_context,
        UDS_BROADCAST_NETWORKNODEID, UDSCONTYPE_Client,
        MULTIPLAYER_TRANSPORT_DATA_CHANNEL, UDS_DEFAULT_RECVBUFSIZE);
    if (R_FAILED(result))
        return false;

    multiplayer_bind_ready = true;
    multiplayer_hosting = false;
    multiplayer_active = true;
    return true;
}

bool multiplayer_transport_send(uint16_t destination,
                                const void* data, size_t size)
{
    if (!multiplayer_active || data == NULL || size == 0u ||
        size > UDS_DATAFRAME_MAXSIZE)
        return false;

    const Result result = udsSendTo(
        destination, MULTIPLAYER_TRANSPORT_DATA_CHANNEL,
        UDS_SENDFLAG_Default, data, size);
    return R_SUCCEEDED(result);
}

bool multiplayer_transport_receive(void* data, size_t capacity,
                                   size_t* received_size,
                                   uint16_t* sender_node)
{
    if (received_size != NULL)
        *received_size = 0u;
    if (!multiplayer_active || data == NULL || received_size == NULL ||
        sender_node == NULL || capacity == 0u)
        return false;

    const Result result = udsPullPacket(
        &multiplayer_bind_context, data, capacity,
        received_size, sender_node);
    if (R_FAILED(result))
        return false;

    return *received_size > 0u;
}

bool multiplayer_transport_get_status(udsConnectionStatus* status)
{
    if (!multiplayer_active || status == NULL)
        return false;
    return R_SUCCEEDED(udsGetConnectionStatus(status));
}

bool multiplayer_transport_is_active(void)
{
    return multiplayer_active;
}

void multiplayer_transport_stop(void)
{
    if (multiplayer_bind_ready)
    {
        if (multiplayer_hosting)
            (void)udsDestroyNetwork();
        else
            (void)udsDisconnectNetwork();
        (void)udsUnbind(&multiplayer_bind_context);
    }

    multiplayer_bind_ready = false;
    multiplayer_hosting = false;
    multiplayer_active = false;

    if (multiplayer_uds_initialized)
        udsExit();
    multiplayer_uds_initialized = false;
    memset(&multiplayer_bind_context, 0, sizeof(multiplayer_bind_context));
}
