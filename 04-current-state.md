# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current visual benchmark branch: `visual/coastal-benchmark`; latest implementation includes the revised circuit, corrected vehicle-local model, kerbs, distant mountain silhouettes, and chase-camera smoothing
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

The owner tested the revised coastal benchmark in Azahar: the road and environment improved substantially, but the course still felt too circular and the player vehicle was not visible. The missing vehicle was traced to incorrect vertical coordinates after the track origin changed. The car mesh is now authored in vehicle-local coordinates above the road surface and has been rebuilt as a more detailed sports-car model with body sides, hood, cabin glass, wheels, hubs, headlights and rear lamps. The circuit has been redesigned as an asymmetric rounded grand-prix layout with long straights and broad sweepers. Its control polygon was checked for convexity and the generated spline for self-intersections; no intersections were found in the sampled route. Track edge kerbs, more roadside vegetation and distant mountain silhouettes have been added. The chase camera now smooths position and heading once per frame, before stereo rendering, to reduce visible sample-to-sample movement. These changes compile in CI; the combined milestone still needs owner runtime validation. Physical stereoscopic depth, slider response, New Nintendo 3DS XL frame rate, and real-device input remain unverified.

## Build history

- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.
- Player driving, input, dynamic car, and HUD build: https://github.com/kvaldes84/3DS/actions/runs/53004854427 — successful.\n- Documentation update build: https://github.com/kvaldes84/3DS/actions/runs/53005031422 — successful.
- Compiler output contains no source warnings. The only remaining warning is emitted by the devkitARM linker about the toolchain's `crtn.o` GNU-stack note.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Finish the coastal visual benchmark with the new car model, asymmetric course, road kerbs, richer roadside composition and smoothed chase camera.
2. Verify the combined milestone in Azahar: visible player car, unobstructed road, stable camera, and smooth driving.
3. Begin the reusable material and texture pipeline for more detailed 3D vehicles and environments, using 80's Overdrive as a visual-density and color-design reference rather than copying its sprite-based rendering architecture.
4. Check scene stability and frame pacing with stereoscopic rendering enabled and disabled.
4. Continue the driving foundation with road-edge collision response and lap timing.
5. Build race states, countdown, results, and opponent simulation.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime driving behavior or hardware stereoscopy.
