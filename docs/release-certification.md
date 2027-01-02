# Release Certification — Technical Readiness

> Audit date: 2027-01-02
> Status: EMULATOR TEST READY — RUNTIME AND OWNER LICENSE GATES OPEN

## Automated build evidence

Latest code-bearing full workflow: [#53321937625](https://github.com/kvaldes84/3DS/actions/runs/53321937625).
- Branch commit: `d7287a183317c0b78d0dada2da50bf9b2951870e`.
- Latest code-bearing commit: `28ed81107f14f1f3247cfcd26ff802c439192428`; later commits update release notices and certification documentation.
- Source audits: passed.
- Host tests: passed, including race framework, vehicle dynamics, collision, stable-ID opponent elimination, Drift Challenge scoring and penalties, save persistence and v6-to-v7 migration, environment state, five-track environment integration, Sprint and Elimination.
- Clean devkitPro build and Homebrew Launcher package: passed.

Artifacts:
- `ArcadeRacer-build` — artifact 18474753579.
- `ArcadeRacer-SD-Package` — artifact 18474988001.
- `PICA200-ShadowMap-Probe` — artifact 18475681817.

The build archive was downloaded and inspected:
- `ArcadeRacer.3dsx`: 1,167,388 bytes.
- `ArcadeRacer.smdh`: 14,016 bytes.
- `ArcadeRacer.elf`: 3,719,504 bytes.

The SD package archive was downloaded and inspected. It contains:
- `3ds/ArcadeRacer/ArcadeRacer.3dsx` (1,167,388 bytes).
- `3ds/ArcadeRacer/ArcadeRacer.smdh` (14,016 bytes).
- `THIRD_PARTY_NOTICES.md` (3,362 bytes).

## Emulator test readiness

**READY FOR CONSOLIDATED EMULATOR TESTING.** The current build and SD package were downloaded and inspected. The source audits and host tests passed, the .3dsx is present at the expected Homebrew Launcher path, and the SD package includes third-party notices.

The one-pass checklist is `docs/consolidated-emulator-test-plan.md`. It covers all five circuits, four vehicles, six paints, seven modes, five weather/time presets, audio, HUD, camera, stereo, save persistence and stability.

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

The active development branch is `roadmap/full-game-development`. Draft PR #57 remains open; final integration into `main` is not complete. There are currently no open GitHub issues. Multiplayer is excluded from release scope by owner direction.

## Certification decision

- **Technical build and packaging:** PASSED.
- **Consolidated emulator test readiness:** PASSED.
- **Release certification:** OPEN.

Release certification still requires the consolidated emulator test, physical New Nintendo 3DS XL checks for performance/memory/stereo/input/audio, and the owner's source-code license choice. A successful CI build does not prove runtime appearance, gameplay quality or hardware performance.
