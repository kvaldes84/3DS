# ArcadeRacer (Nintendo 3DS)

A 3D arcade racing game for the New Nintendo 3DS family, built in C with devkitPro/devkitARM, libctru, citro3d, and citro2d.

## Current development state

The project has a working Homebrew Launcher application, a playable closed-loop driving test, a stereoscopic Citro3D renderer, and three selectable circuits under development: North Ridge, Long Beach 1983, and the provisional 1987-era Laguna Seca layout. Vehicle assets are authored in Blender and converted automatically into Citro3D-ready vertex data during CI.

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

## Controls

- START: exit to the Homebrew Launcher.
- 3D slider: adjust stereoscopic depth; at zero, only the left-eye view is rendered.

## Development

- C11, devkitARM, libctru, citro3d, and citro2d.
- Vehicle source: `tools/blender/build_nsx.py` (Blender Python API).
- Blender exports an editable `.blend` project and glTF 2.0 `.glb`; the same build step bakes smooth-normal mesh data into `source/nsx_asset.h` for the existing Citro3D vertex pipeline.
- The CI asset job uploads the editable Blender project and GLB separately as `nsx-blender-assets`.
- The generated C header is a build product. `make clean` removes it; the next local build regenerates it with Blender.
- The main loop uses `aptMainLoop()`.
- GitHub Actions builds inside `devkitpro/devkitarm:latest`.
- Build artifacts are uploaded by CI and are not committed.
- Emulator launch testing is required for each meaningful milestone. Stereo depth, performance, and final Homebrew Launcher compatibility also require testing on the target New Nintendo 3DS XL.

## Project structure

- `source/`: C implementation, including separate renderer and HUD modules
- `include/`: shared project headers
- `romfs/`: runtime assets
- `.github/workflows/`: GitHub Actions build
- `Makefile`: devkitPro build rules
- `04-current-state.md`: verified project state and next work
