# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Latest implementation commit: `9a1916eaa74352db841cf4e6452c47830e84fa0b`
- Current stage: Stage 2 — camera and road foundation (camera subsystem underway)
- Build output scope: `.3dsx`, matching `.smdh`, and debug `.elf`. CIA conversion and packaging are not part of this repository workflow.

## Implemented

### Stage 0 — application and build foundation

- Standard libctru application lifecycle and Homebrew Launcher-friendly main loop.
- START exits the application cleanly.
- devkitPro 3DS Makefile based on the official application template.
- GitHub Actions build using `devkitpro/devkitarm:latest`.
- CI verifies `.3dsx`, `.smdh`, and `.elf`, and creates the Homebrew Launcher SD folder package.

### Stage 1 — graphics foundation

- Dedicated Citro3D renderer and Citro2D HUD modules.
- PICA200 vertex shader assembled by devkitPro's `picasso`.
- Separate left- and right-eye render targets; right-eye rendering is skipped when the 3D slider is at zero.
- Renderer-owned attribute and buffer state is rebound for each 3D eye; Citro2D is prepared again before drawing the bottom HUD.
- Reverse-Z depth mapping and depth testing.
- Static low-poly test scene with a perspective road, shoulders, edge lines, broken center markings, grass, distant hills, layered roadside trees, and a rear-view player-car silhouette.
- Bottom-screen test panel with explicit text colors and a slider indicator.\n- Reusable camera module with chase, low-chase, and high-chase profiles.\n- Camera builds a view matrix with `Mtx_LookAt`, a stereo projection with `Mtx_PerspStereoTilt`, and a combined view-projection matrix for each eye. The default profile preserves the previously validated framing; profile selection is exposed to the game layer but is not yet wired to player-facing controls.

The scene is a renderer and perspective test. It is not yet a playable track or final vehicle asset.

## Runtime verification

The owner tested commit `e0c1dea4011b3e224ccd11ff693bcf3b0dc6e441` in Azahar and confirmed:
- The top screen displayed the road, roadside tree-like geometry, and player-car-like geometry.
- The bottom screen displayed the HUD text.
- The emulator test had no controller or physical 3D slider available.

This confirms that both rendering systems produce visible output. It does not verify physical stereoscopic depth, slider response, controller input, frame rate on hardware, or final visual quality.

## Current revision and build

- Latest code commit: `9a1916eaa74352db841cf4e6452c47830e84fa0b`.\n- Camera subsystem integration commit: `7f15c9d88316e72fd3b32698bba9df5ddbfce43d`.
- It improves scene perspective and object recognition, brings the car wheels forward so they remain visible, and changes HUD text to explicit light colors on a dark panel.
- Build run for the main scene/HUD revision: https://github.com/kvaldes84/3DS/actions/runs/53001963190 — successful.
- Build run for the final wheel visibility adjustment: https://github.com/kvaldes84/3DS/actions/runs/53002039539 — successful.\n- Camera integration build: https://github.com/kvaldes84/3DS/actions/runs/53002434345 — successful.\n- Latest warning-cleanup build: https://github.com/kvaldes84/3DS/actions/runs/53002512429 — pending at time of this update.
- Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Confirm the latest commit builds and packages successfully.
2. Owner tests the latest `.3dsx` in Azahar: top-screen scene visibility, car silhouette, road perspective, and readable bottom HUD.
3. After emulator confirmation, test on the New Nintendo 3DS XL.
4. Verify actual slider-controlled stereoscopic depth and zero-slider behavior on hardware.
5. Complete camera profiles and player-facing camera selection.\n6. Build a data-driven closed-circuit track definition and road mesh generator supporting straights, sweepers, S-bends, elevation changes, and lap continuity.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime rendering or hardware stereoscopy.
