# 06 — Roadmap Execution Log

> Last updated: 2027-01-02
> Active branch: `roadmap/full-game-development`
> Latest implementation commit: `b8b129996cc032b8fefde614d603c99008677bbe`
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
| 6 | Vehicle Platform | IMPLEMENTED + CI PASS | Four selectable vehicles (NSX, Aero GT, Rally Compact, V8 Grand Tourer), per-model handling/collision dimensions, original generated full/LOD models, six paint finishes and save-v3 migration. |
| 7 | Tracks and Environments | IMPLEMENTED + CI PASS | Four circuits, JSON route source-of-truth, deterministic generation/validation, Mesa Run desert environment and all-track host mesh integration. |
| 8 | Rendering | ACTIVE — CI PASS, RUNTIME PENDING | Stereo rendering, road normal mapping/lightmap, sky atmosphere, static/dynamic shadows, NPC frustum culling/LOD, pose reuse and weather/time-of-day ambient tint. Draw/triangle/visible-NPC/stereo/shadow counters, current/minimum free-memory telemetry and cached NPC animation metadata pass CI. |
| 9 | Audio and Presentation | ACTIVE — CI PASS, RUNTIME PENDING | Procedural effects, original menu/race synth cue, rain ambience, live circuit minimap and corrected circuit-selection wraparound. Multi-track soundtrack variation and presentation polish remain. |
| 10 | Modes and Progression | ACTIVE — MODE FOUNDATION + PERSISTENCE CI PASS | Four mode selection, mode-specific race rules, four-round championship, persistent records, selected vehicle/paint persistence, version-2-to-3 migration and record display in the mode menu. Unlock flags exist; progression-driven unlock rules remain. |
| 11 | Advanced Expansion | ACTIVE — PARTIAL IMPLEMENTATION + RESEARCH | Five weather/time presets, rain ambience and grip, day/night sky/world tint, fourth vehicle, sixth paint and multiplayer/vehicle/track/race-format feasibility. Local wireless prototype, fifth circuit and further race formats remain. |
| 12 | Release Certification | NOT STARTED | Final CI, emulator, physical hardware, performance, memory, licensing and release checks remain. |

