# Silverpine Mountain Pass — Full Circuit Mapping Analysis

**Repository state audited:** `roadmap/full-game-development` at `1cfac6d9e5c927c721d2fb180c6e49c59d836cbf`  
**Target:** New Nintendo 3DS XL  
**Status:** Existing fifth-circuit implementation audited; mapping and environment polish in progress.

## 1. Existing circuit inventory

The route pipeline currently validates five closed circuits from JSON source files. All use metre coordinates, X-east/Z-north map projection, closed Catmull–Rom interpolation and 44 runtime samples per control-point span.

| Circuit | Horizontal route length | Minimum horizontal radius | Maximum grade |
|---|---:|---:|---:|
| North Ridge | 3,969.3 m | 69.9 m | 0.0% |
| Long Beach 1983 | 3,275.0 m | 31.3 m | 0.0% |
| Laguna Seca 1987 | 3,058.0 m | 26.4 m | 12.3% |
| Mesa Run Desert | 3,576.9 m | 171.1 m | 9.9% |
| Silverpine Mountain Pass | 3,302.8 m | 155.4 m | 14.4% |

The route lengths above are horizontal spline lengths reported by `tools/track_route_pipeline.py`. Runtime `track_get_length()` includes the elevation component and can therefore differ.

## 2. Silverpine source-map definition

- Track ID: `silverpine_pass`
- 24 original control points, closed loop.
- Clockwise winding.
- 12 m road width and 2.5 m shoulders.
- 44 samples per span: 1,056 generated route samples.
- Source coordinate bounds: approximately X -572 m to +581 m, Z -480 m to +460 m.
- Elevation range: -2 m to +108 m, giving 110 m total relief.
- Start/finish is in the southern valley at (0, 0, -480.49).
- Highest control point is near the northern ridge at (-409.82, 108, 337.92).

### Mapped sectors

| Approx. distance | Sector | Elevation character |
|---|---|---|
| 0–450 m | Valley start and western approach | Low valley, gradual climb |
| 450–820 m | Western mountainside | Sustained climb to about 78 m |
| 820–1,220 m | Upper western ridge | Climb through linked direction changes to the 108 m summit |
| 1,220–1,660 m | Summit crest | High, flowing ridge transition |
| 1,660–2,090 m | Eastern ridge descent | Descending sweepers, 82 m to 31 m |
| 2,090–2,500 m | Eastern face | Technical descent and lower switchback transition |
| 2,500–3,303 m | Valley return | Lower, flowing return to the start |

## 3. Mapping diagnosis

The original route passes the geometry validator: it is closed, has no sampled self-intersection, has a 3.59 m maximum sample gap and a 14.4% maximum grade. Its 155.4 m minimum radius, however, and the curvature-sign distribution show that the path is too consistently oval-shaped for the intended mountain-pass character. Most of the course bends in the same direction. The route description promises linked sweepers and technical transitions, but the control-point path does not create enough sustained left/right change.

The elevation profile is useful and should be preserved: a long valley-to-ridge climb, a high crest, and a descending eastern section. The mapping revision should reshape selected west and east ridge control points to create two readable S-bend sequences without adding a hairpin that would compromise the road width, opponent lines or collision envelope.

### Revised mapping acceptance targets

- Preserve the southern valley start and clockwise loop.
- Preserve the 110 m elevation profile and the main climb/crest/descent rhythm.
- Keep horizontal route length within 3.2–3.4 km.
- Keep minimum horizontal radius at or above 90 m.
- Keep maximum grade at or below 20%.
- Keep maximum runtime sample gap below 8 m.
- Require at least four meaningful curvature-direction transitions, measured only where absolute curvature exceeds 0.0015 m⁻¹.
- Reject any sampled self-intersection.
- Preserve adequate separation between nonadjacent road sections.

## 4. Runtime and hardware budget

Current host integration output for Silverpine:

- Runtime track length: 3,313.7 m.
- Environment mesh: 26,580 vertices.
- Registered static shadow casters: 165.
- Shared environment vertex allocation: 81,920 vertices.
- Shared track vertex allocation: 65,536 vertices.
- Track sample allocation: 2,048 samples.
- Terrain proximity cache: up to 1,024 route points, sampled at approximately 6 m.
- Elevated-ground height probes: 96 route samples.

Silverpine currently consumes about 32.5% of the environment vertex ceiling and leaves 55,340 vertices of headroom. The fixed `EnvironmentVertex` layout is seven floats (28 bytes), so the current generated Silverpine environment payload is approximately 744 KB. These are source/host measurements, not physical-console memory or frame-time measurements.

The route revision remains at 1,056 samples, below the 2,048-sample capacity. Track geometry and environment geometry must stay comfortably below their fixed arrays; environment generation must fail rather than silently truncate. Static scenery should be built once at track initialization and reused by both stereo eyes, with no new per-frame geometry generation, texture allocation or render pass.

## 5. Existing scenery and reusable objects

Silverpine already reuses the shared environment systems:

- Inland terrain mesh and adaptive road-clearance subdivision.
- Grass verges and gravel runoff.
- Safety barriers and posts.
- Low-poly pine trees and tree billboards.
- Pit lane, garages, pit wall and timing tower.
- Start/finish stripe and grid boxes.
- Marshal posts and signs.
- Grandstands and baked spectator figures.
- Shared shadow-caster registration and static shadow baking.

The Silverpine-specific additions are a cool high-altitude sky palette and a rock-face placement pass. The current rock-face pass is composed largely of generic boxes; it should be upgraded to irregular low-poly rock outcrops and layered mountain silhouettes while retaining the existing pine, barrier, pit, grandstand and signage implementations.

## 6. Environment mapping improvements

1. Give Silverpine a dedicated mountain terrain height profile instead of reusing the generic inland rolling profile unchanged.
2. Interpolate the nearest route-ground height between cached road probes for Silverpine. The current nearest-probe selection can produce height steps between the 96 probe locations.
3. Add layered ridge silhouettes around the existing terrain footprint, using low-polygon triangles and the existing vertex-colour lighting path.
4. Replace box-like rock faces with irregular faceted outcrops, keeping the same placement cadence and shared shadow-caster path.
5. Retain the existing pine tree and billboard mix; use density and placement to frame the route rather than filling every terrain cell.
6. Reuse existing safety barriers on exposed sections and avoid duplicate overlapping rails.
7. Keep the existing Silverpine sky palette and weather/day-night system.

No new texture, shader stage, dynamic shadow pass or third-party asset is required.

## 7. Implementation and verification sequence

1. Revise the route control points and strengthen the route-specific curvature audit.
2. Implement the Silverpine-specific ground-height interpolation/profile.
3. Add layered mountain terrain silhouettes and faceted rock outcrops using the existing static environment mesh.
4. Extend host integration tests to report track/environment vertex counts and enforce safe headroom.
5. Run all route audits, track/environment integration tests, source audits and the clean devkitPro build.
6. Record the generated `.3dsx` artifact and exact commit.

The final visual shape, collision feel, camera sightlines, stereo comfort, frame pacing and physical memory use still require the one consolidated Azahar/New Nintendo 3DS XL verification. CI geometry acceptance does not prove those runtime properties.
