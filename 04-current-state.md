# 04 — Current Project State

> Last updated: 2026-12-31

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Current visual benchmark branch: `visual/coastal-benchmark`; includes the asymmetric coastal circuit, Blender-authored blue 1991 NSX source, reflective paint/glass matcap, procedural asphalt, warm/cool baked lighting, world-space speed effects, visible ocean and mainland-backed mountains, rounded 3D vegetation, distant tree billboards and spectator silhouettes
- Current stage: Stage 4 — retro 3D visual production pipeline; Blender-to-Citro3D vehicle asset pipeline is being integrated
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

The owner tested the earlier coastal benchmark in Azahar and confirmed that the road, coastal environment, HUD and driving worked. The owner rejected the previous NSX model as visually incorrect. The replacement now uses a curved longitudinal loft, real wheel-arch openings, a forward-set cockpit and a broad wedge nose. Build #126 passed CI; this model revision has not yet been tested in Azahar.

The visual direction is **retro-styled 3D, not low-poly as a hard constraint**. The previous NSX mesh was rejected and its body geometry has been replaced again. The current original model uses a Catmull-Rom longitudinal body loft, a broad blunt wedge nose, forward-set greenhouse, separate reflective glass surfaces, crowned roof, sculpted front/rear fender shoulders, side intake recesses and actual wheel-arch openings formed by raising the lower side-panel boundary around each tire. The old continuous side slab that obscured the wheels is gone. It uses factory dimensions from Acura's 1991 press kit: 4,405 mm length, 1,810 mm width, 1,170 mm height, 2,530 mm wheelbase; front tire 205/50ZR15 and rear tire 225/50ZR16. Source: [Acura 1991 NSX official press kit](https://acuranews.com/en-US/releases/release-4edb8848ab8a9f2f9a24ee004c34ca7a-1991-acura-nsx-introduction).

Current graphics implementation on `visual/coastal-benchmark`:
- Curved 13-station body profile sampled with Catmull-Rom interpolation and eight subdivisions per station span.
- Broad, blunt wedge nose and fascia; the nose width now transitions into the front fenders instead of tapering to a narrow point.
- Open-bottom body shell with real front/rear wheel openings; fender lower edges follow the tire radii, so the wheels are no longer hidden behind a continuous side panel.
- Low hood, broad front/rear fenders, forward-set greenhouse, crowned roof, separate glass, side intake recesses, closed pop-up headlamp covers, rear deck vents and wraparound tail lamps.
- Correct 2,530 mm wheelbase, 1,510/1,530 mm track widths, and staggered front/rear tire diameters and widths.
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

The owner tested the prior clean-sheet NSX attempt and still found the car model incorrect. The latest rebuild addresses the structural defects found in source review: the former solid shell covered the tire sidewalls, the arches were decorative overlays, the nose was too pointed, and the greenhouse sat too far back. The new model has genuine openings, a broad nose and forward-set cockpit. **Build #126 passes CI; runtime appearance is still unverified.**

CI validates compilation, shader assembly, linking, output validation and package creation. It does not establish visual correctness, frame rate or stereo behavior. Physical New Nintendo 3DS XL performance and stereoscopic depth remain unverified. Latest code commit: `bac445d1ed20a43d01753efdf982f7573c30be25`; build #126: https://github.com/kvaldes84/3DS/actions/runs/53029319526 — successful.

## Build history

- Initial generated track and distance-query build: https://github.com/kvaldes84/3DS/actions/runs/53003865321 — successful.
- Track-follow camera build: https://github.com/kvaldes84/3DS/actions/runs/53004118820 — successful.
- Player driving, input, dynamic car, and HUD build: https://github.com/kvaldes84/3DS/actions/runs/53004854427 — successful.\n- Documentation update build: https://github.com/kvaldes84/3DS/actions/runs/53005031422 — successful.
- Builds #96–#108 passed after the retro graphics additions. Builds #112–#116 failed during initial clean-sheet model integration; the missing type declaration was corrected and #117–#119 passed. Build #121 validates the curved NSX body rebuild, shader, `.3dsx`, `.smdh`, `.elf`, and Homebrew Launcher package.

Artifacts are uploaded as `ArcadeRacer-build` and `ArcadeRacer-SD-Package`.

## Next steps

1. Validate the rebuilt NSX in Azahar: visible wheels and arch openings, broad front and rear proportions, forward cockpit, front/rear silhouette, and no driving regression.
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


## Blender vehicle asset pipeline — implementation in progress

