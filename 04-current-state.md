# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Latest reviewed visual build: `a8f0ebb5ba6670fb266cc48f00138de1c3cee1e6`; road/camera correction is being developed on `fix/coastal-road-camera`
- Current stage: Stage 4 — coastal visual benchmark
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
- Reusable chase, low-chase, and high-chase camera profiles.
- Stereo-aware camera view-projection is built from the current track pose.

### Stage 2 — initial track geometry

- `TrackDefinition` separates track identity, control points, road width, shoulder width, and spline sampling density from mesh generation.
- A closed Catmull-Rom spline samples a loop of control points, including elevation.
- Mesh generation produces the road surface, shoulders, edge markings, and dashed center line.
- Track distance queries wrap around the closed loop and return world position, forward direction, right direction, and lateral-offset position.
- Initial content is a coastal test loop. It is geometry-validation content, not a finished race track.

### Stage 3 — initial player driving loop

- Circle Pad steering with a dead zone and D-pad steering fallback.
- A accelerates; B brakes.
- Vehicle simulation uses a fixed 60 Hz update step driven by libctru's `osGetTime()`.
- Arcade acceleration, braking, coasting, steering response, speed cap, and off-road speed penalty.
- Vehicle distance follows the closed track and lap count advances on each completed circuit.
- Player-car geometry is transformed from track-local coordinates to the current sampled track pose.
- Chase camera follows the player position and track heading.
- Bottom HUD displays live speed in km/h and current lap.

## Runtime verification

The owner tested the Stage 3 driving milestone in Azahar and confirmed that acceleration, braking, steering, camera follow around the circuit, lap counting, and START-to-exit all worked.

Earlier graphics testing also confirmed that the top-screen 3D scene and bottom-screen Citro2D HUD render together. The emulator test did not provide a physical 3D slider or controller.

The owner tested the coastal benchmark in Azahar: scenery was visible and driving remained functional, but the road overlapped terrain in places, the loop contained excessively tight turns, and the camera view shook. The current review identified the loop geometry, fixed island-centre assumption, and piecewise-linear track heading as likely causes. The correction branch replaces the route with a broad non-crossing loop, increases spline sampling, uses analytic spline tangents for continuous heading, reduces elevation variation, and recentres the environment generator. These corrections still require a new emulator test. The corrected source is committed on the visual benchmark pull request branch; CI validation is pending. Physical stereoscopic depth, slider response, New Nintendo 3DS XL frame rate, and real-device input remain unverified.

## Build history

- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.
- Player driving, input, dynamic car, and HUD build: https://github.com/kvaldes84/3DS/actions/runs/53004854427 — successful.\n- Documentation update build: https://github.com/kvaldes84/3DS/actions/runs/53005031422 — successful.
- Compiler output contains no source warnings. The only remaining warning is emitted by the devkitARM linker about the toolchain's `crtn.o` GNU-stack note.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Test the corrected coastal loop in Azahar: road must remain unobstructed, turns must be broad and readable, and the camera must remain stable.
2. Raise the visual benchmark beyond placeholder geometry with higher-detail vehicle and environment assets, richer materials, and improved surface treatment while profiling the New 3DS GPU budget.
3. Check scene stability and frame pacing with stereoscopic rendering enabled and disabled.
4. Continue the driving foundation with road-edge collision response and lap timing.
5. Build race states, countdown, results, and opponent simulation.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime driving behavior or hardware stereoscopy.
