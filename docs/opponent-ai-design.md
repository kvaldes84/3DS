# Opponent AI — Stage 5 Design

> Status: Implemented; host NPC tests, audits and clean devkitPro build passed. Runtime opponent quality remains for final verification.
> Scope: NPC opponent logic only. Player handling, shared collision response, track generation, menus, audio and rendering remain unchanged.

## Driving personalities

Seven deterministic tuning profiles define:
- Maximum pace and acceleration/braking.
- Lateral cornering capability.
- Racing-line offset.
- Overtaking willingness.
- Defensive-line strength.
- Off-line recovery strength.
- Controlled-error frequency and severity.

This keeps opponents recognizably different without catch-up boosts or changes to player physics.

## Racing line

Each opponent samples track curvature at the current position and three lookahead points. The resulting profile classifies the bend as approaching, apex or exit:
- Approach: position toward the outside.
- Apex: bias toward the inside.
- Exit: move back toward the outside.
- Straight: return to the driver's preferred lane.

The sign convention preserves the existing track-relative lateral direction.

## Corner braking

A curvature-based speed target uses each driver's lateral acceleration limit. For upcoming curvature samples, the reachable speed is calculated from available distance and the driver's braking capability. Rivals brake before the bend rather than maintaining cruise speed until they reach it.

## Overtaking and defending

- A slower lead vehicle is identified within a forward passing window.
- Candidate lanes are checked against the player and all opponents.
- The rival chooses the clear lane closest to its intended racing line.
- If neither lane is safe, it reduces speed and follows at a controlled gap.
- A faster rival behind causes a stable defensive line, not a blocking swerve.

## Collision avoidance and recovery

Following speed is limited by desired gap and time-to-collision. Collision impulses feed into the NPC's lateral recovery velocity. Off-line rivals increase their lane recovery rate until they return to a safe corridor.

## Performance

The AI uses fixed-size arrays, deterministic tuning and a small number of curvature samples per rival. No per-frame allocations, neural inference or changes to player physics are introduced.

## Automated tests

A host harness links production `source/npc.c` against deterministic vehicle and track stubs. It checks corner braking, approach/apex/exit lines, overtaking, defending, following/braking, recovery and personality differentiation.

## Acceptance criteria

- Rivals brake for upcoming corners according to their own grip and braking profiles.
- Racing lines change through approach, apex and exit phases.
- Overtakes occur only into a clear lane.
- Rivals defend without deliberate contact or blocking.
- Following distance and time-to-collision reduce rear-end impacts.
- Collision-displaced rivals recover smoothly.
- Host AI tests, all audits and clean devkitPro build pass.
- Runtime race quality remains for consolidated final verification.