- Vehicle source is authored by Blender's Python API in `tools/blender/build_nsx.py`; this creates a native editable `NSX_1991.blend` project and exports `NSX_1991.glb`.
- The model is built from separate body, glazing, trim, wheel, rim, lamp and detail objects. Wheel objects retain separate origins in the Blender project for future wheel animation.
- Blender evaluates mesh modifiers and exports triangle vertices with smooth corner normals and material groups into generated `source/nsx_asset.h`.
- Citro3D consumes this generated header through the existing vertex-buffer renderer. This avoids requiring a general-purpose glTF runtime parser on the 3DS.
- GitHub Actions now has a dedicated Ubuntu/Blender asset-generation job followed by the existing devkitPro build job. The `nsx-blender-assets` artifact contains the editable `.blend`, interchange `.glb`, and generated C mesh.
- The local Makefile regenerates the header when it is absent and therefore requires Blender for local asset regeneration. CI performs this step automatically.
- Commit `116c8a8b74f035fa05228bd940930dcff491f0c9` also fixes duplicated lateral steering offsets in world-space speed effects and tire dust placement.
- The Blender model and new import path are not yet visually validated in Azahar. CI success alone does not establish model accuracy, in-game materials, wheel placement, or performance.


## Long Beach 1983 street circuit — current development branch

- Feature branch: `track/long-beach-city-environment`; PR #5 is draft and stacked on PR #4. Both remain unmerged pending Azahar validation.
- Latest successful build including expanded land and downtown building coverage: #272, commit `00096ed0c014a50d01cb543de05fa04a9f69dcfe`.
- Latest work extends the Long Beach urban ground grid to 2.7 km × 1.4 km, moves the seawall and harbor edge south, extends piers into the harbor, and adds eight more low-detail CC0 commercial building instances on the opposite side of the route.
- Environment uses ten converted CC0 Kenney source models plus custom period-inspired Hyatt Regency, Convention Center, Arena, lagoon, bridges and underpasses. Conversion is offline; runtime meshes use vertex colours.
- Route is a 36-control-point, clockwise 3,275 m map-traced approximation using the 1983 event map, contemporary race report, official Grand Prix media guide, FIA historical overview, circuit archive and 1981 California State Lands Commission site plan.
- CI validates source mesh, track geometry, route geometry, compilation and package output. It does not validate environment vertex count at runtime, 3DS frame pacing or visual quality.
- Latest street-marking/catch-fence build #274 passed; Azahar visual validation remains outstanding. No Azahar test of the expanded city scene has been reported; top-screen corruption and scene visibility remain runtime acceptance checks.

## Stage 4 continuation — terrain, opponents, audio and render optimization (2027-01-02)

The following work is in a stacked draft-PR sequence. The repository's default branch has not been changed by these feature branches.

### Current implementation

- **Terrain corridor:** terrain cells are tested against the full route at six-metre sampling intervals using rectangle-to-route distance. Long Beach city street and sidewalk strips are segmented and omitted near the racing corridor so broad decorative planes do not cross the asphalt.
- **Ground-height authority:** `track_ground_height()` now owns the Laguna Seca bowl profile as well as the other track ground profiles. Environment props, roadside geometry and terrain use that shared function.
- **Opponent pacing:** seven deterministic pace profiles are calibrated around the player's 45 m/s speed cap. The existing passing, lane selection and collision-aware following remain in place; no player-relative rubberband speed boost was added.
- **Race audio:** libctru NDSP manages separate player and opponent engine loops, speed-responsive road/wind ambience, tire scrub and a synthesized stadium-crowd bed. Each channel has its own wave-buffer descriptor and PCM allocation. Pause, race start, race stop and application exit have explicit handling.
- **Pause:** Select pauses/resumes vehicle and opponent simulation and all audio channels. START still exits. The bottom-screen HUD shows a pause overlay.
- **Contact shadows:** player and visible NPC contact shadows are transformed once per frame and reused across stereo eyes. NPC shadows are batched into one draw call per eye.
- **Render batching:** the ten transformed player NSX parts are submitted as one indexed draw per eye. CPU-side car transforms remain shared between stereo eyes.
- **Visual direction:** baked vertex lighting, procedural RGB565 asphalt, existing clear-sky horizon and contact shadows are retained. Hardware fog remains disabled as directed. No real-time shadow-map pass or full-screen post-process was added.

### Current stacked pull requests

