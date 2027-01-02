# Vehicle Dynamics — Stage 2 Design

> Status: Implementation underway; host test harness and CI integration added.
> Target: New Nintendo 3DS XL, fixed 60 Hz simulation.

## Design decision

Use a **grip-limited dynamic bicycle model in track-relative (Frenet) coordinates**. This gives the player independent body heading, meaningful cornering limits, recoverable oversteer and controlled handbrake slides without a full rigid-body physics engine.

### Alternatives considered

1. **Kinematic steering** — very cheap and stable, but the car remains locked to a prescribed path and cannot produce convincing tyre slip or controlled slides. It is the current prototype's general limitation.
2. **Dynamic bicycle model (selected)** — models steering-to-yaw response, tyre grip, slip angle, lateral velocity and road grade. It is inexpensive enough for a single player vehicle at 60 Hz and is a good fit for arcade handling.
3. **Full rigid-body/tire simulation** — offers suspension, wheel loads and more detailed tyre forces, but adds tuning and CPU cost before the game needs that fidelity. It remains a possible later upgrade, not a feature ceiling.

## Coordinate model

The track supplies a local tangent frame:
- (T): forward tangent, including elevation grade.
- (R): horizontal right vector.
- (U): track up vector.
- (kappa): signed track curvature.

Player state stores:
- Track distance and lateral offset.
- Independent body heading relative to the track tangent.
- Speed, filtered steering and yaw rate.
- Slip angle and lateral velocity.
- Current steering angle, grip level and drift amount.
- Lap distance and lap count.

The body frame is rotated around the track up axis by the independent heading. Rendering and chase-camera orientation consume that body frame; track progress remains track-relative.

## Motion integration

At each fixed 1/60-second simulation step:

1. Sample the current track pose once to obtain curvature and grade.
2. Filter steering and calculate a speed-sensitive steering angle.
3. Apply engine, brake, coasting, rolling resistance and grade gravity to speed.
4. Select surface grip from road, shoulder and off-road position.
5. Calculate bicycle-model yaw demand, then limit lateral acceleration by available grip.
6. Integrate body yaw relative to track curvature.
7. Evolve slip angle; the handbrake lowers rear grip and increases controllable slip.
8. Convert body heading minus slip angle into the velocity/course angle.
9. Integrate forward track distance and lateral offset using the Frenet frame.
10. Update lap counters and derived telemetry.

For positive curvature, positive yaw is a right turn. The relative heading update is:

[
dot{psi}=r-kappadot{s}
]

where (r) is body yaw rate and (dot{s}) is forward progress along the track.

Track-relative movement uses the velocity course angle (chi=psi-eta), where (eta) is slip angle:

[
dot{s}=rac{vcos(chi)}{1-kappa d},qquad
dot{d}=vsin(chi)
]

where (d) is lateral offset. The denominator is bounded away from zero for numerical safety.

Elevation affects longitudinal acceleration through the gravity component along the track tangent. Uphill sections reduce acceleration; downhill sections add acceleration. Grip also varies by road surface.

## Controls

- Circle Pad / D-pad: steering.
- A: accelerate.
- B: brake.
- X: headlights toggle (existing).
- Y: handbrake for initiating and sustaining a controlled slide.
- No changes to the existing race pause/exit controls.

## Integration boundaries

- Preserve the existing `VehicleState` fields used by NPC, HUD, audio and rendering.
- Extend `VehicleState` with dynamics telemetry rather than replacing shared interfaces.
- Keep opponent logic unchanged in this stage. NPCs continue to use their existing distance, lateral offset and speed fields.
- Extend the track API only with the shoulder-width accessor needed for surface-grip selection.
- Update player wheel steering animation to use the calculated steering angle.
- Use slip/drift telemetry for tire-scrub audio and existing speed-effect presentation.
- Do not modify track geometry, NPC tuning, race rules or renderer architecture beyond consuming the new player body frame.

## Automated validation

A host-compiled C test harness will link the production `vehicle.c` against deterministic track stubs. It will cover:
- Initialization and finite-state checks.
- Acceleration and braking response.
- Steering and independent heading on a straight.
- Natural heading divergence through a curve when the player does not steer.
- Grip-limited cornering and bounded lateral position.
- Handbrake drift initiation and slip recovery after release.
- Uphill/downhill acceleration differences.
- Lap rollover and long-run numerical stability.

The CI harness tests the production vehicle source; it is not an AI simulation or a substitute for the final owner gameplay test.

## Acceptance criteria

- Existing vehicle interfaces remain source-compatible for NPC, audio, HUD and rendering consumers.
- Independent heading is visible through the existing car model and camera.
- The player can follow curves by steering and can leave the racing line when steering is insufficient.
- Grip limits prevent impossible cornering; braking reduces speed predictably.
- Handbrake produces a controllable, recoverable slide rather than an uncontrolled spin.
- Uphill/downhill grade changes acceleration in the correct direction.
- No NaN/Inf state, unbounded offset or negative forward speed occurs.
- Host dynamics tests, all existing audits and clean devkitPro CI build pass.
- Runtime tuning and physical frame-rate claims remain deferred to the final consolidated verification.
