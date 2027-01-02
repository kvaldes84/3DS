> **Project decision (2027-01-02):** Multiplayer mode is parked by owner direction. The feasibility notes and isolated protocol/UDS prototype are retained as research only; they are not connected to the game, are not an active implementation target, and are not part of release acceptance.

# Stage 11 — Multiplayer Feasibility and Architecture

## Finding

Local wireless multiplayer is technically supported by the current libctru stack through the UDS (NWMUDS) service. The official devkitPro/libctru header exposes network creation, beacon scanning, connection, node binding, packet send/receive, connection-status events and disconnect/eject operations.

Relevant official API:
- `libctru/include/3ds/services/uds.h`: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/services/uds.h
- `libctru/include/3ds/services/soc.h`: https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/services/soc.h

The UDS header defines:
- `UDS_MAXNODES = 16`, including the host.
- `UDS_HOST_NETWORKNODEID = 1`.
- `UDS_DATAFRAME_MAXSIZE = 0x5C6` bytes for user data frames.
- `udsInit`, `udsCreateNetwork`, `udsScanBeacons`, `udsConnectNetwork`, `udsBind`, `udsSendTo`, `udsWaitDataAvailable`, `udsPullPacket`, `udsGetConnectionStatus`, `udsDisconnectNetwork` and `udsExit`.

These declarations establish an available local-wireless transport. They do not establish measured throughput, latency, packet-loss behaviour or compatibility across actual consoles; those require a two-device test.

## Prototype implemented

Two isolated building blocks now exist:

- `source/multiplayer_protocol.c/.h` implements fixed-width, little-endian input and race-snapshot packets, validation, eight-racer bounds and wrap-safe sequence ordering. The maximum eight-racer snapshot is 108 bytes, well below the UDS 0x5C6-byte user-data frame limit.
- `source/multiplayer_transport.c/.h` wraps UDS initialization, host network creation, beacon scanning, client connection, send/receive, connection status and orderly shutdown. It uses a bounded scan allocation only during lobby scanning and does not wait for packets in the frame loop.

Host tests cover packet round-trips, malformed input, duplicate racer IDs, packet bounds and sequence wraparound. CI compiles the protocol tests and audits the UDS API usage. This is a transport/protocol prototype only: it is not yet exposed in the game menu, connected to the race manager, or tested between physical consoles.

## Recommended first target

Build local wireless first, not internet matchmaking. A host-authoritative race with up to eight human racers is within the UDS node-count limit, leaving room for a host and limited session overhead. The actual game roster must remain bounded by the eight-car race framework until a separate larger-grid design is tested.

### Session roles

- One console hosts the race and owns the authoritative race clock, grid, AI, collision resolution, checkpoints, standings and finish state.
- Other consoles send compact player-input packets and receive authoritative state snapshots.
- The host's local player and all remote racers use the same production vehicle/collision systems.
- AI opponents fill empty human slots up to the existing eight-racer capacity.
- A session nonce and protocol version prevent stale or incompatible packets from being accepted.

### Packet model

Use a fixed-width, versioned binary protocol. Do not send C structs directly without explicit field encoding and compile-time size checks.

Client input packet:
- protocol version and packet type
- session nonce
- sender node ID and monotonically increasing sequence
- client input tick
- steering, throttle, brake, handbrake and other supported controls

Host snapshot packet:
- protocol version and packet type
- session nonce and host tick
- race state, countdown/lap/checkpoint/finish data
- one compact state record per racer: stable racer ID, distance, lateral offset, speed, heading and flags

Keep packets far below the 0x5C6-byte UDS data-frame maximum. Send inputs at a modest fixed cadence (initial target 20–30 Hz) while the host simulates at the existing 60 Hz. Remote cars are rendered from timestamped snapshots with interpolation; the host remains authoritative for collisions and results. Do not assume deterministic lockstep across consoles.

### Threading and lifecycle

- Initialize UDS only after the user enters a multiplayer lobby; do not hold the service open in single-player.
- Supply a page-aligned shared-memory buffer of the size required by `udsInit`; preserve explicit ownership until `udsExit`.
- Keep packet parsing and session state in a dedicated `multiplayer.c/.h` subsystem.
- Use bounded, non-blocking packet processing per frame. Never wait for network data inside the fixed-step simulation loop or render path.
- Validate sender, session, packet type, protocol version, lengths, sequence and numeric ranges before applying data.
- Handle host/client disconnects, stale packets, duplicate packets and lobby cancellation.
- Always unbind contexts and destroy/disconnect networks before releasing shared memory or exiting UDS.

## Internet multiplayer

The official SOC header exposes socket support after `socInit`, so TCP/UDP internet transport is also technically available. It is a separate, higher-cost project: public matchmaking, NAT traversal, relay/authoritative server hosting, authentication, abuse controls and service operations are not supplied by libctru. A future internet mode should reuse the packet/session layer and add a transport adapter rather than entangling the race simulation with sockets.

## Risks and required experiments

1. Measure UDS round-trip and one-way snapshot latency between two New Nintendo 3DS XL systems.
2. Measure packet loss and burst behaviour while both consoles run full-scene stereo rendering.
3. Confirm practical maximum human players; UDS's 16-node API limit is not a performance guarantee.
4. Verify host authority and interpolation under packet delay, loss and reordering.
5. Confirm the shared-memory allocation size and alignment against the installed devkitPro headers at implementation time.
6. Test service lifecycle across lobby cancellation, race completion and Home Menu suspension.
7. Keep single-player startup and memory use unchanged when multiplayer is not selected.

## Implementation recommendation

After the weather system's single-player regression checks pass, prototype the transport in isolation with a two-console lobby and ping/snapshot exchange. Do not begin with a full multiplayer race. Once measured transport behaviour is acceptable, implement the host-authoritative session protocol and integrate it through the game manager. Preserve the existing single-player modes and their CI tests throughout.
