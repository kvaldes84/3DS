# Collision System — Stage 3 Design

> Status: Implemented; host collision tests and clean devkitPro build passed. Visible barrier geometry and runtime tuning remain pending.
> Target: Fixed 60 Hz simulation; New Nintendo 3DS XL.

## Design

Implement a dedicated collision subsystem that runs after player and opponent movement on each fixed simulation step. It owns contact detection, penetration correction, impact impulses, barrier response and collision audio events.

### Vehicle contact

Use a two-dimensional oriented bounding-box (OBB) model in track-relative coordinates:
- Longitudinal axis: distance along the track.
- Lateral axis: offset from the racing line.
- Player OBB rotates by the player's independent body heading.
- Opponent OBBs use their current track-aligned orientation.
- The separating-axis theorem tests both cars' forward and lateral axes.

For each overlap, select the minimum-penetration axis as the collision normal. Apply a small restitution impulse only when relative velocity is closing. Correct penetration using a mass-weighted positional correction. A per-pair contact latch prevents repeated impact audio while two cars remain in contact.

The player and opponents receive separate response calls, preserving ownership of their state. The collision module does not directly write into their private state arrays.

### Road-edge recovery and barriers

- Asphalt-to-shoulder transition applies a gradual inward correction to outward lateral momentum.
- The outer shoulder boundary is treated as a hard barrier envelope.
- A barrier impact reduces forward speed, reverses outward lateral momentum and nudges body heading away from the boundary.
- Contact state is latched so a continuous scrape does not trigger a new full impact every frame.
- The collision envelope uses the selected track's road and shoulder widths.

The physical barrier envelope is implemented now. Matching visible guardrail/wall geometry is a track-production/rendering task and will be aligned with the same track data during Stage 7.

### Collision audio

The collision system aggregates the strongest player collision event during a simulation step and exposes one consume-once event to the game manager. Existing audio channels and PCM ownership remain in the audio subsystem.

## Alternatives considered

1. **Axis-aligned rectangles** — cheapest, but rotated player impacts are inaccurate and side contacts feel inconsistent.
2. **Oriented rectangles with SAT (selected)** — low cost for eight cars and accurate enough for racing impacts.
3. **Full 3D convex collision** — unnecessary for cars constrained to a road surface; vertical contact is not part of this stage.

## Automated tests

A host C harness links the production collision module against deterministic vehicle, NPC and track stubs. It checks:
- No contact at safe separation.
- Player rear-end and side impacts.
- Impact impulse, panning and one-shot contact latching.
- Outer barrier impact and shoulder recovery.
- Opponent-to-opponent contact response.

## Acceptance criteria

- Player and NPC contact produces consistent, mass-weighted impact response.
- Sustained overlap does not generate repeated full collision impulses or repeated audio events.
- Road shoulders remain recoverable; crossing the outer boundary produces a bounded barrier response.
- Collision resolution is deterministic at the fixed simulation step.
- No per-frame allocations are introduced.
- Host collision tests, existing audits and clean devkitPro build pass.
- Runtime collision feel and visible barrier alignment remain for consolidated final verification.
