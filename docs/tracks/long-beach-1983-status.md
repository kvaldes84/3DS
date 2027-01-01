# Long Beach 1983 — implementation status

The Long Beach route is an intentionally provisional arcade approximation, not a surveyed reconstruction.

## Current implementation

- Separate selectable circuit ID: `long_beach_1983`.
- North Ridge remains available as a separate circuit.
- The launch flow now uses a graphical title screen with a **Circuit** option, followed by a separate circuit list.
- The circuit list supports North Ridge and Long Beach 1983; D-pad selects, A confirms, and B returns.
- Long Beach uses a clockwise closed spline with a target centreline length of approximately 3,275 m.
- Runtime road, shoulders, edge markings and corner kerbs are generated from the same spline used by vehicle sampling.
- Long Beach uses a flat coastal ground profile and a first-pass cityscape made from reused low-cost box geometry.
- The track vertex upload now flushes its CPU data cache before GPU submission.
- Track sampling reads the active circuit's sampling configuration.
- The CI route audit checks winding, self-intersection, route length tolerance and maximum spline sample gap.

## Latest Azahar test report

The owner confirmed that the circuit selector worked, Long Beach could be selected, and the bottom-screen HUD displayed normally. The top-screen 3D image became severely corrupted after Long Beach loaded.

The missing GPU data-cache flush on the uploaded track vertex buffer was identified and corrected as a credible cause of the top-screen corruption. This is a code-level diagnosis, not yet a confirmed runtime fix; the next Azahar test must verify it.

## Current limitations

- The route shape is approximate and has not been visually compared against the period map in a georeferenced coordinate system.
- The urban scene is a blockout. It does not yet contain detailed period buildings, a convincing marina/waterfront, bridge structures, garage underpass, grandstands, period pit buildings, crowds or sponsor/event signage.
- The existing pit-lane generator is reused as a first pass; pit entry/exit and race-session behaviour still need dedicated Long Beach review.
- The latest graphical menu and rendering fix still require a successful build and Azahar verification.
- Physical New Nintendo 3DS XL validation remains outstanding.

## Validation

- Route geometry audit: passing in GitHub Actions run #245.
- NSX runtime mesh audit: passing in GitHub Actions run #245.
- The first build of the graphical menu failed because the menu used an incorrect render-target type name. This was corrected to the libctru/Citro3D target type; a replacement build is pending.
- The latest user test confirms the earlier text selector's circuit selection worked and the bottom HUD was unaffected, but Long Beach top-screen rendering failed.
- PR #4 remains open and draft. Do not merge until the corrected build runs in Azahar and both circuits are visually checked.
