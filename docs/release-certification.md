# Release Certification — Technical Readiness

> Audit date: 2027-01-02
> Status: EMULATOR TEST READY — RUNTIME AND OWNER LICENSE GATES OPEN

## Automated build evidence

Latest full workflow: [#53330604892](https://github.com/kvaldes84/3DS/actions/runs/53330604892).
- Branch commit: `ffaa5266b3110e2d660ee17a66feed5b16854df1`.
- Latest production implementation commit: `8c05553db2aed96305d47f332ee22a2c4dbe24f8`.
- The run validates the three procedural soundtrack themes, eight player paint finishes, six-colour NPC palette separation, save-v2-through-v7 migration into v8, two progression reward unlocks and selection persistence, all source audits and the clean devkitPro build/package.
- Source audits: passed.
- Host tests: passed, including race framework, vehicle dynamics, collision, stable-ID opponent elimination, Drift Challenge scoring and penalties, save persistence and v2-to-v7 migration into v8, progression paint unlocks, environment state, five-track environment integration, Sprint and Elimination.
- Clean devkitPro build and Homebrew Launcher package: passed.

Artifacts:
- `ArcadeRacer-build` — artifact 18478048404.
- `ArcadeRacer-SD-Package` — artifact 18479136456.
- `PICA200-ShadowMap-Probe` — artifact 18479001259.

The build archive was downloaded and inspected:
- `ArcadeRacer.3dsx`: 1,170,540 bytes.
- `ArcadeRacer.smdh`: 14,016 bytes.
- `ArcadeRacer.elf`: 3,737,788 bytes.

The SD package archive was downloaded and inspected. It contains:
- `3ds/ArcadeRacer/ArcadeRacer.3dsx` (1,170,540 bytes).
- `3ds/ArcadeRacer/ArcadeRacer.smdh` (14,016 bytes).
- `THIRD_PARTY_NOTICES.md` (3,362 bytes).

## Emulator test readiness

**READY FOR CONSOLIDATED EMULATOR TESTING.** The current build and SD package were downloaded and inspected. The source audits and host tests passed, the .3dsx is present at the expected Homebrew Launcher path, and the SD package includes third-party notices.

The one-pass checklist is `docs/consolidated-emulator-test-plan.md`. It covers all five circuits, four vehicles, eight paints and both achievement unlocks, seven modes, five weather/time presets, audio, HUD, camera, stereo, save persistence and stability.

This is a technical test-readiness decision, not a claim that the game has run in an emulator or on hardware.

## Runtime verification

No Azahar/Citra-compatible emulator executable is available in the current build environment, and no physical New Nintendo 3DS XL is attached. The following remain unverified and must not be described as passed:

- Boot, clean exit and SD-card save persistence.
- Top-screen scene quality, missing geometry, stereo comfort and bottom-screen UI.
- Vehicle steering, braking, collisions, opponent behaviour and all seven modes: Single Race, Sprint, Time Trial, Championship, Elimination, Drift Challenge and Endless.
- All five circuits and their scenery/collision alignment.
- Weather selection, rain visibility/audio, wet-grip response, dusk/night ambient tint and headlights.
- V8 Grand Tourer orientation, bonnet details, wheel alignment and collision clearance.
- Frame pacing, 60 FPS target/30 FPS fallback, CPU/GPU load and full-scene memory headroom.
- Drift score feel, combo behavior and penalties in actual gameplay.

The renderer records draw calls, submitted triangles, visible NPC LOD counts, shadow updates, stereo eyes and free-memory low-water marks. These are instrumentation only; no runtime measurement exists yet.

## Licensing

See `docs/release-asset-provenance.md` and `THIRD_PARTY_NOTICES.md`.
- The owner has confirmed the project has the rights needed to use the supplied NSX model. Exact upstream creator/source/license details remain undocumented; the repository preserves the owner-confirmation record and does not invent attribution.
- The four Kenney source packs used by the Long Beach conversion pipeline retain local CC0 1.0 license/provenance files.
- Official devkitPro libctru, Citro3D and Citro2D permissive license terms and copyright notices are summarized in `THIRD_PARTY_NOTICES.md`.
- There is no root `LICENSE` file. The owner must select the ArcadeRacer source-code license before public source distribution.

## Repository integration

The active development branch is `roadmap/full-game-development`. Draft PR #57 remains open as part of the stacked implementation chain, and draft PR #58 is the full integration candidate targeting `main`. Final integration into `main` is not complete. There are no open GitHub issues. Multiplayer is excluded from release scope by owner direction.

## Certification decision

- **Technical build and packaging:** PASSED.
- **Consolidated emulator test readiness:** PASSED.
- **Release certification:** OPEN.

Release certification still requires the consolidated emulator test, physical New Nintendo 3DS XL checks for performance/memory/stereo/input/audio, and the owner's source-code license choice. A successful CI build does not prove runtime appearance, gameplay quality or hardware performance.
