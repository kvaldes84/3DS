# Silverpine Mountain Pass — Full Circuit Mapping Analysis

**Repository:** `kvaldes84/3DS`  
**Implementation branch:** `roadmap/full-game-development`  
**Mapping/environment implementation:** `b4446b729b69dcc46134dbc82cd94770589e53ca` (follow-up initialization optimization: `d8713a20cb5fe0891032fabc4ceaa8ac82b72ce8`)  
**Target:** New Nintendo 3DS XL  
**Status:** Revised route and mountain environment implemented; host integration and clean devkitPro build/package passed.

## 1. Existing circuit inventory

The route pipeline validates five closed circuits from JSON source files. All use metre coordinates, X-east/Z-north map projection, closed Catmull–Rom interpolation and 44 runtime samples per control-point span.

| Circuit | Horizontal route length | Minimum horizontal radius | Maximum grade |
|---|---:|---:|---:|
| North Ridge | 3,969.3 m | 69.9 m | 0.0% |
| Long Beach 1983 | 3,275.0 m | 31.3 m | 0.0% |
| Laguna Seca 1987 | 3,058.0 m | 26.4 m | 12.3% |
| Mesa Run Desert | 3,576.9 m | 171.1 m | 9.9% |
| Silverpine Mountain Pass — revised | 3,304.6 m | 94.4 m | 14.4% |

The route lengths above are horizontal spline lengths reported by `tools/track_route_pipeline.py`. Runtime `track_get_length()` includes the elevation component and can therefore differ.

## 2. Silverpine source-map definition

- Track ID: `silverpine_pass`
- 24 original control points, closed loop.
- Clockwise winding.
- 12 m road width and 2.5 m shoulders.
- 44 samples per span: 1,056 generated route samples.
- Source coordinate bounds: approximately X -569 m to +581 m, Z -480 m to +460 m.
- Elevation range: -2 m to +108 m, giving 110 m total relief.
- Start/finish is in the southern valley at (0, 0, -480.49).
- Highest control point is near the northern ridge at (-409.82, 108, 337.92).
- The southern start, broad valley return, western climb, summit and eastern descent are preserved.

### Revised mapped sectors

| Approx. distance | Sector | Elevation character |
|---|---|---|
| 0–450 m | Valley start and western approach | Low valley, gradual climb |
| 450–820 m | Western mountainside | Sustained climb to about 78 m |
| 820–1,220 m | Upper western ridge S-bends | Linked direction changes during the climb to the 108 m summit |
| 1,220–1,660 m | Summit crest | High, flowing ridge transition |
| 1,660–2,090 m | Eastern ridge descent | Descending sweepers, 82 m to 31 m |
| 2,090–2,500 m | Eastern face S-bends | Technical descent and second linked direction-change sequence |
| 2,500–3,305 m | Valley return | Lower, flowing return to the start |

## 3. Mapping diagnosis and revision

The original 24-point route was a valid closed loop, but its 155.4 m minimum radius and curvature-sign distribution made it read too much like a broad oval. Most of the course bent in the same direction, despite the intended mountain-pass character.

The west and east ridge control points have now been reshaped while preserving the original 110 m elevation profile and the overall clockwise loop. The revised path remains a 24-point route and adds two linked S-bend sequences.

The revised route passes these acceptance checks:

- 3,304.6 m horizontal spline length.
- 94.4 m minimum horizontal radius (90 m route-specific floor).
- 14.4% maximum grade (20% limit).
- 4.02 m maximum runtime sample gap (8 m limit).
- Six meaningful curvature-direction changes, counted only where absolute curvature exceeds 0.0015 m⁻¹.
- No sampled self-intersection.
- Same 1,056-sample route capacity and southern valley start.

The route-specific audit now checks for meaningful left/right changes, rather than accepting a smooth oval solely because it is closed and within length/grade limits.

## 4. Runtime and hardware budget

Latest host integration output for revised Silverpine:

- Runtime track length: 3,315.5 m.
- Track mesh: 32,544 vertices.
- Environment mesh: 29,586 vertices.
- Registered static shadow casters: 197.
- Shared environment vertex allocation: 81,920 vertices.
- Shared track vertex allocation: 65,536 vertices.
- Track sample allocation: 2,048 samples.
- Terrain proximity cache: up to 1,024 route points, sampled at approximately 6 m.
- Elevated-ground height probes: 96 route samples, now used as line segments for Silverpine ground-height interpolation.

