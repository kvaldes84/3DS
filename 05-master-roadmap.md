# 05 — Master Roadmap

> Source: 3DS RACING GAME — MASTER ROADMAP
> Target: New Nintendo 3DS XL
> Status: Living development plan; the owner controls scope and direction.

## 1. Project Goal

Develop a polished, expandable 3D arcade racing game for the New Nintendo 3DS XL, using C, devkitPro, libctru and citro3d.

Targets:
- 60 FPS preferred; stable 30 FPS fallback.
- Full 3D presentation with a deliberate retro-inspired visual style.
- Stereoscopic 3D support.
- Responsive arcade vehicle handling.
- Multiple vehicles, circuits and environments.
- Competitive AI opponents.
- Complete racing modes, progression and records.
- Expandable architecture without arbitrary feature limits.

The hardware determines implementation strategy, not the game's ambition.

## 2. Development Roadmap

0. **Integrated Baseline** — Audit repository, branches, pull requests, CI, existing builds, assets, defects and current performance.
1. **Architecture** — Establish modular subsystem interfaces, resource ownership, game-state management, diagnostics and performance monitoring.
2. **Vehicle Dynamics** — Implement independent heading, steering, grip, braking, acceleration, controlled sliding and elevation-aware handling.
3. **Collisions** — Implement vehicle contact, impact response, barriers, road-edge recovery and consistent collision behaviour.
4. **Race Framework** — Implement starting grids, countdowns, laps, checkpoints, timing, finishing, standings, results and restart flow.
5. **Opponent AI** — Develop distinct driving personalities, racing lines, overtaking, defending, braking, collision avoidance and recovery.
6. **Vehicle Platform** — Generalize vehicle systems, introduce the initial three selectable vehicles, customization and reusable model integration.
   - **Current status:** Implemented; host tests, audits and clean devkitPro build passed. Emulator model appearance and handling verification remain.
7. **Tracks and Environments** — Refine existing circuits, validate geometry and scenery, establish track-production tools and expand content.
   - **Current status:** JSON route source-of-truth, deterministic C generation, unified geometry validation and clean CI build passed for all three existing circuits. Added Mesa Run Desert Circuit and its original desert environment; all five runtime track/environment combinations now have a host integration test. Route and environment CI passed for all five circuits, including a host mesh-generation test. Emulator visuals, handling and full-scene performance remain.
8. **Rendering** — Refine vehicles, roads, terrain, lighting, shadows, atmosphere, scenery and effects within measured hardware budgets.
9. **Audio and Presentation** — Improve engine and racing audio, music, HUD, minimap, two-screen presentation, menus and results.
10. **Modes and Progression** — Complete single races, championships, time trials, endless mode, records, unlocks and persistent saves.
11. **Advanced Expansion** — Investigate additional vehicles, circuits, weather, day/night, customization, race formats and multiplayer possibilities.
12. **Release Certification** — Complete CI, emulator and physical hardware testing, performance verification, memory testing, licensing review and release documentation.

Milestones may overlap when dependencies permit, but acceptance criteria must not be bypassed.

## 3. Essential Engineering Rules

1. New Nintendo 3DS XL is the target hardware.
2. Never impose arbitrary limits on features or content.
3. Research difficult features before rejecting them.
4. Preserve working functionality.
5. Change one subsystem at a time.
6. Keep gameplay, rendering, audio and interface responsibilities separate.
7. Use stable interfaces and data-driven vehicle/track definitions.
8. Verify APIs against official documentation or installed headers.
9. Measure CPU, GPU, memory and frame pacing before optimizing.
10. Treat stereoscopic rendering as a core requirement.
11. Give every resource explicit ownership and cleanup.
12. Use original or properly licensed assets.
13. Keep development diagnostics out of the player-facing release.
14. Never silently remove existing features.
15. Owner controls product direction; assistant controls technical implementation.

## 4. Development and Verification

For each milestone:
1. Inspect the current repository and relevant source files.
2. Research technical requirements and hardware implications.
3. Define acceptance criteria.
4. Implement the isolated subsystem.
5. Run automated tests and self-audits.
6. Fix failures before proceeding.
7. Run integration and regression checks.
8. Build the .3dsx and retain the artifact.
9. Document results, limitations and changed files.

