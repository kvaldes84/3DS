# 06 — Roadmap Execution Log

> Last updated: 2027-01-02
> Active branch: `roadmap/full-game-development`
> Latest implementation commit: `1af6d803ea874621b15729099c779e64671991a0`
> Stacked pull request: [#57 — Separate game-state management and add performance diagnostics](https://github.com/kvaldes84/3DS/pull/57)

This log records implementation progress against `05-master-roadmap.md`. The roadmap remains owner-directed and is not a feature ceiling.

## Milestone status

| Stage | Name | Status | Notes |
|---:|---|---|---|
| 0 | Integrated Baseline | AUDITED — INTEGRATION OPEN | Active implementation stack, repository history, CI, assets and artifacts inspected. The feature stack remains a chain of draft PRs; final integration into main is not complete. |
| 1 | Architecture | IMPLEMENTED + CI PASS | Game-state ownership, fixed-step orchestration, safe subsystem shutdown and frame/update/render-submission diagnostics implemented. Current source audits and clean devkitPro builds pass. Runtime verification remains deferred. |
| 2 | Vehicle Dynamics | IMPLEMENTED + CI PASS | Grip-limited dynamic bicycle model, independent heading, slip angle, handbrake drift, surface grip and grade gravity. Production vehicle.c host tests and clean devkitPro build passed. Runtime tuning remains pending. |
| 3 | Collisions | IMPLEMENTED + CI PASS | SAT-based player/NPC and NPC/NPC response, mass-weighted impulses, one-shot events, shoulder recovery and outer barrier response. Host tests and clean devkitPro build passed. Barrier visuals/runtime feel remain pending. |
| 4 | Race Framework | IMPLEMENTED + CI PASS | Eight-car grid, countdown, three-lap timing, ordered checkpoints, standings, finish/results and restart. Host tests and clean devkitPro build passed. Runtime verification remains pending. |
| 5 | Opponent AI | IMPLEMENTED + CI PASS | Seven tuned rivals, distinct pace/cornering/personality profiles, curvature-aware racing lines and braking, passing, defending, time-to-collision following and collision recovery. Host tests and CI passed; runtime opponent quality remains pending. |
| 6 | Vehicle Platform | IMPLEMENTED + CI PASS | Three selectable vehicles (NSX, Aero GT, Rally Compact), per-model handling/collision dimensions, original generated models, paint selection and full/shadow-LOD integration. Runtime appearance and balance remain pending. |
| 7 | Tracks and Environments | IMPLEMENTED + CI PASS | Four circuits, JSON route source-of-truth, deterministic generation/validation, desert environment and all-track host mesh integration. Runtime scenery, barrier visuals and loading remain pending. |
| 8 | Rendering | ACTIVE — CI PASS, RUNTIME PENDING | Stereo renderer, road normal mapping/lightmap, sky atmosphere, static/dynamic shadows, NPC frustum culling/LOD and pose reuse. Draw/triangle/visible-NPC/stereo/shadow counters, current/minimum free-memory telemetry and cached NPC animation metadata pass CI. Runtime visual correctness and New 3DS performance are unverified. |
| 9 | Audio and Presentation | ACTIVE — CI PASS, RUNTIME PENDING | Procedural engine/opponent/ambience/tire/road/collision audio plus original synth race music; live circuit minimap and circuit-selection wraparound fix. Menu music, broader soundtrack variation and presentation polish remain. |
| 10 | Modes and Progression | NOT STARTED | Persistent records, championships, time trials, endless mode, unlocks and save data remain. |
| 11 | Advanced Expansion | RESEARCH | Weather, day/night, additional content and multiplayer require integrated-game feasibility research and subsequent implementation. |
| 12 | Release Certification | NOT STARTED | Final CI, emulator, physical hardware, performance, memory, licensing and release checks remain. |

## Stage 0 — Baseline audit

- Repository: `kvaldes84/3DS`; default branch: `main`.
- At audit time, `main` ended at `f1c8b1df335998a8fe8a05278a21f20510955fa2` and its README/current-state documentation understated the actual implementation.
- Actual working implementation was at `performance/curvature-only-track-sampling`, commit `102079c7ec83e23d5a38f27c294458bc7243b3db`.
- Existing feature work is a long stack of 31 draft PRs, #6 through #56 (with closed/omitted branches documented in the repository's current-state record). Do not build from stale `main` or accidentally discard the stack.
- Latest recorded build for the active implementation: workflow [#53254524760](https://github.com/kvaldes84/3DS/actions/runs/53254524760), successful. Artifact listings show recent `ArcadeRacer-build`, `ArcadeRacer-SD-Package` and `PICA200-ShadowMap-Probe` artifacts.
- CI audits and build are not runtime verification. Rendering, terrain, shadows, audio, LOD, stereo, performance and physical hardware remain for the one consolidated owner test.
- A local Git clone was unavailable in the current execution environment; repository reads/writes are being performed through the connected GitHub integration and CI.

## Stage 1 — Architecture implementation

### Change set: game-state ownership and diagnostics

- Added `source/game.h` and `source/game.c`.
- Moved menu-to-race initialization, pause/resume state transitions, fixed-step vehicle/NPC updates, camera/audio updates, drawing orchestration and subsystem cleanup into the game module.
- `source/app.c` now owns libctru startup/shutdown, `aptMainLoop()`, input scanning, frame-delta measurement and calls into the game manager.
- Added explicit game states: menu, loading, racing, paused, results and exiting. Results is defined for the race-framework stage; its full flow is not yet implemented.
- Added `source/diagnostics.h` and `source/diagnostics.c`, using libctru `TickCounter` timing to record full-frame, update and render-submission durations, rolling frame average, 60/30 FPS budget overruns and fixed-step counts.
- Render timing is CPU submission/frame synchronization time, not an independent GPU execution timer. Do not label it GPU time.
- Added `tools/audit_game_architecture.py` and `tools/audit_performance_monitor.py`, and wired them into CI.
- PR #57 was opened as a draft on top of the current implementation stack. Its clean CI result is pending at the time of this log update.
- No emulator or physical-hardware verification was performed; it remains deferred until the full roadmap implementation and internal checks are complete.

### Stage 1 acceptance still required

- New CI architecture and diagnostics audits pass.
- Clean devkitPro build and all required artifacts pass.
- Resource cleanup remains safe on partial initialization failure.
- Main-loop/game-state ownership boundaries are confirmed by source audit.
- Future gameplay systems use the game-state manager rather than adding state transitions back into `app.c`.

## Current implementation target

Stage 10 — Modes and Progression is the next major feature group after the current Stage 8/9 implementation work. Existing single-race, three-lap flow is stable and must remain the baseline. Add modes through explicit configuration and isolated mode rules rather than duplicating the game loop or changing default race behaviour. Persistent records and save ownership must be designed against official libctru filesystem APIs before implementation.



## Stage 1 CI evidence

- Workflow: [#53257726963](https://github.com/kvaldes84/3DS/actions/runs/53257726963)
- Commit tested: `c6bdfa2d08930c1de100f6a9c26e3218cb17aade`
- Result: both the complete source-audit job and the clean devkitPro build/package job passed.
- Artifacts: `ArcadeRacer-build` ID `18448054640`; `ArcadeRacer-SD-Package` ID `18448244197`; `PICA200-ShadowMap-Probe` ID `18448638350`.
- Artifact expiration: 2027-01-16.
- This is build/CI evidence only. No emulator or physical hardware claim is made.


## Stage 2 — Vehicle dynamics implementation

- Selected the dynamic bicycle model in Frenet coordinates, documented in `docs/vehicle-dynamics-design.md`.
- Extending the existing vehicle state rather than replacing fields consumed by NPC, HUD, audio and rendering.
- Adding independent heading, yaw rate, lateral velocity, steering angle, slip angle, grip and drift telemetry.
- Adding Y-button handbrake while preserving A acceleration, B brake, X headlights, Circle Pad/D-pad steering, SELECT pause and START exit.
- Track shoulder width is exposed through a read-only accessor so surface grip remains data-driven.
- Adding a host-compiled C test harness that links the production `source/vehicle.c` against deterministic track stubs. It covers acceleration/braking, heading, curve tracking, grip limits, drift/recovery, grade response, lap rollover and long-run finite-state bounds.
- PASSED: host tests compile and run against production `source/vehicle.c`.
- PASSED: all source audits and clean devkitPro `.3dsx`/SD package build in workflow [#53258124314](https://github.com/kvaldes84/3DS/actions/runs/53258124314).
- PENDING: runtime handling and physical performance verification, reserved for the final consolidated owner test.


### Stage 2 CI evidence

- Workflow: [#53258124314](https://github.com/kvaldes84/3DS/actions/runs/53258124314), tested commit `3f8352d1e33f52858cf795cbd1ed432c6ace31cd`.
- Host C test output: `Vehicle dynamics tests passed.`
- Clean devkitPro build, SD package and shadow-map probe: successful.
- Artifacts: `ArcadeRacer-build` 18449343988; `ArcadeRacer-SD-Package` 18450205144; `PICA200-ShadowMap-Probe` 18449905723.
- The build emitted two linker metadata warnings from the toolchain's `crtn.o`; no project C compilation errors were reported.
- Stage 2 implementation/CI acceptance is complete; runtime tuning is still pending.


## Stage 3 — Collision system implementation

- Added a dedicated `collision.c/h` subsystem; it runs after player and NPC movement on each fixed simulation step.
- Vehicle contact uses oriented rectangles and the separating-axis theorem in track-relative coordinates. The player's independent body heading rotates its collision box.
- Closing contacts receive restitution impulses and mass-weighted penetration correction. Player and NPC state remain encapsulated behind `vehicle_apply_collision` and `npc_apply_collision`.
- NPC-to-NPC contacts now receive collision response as well as player-to-NPC contacts.
- Road shoulders apply gradual inward damping; the outer shoulder edge is a hard barrier envelope with speed loss, lateral rebound, heading response and a latched impact event.
- Collision events are aggregated and consumed once by the game manager, which forwards them to the existing collision audio channel.
- Removed the previous NPC-only audio contact detector to avoid duplicate collision ownership.
- PASSED: host collision tests and static collision integration audit in workflow [#53258748143](https://github.com/kvaldes84/3DS/actions/runs/53258748143).
- PASSED: all existing audits, clean devkitPro build and SD package.
- Visible wall/guardrail geometry will be aligned with the same barrier data during Stage 7 track production. Final runtime feel remains deferred to consolidated verification.


### Stage 3 CI evidence

- Workflow: [#53258748143](https://github.com/kvaldes84/3DS/actions/runs/53258748143), tested code commit `3bf36ad93dbe90db3f78afd9d5cf910c02b75342`.
- Collision test output: `Collision system tests passed.`
- Collision audit, all prior source audits and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18449981314; `ArcadeRacer-SD-Package` 18449088485; `PICA200-ShadowMap-Probe` 18449552282.
- Stage 3 implementation/CI acceptance is complete. Barrier visuals and runtime impact tuning remain open for Stage 7 and final consolidated testing.


## Stage 4 — Race framework implementation

- Added `race.c/h` for starting-grid setup, countdown, three-lap race timing, three intermediate checkpoints per lap, start/finish validation, standings and finish state.
- Starting grid: player on the front row; seven opponents staggered in two columns behind.
- The game manager now transitions through COUNTDOWN, RACING and RESULTS; race audio starts on GO and stops at finish.
- A on the results screen restarts the same circuit and returns to countdown; START exits.
- HUD adds countdown, current position, lap/total time, best lap, checkpoint progress and final standings.
- PASSED: host race-framework tests and static race integration audit in workflow [#53259349091](https://github.com/kvaldes84/3DS/actions/runs/53259349091).
- PASSED: vehicle dynamics and collision regression tests, all existing audits and clean devkitPro build/package.
- Championships, selectable race lengths, records and persistent progression remain Stage 10.


### Stage 4 CI evidence

- Workflow: [#53259349091](https://github.com/kvaldes84/3DS/actions/runs/53259349091), tested commit `35a9e7273d59ac65fa0783504292f967168ed8f2`.
- Host outputs: `Vehicle dynamics tests passed.`, `Collision system tests passed.`, `Race framework tests passed.`
- Race integration audit, all prior audits and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18450151135; `ArcadeRacer-SD-Package` 18449148885; `PICA200-ShadowMap-Probe` 18449842005.
- Stage 4 implementation/CI acceptance is complete; runtime race flow remains for final consolidated verification.


## Stage 5 — Opponent AI implementation

- Scope remains isolated to `source/npc.c`, `source/npc.h` and NPC-specific tests. Player vehicle physics, collision resolution, track generation, menus, audio and rendering are unchanged.
- Added per-rival cornering acceleration, racing-line offset, overtake aggression, defensive strength and recovery strength.
- Rivals sample curvature ahead and move outside on approach, toward the apex, then back outside on exit.
- Corner speed targets use each rival's lateral acceleration and braking capability.
- Passing checks both candidate lanes against the player and opponents; unsafe passes fall back to following/braking.
- Faster rivals behind trigger stable defensive-line behaviour.
- Following limits now include time-to-collision; collision-displaced rivals recover toward their preferred corridor.
- Added a host harness linking production `npc.c` and a static AI integration audit. Validation is pending.


### Stage 5 CI evidence

- Workflow: [#53259925155](https://github.com/kvaldes84/3DS/actions/runs/53259925155), tested commit `40c19e6ae1451973baa1ce1a3c3ab01a905875ff`.
- Host output: `Opponent AI tests passed.`
- NPC AI audit, curvature-only sampling audit, all prior audits and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18450212592; `ArcadeRacer-SD-Package` 18451005411; `PICA200-ShadowMap-Probe` 18449569075.
- Stage 5 implementation/CI acceptance is complete; runtime opponent quality remains for final consolidated verification.


## Stage 6 — Vehicle Platform

**Status:** Implemented; host tests, audits and clean devkitPro build passed. Runtime verification remains.

### Changes prepared

- Added `VehicleModelId` and `VehicleDefinition` with three initial vehicle profiles.
- Generalized player mesh selection through `VehicleModelMesh`, with full and shadow-LOD geometry and common body/lamp/wheel part roles.
- Added original procedural Aero GT and Rally Compact meshes. The deterministic Python source generator produces runtime headers during builds; no third-party model assets are used.
- Added vehicle selection and per-vehicle paint selection to the menu flow.
- Routed selected model tuning into acceleration, braking, steering, speed and lateral-grip calculations.
- Updated player collision bounds to match the selected vehicle; NPC collision and rendering dimensions remain on the existing NSX baseline.
- Added host tests and a static integration audit.

### Validation plan

- PASSED: generated both original model headers in CI.
- PASSED: vehicle platform host test and static integration audit.
- PASSED: existing collision, dynamics, NPC, track and renderer audits/regression tests.
- PASSED: clean devkitPro .3dsx and Homebrew Launcher package.
- PASSED: build artifacts uploaded.
- Workflow: [#53262043803](https://github.com/kvaldes84/3DS/actions/runs/53262043803), tested commit `a362bac200ac78d376eee2e46f7589100a41f4f6`.
- Artifacts: `ArcadeRacer-build` 18451590537; `ArcadeRacer-SD-Package` 18450927831; `PICA200-ShadowMap-Probe` 18451262901.
- Runtime model appearance, collision feel and handling balance remain for consolidated emulator verification.


### Stage 6 implementation checkpoint

The first CI attempt exposed a Makefile recipe-placement error: the nested build recipe had become attached to the procedural mesh target. This was corrected by restoring the nested make recipe to `all`. The subsequent workflow passed the complete host audit and clean 3DS build.


## Stage 7 — Tracks and Environments

**Status:** Route-data pipeline implemented; all route audits and clean devkitPro build passed. Content expansion/runtime verification remain.

### Changes prepared

- Promoted the three existing circuit routes into structured JSON source files while preserving every existing control point.
- Added a deterministic validator/generator for winding, finite coordinates, 2D/3D consistency, Catmull-Rom route length, sample gaps, self-intersections and elevation grade.
- Replaced inline route arrays in `source/track.c` with a generated header.
- Updated per-track audits to consume route JSON.
- Added build and CI generation hooks.

### Remaining Stage 7 work

- PASSED: shared route JSON validation/generation and generated-header freshness check.
- PASSED: North Ridge, Long Beach and Laguna Seca route-specific geometry audits.
- PASSED: existing track/curvature and other host regression audits.
- PASSED: clean devkitPro .3dsx and Homebrew Launcher package build.
- Workflow: [#53262834443](https://github.com/kvaldes84/3DS/actions/runs/53262834443), tested commit `9d3b8968a9f02998937d4d6111628d5a6d2906f3`.
- Artifacts: `ArcadeRacer-build` 18451172718; `ArcadeRacer-SD-Package` 18451801168; `PICA200-ShadowMap-Probe` 18451686543.
- IMPLEMENTED: added Mesa Run Desert Circuit (3,576.9m, 20 control points, elevated profile) and its desert terrain, mesa silhouettes, rock formations and scrub.
- IMPLEMENTED: added Mesa route acceptance audit, desert integration audit and a host test that builds all four track/environment combinations.
- PASSED: Mesa route acceptance, static desert integration audit and host environment mesh generation for all four circuits.
- PASSED: clean devkitPro .3dsx and Homebrew Launcher package build.
- Environment mesh counts: North Ridge 23,448; Long Beach 77,484; Laguna Seca 61,812; Mesa Run 30,006 (allocation limit 81,920).
- Fixed a pre-existing Long Beach environment overflow by reducing distant city asset detail and non-essential scenery mesh density; the full environment now builds with 4,436 vertices of headroom.
- Workflow: [#53264475398](https://github.com/kvaldes84/3DS/actions/runs/53264475398), tested commit `f9f4fb0788d0a528a481adb5ba1e814a42f0d91c`.
- Artifacts: `ArcadeRacer-build` 18451209024; `ArcadeRacer-SD-Package` 18452495609; `PICA200-ShadowMap-Probe` 18452375769.
- REMAINING: consolidated emulator verification of road/scenery appearance, collision, camera framing, loading and full-scene frame pacing.


### Mesa Run implementation checkpoint

Mesa Run is now exposed in the circuit-selection menu and registered as an elevated track. Its terrain uses a separate desert profile while retaining the shared track sampling and environment interfaces. The new host integration test exercises North Ridge, Long Beach, Laguna Seca and Mesa Run through track construction and environment mesh generation.


## Stage 8 — Rendering and performance instrumentation

- Added `RenderStats` counters for draw calls, submitted triangles, visible NPCs split by full-detail/LOD, environment/track/effect vertices, environment shadow casters, dynamic shadow-map updates and stereo eyes.
- Wrapped every renderer `C3D_DrawArrays` and `C3D_DrawElements` submission so the draw-call and triangle counters cover all renderer submissions.
- Diagnostics sample current free application memory and free linear allocator space every 60 frames, with an initial post-resource-load snapshot. Minimum free-memory values are retained as low-water marks.
- Added conservative chase-camera frustum culling for NPC render poses. Simulation remains independent; cached visibility is reused for both stereo eyes and the dynamic shadow pass.
- Added one-time per-vertex NPC animation metadata for full and LOD meshes. The cache stores part pivots and wheel/front-wheel/pod/taillamp flags. The hot transform loop now uses cached metadata rather than repeated part-index lookup and classification.
- Added CI source audits for render/memory telemetry and the NPC animation metadata cache.
- First telemetry CI attempt failed because the existing static-vehicle audit still searched for the old direct part-index lamp condition. Updated the audit to recognize the equivalent cached flag. This was an audit expectation mismatch, not a C compile failure.
- PASSED: workflow [#53299572684](https://github.com/kvaldes84/3DS/actions/runs/53299572684), including complete source audits and clean devkitPro build/package. Artifacts: `ArcadeRacer-build` 18466761656; `ArcadeRacer-SD-Package` 18466358239; `PICA200-ShadowMap-Probe` 18466771538.
- PASSED: follow-up memory low-water telemetry and visibility-boundary tests in workflow [#53300121814](https://github.com/kvaldes84/3DS/actions/runs/53300121814). The clean build/package job passed.
- No emulator or physical New Nintendo 3DS XL performance results are claimed.

## Stage 9 — Audio and presentation progress

- Added an original eight-second, 22,050 Hz procedural synth cue using a repeating A-minor / F / C / G progression, lead, bass, chord tones and percussion accents. It is generated once at audio initialization and uses no third-party recording or copyrighted composition.
- The music runs on a dedicated NDSP channel, starts at race start, pauses/resumes with race audio, and is cleared during race shutdown. Its linear PCM buffer is released only after NDSP shuts down.
- Added a live bottom-screen minimap. A 40-point route outline is sampled once after track initialization; the player and opponent markers use current track positions. The minimap is skipped safely if route sampling fails and its state is reset during HUD shutdown.
- Fixed circuit-menu up-navigation: wrapping from the first circuit now selects the final roster entry (Mesa Run), rather than hard-coding the third circuit.
- Added CI source audits for music lifecycle, minimap integration and menu circuit wraparound.
- PASSED: audio-only workflow [#53300676882](https://github.com/kvaldes84/3DS/actions/runs/53300676882), including clean devkitPro build/package.
- PASSED: combined music + minimap + navigation workflow [#53300944580](https://github.com/kvaldes84/3DS/actions/runs/53300944580), including complete source audits and clean devkitPro build/package. Artifacts: `ArcadeRacer-build` 18466512993; `ArcadeRacer-SD-Package` 18467086538; `PICA200-ShadowMap-Probe` 18466159234.
- No emulator or physical-hardware audio, minimap or visual-quality verification is claimed.