Silverpine uses about 36.1% of the environment vertex ceiling and leaves 52,334 vertices of headroom. The fixed `EnvironmentVertex` layout is seven floats (28 bytes), so the current generated Silverpine environment payload is approximately 828 KB. Track geometry uses about 49.6% of the track vertex ceiling. These are source/host measurements, not physical-console memory or frame-time measurements.

The route remains at 1,056 samples, below the 2,048-sample capacity. Environment generation still fails rather than silently truncating when the fixed vertex allocation is exceeded. Static scenery is generated at track initialization and reused by both stereo eyes; no new per-frame geometry generation, texture allocation or render pass was introduced.

## 5. Existing scenery and reusable objects

Silverpine reuses the shared environment systems:

- Inland terrain mesh and adaptive road-clearance subdivision.
- Grass verges and gravel runoff.
- Safety barriers and posts.
- Low-poly pine trees and tree billboards.
- Pit lane, garages, pit wall and timing tower.
- Start/finish stripe and grid boxes.
- Marshal posts and signs.
- Grandstands and baked spectator figures.
- Shared shadow-caster registration and static shadow baking.

The Silverpine-specific environment now includes:
- A mountain-specific ground-height profile with segment-interpolated route elevation.
- Layered mountain backdrop silhouettes using low-polygon triangles.
- Irregular faceted rock outcrops instead of box-only rock placements.
- The existing cool high-altitude sky palette.

Pines, barriers, pits, grandstands, signs and ground markings remain shared implementations rather than duplicated Silverpine-only systems.

## 6. Environment mapping and implementation details

1. **Mountain ground profile:** Silverpine now projects terrain queries onto the nearest cached route segment and interpolates route elevation along that segment. This avoids the abrupt height steps caused by choosing only the nearest one of 96 isolated probe points. Segment X/Z vectors and inverse squared lengths are precomputed once when the cache is built, avoiding repeated per-vertex divisions. The existing elevated-terrain behaviour for the other circuits remains on its previous path.
2. **Mountain slopes:** The mountain-only ground profile rises away from the road with a bounded 58 m slope contribution and low-amplitude ridge variation. The road corridor remains aligned with the route elevation.
3. **Backdrop:** Four layered ridge bands, each built from 14 low-polygon triangles, frame the course without textures or a new draw pass.
4. **Rock outcrops:** Existing rock placement cadence is retained, but each box is replaced with an irregular faceted low-poly outcrop. The shared static shadow-caster path is reused. Six ring directions are constant data, avoiding per-rock trigonometric setup.
5. **Vegetation:** Existing pine trees and billboards are retained to frame the route; no dense per-cell vegetation generation is added.
6. **Safety:** Existing outer-corner barriers and support posts remain in use. No second overlapping rail system is added.
7. **Presentation:** Existing Silverpine sky palette and shared weather/day-night transitions remain active.

## 7. Host acceptance results

The host integration test passed for all five circuits. For Silverpine it verified:

- Track initialization and a valid start pose.
- Environment construction without vertex overflow.
- Ground mesh and shadow-caster registration.
- Track mesh below 45,000 vertices.
- Environment mesh below 50,000 vertices.
- Shadow-caster count below 256.
- No large ground-height discontinuity along a sampled 40 m lateral offset at 20 m route intervals.

Latest Silverpine host output: 3,315.5 m runtime length, 32,544 track vertices, 29,586 environment vertices and 197 shadow casters.

The clean devkitPro build and package passed in workflow [#53317101332](https://github.com/kvaldes84/3DS/actions/runs/53317101332). Artifacts: `ArcadeRacer-build` 18472129535; `ArcadeRacer-SD-Package` 18473537695; `PICA200-ShadowMap-Probe` 18473461834.

## 8. Remaining verification boundary

The route and environment have passed automated geometry and host mesh tests. They have not yet been visually inspected in Azahar or on a physical New Nintendo 3DS XL.

The remaining consolidated runtime checks are:
- S-bend readability and racing-line quality.
- Road/terrain/rock overlap and barrier placement.
- Camera sightlines over the crest and down the descent.
- Collision feel on the revised corners.
- Stereoscopic comfort.
- Full-scene frame pacing and physical memory use.

CI geometry acceptance does not prove those runtime properties.
