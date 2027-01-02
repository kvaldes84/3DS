# Persistent Save Data

## Location and format

The application stores data at:

`sdmc:/3ds/ArcadeRacer/ArcadeRacer.sav`

Writes are made to a sibling `.tmp` file and then renamed over the save file. This keeps the previous valid save intact if the application is interrupted before the replacement is complete. If the SD path is unavailable, the game continues with defaults; saving is not allowed to block gameplay.

The binary record is format version 3 and contains fixed-width record fields, unlock masks and a CRC-32 checksum. Missing, truncated, corrupt or unsupported files are ignored and safe defaults are loaded. The file is not written every frame.

Version 2 saves are migrated in place to version 3. Migration preserves the four-circuit records, three original vehicle records, selected vehicle/paint and existing unlock masks. The new V8 Grand Tourer and Midnight Purple paint are unlocked for the migrated profile. The migration is written through the same temporary-file/rename path. A failed migration write leaves the migrated values usable in memory and retries on a later save.

## Stored records

- Single Race: best finish time, best lap time, best finishing position and wins per circuit.
- Time Trial: best lap and total time per circuit and vehicle.
- Championship: highest total points and championship wins.
- Endless: maximum distance and elapsed time per circuit.
- Unlocks: vehicle and paint bitmasks, currently initialized with the existing vehicles and paints unlocked so current selection behaviour is preserved. The selected vehicle and each vehicle's selected paint are also persisted.

The current vehicle roster is NSX, Aero GT, Rally Compact and V8 Grand Tourer. The paint roster contains six finishes, including Midnight Purple.

The game reports completed results to the save module. The save module owns serialization, validation and file I/O. Failed writes leave the in-memory data available for a later retry and do not interrupt a race.

## Verification

The CI host test compiles the production `source/save.c` with a temporary host file path and verifies default initialization, record updates, unlock flags, CRC validation, persistence across reload, version-2 migration and recovery from a corrupt file. This validates the production serialization and file-write path on the host; it does not replace a real SD-card test on the 3DS.
