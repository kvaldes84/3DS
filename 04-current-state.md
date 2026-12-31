# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current visual benchmark branch: `visual/coastal-benchmark`; includes the revised circuit, refined GT coupe, modeled roadside barriers, detailed coastal landmarks, upgraded HUD, kerbs, distant mountain silhouettes, and chase-camera smoothing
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
- Bottom HUD displays live speed in mph and current lap.

## Runtime verification

The owner tested the Stage 3 driving milestone in Azahar and confirmed that acceleration, braking, steering, camera follow around the circuit, lap counting, and START-to-exit all worked.

Earlier graphics testing also confirmed that the top-screen 3D scene and bottom-screen Citro2D HUD render together. The emulator test did not provide a physical 3D slider or controller.

The owner tested the earlier coastal benchmark in Azahar and reported that the course still felt too circular and the player vehicle was not visible. The vehicle issue was traced to incorrect vertical coordinates after the track origin changed. The current branch corrects the vehicle-local placement and upgrades the coupe with faceted body panels, sloped glazing, side skirts, mirrors, detailed ten-sided tires, machined wheel faces, rear lighting, diffuser, number plate, and rear wing. The asymmetric grand-prix circuit retains long straights and broad sweepers; its control polygon was checked for convexity and the sampled spline for self-intersections. Track edge kerbs, coastal mountain silhouettes, denser vegetation, two modeled roadside safety-barrier runs with vertical rail profiles correctly oriented along the circuit, lighthouse lantern glazing, hut doors/windows, and a revised racing telemetry HUD have been added. The chase camera smooths position and heading once per frame before stereo rendering. The owner tested the coastal visual milestone in Azahar and confirmed that the car is visible while driving, the road is clear, the coastal environment is present, the HUD operates, and driving is functional. The owner also identified that the vehicle disappears when stationary, the car proportions read as an RC car, and the presentation remains too rudimentary. The latest correction scales/recenters the model longitudinally, reframes the chase camera, increases the scene vertex budget to avoid starving the player model, and changes the speed display to mph. These latest corrections are awaiting CI and another runtime validation. Physical stereoscopic depth, slider response, New Nintendo 3DS XL frame rate, and real-device input remain unverified.

## Build history

- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.
- Player driving, input, dynamic car, and HUD build: https://github.com/kvaldes84/3DS/actions/runs/53004854427 — successful.\n- Documentation update build: https://github.com/kvaldes84/3DS/actions/runs/53005031422 — successful.
- Previous compiler output contained no source warnings. The only remaining warning was emitted by the devkitARM linker about the toolchain's `crtn.o` GNU-stack note. The current modeling-polish branch is awaiting CI validation.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Validate the stationary vehicle visibility, improved GT proportions/camera framing, and mph HUD in Azahar.
2. Extend the material pipeline to road markings, shoulders, vehicle paint/glass, and environmental surfaces; then move to richer vehicle and scenery models, using 80's Overdrive as a visual-density and color-design reference rather than copying its sprite-based rendering architecture.
3. Check scene stability and frame pacing with stereoscopic rendering enabled and disabled.
4. Continue the driving foundation with road-edge collision response and lap timing.
5. Build race states, countdown, results, and opponent simulation.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime driving behavior or hardware stereoscopy.
