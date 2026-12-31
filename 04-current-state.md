# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Latest implementation commit: `5728abad9f942b2ea4e2d100c413ccb9ff3c199b`
- Current stage: Stage 1 — graphics and stereoscopic rendering foundation
- Build output scope: `.3dsx`, matching `.smdh`, and debug `.elf`. CIA conversion and packaging are not part of this repository workflow.

## Implemented

### Stage 0 — application and build foundation

- Initial README and project build instructions.
- Standard libctru application entry point and Homebrew Launcher-friendly main loop.
- START exits the application loop cleanly.
- devkitPro 3DS Makefile based on the official application template.
- GitHub Actions workflow using `devkitpro/devkitarm:latest`.
- CI checks for `.3dsx`, `.smdh`, and `.elf` outputs.
- CI assembles the Homebrew Launcher folder layout:
  `3ds/ArcadeRacer/ArcadeRacer.3dsx` and matching `.smdh`.

### Stage 1 — first graphics proof

- Added a dedicated Citro3D renderer module (`source/render.c/.h`).
- Added a dedicated Citro2D bottom-screen HUD module (`source/hud.c/.h`).
- Added a PICA200 vertex shader, assembled by the Makefile using devkitPro's `picasso` tool.
- Added a static 3D test scene with a road surface, shoulders, lane markings, roadside silhouettes, and a simple player-car silhouette.
- Added separate left- and right-eye render targets.
- Enabled stereoscopic output and read the physical 3D slider each frame.
- The right-eye render is skipped when the slider is at zero.
- Enabled reverse-Z depth mapping and GEQUAL depth testing, clearing depth to zero each frame.
- Added a separate bottom-screen status panel and a slider-level indicator.
- START exits back to Homebrew Launcher.

The scene is a renderer test, not yet a playable track or final vehicle asset.

## Verification status

- Core application foundation CI run #6 passed for commit `cc91c7a15ad1a18ebcb72df6e23aad177b577567`.
- First complete graphics build passed CI for commit `c06b5fc6baf04e8e0d7cc67ede0d2594335e887c`.
- Latest depth-enabled graphics build passed GitHub Actions run `52999397787` for commit `5728abad9f942b2ea4e2d100c413ccb9ff3c199b`.
- Latest build successfully compiled and linked the application, verified `.3dsx`, `.smdh`, and `.elf`, and created both CI artifacts.
- The Homebrew Launcher SD package preserves:
  `3ds/ArcadeRacer/ArcadeRacer.3dsx`
  and `3ds/ArcadeRacer/ArcadeRacer.smdh`.
- Earlier package inspection confirmed the `3DSX` and `SMDH` binary headers and populated SMDH metadata.
- Azahar runtime test of the graphics scene: pending.
- New Nintendo 3DS XL Homebrew Launcher test: pending.

CI confirms compilation, linking, shader assembly, output validation, and package creation. It does not prove that the graphics scene renders correctly or that stereoscopic depth behaves correctly at runtime.

## Next steps

1. Launch the latest `.3dsx` in Azahar.
2. Confirm the top screen displays the road and car test scene.
3. Confirm the bottom screen displays the status panel and slider indicator.
4. Move the 3D slider from zero to maximum and confirm depth changes without visual instability; at zero, the image should remain correctly visible.
5. Press START and confirm the application returns cleanly to Homebrew Launcher.
6. After emulator confirmation, test the same SD package on the New Nintendo 3DS XL.
7. Continue Stage 1 by validating render-target behavior and preparing the reusable camera/projection interface before building the road system.

## Latest build

- Workflow: https://github.com/kvaldes84/3DS/actions/runs/52999397787
- Commit: `5728abad9f942b2ea4e2d100c413ccb9ff3c199b`
- Artifact names: `ArcadeRacer-build` and `ArcadeRacer-SD-Package`
