# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current visual benchmark branch: `visual/coastal-benchmark`; includes the asymmetric coastal circuit, blue first-generation NSX-inspired player model, sphere-map paint/glass reflections, procedural asphalt, hardware distance fog, warm/cool baked lighting, speed effects, coastal waterline, rounded 3D vegetation, distant tree billboards and spectator silhouettes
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

The visual direction is **retro-styled 3D, not low-poly as a hard constraint**. Geometry detail is chosen for silhouette and readability, then optimized for PICA200. The hero vehicle is a blue, original-project 1991 first-generation Acura NSX-inspired model. Its modeled proportions now follow the factory specification: 4,405 mm length, 1,810 mm width, 1,170 mm height and 2,530 mm wheelbase. The model includes a smoothly interpolated body shell, long low nose, pop-up headlamp covers, fastback greenhouse, side air intakes, fender arches, alloy wheels, engine-cover vents, rear lights and integrated deck lip. The model is original geometry, not copied from a downloaded model.

Current graphics additions on `visual/coastal-benchmark`:
- 128×128 PICA200 RGB565 procedural asphalt texture, UV-mapped track mesh, worn edge-paint variation and deterministic paired rubber skid marks.
- 64×64 sphere-map reflection texture on blue body panels and tinted glass; tires and trim use matte vertex colors.
- Three-layer ground-hugging blob shadow under the player car.
- Hardware distance fog using the Citro3D fog LUT and linear W-buffer depth mapping, with a warm coastal horizon color.
- Speed-responsive chase-camera FOV, restrained camera shake, screen-edge speed streaks, drifting tire smoke, off-road dust and scrape sparks.
- Static warm sun disc, warm key/cool ambient vertex lighting, cool rim contribution on grazing surfaces, and a subtle screen-edge vignette.
- Static vertex-baked directional lighting and contact ambient-occlusion shading on track and scenery; this is intentionally a low-cost vertex bake, not a separate high-resolution lightmap texture system.
- Ocean now forms a water ring beyond the island/beach rather than a flat plane hidden under the terrain; wave height variation and selected sunlight glints are retained.
- Pine crowns and shoreline rocks use rounded multi-ring geometry instead of four-sided pyramids; palms retain radial fronds.
- Distant tree placements use crossed-card billboard LODs; small spectator silhouettes add distant crowd detail.
- Scene vertex capacity raised to 49,152 and environment capacity to 32,768 to accommodate the expanded content.

Still outstanding from the requested effects list:
- True PICA200 bump/normal mapping on the asphalt. The current road uses procedural microtexture and surface markings; I verified the Citro3D bump APIs and the official normal-quaternion shader example, but have not enabled bump mapping with the current shader because it requires a proper normal/view output and texture-unit pipeline.
- Separate texture lightmaps. Current lighting and contact AO are baked into vertex colors for low memory/bandwidth cost.
- Distant car LOD selection. The project does not yet have NPC/traffic car rendering, so there is no distant-car population to switch between LOD meshes. The hero car remains full detail.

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
