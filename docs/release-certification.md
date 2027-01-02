# Release Certification — Technical Readiness

> Audit date: 2027-01-02
> Status: CI/PACKAGING PASS — RUNTIME AND LICENSING GATES OPEN

## Automated build evidence

Latest code-bearing workflow: [#53320689500](https://github.com/kvaldes84/3DS/actions/runs/53320689500), commit `28ed81107f14f1f3247cfcd26ff802c439192428`.

- Source audits: passed.
- Host tests: passed, including race framework, vehicle dynamics, collision, stable-ID NPC elimination, Drift Challenge scoring/penalties, save persistence and v6-to-v7 migration, environment state, five-track environment integration, Sprint and Elimination.
- Clean devkitPro build: passed.
- Homebrew Launcher SD package: created.

Artifacts:
- `ArcadeRacer-build` — artifact 18475401150.
- `ArcadeRacer-SD-Package` — artifact 18475411157.
- `PICA200-ShadowMap-Probe` — artifact 18475605378.

The downloaded build archive was inspected:
- `ArcadeRacer.3dsx`: 1,167,388 bytes.
- `ArcadeRacer.smdh`: 14,016 bytes.
- `ArcadeRacer.elf`: 3,719,504 bytes.

The downloaded SD package was inspected and contains:
- `3ds/ArcadeRacer/ArcadeRacer.3dsx` (1,167,388 bytes).
- `3ds/ArcadeRacer/ArcadeRacer.smdh` (14,016 bytes).

## Emulator test readiness

**READY FOR CONSOLIDATED EMULATOR TESTING.** The current build and SD package were downloaded and inspected. The source audit and host test suite passed, and the .3dsx is present at the expected Homebrew Launcher path. This is a technical test-readiness decision, not a claim that the game has run in an emulator or on hardware.

## Runtime verification

No Azahar/Citra-compatible emulator executable is available in the current build environment, and no physical New Nintendo 3DS XL is attached. Therefore the following remain unverified and must not be described as passed:

- Boot, clean exit and SD-card save persistence.
- Top-screen scene quality, missing geometry, stereo comfort and bottom-screen UI.
- Vehicle steering, braking, collisions, opponent behaviour and all seven game modes (Single Race, Sprint, Time Trial, Championship, Elimination, Drift Challenge and Endless).
- Weather selection, rain visibility/audio, dusk/night ambient tint and headlights.
- V8 Grand Tourer orientation, bonnet details, wheel alignment and collision clearance.
- Frame pacing, 60 FPS target/30 FPS fallback, CPU/GPU load and full-scene memory headroom.

The renderer already records draw calls, submitted triangles, visible NPC LOD counts, shadow updates, stereo eyes and free-memory low-water marks. These are instrumentation only; no runtime measurement exists yet.

## Licensing

See `docs/release-asset-provenance.md`. The NSX source model is described as supplied, but the repository contains no creator/license/redistribution record. There is also no root `LICENSE` file. Public redistribution must remain blocked until the owner confirms the NSX rights and selects a source-code license. Dependency notices must also be checked.

## Repository integration

The active development branch is `roadmap/full-game-development`. Draft PR #57 remains open; final integration into `main` is not complete. There are currently no open GitHub issues.

## Certification decision

**Technical build and packaging:** PASSED
**Consolidated emulator test readiness:** PASSED
**Release certification:** OPEN CI and package inspection pass, but emulator/physical hardware testing, performance/memory measurement and licensing decisions remain open. Multiplayer is excluded from release scope by owner direction. Complete these as one consolidated release test cycle rather than treating compilation as runtime acceptance.
