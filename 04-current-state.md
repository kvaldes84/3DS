# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Latest implementation commit: `acb776b55b379b7c6deefc7051e61456471c8b00`
- Current stage: Stage 2 — camera and road foundation
- Build output scope: `.3dsx`, matching `.smdh`, and debug `.elf`. CIA conversion and packaging are not part of this repository workflow.

## Implemented

### Stage 0 — application and build foundation

- Standard libctru application lifecycle and Homebrew Launcher-friendly main loop.
- START exits the application cleanly.
- devkitPro 3DS Makefile based on the official application template.
- GitHub Actions build using `devkitpro/devkitarm:latest`.
- CI verifies `.3dsx`, `.smdh`, and `.elf`, and creates the Homebrew Launcher SD folder package.

### Stage 1 — graphics and camera foundation

- Dedicated Citro3D renderer and Citro2D HUD modules.
- PICA200 vertex shader assembled by devkitPro's `picasso`.
- Separate left- and right-eye render targets; right-eye rendering is skipped when the 3D slider is at zero.
- Renderer-owned attribute and buffer state is rebound for each 3D eye; Citro2D is prepared again before drawing the bottom HUD.
- Reverse-Z depth mapping and depth testing.
- Low-poly scenery, player-car silhouette, and bottom-screen test HUD.
- Reusable camera module with chase, low-chase, and high-chase profiles.
- Camera builds a view matrix with `Mtx_LookAt`, a stereo projection with `Mtx_PerspStereoTilt`, and a combined view-projection matrix for each eye.

### Stage 2 — initial track geometry

- `TrackDefinition` separates track identity, control points, road width, shoulder width, and spline sampling density from mesh generation.
- A closed Catmull-Rom spline samples a loop of control points, including elevation.
- Mesh generation produces the road surface, shoulders, edge markings, and dashed center line.
- The renderer consumes the generated track mesh through a small track interface.
- Track distance queries wrap around the closed loop and return world position, forward direction, right direction, and lateral-offset position.
- The chase camera builds its view from the sampled track pose, with three tunable follow profiles.
- Initial content is a coastal test loop. It is geometry-validation content, not a finished race track.

## Runtime verification

The owner tested commit `e0c1dea4011b3e224ccd11ff693bcf3b0dc6e441` in Azahar and confirmed:
- The top screen displayed the road, roadside tree-like geometry, and player-car-like geometry.
- The bottom screen displayed the HUD text.
- The emulator test had no controller or physical 3D slider available.

This confirms that both rendering systems produce visible output. It does not verify physical stereoscopic depth, slider response, controller input, frame rate on hardware, or the new generated closed-loop mesh.

## Build history

- Scene/HUD revision: https://github.com/kvaldes84/3DS/actions/runs/53001963190 — successful.
- Final wheel visibility adjustment: https://github.com/kvaldes84/3DS/actions/runs/53002039539 — successful.
- Camera integration: https://github.com/kvaldes84/3DS/actions/runs/53002434345 — successful.
- Camera profile validation: https://github.com/kvaldes84/3DS/actions/runs/53002512429 — successful.
- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Build and review the generated track mesh in Azahar.
2. Add track sampling queries for world position, heading, lateral offset, and distance along the loop.
3. Add a player vehicle state and fixed-step arcade movement along the road coordinate system.
4. Connect Circle Pad steering and button acceleration/braking to vehicle controls.
5. Add road-edge collision boundaries and lap-distance progression.
6. Expand track definitions and roadside scenery placement.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime rendering or hardware stereoscopy.
