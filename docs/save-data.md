# Persistent Save Data

## Location and format

The application stores data at:

`sdmc:/3ds/ArcadeRacer/ArcadeRacer.sav`

Writes are made to a sibling `.tmp` file and then renamed over the save file. This keeps the previous valid save intact if the application is interrupted before the replacement is complete. If the SD path is unavailable, the game continues with defaults; saving is not allowed to block gameplay.

The binary record contains a magic value, format version, fixed-width record fields, unlock masks and a CRC-32 checksum. Missing, truncated, corrupt or unsupported files are ignored and safe defaults are loaded. The file is not written every frame.

## Stored records

- Single Race: best finish time, best lap time, best finishing position and wins per circuit.
- Time Trial: best lap and total time per circuit and vehicle.
- Championship: highest total points and championship wins.
- Endless: maximum distance and elapsed time per circuit.
- Unlocks: vehicle and paint bitmasks, currently initialized with the existing vehicles and paints unlocked so current selection behaviour is preserved. The selected vehicle and each vehicle's selected paint are also persisted.

The game reports completed results to the save module. The save module owns serialization, validation and file I/O. Failed writes leave the in-memory data available for a later retry and do not interrupt a race.

## Verification

The CI host test compiles the production `source/save.c` with a temporary host file path and verifies default initialization, record updates, unlock flags, CRC validation, persistence across reload, and recovery from a corrupt file. This validates the production serialization and file-write path on the host; it does not replace a real SD-card test on the 3DS.
