# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current stage: Stage 0 — repository and application foundation
- Baseline before implementation: empty repository, no commits, workflows, issues, pull requests, or artifacts.

## Implemented

- Initial README and project build instructions.
- Standard libctru application entry point and Homebrew Launcher-friendly main loop.
- START exits the application loop cleanly.
- devkitPro 3DS Makefile based on the official application template.
- GitHub Actions workflow using `devkitpro/devkitarm:latest`.
- CI checks for `.3dsx`, `.smdh`, and `.elf` outputs.
- CI assembles the Homebrew Launcher folder layout:
  `3ds/ArcadeRacer/ArcadeRacer.3dsx` and matching `.smdh`.

## Verification status

- Source/API pattern checked against official devkitPro 3DS application template.
- GitHub Actions run #5: **passed** for commit `d142b771f34603cdffb1502511dfe9671a9b41b3`.
- Build output checks passed for `.3dsx`, `.smdh`, and `.elf`.
- The generated SD-package ZIP was downloaded and inspected. It contains exactly:
  `3ds/ArcadeRacer/ArcadeRacer.3dsx`
  and `3ds/ArcadeRacer/ArcadeRacer.smdh`.
- Binary header checks passed: `3DSX` for the application and `SMDH` for its metadata.
- SMDH metadata was inspected: title, description, and publisher fields are populated.
- Azahar launch test: pending.
- New Nintendo 3DS XL Homebrew Launcher test: pending.

CI confirms the toolchain and package structure. It does not prove that the application launches or behaves correctly on an emulator or physical console.

## Next steps

1. Inspect the first CI build and fix any compiler/linker errors.
2. Launch the resulting `.3dsx` in Azahar and verify START exits.
3. Test the SD package on the New Nintendo 3DS XL.
4. Once the foundation passes, begin the graphics/stereoscopic rendering subsystem.
