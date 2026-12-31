# ArcadeRacer (Nintendo 3DS)

A 3D arcade racing game for the New Nintendo 3DS family, built in C with devkitPro/devkitARM and libctru. The planned renderer uses citro3d for 3D and citro2d for 2D presentation.

## Current development state

The repository is at the foundation stage. The first milestone is a small Homebrew Launcher application that builds as a standard `.3dsx`, launches, displays a startup screen, and exits cleanly with START. It is a toolchain and packaging test, not a gameplay prototype.

## Build

Build with the devkitPro devkitARM environment and 3DS development packages:

```sh
make
make clean
```

The build produces `ArcadeRacer.3dsx`, `ArcadeRacer.smdh`, and `ArcadeRacer.elf`.

## Homebrew Launcher SD layout

The CI workflow also creates `ArcadeRacer-homebrew.zip`. Extract the downloaded artifact contents to the root of the console SD card. The artifact preserves the top-level `3ds` directory. The expected application folder is:

```text
SD:/3ds/ArcadeRacer/ArcadeRacer.3dsx
SD:/3ds/ArcadeRacer/ArcadeRacer.smdh
```

Keep the `.3dsx` and matching `.smdh` together. Runtime assets will be packaged in RomFS as the game grows.

## Development

- C11, devkitARM, libctru, citro3d, and citro2d.
- The main loop uses `aptMainLoop()`; START exits back to the Homebrew Launcher.
- GitHub Actions builds inside `devkitpro/devkitarm:latest`.
- Build artifacts are uploaded by CI and are not committed.
- Emulator launch testing is required for each meaningful milestone. Stereo depth, performance, and final Homebrew Launcher compatibility also require testing on the target New Nintendo 3DS XL.

## Project structure

- `source/`: C implementation
- `include/`: public project headers
- `romfs/`: runtime assets
- `.github/workflows/`: CI build
- `Makefile`: devkitPro build rules
- `04-current-state.md`: verified project state and next work
