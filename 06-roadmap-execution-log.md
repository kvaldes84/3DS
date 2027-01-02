# 06 — Roadmap Execution Log

> Last updated: 2027-01-02
> Active branch: `roadmap/full-game-development`
> Latest circuit implementation commit: `62a31906246e80390069bb7e7c22004ae1c493c8`
> Latest code-bearing commit: `8c05553db2aed96305d47f332ee22a2c4dbe24f8`
> Stacked pull request: [#57 — Separate game-state management and add performance diagnostics](https://github.com/kvaldes84/3DS/pull/57)

This log records progress against `05-master-roadmap.md`. The roadmap remains owner-directed and is not a feature ceiling. CI success is not a substitute for the consolidated emulator and New Nintendo 3DS XL runtime verification reserved for the end.

## Milestone status

| Stage | Name | Status | Notes |
|---:|---|---|---|
| 0 | Integrated Baseline | AUDITED — INTEGRATION OPEN | Active implementation stack, repository history, CI, assets and artifacts inspected. Feature work remains on the stacked draft-PR branch; final integration into `main` is not complete. |
| 1 | Architecture | IMPLEMENTED + CI PASS | Game-state ownership, fixed-step orchestration, safe subsystem shutdown and frame/update/render-submission diagnostics. |
| 2 | Vehicle Dynamics | IMPLEMENTED + CI PASS | Grip-limited dynamic bicycle model, independent heading, slip angle, handbrake drift, surface grip and grade gravity. Production vehicle host tests pass. |
| 3 | Collisions | IMPLEMENTED + CI PASS | SAT player/NPC and NPC/NPC response, mass-weighted impulses, one-shot events, shoulder recovery and outer barrier response. Host tests pass. |
| 4 | Race Framework | IMPLEMENTED + CI PASS | Eight-car grid, countdown, three-lap timing, ordered checkpoints, standings, finish/results and restart. Host tests pass. |
| 5 | Opponent AI | IMPLEMENTED + CI PASS | Seven tuned rivals, distinct pace/cornering/personality profiles, curvature-aware racing lines and braking, passing, defending, TTC following and collision recovery. |
| 6 | Vehicle Platform | IMPLEMENTED + CI PASS | Four selectable vehicles, per-model handling/collision dimensions, original generated full/LOD models, eight paint finishes and save-v8 migration. |
| 7 | Tracks and Environments | IMPLEMENTED + CI PASS | Five circuits, JSON route source-of-truth, deterministic generation/validation, Mesa Run desert and Silverpine mountain environments, all-track host mesh integration. Runtime visuals/handling remain. |
| 8 | Rendering | ACTIVE — CI PASS, RUNTIME PENDING | Stereo rendering, road normal mapping/lightmap, sky atmosphere, static/dynamic shadows, NPC frustum culling/LOD, pose reuse and weather/time-of-day ambient tint. Draw/triangle/visible-NPC/stereo/shadow counters, current/minimum free-memory telemetry and cached NPC animation metadata pass CI. |
| 9 | Audio and Presentation | IMPLEMENTED + CI PASS — RUNTIME PENDING | Procedural effects, three original circuit/mode-selected race music themes, rain ambience, live circuit minimap and corrected circuit-selection wraparound. Authored venue-specific themes and runtime presentation review remain. |
| 10 | Modes and Progression | IMPLEMENTED + CI PASS | Seven modes, five-round Championship, stable-ID Elimination, per-mode records, save-v8 migration, and Championship Gold / Drift Cyan achievement-based paint unlocks. Runtime reward verification remains. |
| 11 | Advanced Expansion | IMPLEMENTED + CI PASS — RUNTIME PENDING | Five weather/time presets, rain ambience and grip, day/night rendering, four vehicles, eight paints, five circuits, Sprint, Elimination and Drift Challenge. Multiplayer is excluded by owner direction. |
| 12 | Release Certification | ACTIVE — EMULATOR TEST READY | Build/package and notices are verified; the consolidated emulator checklist is prepared. Runtime, physical New 3DS XL performance and the owner source-license choice remain. |

## Stage 11 — Advanced expansion

### Race-format completion — Drift Challenge and save v7

- Completed Drift Challenge as a seven-mode option: one lap, no NPC opponents, live score/combo HUD and dedicated results presentation.
- Controlled sustained drift earns score with a bounded combo multiplier. Collision contact applies an immediate penalty and breaks the combo; spinouts and leaving the road apply penalties. The penalty latch resets only after controlled drift is re-established, preventing repeated deductions every frame during one continuous incident.
- Added per-circuit best score, best combo and run-count persistence through `save_record_drift`. Save format v7 migrates v2–v6 data and preserves existing Elimination records and other compatible progress.
- Updated race collision handling to refresh the public race snapshot immediately after a drift penalty, so the combo reset and score deduction are reflected without waiting for another simulation tick.
- Added host tests for controlled drift scoring, combo progression, collision penalties, distinct spinout/off-road penalties, restart reset, drift record persistence and v6-to-v7 migration.
- Added a dedicated Drift Challenge integration audit and updated the race-framework audit for the expanded single-lap mode.
- Corrected the race test's road-width stub, adjusted penalty tests to recover controlled drift between independent hazards, and seeded the existing Elimination record before testing v6-to-v7 migration.
- PASSED: workflow [#53320689500](https://github.com/kvaldes84/3DS/actions/runs/53320689500) on commit `28ed81107f14f1f3247cfcd26ff802c439192428`. Race tests, save migration/persistence tests, Drift Challenge integration audit, all other source audits and clean devkitPro build/package passed.

### Weather and time of day

- Added `source/environment_state.c/.h` with Clear, Overcast, Rain, Dusk and Night presets, a deterministic 600-second day/night cycle, bounded fixed-step updates, pause freeze and race restart reset.
- Added a weather/time-of-day selection page after vehicle and paint selection. Clear daytime remains the default.
- Sky gradient colours transition with time. Road and world brightness are modulated through existing Citro3D texture-environment stages; no new render pass or texture allocation is added.
- Rain uses a bounded procedural streak batch in the existing effect buffer and an original procedural PCM ambience loop on the NDSP channel shared with menu music. The channel is not used for both at once.
- A single wet-grip multiplier affects player surface grip and NPC corner-speed limits.
- Host tests cover preset bounds, deterministic progression, pause/reset, wet-grip values, player grip response and NPC corner-speed response.
- PASSED: weather menu/render integration workflow [#53305873635](https://github.com/kvaldes84/3DS/actions/runs/53305873635); rain audio and wet-grip workflow [#53306396747](https://github.com/kvaldes84/3DS/actions/runs/53306396747).
- Workflow [#53308076137](https://github.com/kvaldes84/3DS/actions/runs/53308076137) caught an audit boundary issue after the ambient tint helper was inserted. The helper and render-eye linkage were corrected in commit `b8b1299`; rerun [#53308273440](https://github.com/kvaldes84/3DS/actions/runs/53308273440) passed all source audits and the clean devkitPro build/package. Artifacts: ArcadeRacer-build 18469633683; ArcadeRacer-SD-Package 18469802048; PICA200-ShadowMap-Probe 18470002099.

### Vehicle and customization

- Added the original V8 Grand Tourer: a front-engine long-hood fastback coupe with generated full/LOD geometry, bonnet scoop/grille, dedicated handling profile and matching collision dimensions.
- Added Midnight Purple as a sixth paint finish across player, NPC and LOD palettes.
- Save format v5 migrates version-2, version-3 and version-4 saves. Version-2 migration preserves the original three vehicles and unlocks the V8 Grand Tourer and Midnight Purple; all migrations preserve compatible existing records and selections.
- PASSED: save migration and paint workflow [#53307105439](https://github.com/kvaldes84/3DS/actions/runs/53307105439).
- PASSED: V8 mesh, LOD, handling and collision platform workflow [#53307757340](https://github.com/kvaldes84/3DS/actions/runs/53307757340).

### Circuit and race-format expansion

- Added `data/tracks/silverpine-mountain-pass-route.json`, an original 24-point elevated circuit with approximately 3,303 m centreline and approximately 110 m elevation relief.
- Extended deterministic JSON-to-C route generation and validation; the Silverpine-specific audit checks route identity, length, elevation relief, maximum grade and minimum corner radius. The shared route pipeline also checks winding, sample spacing and self-intersection.
- Added Silverpine to the circuit menu, track selector, five-round Championship roster and all-track environment integration test.
- Added a track-specific high-altitude sky palette and mountain rock-face scenery, using the existing elevation-aware terrain, woodland and barrier systems.
- Completed a full circuit mapping audit in `docs/silverpine-circuit-mapping-analysis.md`. The original oval-like path was refined at the west/east ridge into two linked S-bend sequences while retaining its southern valley start and 110 m elevation relief.
- Revised route audit passed: 3,305.0 m horizontal length, 107.8 m minimum radius, 13.4% maximum grade, 3.85 m maximum sample gap, fifteen meaningful curvature-direction changes and no sampled self-intersection.
- Added Silverpine-only nearest-segment interpolation across 96 cached route-ground probes and a bounded mountain slope profile. Added four 14-triangle ridge bands and irregular faceted low-poly rock outcrops; existing pine/billboard, barriers, pits, grandstands, marshal posts and signage are reused.
- Expanded host integration tests for mountain-ground continuity and fixed-array headroom. Silverpine output: 3,315.6 m runtime length, 34,104 track vertices, 31,002 environment vertices and 197 shadow casters. Host tests passed without vertex overflow.
- Follow-up initialization optimization precomputes the 96 ground-probe segment vectors and inverse squared lengths once, then reuses them for Silverpine terrain queries. Rock ring directions are constant data rather than repeated per-rock trigonometric calculations.
- Workflow [#53313715284](https://github.com/kvaldes84/3DS/actions/runs/53313715284) passed all five route/environment host mesh tests, source audits and clean devkitPro build/package. Artifacts: `ArcadeRacer-build` 18471419690; `ArcadeRacer-SD-Package` 18471348525; `PICA200-ShadowMap-Probe` 18472461482.
- Expanded Championship from four to five circuits and updated the five-round results display and maximum points from 40 to 50.
- Added Sprint as a distinct one-lap race with seven opponents. Sprint has separate per-circuit best finish time, best position and win records, displayed in the mode-selection screen.
- Save format v5 added Sprint records. Save format v6 adds Elimination records and supports migration from v5, v4, v3 and v2. V5 migration preserves Sprint records; v4 migration preserves all five circuit records and four-vehicle data; v3/v2 migrations preserve their existing four-circuit data, with v2 retaining the V8 Grand Tourer/Midnight Purple unlock migration. New Elimination records initialize empty after migration.
- Host tests cover Sprint race configuration/restart, Sprint record persistence, invalid record inputs, and all four legacy save migrations.
- Added Elimination as a sixth mode: one racer is removed at each completed lap until a single racer remains. Player elimination ends the player's race; NPC eliminations update the live standings. Save v6 adds independent per-circuit Elimination finish-time, position and win records, with v5/v4/v3/v2 migration support.
- Host race tests cover Elimination setup, lap-end elimination, player elimination and restart; save tests cover Elimination record persistence and legacy migration. Workflow [#53317101332](https://github.com/kvaldes84/3DS/actions/runs/53317101332) passed these checks and the clean build/package.
- Workflow [#53315423754](https://github.com/kvaldes84/3DS/actions/runs/53315423754) passed all source audits, host tests and clean devkitPro build/package. Artifacts: `ArcadeRacer-build` 18472352284; `ArcadeRacer-SD-Package` 18471583899; `PICA200-ShadowMap-Probe` 18472032853.
- Multiplayer is parked by owner direction. The isolated UDS/packet prototype remains disconnected from gameplay and is not part of active development or release acceptance.

### Stage 11 verification boundary

- Latest code implementation commit: `8c05553db2aed96305d47f332ee22a2c4dbe24f8` adds three procedural soundtrack themes, two achievement-based paint rewards, save-v8 migration and the expanded player paint palette while keeping NPC render buffers at six variants.
- Latest full workflow [#53329605805](https://github.com/kvaldes84/3DS/actions/runs/53329605805) passed all source audits, five-circuit host integrations, all seven mode checks, Drift Challenge scoring/penalty tests, save-v2-through-v7 migration into v8, reward-unlock and selection-persistence tests, and the clean devkitPro build/package.
- Artifacts: `ArcadeRacer-build` 18477378937; `ArcadeRacer-SD-Package` 18479195047; `PICA200-ShadowMap-Probe` 18477588572. The build and SD package archives were downloaded and inspected; the package contains the .3dsx, SMDH and `THIRD_PARTY_NOTICES.md`.
- Stage 9 soundtrack variation and Stage 10 progression reward implementation are complete at source/host-test level. Stage 11 implementation and CI/build validation remain complete. The current build is ready for the consolidated emulator test; see `docs/consolidated-emulator-test-plan.md`.
- No emulator visuals, audio quality, stereo comfort, frame pacing or physical New Nintendo 3DS XL performance have been verified. Licensing and final integration into `main` remain open.
- Stage 12 Release Certification remains open.

## Stage 8 — Rendering and performance instrumentation

- Added `RenderStats` counters for draw calls, submitted triangles, visible NPCs split by full-detail/LOD, environment/track/effect vertices, environment shadow casters, dynamic shadow-map updates and stereo eyes.
- Wrapped every renderer `C3D_DrawArrays` and `C3D_DrawElements` submission so draw-call and triangle counters cover all renderer submissions.
- Diagnostics sample current free application memory and free linear allocator space every 60 frames, with an initial post-resource-load snapshot. Minimum free-memory values are retained as low-water marks.
- Added conservative chase-camera frustum culling for NPC render poses. Simulation remains independent; cached visibility is reused for both stereo eyes and the dynamic shadow pass.
- Added one-time per-vertex NPC animation metadata for full and LOD meshes. The hot transform loop now uses cached pivots and wheel/front-wheel/pod/taillamp flags rather than repeated part-index lookup and classification.
- Added CI source audits for render/memory telemetry and the NPC animation metadata cache.
- PASSED: workflows [#53299572684](https://github.com/kvaldes84/3DS/actions/runs/53299572684) and [#53300121814](https://github.com/kvaldes84/3DS/actions/runs/53300121814), including source audits and clean devkitPro build/package.
- No emulator or physical New Nintendo 3DS XL performance results are claimed.

## Stage 9 — Audio and presentation

- Added an original eight-second, 22,050 Hz procedural synth cue using a repeating A-minor / F / C / G progression, lead, bass, chord tones and percussion accents. PCM is generated once at audio initialization.
- The same cue plays on a quieter dedicated NDSP channel while the title/menu is open, then fades out before track loading. A separate race channel starts it at race start, pauses/resumes with race audio, and is cleared during race shutdown.
- The music uses no third-party recording or copyrighted composition. Its linear PCM buffer is released only after NDSP shuts down.
- Added a live bottom-screen minimap. A 40-point route outline is sampled once after track initialization; player and opponent markers use current track positions. The minimap skips safely if route sampling fails and resets during HUD shutdown.
- Fixed circuit-menu up-navigation so wrapping from the first circuit selects the final roster entry (Mesa Run).
- Added CI source audits for music lifecycle, minimap integration and menu circuit wraparound.
- PASSED: audio-only workflow [#53300676882](https://github.com/kvaldes84/3DS/actions/runs/53300676882).
- PASSED: combined music + minimap + navigation workflow [#53300944580](https://github.com/kvaldes84/3DS/actions/runs/53300944580).
- Expanded the single procedural cue into three original eight-second race themes with distinct note progressions and rhythmic emphasis. The title menu retains cue 0; race music is selected from circuit and mode when the track loads.
- Reuses the existing PCM buffer rather than allocating additional long-lived music memory. Theme generation and cache flush happen during track loading, not in the frame update; Championship heat changes prepare the next cue before the next countdown.
- Added a CI source audit for the three theme variants, circuit/mode selection and pre-playback cache flush.
- No emulator or physical-hardware audio, minimap or visual-quality verification is claimed.

## Stage 10 — Modes and progression

### Mode rules implemented

- Added a shared `GameMode` enum and mode-selection page.
- **Single Race:** preserves the existing three-lap, seven-opponent, eight-racer flow.
- **Sprint:** one lap with seven active NPC opponents and independent per-circuit finish-time, position and win records.
- **Time Trial:** one lap and zero active NPC opponents. The race manager retains the same fixed-step vehicle/collision/camera pipeline and finishes after one valid lap.
- **Elimination:** seven rivals are removed one at a time at completed-lap boundaries, starting with the last-place racer. Player elimination ends the run; restart restores the full field.
- **Drift Challenge:** one solo lap with score for controlled sustained drift, bounded combo multipliers and penalties for collision, spinout and leaving the road. Best score, best combo and run count are saved separately per circuit.
- **Championship:** five rounds, all five circuits exactly once. The selected circuit is round one; remaining rounds follow the fixed circuit roster order and wrap. Seven rivals compete in each three-lap heat. Points are 10/8/6/5/4/3/2/1 for positions 1–8. Rival points accumulate across heats; the final HUD shows the player's total points and each round's finishing position.
- **Endless:** no lap limit, no checkpoint/finish processing and no automatic results state. Distance and elapsed time continue across repeated circuit loops; seven opponents remain active.
- Race restart preserves the selected mode. Mode-specific HUD status displays Time Trial or Endless distance rather than presenting an invalid lap count.

### Persistent data

- The original versioned save format v2 has advanced to v8 with CRC-32 validation, safe defaults and migration from v2 through v7.
- Save writes use a sibling temporary file and rename over the previous save. Writes occur on record/selection changes and at Endless exit, never per frame.
- Save format v8 stores Single Race best finish/lap/position/wins per circuit; Sprint best finish/position/wins per circuit; Time Trial best lap/total per circuit and vehicle; Championship best points/wins; Elimination finish/position/wins per circuit; Drift Challenge best score/combo/run count per circuit; Endless maximum distance/time per circuit; vehicle/paint unlock masks; and selected vehicle/paint.
- All four existing vehicles and six original paints remain unlocked by default. Championship Gold unlocks for all vehicles after a complete Championship win; Drift Cyan unlocks after achieving the x5 Drift Challenge combo. Locked paints are shown in the menu and skipped during selection.
- The mode menu displays saved records for the selected circuit and mode.
- Added a host test compiling production `source/save.c` to verify default initialization, record updates, unlock/selection flags, CRC validation, persistence across reload, v2–v7 migration and recovery from corrupt files.
- Added CI audits for mode selection, race mode rules, championship progression, reward paint unlocks, menu lock handling and save integration.

### CI evidence

- Mode foundation, race tests and championship flow passed workflow [#53302886468](https://github.com/kvaldes84/3DS/actions/runs/53302886468).
- Save-data integration and host persistence test passed workflow [#53303547710](https://github.com/kvaldes84/3DS/actions/runs/53303547710).
- Latest selection-persistence and saved-record menu change passed complete source audits and clean devkitPro build/package in workflow [#53303802792](https://github.com/kvaldes84/3DS/actions/runs/53303802792).
- Latest artifacts: `ArcadeRacer-build` 18468142192; `ArcadeRacer-SD-Package` 18468501315; `PICA200-ShadowMap-Probe` 18468266288.
- Host save tests cover the two achievement reward unlock APIs and v7-to-v8 migration. Actual SD-card persistence and gameplay reward flow remain unverified on emulator/hardware.

## Current implementation target

Stage 9 now includes three original circuit/mode-selected procedural race themes. Stage 10 now includes two gameplay-earned paint rewards and save-v8 migration. Stage 11 implementation is complete. Stage 12 — Release Certification is the active target: maintain the passing CI baseline, finish source/dependency licensing review, verify release-package contents, and complete one consolidated emulator/physical New Nintendo 3DS XL test covering all seven modes, five circuits, four vehicles, eight paints, weather/time presets, audio, stereo, save persistence, frame pacing and memory. Do not describe the game as release-certified until runtime and rights gates are closed.
