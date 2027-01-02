# Persistent Save Data

## Location and format

The application stores data at:

`sdmc:/3ds/ArcadeRacer/ArcadeRacer.sav`

Writes are made to a sibling `.tmp` file and then renamed over the save file. This preserves the previous valid save if the application is interrupted before replacement completes. If the SD path is unavailable, the game continues with defaults; saving must not block gameplay.

The current binary record is **format version 8**. It contains fixed-width record fields, vehicle/paint unlock masks, selected vehicle/paint values and a CRC-32 checksum. Missing, truncated, corrupt or unsupported files load safe defaults. The file is not written every frame.

## Migration

- Version 7 migrates to v8, preserving all seven-mode records, selected vehicle/paint and the six existing paint unlocks. The two new reward paints start locked.
- Version 6 migrates to v8, preserving all five circuit records, Sprint and Elimination records, four-vehicle data, selection and unlock masks. Drift records and reward paints start empty/locked.
- Version 5 migrates to v8, preserving its available circuit, Sprint, vehicle, selection and unlock data. Elimination, Drift and reward paints start empty/locked.
- Version 4 migrates to v8, preserving its five-circuit and four-vehicle records; newer mode records and reward paints start empty/locked.
- Version 3 migrates to v8 while preserving its four original circuit records and four-vehicle data.
- Version 2 migrates to v8 while preserving its four-circuit and original three-vehicle data, and applying the existing V8 Grand Tourer and Midnight Purple migration.
- All migrations use the same temporary-file/rename path. A failed migration write leaves migrated values usable in memory and retries on a later save.

## Stored records

- **Single Race:** best finish time, best lap time, best finishing position and wins per circuit.
- **Sprint:** best finish time, best finishing position and wins per circuit.
- **Time Trial:** best lap and total time per circuit and vehicle.
- **Championship:** highest cumulative points and championship wins.
- **Elimination:** best finishing position, best winning time and wins per circuit.
- **Drift Challenge:** best score, best combo and run count per circuit.
- **Endless:** maximum distance and corresponding elapsed time per circuit.
- **Selection:** selected vehicle and each vehicle's selected paint.

The current roster is four vehicles (NSX, Aero GT, Rally Compact and V8 Grand Tourer) and eight paint finishes, including Midnight Purple, Championship Gold and Drift Cyan. The original six finishes remain available to every vehicle.

## Unlock status

Vehicle and paint unlock masks are persisted and validated. All four existing vehicles and the original six paint finishes remain unlocked by default. Two additional finishes are earned through gameplay: Championship Gold unlocks for all vehicles after winning a five-round Championship; Drift Cyan unlocks for all vehicles after achieving a maximum x5 combo in Drift Challenge. The menu visibly marks locked paints, skips them during selection, and displays the reward conditions.

## Ownership and failure behaviour

The game reports completed results to the save module. The save module owns serialization, validation and file I/O. Failed writes leave in-memory data available for a later retry and do not interrupt a race.

## Verification

The CI host test compiles the production `source/save.c` with a temporary host file path and verifies default initialization, record updates, unlock flags, CRC validation, persistence across reload, version-2 through version-7 migration and recovery from a corrupt file. This validates the production serialization and file-write path on the host; it does not replace a real SD-card test on the 3DS.
