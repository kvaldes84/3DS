# Long Beach 1983 — implementation status

The Long Beach 1983 route is a map-traced arcade approximation. The source map is schematic, not a surveyed engineering drawing, so exact street coordinates and radii remain estimates.

## Current implementation

- Separate selectable circuit ID: `long_beach_1983`; North Ridge remains available.
- Graphical title screen with a **Circuit** option and a separate circuit list.
- Long Beach route now follows the 1983 sequence: Shoreline Drive start/finish, early Shoreline chicane, Linden kink bypassing the old west hairpin, Pine Avenue/Michelob section, Hyatt garage, Convention Center underpass, Seaside Way straight, Le Gasomet hairpin and Bridgestone return.
- Route uses 36 control points, clockwise, scaled to the documented 3,275 m centreline target.
- Route JSON records approximate landmark distances and the source map URL.
- Continuous urban land mesh now extends from x=-1,650 m to x=1,050 m and z=-350 m to z=1,050 m, with a denser parcel grid, downtown streets, sidewalks, waterfront apron, seawall, harbor water, piers and promenade palms.
- The harbor edge was moved south to create a wider continuous urban parcel between the circuit and the waterfront; piers now run from the seawall into the harbor.
- Eight additional CC0 low-detail commercial building instances populate the opposite side of the downtown route, improving skyline coverage without using high-detail hero meshes at distance.
- Kenney City Kit (Commercial) CC0 building models, City Kit (Roads) streetlights/traffic signals, Nature Kit palms and Watercraft Kit speedboats are stored under `assets/source/environment/` with pack-specific license records.
- Build-time converter handles embedded GLB colormaps and simple base-colour materials, baking all selected models to vertex colours; GLB/PBR loading is not performed at runtime.
- Long Beach skyline and waterfront now use detailed source-backed architectural and prop meshes rather than box-only buildings and primitive boat/palm stand-ins.
- North Ridge retains its separate terrain/environment generation.
- GPU cache flush remains in place for the uploaded track vertex buffer.

## Historical and environment research

- Contemporary 1983 AROSC event map and Motor Sport race report.
- Official Grand Prix of Long Beach media guide's 1983 circuit inset.
- RacingCircuits.info 1983 layout map and independent circuit archive.
- 1981 California State Lands Commission Convention Center/Hotel-Boardwalk site plan for the Hyatt, Convention Center, Arena, lagoon, Pine Avenue, Seaside Way and waterfront relationships.

Research and source links are recorded in `docs/tracks/long-beach-1983-environment-research.md`.

## Validation status

- Previous graphical menu, GPU cache-flush, initial city ground and six-building asset-import build passed in GitHub Actions run #248.
- The converter handles ten source models across four CC0 Kenney packs. Run #269 validated conversion and a clean devkitPro build before the latest land expansion.
- Build #272 passed on commit 00096ed0. It includes the expanded ground grid, moved seawall/harbor edge, piers, and eight additional low-detail building instances. The later catch-fencing and street-marking additions are committed separately and need their own CI run.
- The owner's Azahar test confirmed the previous menu and bottom HUD work, but showed top-screen corruption on the earlier Long Beach scene. The cache flush fix has compiled but still needs a fresh Azahar test.
- The expanded ground, asset-based buildings, Hyatt/Convention Center/Arena complex, lagoon, bridges, underpasses, street markings, temporary catch fencing and corrected route have not yet been visually validated in Azahar.
- Physical New Nintendo 3DS XL testing and full-scene frame pacing remain outstanding.

## Remaining environment work

- Add period-specific Hyatt Regency, garage/underpass, Convention Center and Arena architecture based on the 1981 site plan.
- Add source-backed street furniture, pedestrian bridges, race barriers, catch fencing, temporary grandstands, period event signage and marina props.
- Reconcile exact pit-lane entry/exit and the 1983 temporary bridge/barrier arrangement against the AROSC map and period race report.
- Inspect route camera framing and object placement in Azahar, then tune the skyline and LODs to the full-scene 3DS performance budget.

PR #5 is stacked on PR #4 and remains draft/unmerged. Do not merge until both circuits are runtime-verified.
