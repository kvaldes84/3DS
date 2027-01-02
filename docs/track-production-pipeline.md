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
