# Track route data

These JSON files are the source of truth for runtime circuit control points.

## Coordinate format

- Units: metres.
- Map coordinates: X east, Z north.
- Runtime control points: `[x, elevation, z]`.
- `control_points` contains the matching 2D map projection `[x, z]`.
- The first point is the start/finish reference; closure is implicit.
- `direction` records the intended winding on a north-up map.
- Road width, shoulder width, samples per span and target horizontal length are explicit metadata.

Do not rescale a route automatically to force its target length. Adjust the traced points from source evidence, then rerun the geometry pipeline and route-specific audits.

## Build integration

`tools/track_route_pipeline.py` validates the JSON and writes `source/generated_track_routes.h`. The generated header is ignored by Git and recreated by `make` and CI. The runtime keeps its existing Catmull-Rom sampling and track-definition interfaces.


## Current routes

- `north-ridge-circuit-route.json` — North Ridge Circuit.
- `long-beach-1983-route.json` — Long Beach 1983 arcade approximation.
- `laguna-seca-1987-route.json` — pre-1988 Laguna Seca reconstruction.
- `mesa-run-desert-route.json` — original elevated desert circuit.
- `silverpine-mountain-pass-route.json` — original elevated mountain-pass circuit.