Complete all planned implementation and internal checks before requesting owner testing. Request consolidated emulator verification rather than repeated intermediate checks.

Clearly distinguish automated tests, successful CI builds, emulator tests and physical hardware tests.

## 5. Definition of Done

A milestone is complete only when:
- Requested functionality is implemented.
- Code compiles and CI passes.
- Relevant regression tests pass.
- Architecture and resource ownership are sound.
- Hardware costs are measured where relevant.
- A .3dsx artifact is produced.
- Required emulator and hardware verification is completed.
- Known limitations and changed files are documented.

A successful build alone does not prove correct gameplay or hardware performance.

## 6. Project References

- 00-project-brief.md
- 01-technical-rules.md
- 02-source-index.md
- 03-build-and-test.md
- 04-current-state.md
- 05-master-roadmap.md

## Final Directive

Build a complete, enjoyable and expandable 3D arcade racing game for the New Nintendo 3DS XL. Protect gameplay quality and visual ambition through sound architecture, measured optimization and disciplined testing—not premature feature cuts.


## 7. Execution status

| Stage | Status | Evidence / remaining work |
|---|---|---|
| 0. Integrated Baseline | AUDITED — INTEGRATION OPEN | Active branch, PR stack, CI, assets and artifacts audited. Final integration into `main` remains open. |
| 1. Architecture | IMPLEMENTED + CI PASS | Modular game-state orchestration, resource ownership, cleanup and performance diagnostics. Runtime verification remains. |
| 2. Vehicle Dynamics | IMPLEMENTED + CI PASS | Dynamic bicycle model, independent heading, grip, braking, drift and elevation response. Runtime tuning remains. |
| 3. Collisions | IMPLEMENTED + CI PASS | SAT vehicle contact, impact response, shoulder recovery and outer barrier envelope. Runtime feel remains. |
| 4. Race Framework | IMPLEMENTED + CI PASS | Grid, countdown, checkpoints, lap timing, standings, finish/results and restart. Runtime verification remains. |
| 5. Opponent AI | IMPLEMENTED + CI PASS | NPC profiles, curvature-preview racing lines, corner braking, passing/defence and recovery. Runtime balance remains. |
| 6. Vehicle Platform | IMPLEMENTED + CI PASS | Four selectable vehicles, original V8 Grand Tourer full/LOD mesh, eight player paint finishes (two gameplay rewards), six-colour NPC render palette, per-model handling/collision dimensions and save-v8 migration. Runtime appearance and handling remain. |
| 7. Tracks and Environments | IMPLEMENTED + CI PASS | Five JSON-defined circuits, deterministic route pipeline, desert and mountain environments, and all-track host mesh integration. Runtime visual/handling regression remains. |
| 8. Rendering | IMPLEMENTED + CI PASS | Stereo rendering, road normal mapping, sky, static/dynamic shadows, LOD, culling, cached transforms and weather/time-of-day ambient tint. Full-scene hardware profiling remains. |
| 9. Audio and Presentation | IMPLEMENTED + CI PASS | Procedural effects and three original circuit/mode-selected race music themes, minimap, pause lifecycle, weather rain ambience and expanded weather menu. Authored venue themes and runtime audio/visual review remain. |
| 10. Modes and Progression | IMPLEMENTED + CI PASS | Seven modes, five-round Championship, stable-ID Elimination, per-mode records, save-v8 migration and achievement-based Championship Gold / Drift Cyan paint unlocks. Runtime reward verification remains. |
| 11. Advanced Expansion | IMPLEMENTED + CI PASS | Five weather/time presets, rain handling/audio, day/night rendering, four vehicles, eight paints, five circuits, Sprint, Elimination and Drift Challenge. Multiplayer is excluded. Runtime verification remains. |
| 12. Release Certification | ACTIVE — EMULATOR TEST READY | Build/package and notices are verified; the consolidated emulator checklist is prepared. Runtime, physical New 3DS XL performance and the owner source-license choice remain. |

CI acceptance does not substitute for the final emulator and physical New Nintendo 3DS XL verification required by the roadmap.
