# Track Production Pipeline

## Source of truth

Each circuit has a JSON file in `data/tracks/`. It records:
- stable track ID and display name;
- metre-based X/elevation/Z control points;
- a matching 2D X/Z map projection;
- clockwise/counterclockwise winding;
- road and shoulder widths;
- runtime samples per span;
- target horizontal length and tolerance.

The route files preserve existing control-point geometry; this migration does not intentionally redesign the three current circuits.

## Generation

Run:

```sh
python3 tools/track_route_pipeline.py --generate
python3 tools/track_route_pipeline.py --check
```

The script validates every route and emits `source/generated_track_routes.h`. The runtime still uses the established Catmull-Rom spline and `TrackDefinition` structures. Generated C is not committed; `make` regenerates it before compilation.

## Geometry checks

The shared pipeline checks finite and unique coordinates, matching 2D/3D route data, winding, spline length against a documented tolerance, maximum runtime sample spacing, non-adjacent spline intersections and elevation grade. Detailed route-specific audits remain in place for North Ridge, Long Beach and Laguna Seca.

## Authoring a new circuit

1. Create a JSON route file with the same schema.
2. Trace the centreline from source material; do not scale it automatically to fit the target.
3. Add the file and its C array name to `ROUTES` in `tools/track_route_pipeline.py`.
4. Add a `TrackDefinition`, track selection ID and environment branch.
5. Run the shared pipeline and the route-specific geometry audit.
6. Build and verify road edges, collision, scenery clearances, camera framing and the full scene budget.


## CI checkpoint

Workflow #53262834443 passed the route generator, freshness check, all three route-specific audits and clean devkitPro build. Measured route reports:
- North Ridge: 3,969.3m centreline, 7.18m maximum sample gap, 69.9m minimum radius.
- Long Beach 1983: 3,275.0m centreline, 2.24m maximum sample gap, 31.3m minimum radius.
- Laguna Seca 1987: 3,058.0m centreline, 5.56m maximum sample gap, 26.4m minimum radius, 0.123 maximum grade.


## Mesa Run Desert Circuit

Mesa Run adds a fourth original route and a distinct desert environment. Its 20-point clockwise route is 3,576.9m long, has a 4.90m maximum runtime sample gap, a 171.1m minimum horizontal radius and a 0.099 maximum control-point grade. The conservative inside-line estimate remains above two miles.

The environment adds a sand-coloured adaptive terrain grid, distant layered mesa silhouettes, rock formations, desert scrub, gravel runoff, safety barriers, pit/paddock, start/finish and marshal signage. The track's ground profile uses its own desert dune and mesa-ridge terms while sharing the elevated-course road-probe cache.

CI now compiles and runs a host integration test against all four runtime track/environment combinations. It verifies successful track construction, environment generation, ground mesh presence, and shadow-caster registration. This does not replace emulator visual/performance verification.


## Mesa and environment integration checkpoint

Workflow #53264475398 passed the Mesa-specific route audit, desert environment static audit, host integration test for all four circuits and clean devkitPro build. Environment vertex counts (allocation limit 81,920): North Ridge 23,448; Long Beach 77,484; Laguna Seca 61,812; Mesa Run 30,006.

The host test caught a pre-existing Long Beach overflow. Distant city buildings now use lower-detail meshes, the ground grid and street markings are less dense, catch fencing uses fewer rails/posts, and the downtown scene uses one generic grandstand. The full environment now builds; emulator inspection is still required to confirm that the reductions preserve the intended presentation.
