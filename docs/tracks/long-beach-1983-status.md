# Long Beach 1983 — implementation status

The Long Beach route is an intentionally provisional arcade approximation, not a surveyed reconstruction.

## Current implementation

- Separate selectable circuit ID: `long_beach_1983`.
- North Ridge remains the default selection in the circuit selector and retains its inland environment.
- Long Beach uses a clockwise closed spline with a target centreline length of approximately 3,275 m.
- Runtime road, shoulders, edge markings and corner kerbs are generated from the same spline used by vehicle sampling.
- Long Beach uses a flat coastal ground profile and a first-pass cityscape made from reused low-cost box geometry.
- The CI route audit checks winding, self-intersection, route length tolerance and maximum spline sample gap.

## Current limitations

- The route shape is approximate and has not been visually compared against the period map in a georeferenced coordinate system.
- The urban scene is a blockout. It does not yet contain detailed period buildings, a convincing marina/waterfront, bridge structures, garage underpass, grandstands, period pit buildings, crowds or sponsor/event signage.
- The existing pit-lane generator is reused as a first pass; pit entry/exit and race-session behaviour still need dedicated Long Beach review.
- No emulator or physical New Nintendo 3DS XL validation has been completed.

## Validation

- Route geometry audit: passing in GitHub Actions run #238.
- 3DS compilation: the first attempt failed because `consoleExit` is not provided by the installed libctru API. The unsupported call has been removed; a fresh build is pending.
- Do not treat this circuit as complete until the .3dsx builds and runs in Azahar, with North Ridge regression checks.