1. PR #9 — [Correct terrain overlap around racing circuits](https://github.com/kvaldes84/3DS/pull/9). Corrected helper declaration and terrain corridor exclusion.
2. PR #10 — [Balance opponent pace against player performance](https://github.com/kvaldes84/3DS/pull/10).
3. PR #11 — [Add event-driven procedural race audio](https://github.com/kvaldes84/3DS/pull/11).
4. PR #12 — [Keep city ground parcels clear of the racing surface](https://github.com/kvaldes84/3DS/pull/12).
5. PR #13 — [Unify ground height and optimize race rendering](https://github.com/kvaldes84/3DS/pull/13).
6. PR #16 — [Add race pause, crowd ambience and player contact shadow](https://github.com/kvaldes84/3DS/pull/16).

Older parallel PRs #14 and #15 were closed after their changes were consolidated into PR #16.

### CI state

- PR #9 corrected commit `f4a448d8ca9d7140d84e97de19033e2fd1d7b18a`: clean devkitPro build and geometry audits passed, run [#53226909203](https://github.com/kvaldes84/3DS/actions/runs/53226909203).
- PR #10 commit `ddf3f0cf0f9439d7188b7abb7479b46918100f30`: clean build and geometry audits passed, run [#53227117457](https://github.com/kvaldes84/3DS/actions/runs/53227117457).
- PR #11 commit `adae5cdaa71b9b35c07079385172e89906b222d9`: clean build and geometry audits passed, run [#53227590316](https://github.com/kvaldes84/3DS/actions/runs/53227590316).
- PR #12 commit `0c52a7f4fd87748d35b4c0ef298bc31ff5c9b8c2`: clean build and geometry audits passed, run [#53227781623](https://github.com/kvaldes84/3DS/actions/runs/53227781623).
- PR #13 commit `201b72245b872a2ade68a285ff460d119634dfdf`: clean build and geometry audits passed, run [#53228430272](https://github.com/kvaldes84/3DS/actions/runs/53228430272).
- PR #16 commit `373b939833c8e0902659507e596ce1b5596a1881`: clean build and geometry audits passed, run [#53228759852](https://github.com/kvaldes84/3DS/actions/runs/53228759852).

### Remaining technical work before consolidated runtime verification

- Review the complete stacked diff for lifecycle, memory ownership, buffer bounds and cross-PR integration.
- Keep the final Azahar/New Nintendo 3DS XL runtime pass consolidated after implementation and internal checks are complete.
- Keep the 60 FPS target unclaimed until full-scene frame pacing is measured with eight cars and stereo enabled on a New Nintendo 3DS XL.
- No new terrain, NPC, audio, pause, shadow or render changes in this stack have yet received consolidated Azahar runtime verification.
## Final terrain and opponent refinements — 2027-01-02

The first corridor-cutout approach could remove entire coarse terrain cells and leave broad gaps. It has been replaced by adaptive subdivision near the route:

- Far terrain remains coarse.
- Only cells intersecting the road corridor subdivide, down to 16 m parcels; those near the road are clipped while the rest remain land.
- Long Beach street/sidewalk strips are segmented to 16 m so a crossing circuit does not remove a long stretch of decorative street.
- Route X/Z samples are cached once during environment generation in a fixed 1,024-point buffer (about 8 KB), avoiding repeated spline sampling for every parcel.
- Ground exclusion is 23.5 m from the route centreline; this is a geometric starting value and still needs visual confirmation against road, verge and runoff widths.
- Player and NPC contact shadows conform to the sampled track up-vector and are lifted slightly to avoid z-fighting.

A final NPC behavior refinement makes a rival hold its normal preferred lane when a faster car is close behind on the same line. It avoids late apex shifts without steering toward the following car or using rubberband boosts.

### Latest stacked pull requests

- PR #20 — [Refine terrain corridor edges and slope-conform contact shadows](https://github.com/kvaldes84/3DS/pull/20), based on PR #16.
- PR #22 — [Add restrained defensive lines for closing rivals](https://github.com/kvaldes84/3DS/pull/22), based on PR #20.

Older parallel PRs #17, #18, #19 and #21 were closed as superseded by this current stack.

### Latest CI

- PR #20 commit `27e810c31ef08e02dbd95581ec57399be2d7c6a6`: geometry audits and clean devkitPro build passed, run [#53228862784](https://github.com/kvaldes84/3DS/actions/runs/53228862784).
- PR #22 commit `9c74a92fb3db51d8e85a6cd2a51eeed4697079ee`: geometry audits and clean devkitPro build passed, run [#53228888607](https://github.com/kvaldes84/3DS/actions/runs/53228888607).

These CI results confirm compilation and static audits only. The new terrain, audio, pause, NPC and shadow behavior still awaits one consolidated Azahar/New Nintendo 3DS XL runtime pass. The 60 FPS target remains unclaimed until measured with eight cars and stereo enabled.

