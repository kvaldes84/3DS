# ArcadeRacer — Nintendo 3DS

A 3D arcade racing game for the New Nintendo 3DS family, written in C with devkitPro/devkitARM, libctru, citro3d and citro2d.

## Current development state

The active development branch is `roadmap/full-game-development`. It contains the integrated Stage 1–11 implementation and current Stage 12 release-readiness work. The default `main` branch has not yet received this full integration.

**Current content**
- **Five circuits:** North Ridge Circuit, Long Beach 1983, Laguna Seca 1987, Mesa Run Desert Circuit and Silverpine Mountain Pass.
- **Four selectable vehicles:** NSX, Aero GT, Rally Compact and V8 Grand Tourer.
- **Eight paint finishes:** six original finishes are available immediately; Championship Gold unlocks after winning a five-round Championship, and Drift Cyan unlocks after reaching the x5 Drift Challenge combo.
- **Seven modes:** Single Race, Sprint, Time Trial, Championship, Elimination, Drift Challenge and Endless.
- **Seven AI opponents** in conventional race modes, with distinct pace/handling profiles, passing, defensive lines and recovery.
- **Five weather/time presets:** Clear, Overcast, Rain, Dusk and Night.
- Stereoscopic chase-camera rendering, road normal mapping, sky palettes, baked environment shadows, dynamic car shadows, opponent LOD and a two-screen HUD/menu.
- Procedural music and effects, rain ambience, circuit minimap, race records and save-v8 persistence.

Automated source audits, host tests and the clean devkitPro build/package pass. The current build is ready for consolidated emulator testing. This does **not** mean that emulator gameplay, stereoscopic comfort, visual quality or physical New Nintendo 3DS XL performance have been verified.

## Modes

- **Single Race:** three laps, seven rivals, checkpoints, standings and results.
- **Sprint:** one lap, seven rivals, with separate records.
- **Time Trial:** one lap without opponents.
- **Championship:** five rounds, visiting all five circuits once, with cumulative points.
- **Elimination:** the last-place racer is removed at each completed-lap boundary; the run ends when the player is eliminated or wins.
- **Drift Challenge:** solo one-lap score attack. Controlled sustained drift builds score/combo; collision, spinout and off-road events apply penalties.
- **Endless:** no lap or checkpoint finish; distance and elapsed time are tracked.

Records are saved per mode and circuit where applicable. Save format v8 uses CRC-32 validation and safe temporary-file/rename writes, and migrates older v2–v7 saves while preserving compatible records and unlock data.

## Build

Build with the devkitPro devkitARM environment and 3DS development packages:

```sh
make
```

The build produces:
- `ArcadeRacer.3dsx`
- `ArcadeRacer.smdh`
- `ArcadeRacer.elf`

Blender and its Python NumPy dependency are required when regenerating vehicle meshes locally. GitHub Actions installs the required asset-generation dependencies and builds in `devkitpro/devkitarm:latest`.

## Homebrew Launcher SD layout

Download the latest successful `ArcadeRacer-SD-Package` artifact from the [GitHub Actions runs](https://github.com/kvaldes84/3DS/actions). Extract it to the root of the console SD card. The expected application files are:

```text
SD:/3ds/ArcadeRacer/ArcadeRacer.3dsx
SD:/3ds/ArcadeRacer/ArcadeRacer.smdh
SD:/THIRD_PARTY_NOTICES.md
```

Keep the `.3dsx` and matching `.smdh` together. Runtime assets are packaged through RomFS where required. The notices file records third-party dependency and source-asset provenance.

## Controls

- Circle Pad / D-pad: steer and navigate menus.
- A: accelerate / confirm.
- B: brake / back.
- Y: handbrake and initiate a controlled slide.
- X: toggle headlights.
- START: exit to the Homebrew Launcher.
- SELECT: pause or resume a race.
- 3D slider: adjust stereoscopic depth; at zero, only the left-eye view is rendered.

## Development and verification

- C11, devkitARM, libctru, citro3d and citro2d.
- `source/`: game-state, race, vehicle, collision, renderer, HUD and supporting modules.
- `include/`: shared project headers.
- `romfs/`: runtime assets.
- `data/tracks/*.json`: source-of-truth route definitions.
- `tools/track_route_pipeline.py`: route validation and runtime-header generation.
- `tools/asset_pipeline/`: vehicle/environment asset conversion.
- `tests/`: host tests, source audits and the isolated PICA200 shadow-map probe.
- `source/diagnostics.c`: frame/update/render timing, render statistics and current/minimum free-memory telemetry.

Useful project records:
- `04-current-state.md` — verified implementation state and known limitations.
- `05-master-roadmap.md` — roadmap and milestone status.
- `06-roadmap-execution-log.md` — implementation history and CI evidence.
- `docs/consolidated-emulator-test-plan.md` — one-pass runtime test checklist.
- `docs/release-certification.md` — release gates and evidence.
- `docs/release-asset-provenance.md` and `THIRD_PARTY_NOTICES.md` — asset/dependency licensing records.

Emulator runtime and physical New Nintendo 3DS XL testing remain required. Emulator behaviour does not establish hardware frame pacing, memory headroom or stereoscopic comfort. Public source distribution also requires the owner to select a root project source-code license.
