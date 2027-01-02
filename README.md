# ArcadeRacer (Nintendo 3DS)

A 3D arcade racing game for the New Nintendo 3DS family, built in C with devkitPro/devkitARM, libctru, citro3d, and citro2d.

## Current development state

The active development stack contains four selectable circuits (North Ridge, Long Beach 1983, Laguna Seca 1987 and Mesa Run), four selectable vehicles (NSX, Aero GT, Rally Compact and V8 Grand Tourer) with six paint finishes, and four modes: Single Race, solo Time Trial, a four-round Championship and Endless. It includes seven AI opponents, fixed-step simulation, a stereo-aware chase camera, a two-screen HUD/menu with a live circuit minimap, original procedural menu/race music and effects audio, road normal mapping, static/dynamic shadows, and distance-based opponent LOD. Race records and selected vehicle/paint are saved to the SD card. Five weather/time presets provide clear, overcast, rain, dusk and night conditions, with wet-weather handling and rain ambience. Vehicle assets are authored in Blender and converted automatically into Citro3D-ready vertex data during CI.

The implementation is being developed through stacked pull requests. The default `main` branch is not yet the integrated feature baseline; use the active roadmap branch and its successful CI artifacts when evaluating current work. Runtime appearance, stereo behaviour and New Nintendo 3DS XL performance remain subject to the final consolidated verification.

The master plan is in `05-master-roadmap.md`; progress and verification status are in `06-roadmap-execution-log.md`. Player/NPC and NPC/NPC contact now use a dedicated SAT collision system with impact response, shoulder recovery and an outer barrier envelope.

## Build

Build with the devkitPro devkitARM environment and 3DS development packages. Blender and its Python NumPy dependency are required when regenerating the vehicle mesh locally; GitHub Actions installs both and generates it automatically:

```sh
make
make clean
```

The build produces `ArcadeRacer.3dsx`, `ArcadeRacer.smdh`, and `ArcadeRacer.elf`.

## Homebrew Launcher SD layout

The CI workflow creates an `ArcadeRacer-SD-Package` artifact. Extract its contents to the root of the console SD card. The artifact preserves the top-level `3ds` directory. The expected application folder is:

```text
SD:/3ds/ArcadeRacer/ArcadeRacer.3dsx
SD:/3ds/ArcadeRacer/ArcadeRacer.smdh
```

Keep the `.3dsx` and matching `.smdh` together. Runtime assets will be packaged in RomFS as the game grows.

## Race flow

The current single-race format uses a staggered eight-car grid, a 3-2-1-GO countdown, three laps, three intermediate checkpoints per lap, live standings, lap/best-lap timing, a results screen, and an in-place restart. Seven opponents use individual pace, cornering, passing, defensive and recovery profiles. The player and seven opponents remain stationary until GO. The results screen uses A to restart and START to exit.

## Controls

- Circle Pad / D-pad: steer.
- A: accelerate.
- B: brake.
- Y: handbrake and initiate a controlled slide.
- X: toggle headlights.
- START: exit to the Homebrew Launcher.
- SELECT: pause or resume a race.
- 3D slider: adjust stereoscopic depth; at zero, only the left-eye view is rendered.

## Development

- C11, devkitARM, libctru, citro3d, and citro2d.
- Vehicle source: `tools/blender/build_nsx.py` (Blender Python API).
- Blender exports an editable `.blend` project and glTF 2.0 `.glb`; the same build step bakes smooth-normal mesh data into `source/nsx_asset.h` for the existing Citro3D vertex pipeline.
- The CI asset job uploads the editable Blender project and GLB separately as `nsx-blender-assets`.
- The generated C header is a build product. `make clean` removes it; the next local build regenerates it with Blender.
- The main loop uses `aptMainLoop()`; gameplay states and simulation are owned by `source/game.c`.
- `source/diagnostics.c` records frame, update and render-submission timing, render statistics, and current/minimum free-memory telemetry for performance analysis.
- GitHub Actions builds inside `devkitpro/devkitarm:latest`.
- Build artifacts are uploaded by CI and are not committed.
- Emulator launch testing is required for each meaningful milestone. Stereo depth, performance, and final Homebrew Launcher compatibility also require testing on the target New Nintendo 3DS XL.

## Project structure

- `source/`: C implementation, including separate game-state, race, vehicle, collision, renderer and HUD modules
- `include/`: shared project headers
- `romfs/`: runtime assets
- `.github/workflows/`: GitHub Actions build
- `Makefile`: devkitPro build rules
- `04-current-state.md`: verified project state and next work


## Selectable vehicles

The race-start flow now includes vehicle selection and paint selection. The initial roster is:

- **NSX** — balanced mid-engine GT; retains the existing handling baseline.
- **Aero GT** — original high-speed grand touring coupe.
- **Rally Compact** — original agile hatchback with stronger acceleration and cornering.

Each vehicle has a data-driven handling profile and matching collision dimensions. Five paint colours are available for each. The two new models are generated from the original, deterministic source script `tools/asset_pipeline/generate_original_vehicle_models.py`; generated headers are produced automatically by `make` and are not committed.


## Circuits and route authoring

The initial circuit roster contains North Ridge Circuit, Long Beach 1983, Laguna Seca 1987 and Mesa Run Desert Circuit. Their route control points are maintained in `data/tracks/*.json`; the build generates the C arrays consumed by the runtime. Route files use metres, X/elevation/Z coordinates, an explicit map winding direction and measured target length. Run `python3 tools/track_route_pipeline.py --generate` to validate and generate the runtime header.


**Mesa Run Desert Circuit** is an original 3.58 km elevated desert course with broad high-speed sweepers, a long southern start straight, mesa ridges and desert rock formations. It uses the same JSON route authoring pipeline as the original three circuits.