## Stage 11 — Advanced expansion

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
- Save format v3 migrates version-2 saves, preserving the original three vehicles, their selected paints, existing records and unlock masks. The V8 Grand Tourer and Midnight Purple are unlocked during migration.
- PASSED: save migration and paint workflow [#53307105439](https://github.com/kvaldes84/3DS/actions/runs/53307105439).
- PASSED: V8 mesh, LOD, handling and collision platform workflow [#53307757340](https://github.com/kvaldes84/3DS/actions/runs/53307757340).

### Multiplayer and further content research

- Added `docs/stage-11-multiplayer-feasibility.md`. Official libctru UDS APIs support local wireless discovery, connection, packet send/receive and disconnect. The first recommended implementation is a host-authoritative 2–8-player race with bounded packets and non-blocking processing. Internet SOC sockets are documented as a separate higher-cost transport requiring external matchmaking/relay infrastructure.
- Added `source/multiplayer_protocol.c/.h`: fixed-width little-endian input/snapshot encoding, eight-racer bounds, validation and wrap-safe sequence ordering. Maximum snapshot is 108 bytes.
- Added `source/multiplayer_transport.c/.h`: UDS initialization, host network creation, beacon scan, client join, packet send/receive, connection status and orderly cleanup. This is a transport prototype; it is not yet exposed in the menu or connected to race simulation.
- Host protocol tests and UDS API source audit passed workflow [#53308882468](https://github.com/kvaldes84/3DS/actions/runs/53308882468).
- UDS transport clean devkitPro build/package passed workflow [#53309497702](https://github.com/kvaldes84/3DS/actions/runs/53309497702). Artifacts: `ArcadeRacer-build` 18470660742; `ArcadeRacer-SD-Package` 18469814916; `PICA200-ShadowMap-Probe` 18469294333.
- Added `docs/stage-11-vehicle-track-race-expansion.md` describing the fourth-vehicle pipeline, a future elevated mountain-pass circuit, Sprint/Elimination/Drift formats, save migration requirements and environment vertex-budget considerations.
- The fifth circuit, new race formats and live UDS multiplayer prototype remain unimplemented. These remain Stage 11 work rather than being represented as complete.

### Stage 11 verification boundary

- Latest transport implementation commit: `8b8b228c4400ad66b4fc6bf14ed45ff60237fd7c`; latest branch HEAD is documentation commit `1d38cc4e3ee0587c21ca0de1d5ecf4c310c7d4fe`.
- Host tests and source audits for the fourth vehicle, save migration and multiplayer packet protocol passed. Ambient-tint and UDS transport builds passed cleanly.
- No emulator visuals, audio quality, stereo comfort, frame pacing or physical New Nintendo 3DS XL performance have been verified.
- Stage 11 remains active. Stage 12 Release Certification remains not started.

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
- No emulator or physical-hardware audio, minimap or visual-quality verification is claimed.

## Stage 10 — Modes and progression

### Mode rules implemented

- Added a shared `GameMode` enum and mode-selection page.
- **Single Race:** preserves the existing three-lap, seven-opponent, eight-racer flow.
- **Time Trial:** one lap and zero active NPC opponents. The race manager retains the same fixed-step vehicle/collision/camera pipeline and finishes after one valid lap.
- **Championship:** four rounds, all four circuits exactly once. The selected circuit is round one; remaining rounds follow the fixed circuit roster order and wrap. Seven rivals compete in each three-lap heat. Points are 10/8/6/5/4/3/2/1 for positions 1–8. Rival points accumulate across heats; the final HUD shows the player's total points and each round's finishing position.
- **Endless:** no lap limit, no checkpoint/finish processing and no automatic results state. Distance and elapsed time continue across repeated circuit loops; seven opponents remain active.
- Race restart preserves the selected mode. Mode-specific HUD status displays Time Trial or Endless distance rather than presenting an invalid lap count.

### Persistent data

- Added versioned save format v2 with CRC-32 validation and safe defaults for missing, truncated, corrupt or unsupported files.
- Save writes use a sibling temporary file and rename over the previous save. Writes occur on record/selection changes and at Endless exit, never per frame.
- Stores Single Race best finish/lap/position/wins per circuit; Time Trial best lap/total per circuit and vehicle; Championship best points/wins; Endless maximum distance/time per circuit; vehicle/paint unlock masks; and selected vehicle/paint.
- Existing vehicles and paints remain unlocked by default so the new save system does not change current selection availability.
- The mode menu displays saved records for the selected circuit and mode.
- Added a host test compiling production `source/save.c` to verify default initialization, record updates, unlock/selection flags, CRC validation, persistence across reload and recovery from corrupt files.
- Added CI audits for mode selection, race mode rules, championship progression and save integration.

### CI evidence

- Mode foundation, race tests and championship flow passed workflow [#53302886468](https://github.com/kvaldes84/3DS/actions/runs/53302886468).
- Save-data integration and host persistence test passed workflow [#53303547710](https://github.com/kvaldes84/3DS/actions/runs/53303547710).
- Latest selection-persistence and saved-record menu change passed complete source audits and clean devkitPro build/package in workflow [#53303802792](https://github.com/kvaldes84/3DS/actions/runs/53303802792).
- Latest artifacts: `ArcadeRacer-build` 18468142192; `ArcadeRacer-SD-Package` 18468501315; `PICA200-ShadowMap-Probe` 18468266288.
- Host save tests passed; actual SD-card persistence and gameplay mode flow remain unverified on emulator/hardware.

## Current implementation target

Stage 11 — Advanced Expansion. Investigate and implement weather/day-night systems, additional vehicles/circuits and multiplayer using the integrated game architecture. Keep the existing Single Race baseline stable and isolate optional effects/modes where practical. The next work must prioritize a feasible 3DS hardware architecture, memory and stereo costs, and testable progression rather than treating current content as the final feature ceiling.
