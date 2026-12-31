# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current visual benchmark branch: `visual/coastal-benchmark`; includes the asymmetric coastal circuit, textured road and vehicle body materials, directional face lighting, a graded sky dome, wave-shaded ocean, more detailed 3D pine/palm trees, refined GT coupe, modeled roadside barriers, coastal landmarks, kerbs, mountain silhouettes, and chase-camera smoothing
- Current stage: Stage 4 — retro 3D visual production pipeline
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

The owner tested the earlier coastal benchmark in Azahar and confirmed that the car was visible while driving, the road was clear, the coastal environment was present, the HUD operated, and driving was functional. The owner reported that the vehicle disappeared while stationary, the proportions read as an RC car, and the overall presentation remained rudimentary. The latest correction scales and recenters the car model, reframes the chase camera, increases the scene vertex budget, and changes the speed display to mph. Those fixes have compiled successfully but still need runtime confirmation.

The visual direction is now explicitly **retro-styled 3D, not low-poly as a hard constraint**. Geometry detail should be selected for silhouette and visual quality, then optimized to the 3DS budget. The target is a polished retro arcade racer with richer 3D vehicle models, textured road and environment surfaces, deliberate color grading, atmospheric depth, and arcade-era graphic language.

Current graphics additions on `visual/coastal-benchmark`:
- Dedicated UV-enabled track buffer with 128×128 procedural asphalt texture, PICA200 RGB565 storage, 8×8 Morton tiling, repeat wrapping and linear filtering.
- Separate 64×64 metallic-paint material pass for the player car's primary body panels; glass, tires, lights and trim remain separately colored.
- Static directional face lighting baked into track, environment and vehicle triangles at initialization, avoiding per-frame lighting work.
- Layered four-sided pine trees and radial-frond palm trees, replacing single-plane foliage silhouettes.
- Increased ocean tessellation with static wave forms and selected sunlight glints.
- Inward-facing sky dome with a multi-band horizon-to-zenith color grade.
- Increased environment vertex capacity to 16,384 to accommodate the added scenery geometry.

The owner has not yet tested these latest visual changes. CI verifies compilation, shader assembly, linking, output validation and package creation; it does not establish visual correctness, stationary car visibility, frame rate or stereo behavior. Physical stereoscopic depth, slider response, New Nintendo 3DS XL performance and real-device input remain unverified.

## Build history

- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.
- Player driving, input, dynamic car, and HUD build: https://github.com/kvaldes84/3DS/actions/runs/53004854427 — successful.\n- Documentation update build: https://github.com/kvaldes84/3DS/actions/runs/53005031422 — successful.
- Builds #78–#83 passed after the latest renderer, vehicle material, lighting and environment changes. Build #84 covers the sky dome and final ocean/foliage refinements and is currently pending.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Finish CI validation for the current retro visual-production pass.
2. Audit and improve the player car silhouette and stationary camera framing; then add proper front/rear vehicle detail and material separation.
3. Extend the material pipeline to road markings, shoulders, glass, metal trim, beach, vegetation, buildings and mountain surfaces.
4. Check scene stability and frame pacing with stereoscopic rendering enabled and disabled.
4. Continue the driving foundation with road-edge collision response and lap timing.
5. Build race states, countdown, results, and opponent simulation.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime driving behavior or hardware stereoscopy.
