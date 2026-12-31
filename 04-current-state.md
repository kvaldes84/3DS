# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current visual benchmark branch: `visual/coastal-benchmark`; includes the asymmetric coastal circuit, clean-sheet blue 1991 NSX model, reflective paint/glass matcap, procedural asphalt, warm/cool baked lighting, world-space speed effects, visible ocean and mainland-backed mountains, rounded 3D vegetation, distant tree billboards and spectator silhouettes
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

The owner tested the earlier coastal benchmark in Azahar and confirmed that the car was visible while driving, the road was clear, the coastal environment was present, the HUD operated, and driving was functional. The owner then reported that the model still looked odd, the ocean was not visible, and foliage/rocks were too angular. The latest changes address those findings and add a much larger graphics pass. **The latest build has not yet been tested in Azahar.**

The visual direction is **retro-styled 3D, not low-poly as a hard constraint**. The previous player car was rejected by the owner and has been deleted. The replacement is a clean-sheet original mesh, not a modification of the prior model and not a downloaded asset. It uses separate geometry passes for the lower body shell, canopy, windshield/rear hatch glass, side glazing, front/rear fascias, arches and wheels. It is dimensioned against Acura's 1991 factory data: 4,405 mm length, 1,810 mm width, 1,170 mm height, 2,530 mm wheelbase; 205/50ZR15 front and 225/50ZR16 rear tires. Wheel centers, tire diameters and widths are modeled from those specifications. Source: [Acura 1991 NSX official press kit](https://acuranews.com/en-US/releases/release-4edb8848ab8a9f2f9a24ee004c34ca7a-1991-acura-nsx-introduction).

Current graphics implementation on `visual/coastal-benchmark`:
- New 13-station lower-body shell with tapered nose, low hood, broad rear haunches, separate fastback canopy, flush pop-up headlamp lids, side intakes, front/rear fascias, wraparound rear lights and period five-spoke wheels.
- Correct wheelbase and staggered tire dimensions based on Acura's original specifications.
- Higher-contrast 64×64 sphere-map texture; the full body shell, windshield, rear glass and side glazing are assigned to the reflective pass. The roof is deliberately painted bodywork. Tires and trim remain matte.
- Procedural asphalt, worn edge markings and paired rubber skid marks.
- Three-layer ground-hugging blob shadow beneath the car.
- Speed-responsive chase-camera FOV and subtle camera shake. The previous camera-plane edge bands that produced the transparent rectangular frame have been removed. Speed streaks are now isolated world-space sprites; smoke, dust and sparks are emitted around tire positions during drift, off-road travel and scraping.
- Static vertex-baked warm key/cool ambient lighting and contact AO. A separate high-resolution texture-lightmap system is not present.
- The ocean horizon has been shortened so the water ends before a broad mainland terrain shelf; the mountain range is positioned behind the sea and rises from that land shelf rather than appearing as isolated peaks in the water.
- Removed the painted sun disc and visible sky dome. The sky now uses the renderer's clear color. Per owner direction, hardware fog is disabled/skipped.
- Pine crowns and shoreline rocks use rounded multi-ring geometry; palms retain radial fronds. Distant trees use crossed-card billboards; small spectator silhouettes add distant crowd detail.

Still outstanding:
- True PICA200 bump/normal mapping on asphalt. Current road uses procedural microtexture and surface markings; bump mapping remains a separate shader task.
- Separate texture lightmaps. Current lighting and contact AO are baked into vertex colors.
- Distant car LOD selection. The project does not yet render opponent/traffic cars, so LOD selection will be added with that system.

The owner tested the previous visual build and reported that the NSX was not recognizable, paint/glass reflections were not visible, the speed effect was a large transparent rectangle, mountains looked like they floated in the ocean, and the sun/sky dome looked toy-like. The current branch contains direct corrections for those issues. **The current source has not yet passed CI or been tested in Azahar.**

CI validates compilation, shader assembly, linking, output validation and package creation. It does not establish visual correctness, fog quality, particle visibility, frame rate or stereo behavior. Physical New Nintendo 3DS XL performance and stereoscopic depth remain unverified. Latest validated commit: `e1f7da9d9c5fb18f465f05e9db99ce715f0473aa`; build #108: https://github.com/kvaldes84/3DS/actions/runs/53026410171.

## Build history

- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.
- Player driving, input, dynamic car, and HUD build: https://github.com/kvaldes84/3DS/actions/runs/53004854427 — successful.\n- Documentation update build: https://github.com/kvaldes84/3DS/actions/runs/53005031422 — successful.
- Builds #96–#108 passed after the retro graphics additions. Earlier intermediate builds #91–#95 exposed a camera interface declaration mismatch; the header was corrected and subsequent builds passed. Build #108 validates the current source, shader, `.3dsx`, `.smdh`, `.elf`, and Homebrew Launcher package.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Validate the current NSX/coastal graphics milestone in Azahar: model proportions, ocean visibility, rounded foliage, reflections, fog, speed effects and driving regression.
2. Implement true PICA200 asphalt bump mapping using the verified normal-quaternion shader and light-environment pipeline.
3. Add a compact texture-lightmap path where vertex-baked lighting is not sufficiently detailed; retain vertex AO for distant scenery.
4. Add low-poly car LODs when opponent/traffic car rendering is introduced.
5. Check scene stability and frame pacing with stereoscopic rendering enabled and disabled, then continue the driving foundation with road-edge collision response and lap timing.

CI verifies compilation, linking, shader assembly, output validation, and package creation. It does not prove correct runtime driving behavior or hardware stereoscopy.


## External asset research

The following sources were checked for future original/licensed asset integration; none of their binary assets are included in the current build:

- [Grab3D — 1980s Sports Car](https://grab3d.com/models/vehicles/1980s-sports-car/): CC0 1.0, stylized 1980s wedge coupe, 18,905 triangles and 2K material maps. Strong reference and possible source model; must be optimized for PICA200 before use.
- [ambientCG — Asphalt 033](https://ambientcg.com/view?id=Asphalt033) and [Road 001](https://ambientcg.com/view?id=Road001): CC0 surface assets suitable as sources for reduced-resolution road albedo textures.
- [Kenney — Car Kit](https://kenney-assets.itch.io/car-kit): CC0 1.0 OBJ/FBX/glTF vehicle models suitable for generic traffic and modular parts.

Any integrated asset must retain its source and license record, be converted to 3DS-friendly formats, and be optimized for the hardware. Do not use ripped commercial game assets.
