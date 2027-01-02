# 04 — Current Project State

> Last updated: 2027-01-02

## Repository and target

- Repository: https://github.com/kvaldes84/3DS
- Default branch: main
- Active implementation branch: roadmap/full-game-development
- Current stacked PRs: [#54 — Restore visibility of the race scene](https://github.com/kvaldes84/3DS/pull/54), [#55 — Cache static vehicle vertex attributes](https://github.com/kvaldes84/3DS/pull/55), [#56 — Avoid full track-pose work in NPC curvature queries](https://github.com/kvaldes84/3DS/pull/56), and [#57 — Separate game-state management and add performance diagnostics](https://github.com/kvaldes84/3DS/pull/57). PR #57 is open/draft and targets `performance/curvature-only-track-sampling`; no merge to `main` has occurred.
- Target hardware: New Nintendo 3DS XL.
- Stack: C11, devkitPro/devkitARM, libctru, citro3d and citro2d.
- Primary output: .3dsx. CI also creates the matching .smdh, debug .elf and Homebrew Launcher SD package.
- The active implementation is still on the stacked feature branch. The default branch has not been changed.

## Current implementation

### Application and gameplay

- libctru application lifecycle, Home Menu-aware loop, controller input, fixed 60 Hz vehicle/NPC simulation and stereo-aware chase camera.
- Five selectable circuits: North Ridge, Long Beach 1983, Laguna Seca 1987, Mesa Run Desert and Silverpine Mountain Pass.
- Four selectable player vehicles (NSX, Aero GT, Rally Compact and the original V8 Grand Tourer) with eight paint finishes, animated wheels, brake lights and contact shadows. The six original paints remain available; Championship Gold unlocks after a full Championship win and Drift Cyan unlocks after reaching x5 Drift Challenge combo. The NSX retains its pop-up headlight pods.
- Seven AI opponents, giving eight racers including the player. NPCs use the shared NSX opponent model with distinct pace/handling profiles.
- Opponents use individual pace profiles, lane selection, passing attempts, collision-aware following and restrained defensive line choices.
- Deterministic corner errors give each opponent a short speed lift and small line deviation. The target lane is checked against the player and nearby opponents before the deviation is applied. The lateral controller returns the rival to its normal line.
- No rubberband speed boosts or changes to player handling.

### Modes and progression

- Seven selectable modes: Single Race (three laps, seven rivals), Sprint (one lap, seven rivals), Time Trial (one lap, no NPCs), Championship (five circuits once each, three laps per round, cumulative points), Elimination (one last-place racer removed at each completed lap until one remains), Drift Challenge (one solo lap scored on controlled sustained drift, with collision/spinout/off-road penalties) and Endless (no lap/checkpoint finish, distance/time score).
- Championship points use 10/8/6/5/4/3/2/1 for finishing positions 1–8. The five-round final screen displays total player points and each round's finishing position.
- Version 8 save data uses CRC-32 validation and temporary-file/rename writes. It stores Single Race, Sprint, Time Trial, Championship, Elimination, Drift Challenge (best score, best combo and run count) and Endless records, unlock masks, and selected vehicle/paint. Version 2 through 7 saves migrate while preserving compatible records and unlocks; version 2 migration also unlocks the V8 Grand Tourer and Midnight Purple paint.
- The mode menu displays saved records for the selected mode and circuit.

### Terrain and scene integration

- Shared ground-height authority for terrain and ground-conformed scenery.
- Terrain near the route is adaptively subdivided rather than deleting large parcels. Route samples are cached for corridor checks; far terrain remains coarse.
- Long Beach ground parcels are refined near the road corridor to reduce overlapping brown ground planes and large terrain gaps.
- Player and opponent contact shadows conform to the sampled track up-vector and are transformed once per frame for reuse across stereo eyes.
- The original ground-overlap and floating-scenery reports have code-side corrections, but their visual success remains unverified.

### Road materials and lighting

- Procedural RGB565 asphalt albedo.
- Seamless 128×128 RGB8 tangent-space normal map using the PICA200 bump/normal-mapping unit.
- Track normals are calculated once at initialization; the road remains one draw call per eye.
- The former 256×256 L8 road lightmap was removed; its edge/curvature contribution is baked into road vertex colours so texture unit 0 can serve the dynamic shadow map.
- Road rendering uses four texture-environment stages and three texture units.
- Hardware distance fog is currently disabled in the race scene. The prior global PICA200 fog LUT was not visually validated and is the leading candidate for the reported missing cars/environment; the sky gradient remains active. Fog will only be restored after target-side depth mapping is verified.
- A lightweight screen-space sky gradient transitions from deep blue overhead to a pale horizon behind the trackside silhouette. North Ridge, Long Beach, Laguna Seca and Silverpine use distinct, environment-matched palettes. It uses 12 prebuilt vertices, one draw per eye, no texture and no additional render pass.
- Static environment shadows are baked into terrain/road vertex colours at initialization; dynamic car shadows use the low-resolution PICA shadow map and close-range contact shadows.

### Shadow Maestro integration

- Verified in official citro3d: `C3D_TexInitShadow` creates a VRAM-backed `GPU_TEX_SHADOW_2D` texture; `C3D_RenderTargetCreateFromTex` can attach that texture to a render target with a separate depth buffer; and `C3D_TexShadowParams` configures shadow comparison on texture unit 0.
- The PICA200 shadow path also exposes `C3D_FragOpMode(GPU_FRAGOPMODE_SHADOW)` and `C3D_FragOpShadow(scale, bias)` for writing the packed depth/shadow representation, plus `C3D_LightEnvShadowMode` and `C3D_LightEnvShadowSel` to apply the comparison to lighting. This is a real hardware path, not a CPU-generated fake.
- The road's former lightmap contribution is now baked into road vertex colours. Texture unit 0 is reserved for the dynamic shadow map, unit 1 retains the bump normal map, and unit 2 supplies asphalt albedo. The road shader uses the compact `texcoord0w`/`outtc0.p` output alias so shadow depth does not displace the normal-quaternion or view-vector outputs.
- The dynamic car shadow map is rendered once per frame and reused by both stereo eyes. It adds one low-resolution caster pass, low-detail car draws, a 256×256 shadow texture and a separate depth buffer. Static environment shadows are baked during initialization and do not add runtime passes or texture samples. PICA shadow-comparison, fragment-operation, lighting and fog state are explicitly reset before each eye and again between road and world rendering, preventing experimental road/shadow state from leaking into cars, scenery or HUD.
- An isolated diagnostic homebrew now lives in `tests/shadowmap/`. It creates a shadow texture render target, writes a caster triangle using the PICA shadow fragment operation, then samples the texture at two receiver depths. CI builds this probe as a separate artifact; its rendered result still requires emulator/hardware observation.
- A first in-game implementation now uses a 256×256 shadow map generated once per frame and reused by both stereo eyes. The player and nearby opponents cast from low-detail NSX meshes; the road receives the shadow through texture unit 0 and the PICA lighting environment. Existing contact shadows remain as close-range grounding.
- Static environment shadows are also baked once at initialization from registered tree, building, grandstand and large-structure bounds. A temporary 512×512 RGBA8 depth/strength map (1 MiB) is sampled into terrain and road vertex colours, then freed before gameplay. It adds no runtime texture unit or draw pass.
- Dynamic car shadows remain selective: the player and nearby opponents cast to the road; static buildings, trees and terrain do not enter the per-frame caster pass. That pass adds one shared shadow pass, a 256 KiB shadow texture, a 256 KiB depth buffer and low-detail caster draws.
- No 60 FPS claim is made until full-scene stereo profiling. The static shadow bake uses approximate soft caster footprints rather than full-mesh silhouettes; the dynamic car map supplies actual low-detail car silhouettes.
- The separate shadow probe remains in `tests/shadowmap/` and is built by CI. Its visual compare result and the integrated map's bias/orientation still require the final consolidated Azahar/New 3DS test.

### NSX paint finish

- Adds a restrained chase-camera-biased clearcoat highlight to body-panel vertex colours during initialization.
- Applies the same highlight to player paint variants, all NPC paint variants and the far LOD, so the finish does not change at the LOD transition.
- The highlight is limited to NSX body panels; glass, tyres, wheels and other parts retain their existing colour treatment.
- The full-resolution NPC variant uses the existing per-vertex NSX part map and applies the highlight to both recoloured red panels and original non-red body trim.
- This is a baked vertex-colour approximation, not dynamic reflections. It adds no per-frame transform work, texture memory, shader stage, draw call or GPU pass.

### Opponent LOD and performance

- Each visible opponent's interpolated track pose is calculated once per rendered frame and shared by its animated car mesh and contact-shadow geometry. The player's track pose is also sampled once and shared by car transformation, speed effects, shadow generation and both stereo-eye camera builds. This removes repeated binary-search track lookups and vector normalization without changing simulation, model geometry, shadow geometry or stereo separation. Full-detail opponents outside the dynamic shadow radius also skip the otherwise-unused low-detail shadow-mesh transform and cache flush. When a nearby full-detail opponent needs both meshes, wheel, steering and headlight-pod trigonometry is calculated once and shared by the full and shadow LOD transforms.

- Full NSX mesh: 10,010 vertices / 6,949 triangles.
- Far NSX LOD: 3,499 vertices / 3,591 triangles (about 65% fewer vertices and 48% fewer triangles).
- LOD preserves the ten animated parts and pivots, paint variants, wheel rotation, steering, brake-light brightness and pop-up pod animation.
- Opponents switch to LOD beyond 105 m and return to full detail below 85 m. The hysteresis band avoids rapid switching. The player always uses the full mesh.

### Additional performance review — 2027-01-02

- Player and NPC car transforms now update vertex positions and animated lamp colours while reusing static paint colours and UVs. NPC full/LOD colour attributes are initialized once; player attributes are refreshed only when the selected paint changes. The player shadow LOD no longer recopies static attributes each frame.
- The 24-segment NPC contact-shadow ring and fixed pop-up-headlight-down rotation are precomputed once during renderer initialization rather than recalculated for each car every frame.
- Fixed cube and sixth-power lighting terms use direct multiplications instead of generic `powf` calls during geometry and paint setup. Static shadow caster rasterization also precomputes each caster's inverse footprint radii instead of dividing for every covered texel.
- NPC steering now requests only interpolated track curvature. It preserves the same route segment lookup and curvature interpolation but avoids constructing unused position/basis vectors and normalizing the pose. Selected track profile flags are cached at track selection instead of repeatedly comparing track-name strings.
- These are source-level reductions in CPU-side memory traffic and repeated math. CI audits and builds pass, but no FPS or startup-time improvement is claimed until measured on Azahar and a physical New Nintendo 3DS XL.

- LOD generation is deterministic and CI-checked for reproducibility, index/vertex ranges, part isolation and valid normals.
- The application enables the New 3DS CPU/cache speedup through libctru's osSetSpeedupEnable(true).
- Static world geometry is batched, NPC transforms are reused for both eyes, off-camera opponents are culled, and distant opponents use LOD.
- The 60 FPS target with eight cars and stereo enabled is not claimed; full-scene frame pacing has not been measured.

### Audio and pause

- Procedural PCM16 loops for player engine, opponent engines, road/wind ambience, tire scrub and crowd murmur.
- Engine pitch/volume follow speed; the nearest opponent engine is distance-attenuated and panned according to its lateral position relative to the player. A null opponent array is handled safely.
- Road/wind ambience and tire-scrub pitch respond to speed; tire-scrub volume responds to steering demand and speed.
- Audio uses NDSP channels and explicitly owned wave buffers/PCM allocations.
- Select pauses/resumes vehicle/NPC simulation and race audio channels.
- Race shutdown briefly fades master volume before clearing race buffers, including when paused, then restores master volume for menu/UI sounds.
- Adds a speed-responsive road-rumble loop and a 180 ms spatialized collision transient. New player/NPC contact entries are latched per opponent with exit hysteresis; a short cooldown and NDSP buffer-state check prevent repeated collision playback. Collision audio does not alter race physics.
- Original procedural audio includes engine/effects, a rain ambience loop driven by precipitation intensity, plus an eight-second synth cue used for both menu and race music. Music uses separate NDSP channels for menu fade-out and race pause/resume; no third-party recording or copyrighted composition is used.
- The bottom screen includes a 40-point circuit minimap with live player/opponent markers.

## Stage 11 — Advanced expansion (active)

### Weather and time of day

- Added `source/environment_state.c/.h` with deterministic Clear, Overcast, Rain, Dusk and Night presets, a 600-second day/night cycle, bounded fixed-step updates, pause freeze and restart reset.
- Added a weather/time-of-day selection page to race setup. Clear daytime remains the default.
- Sky colours transition using the existing 12-vertex gradient. Road and world rendering receive an ambient brightness multiplier through existing Citro3D texture-environment stages; no new render pass or texture allocation is introduced.
- Rain uses a bounded procedural streak batch in the existing effect buffer and an original procedural PCM ambience loop on the NDSP channel shared with menu music (never active concurrently).
- Rain affects both player surface grip and NPC corner-speed limits through one shared wet-grip multiplier.
- Host tests cover preset bounds, deterministic time progression, pause/reset, wet-grip values, player grip response and NPC corner-speed response.
- Workflows #53305873635 and #53306396747 passed the menu/weather, renderer/audio and wet-grip integration builds. Workflow #53308076137 exposed a source-audit boundary issue after ambient tint insertion; the render helper linkage was corrected in commit `b8b1299` and workflow #53308273440 is the rerun.

### Vehicle and customization expansion

- Added the original V8 Grand Tourer, with generated full/LOD geometry, bonnet scoop/front grille details, dedicated handling profile and model-sized collision bounds.
- Added Midnight Purple as a sixth paint finish across player, NPC and LOD palettes.
- Save format version 3 migrates version 2 records. The migration preserves existing circuit/mode records and original vehicle/paint selections, then unlocks the new vehicle and paint.
- Workflow #53307105439 passed save migration tests and a clean devkitPro build. Workflow #53307757340 passed the fourth-vehicle mesh, LOD, handling and collision platform checks and clean build/package.

### Circuit and race-format expansion

- Added Silverpine Mountain Pass from `data/tracks/silverpine-mountain-pass-route.json`: 24 control points, approximately 3,303 m centreline and approximately 110 m elevation relief.
- Added deterministic route generation, grade/curvature/self-intersection checks and a track-specific acceptance audit. The route uses the existing elevation-aware ground sampler, a dedicated high-altitude sky palette, woodland and additional rock faces.
- Added Silverpine to the circuit menu, all-track environment host tests and the five-round Championship roster. All five track/environment combinations passed host mesh construction and shadow-caster registration.
- Refined Silverpine's west/east ridge route into two linked S-bend sequences: 3,305.0 m horizontal length, 107.8 m minimum radius, 13.4% maximum grade and fifteen meaningful curvature-direction changes. The route remains 24 control points and retains 110 m elevation relief.
- Added Silverpine-only nearest-segment ground-height interpolation, a bounded mountain slope profile, four layered low-poly ridge bands and irregular faceted rock outcrops. Existing pine/billboard, barrier, pit, grandstand, marshal and signage systems are reused.
- Expanded host integration checks for ground-height continuity and resource headroom. Silverpine now measures 3,315.6 m runtime length, 34,104 track vertices, 31,002 environment vertices and 197 shadow casters. No environment or track vertex overflow occurs.
- Full mapping and scenery reuse analysis is recorded in `docs/silverpine-circuit-mapping-analysis.md`.
- Expanded Championship from four to five rounds and updated the results screen and points ceiling to 50.
- Added Sprint as a distinct one-lap, seven-opponent mode. Sprint records are separate per circuit (best finish time, best position and wins) and appear in the mode menu.
- Save format v5 added Sprint records. Save format v6 adds Elimination records. Version 5, 4, 3 and 2 migration paths preserve existing records; older formats receive zeroed newer-mode records. Host tests cover all four migration paths and Sprint/Elimination record persistence.
- Elimination is implemented as a seven-mode option with one last-place racer removed at each completed lap until one racer remains; save v6 introduced separate per-circuit finish/position/win records. Drift Challenge is implemented as a solo one-lap mode with controlled-drift scoring, combo progression, collision/spinout/off-road penalties, results display and per-circuit save-v7 records. Save v8 adds two achievement-based paint rewards while preserving the original six paints. Multiplayer is excluded by owner direction; its isolated prototype is not connected to gameplay or release acceptance.

### Current verification boundary

- Latest completed five-circuit build: workflow [#53314392436](https://github.com/kvaldes84/3DS/actions/runs/53314392436), all source audits and host environment integration passed; clean devkitPro build/package passed. Artifacts: ArcadeRacer-build 18471947541; ArcadeRacer-SD-Package 18472237338; PICA200-ShadowMap-Probe 18471619997.
- Sprint and save-v5 workflow [#53315423754](https://github.com/kvaldes84/3DS/actions/runs/53315423754) passed all source audits, host tests and the clean devkitPro build/package. Artifacts: ArcadeRacer-build 18472352284; ArcadeRacer-SD-Package 18471583899; PICA200-ShadowMap-Probe 18472032853.
- Latest full workflow [#53329605805](https://github.com/kvaldes84/3DS/actions/runs/53329605805) passed all source audits, five-circuit route/environment host tests, all seven game-mode integration checks, Drift Challenge scoring/penalty tests, save-v2-through-v7 migration into v8, progression paint unlock and selection-persistence tests, three procedural soundtrack themes and the clean devkitPro build/package. Artifacts: `ArcadeRacer-build` 18477378937; `ArcadeRacer-SD-Package` 18479195047; `PICA200-ShadowMap-Probe` 18477588572. The build and SD package archives were downloaded and inspected. The build contains the .3dsx (1,170,540 bytes), SMDH (14,016 bytes) and ELF (3,737,788 bytes); the SD package contains the .3dsx, SMDH and `THIRD_PARTY_NOTICES.md`.
- No emulator visual test or physical New Nintendo 3DS XL performance test has been completed. The final consolidated runtime verification remains required.
- Stage 11 content implementation and CI/build validation are complete. The current build is ready for consolidated emulator testing; the one-pass checklist is `docs/consolidated-emulator-test-plan.md`. Stage 12 Release Certification remains open pending emulator/physical-hardware results and the owner's source-code license choice.

## Current stacked pull-request chain

The active draft sequence is:

1. PR #6 — [Add selectable 1987-era Laguna Seca circuit](https://github.com/kvaldes84/3DS/pull/6)
2. PR #7 — [Add eight-car arcade races with NSX opponents](https://github.com/kvaldes84/3DS/pull/7)
3. PR #8 — [Add player NSX paint selection and race presentation polish](https://github.com/kvaldes84/3DS/pull/8)
4. PR #9 — [Correct terrain overlap around racing circuits](https://github.com/kvaldes84/3DS/pull/9)
5. PR #10 — [Balance opponent pace against player performance](https://github.com/kvaldes84/3DS/pull/10)
6. PR #11 — [Add event-driven procedural race audio](https://github.com/kvaldes84/3DS/pull/11)
7. PR #12 — [Keep city ground parcels clear of the racing surface](https://github.com/kvaldes84/3DS/pull/12)
8. PR #13 — [Unify ground height and optimize race rendering](https://github.com/kvaldes84/3DS/pull/13)
9. PR #16 — [Add race pause, crowd ambience and player contact shadow](https://github.com/kvaldes84/3DS/pull/16)
10. PR #20 — [Refine terrain corridor edges and slope-conform contact shadows](https://github.com/kvaldes84/3DS/pull/20)
11. PR #22 — [Add restrained defensive lines for closing rivals](https://github.com/kvaldes84/3DS/pull/22)
12. PR #23 — [Add PICA200 bump mapping to the asphalt](https://github.com/kvaldes84/3DS/pull/23)
13. PR #24 — [Add track-aligned road lightmap to the bump-mapped surface](https://github.com/kvaldes84/3DS/pull/24)
14. PR #26 — [Add distance-based NSX LOD for opponent cars](https://github.com/kvaldes84/3DS/pull/26)
15. PR #29 — [Improve rival pace and fade race audio on shutdown](https://github.com/kvaldes84/3DS/pull/29)
16. PR #34 — [Increase road lightmap resolution for smoother lighting](https://github.com/kvaldes84/3DS/pull/34)
17. PR #37 — [Add a subtle baked clearcoat highlight to NSX paint](https://github.com/kvaldes84/3DS/pull/37)
18. PR #38 — [Add an atmospheric sky gradient behind the race scene](https://github.com/kvaldes84/3DS/pull/38)
19. PR #39 — [Pan nearby opponent engine audio by relative lane](https://github.com/kvaldes84/3DS/pull/39)
20. PR #40 — [Add distinct sky palettes for each circuit](https://github.com/kvaldes84/3DS/pull/40)
21. PR #41 — [Add PICA200 hardware distance fog](https://github.com/kvaldes84/3DS/pull/41)
22. PR #42 — [Add an isolated PICA200 shadow-map probe](https://github.com/kvaldes84/3DS/pull/42)
23. PR #45 — [Add low-resolution dynamic car shadows to the road](https://github.com/kvaldes84/3DS/pull/45)
24. PR #46 — [Bake static environment shadows into terrain and road](https://github.com/kvaldes84/3DS/pull/46)
25. PR #47 — [Combine baked environment shadows with dynamic car shadows](https://github.com/kvaldes84/3DS/pull/47)
26. PR #50 — [Add road rumble and spatialized collision audio](https://github.com/kvaldes84/3DS/pull/50)
27. PR #52 — [Reuse opponent track poses across render passes](https://github.com/kvaldes84/3DS/pull/52)
28. PR #53 — [Guard renderer cleanup after partial initialization failure](https://github.com/kvaldes84/3DS/pull/53)
29. PR #54 — [Restore visibility of the race scene](https://github.com/kvaldes84/3DS/pull/54)
30. PR #55 — [Cache static vehicle vertex attributes during rendering](https://github.com/kvaldes84/3DS/pull/55)
31. PR #56 — [Avoid full track-pose work in NPC curvature queries](https://github.com/kvaldes84/3DS/pull/56)

PR #25's depth-fog experiment was closed and is not included. PR #28 was closed because it was based on an outdated LOD asset; its audio/NPC changes were reapplied on the current stack in PR #29. Earlier parallel PRs #14 and #15 were closed after consolidation into PR #16.

## CI and artifacts

The current feature stack has successful clean builds and geometry audits:

- PR #16: [run #53228759852](https://github.com/kvaldes84/3DS/actions/runs/53228759852).
- PR #20: [run #53229079620](https://github.com/kvaldes84/3DS/actions/runs/53229079620).
- PR #22: [run #53229186577](https://github.com/kvaldes84/3DS/actions/runs/53229186577).
- PR #23: [run #53229214851](https://github.com/kvaldes84/3DS/actions/runs/53229214851).
- PR #24: [run #53229486339](https://github.com/kvaldes84/3DS/actions/runs/53229486339).
- PR #26: [run #53230455098](https://github.com/kvaldes84/3DS/actions/runs/53230455098).
- PR #29: [run #53230858161](https://github.com/kvaldes84/3DS/actions/runs/53230858161).
- PR #52: [run #53239018827](https://github.com/kvaldes84/3DS/actions/runs/53239018827), including shared-pose, shared-animation and shadow-state audits, clean devkitPro build and shadow-probe package.
- PR #53: [run #53239253869](https://github.com/kvaldes84/3DS/actions/runs/53239253869), including partial-renderer-init cleanup audit, clean devkitPro build and all three artifacts.
- PR #54: [run #53253085138](https://github.com/kvaldes84/3DS/actions/runs/53253085138), including adaptive terrain, cached Laguna probes, shoulder clearance, PICA state restoration and clean build.
- PR #55: [run #53254291431](https://github.com/kvaldes84/3DS/actions/runs/53254291431), including static vehicle attribute, fixed-power math, shadow rasterization and cached-trigonometry audits, plus clean build.
- PR #56: [run #53254337884](https://github.com/kvaldes84/3DS/actions/runs/53254337884), including curvature-only NPC sampling audit and clean build.

Earlier PRs #9–#13 also passed their recorded CI builds.

Latest PR #29 artifacts:
- ArcadeRacer-build, artifact ID 18438351625.
- ArcadeRacer-SD-Package, artifact ID 18437737985.
- Both expire 2027-01-16.

CI confirms compilation, shader assembly, linking, geometry checks and package creation. It does not confirm visual correctness, audio quality or frame rate.

## Runtime and hardware verification

The owner asked to defer visual/runtime testing until the planned code-side changes were complete. The current optimization pass has now reached successful CI builds; one consolidated Azahar and physical-hardware verification remains pending.

Still unverified:
- Continuous terrain/road integration and floating scenery in gameplay.
- Asphalt bump mapping, baked road lighting, static/dynamic shadow appearance and stereo depth.
- LOD transition silhouette and animation continuity at 85–105 m.
- Opponent balance and controlled corner errors over a complete race.
- Audio quality, pause/resume and shutdown fade.
- Frame pacing with eight cars and stereoscopic 3D enabled.
- Physical New Nintendo 3DS XL performance.

A successful CI build does not prove correct runtime appearance or the 60 FPS target.

## Next work

Stage 11 implementation and CI/build validation are complete. Stage 9 now has three original circuit/mode-selected procedural race themes; authored venue-specific themes remain optional presentation polish. Stage 10 now has two gameplay-earned paint rewards and save-v8 migration. Stage 12 — Release Certification is the active target: maintain the passing CI baseline, complete the consolidated emulator and physical New Nintendo 3DS XL test, record runtime performance/memory/stereo results, and close the owner's source-license decision. Multiplayer is excluded from release acceptance.


## Scene visibility correction

- User-reported Laguna Seca runtime screenshot showed the road and sky gradient but no player, opponents or environment. The PICA global fog feature was introduced in PR #41 and had not been visually validated.
- PR #54 disables the global fog LUT before any road/world/car draw and retains the atmospheric sky gradient. The environment, player and NPC draw submissions remain intact.
- This is a corrective visibility fallback, not proof that fog was the only cause. Dynamic/static shadow integration remains unchanged pending further diagnosis if objects remain invisible after the next consolidated test.


## World visibility investigation — separate camera matrices

- The user's follow-up confirmed that disabling global fog did not restore the player, NPCs or environment.
- Source comparison identified that the road uses separate view and projection uniforms, while the world/car/scenery shader used a CPU-precombined view-projection matrix.
- The world shader and renderer now use separate `modelView` and `projection` uniforms, matching the already-visible road shader and official Citro3D example practice. The screen-space sky sends identity matrices to both uniforms. The per-eye PICA state baseline also explicitly disables face culling, matching Citro2D's documented `C2D_Prepare` state and preventing state leakage from suppressing differently wound world meshes.
- This removes the combined-matrix path as a possible source of the world-only clipping failure. It is a code-level correction supported by source comparison, not yet a visually confirmed fix.
- Online hardware research also identified a reported New 3DS vs Azahar difference in PICA200 depth-map register behavior. The game currently uses the documented Z-buffer mode; hardware-specific depth behavior remains a separate consideration if the user later tests on console.


## Deep PICA200 visibility audit — 2027-01-02

- The user's unchanged-visibility report refers to build #53245784540 (commit d8cdb9409e7da8586747dfe38989c011563092b7). That build predates the later PR #54 changes to the world camera-transform path and explicit face-culling reset; it is not evidence against the newer commit c33f59ee8b7de20341634d81793538a9689cc9d1.
- The newer world shader uses separate `modelView` then `projection` transforms, matching the official devkitPro `composite_scene` shader. The renderer re-uploads both matrices after switching back from the road shader because PICA200 float uniform registers are shared across shader programs.
- Source review of official Citro3D `C3D_Init` confirms the default culling mode is `GPU_CULL_BACK_CCW`. Citro2D `C2D_Prepare` explicitly sets `GPU_CULL_NONE`, so relying on whichever subsystem last changed the state was unsafe. The race renderer now explicitly establishes no-culling state before scene draws.
- Citro2D `C2D_Prepare` also configures texture-environment stages 4 and 5 for its fade path. The 3D renderer now resets all six Citro3D texture-environment stages, plus fragment operation, depth/early-depth, stencil, alpha test/blend, lighting, shadow compare and fog state before the road/world transitions. The six-stage reset uses `C3D_GetTexEnv` to mark each stage dirty before `C3D_TexEnvInit`.
- Official Citro3D `C3D_DrawElements` uses an index-buffer offset relative to the current vertex-buffer base and returns early only when the index pointer is below that base. In this renderer the NSX index buffers are allocated after the relevant vertex buffers; this check does not explain the missing environment DrawArrays path.
- Added `tools/audit_render_state_baseline.py` and a CI step to check the complete PICA state baseline, all six TEV stages, and world camera-uniform reassertion after the road program bind.
- Research references checked: devkitPro 3ds-examples `graphics/gpu/composite_scene` and `textured_cube`; official Citro3D `source/base.c`, `source/drawElements.c`, `source/maths/mtx_multiply.c`, `source/maths/mtx_lookat.c`, `source/maths/mtx_perspstereotilt.c`, `include/c3d/effect.h`, and `include/c3d/texenv.h`; official Citro2D `source/base.c`; and the maintained CTR-3D New 3DS renderer and `docs/3DS_PORT.md`.
- At the time this audit note was first written, the state-reset patch was still awaiting CI. This was superseded by successful workflow #53249465331 on commit `8c02a95345f67b8b434343cf40eaf7a451eb6fcc`. No commit has yet been visually verified.

- The world shader's three vertex inputs now use Picasso's explicit `.in` declarations, matching official devkitPro examples; the automated camera-transform audit checks the declared inputs and full writes to position, colour and texture-coordinate outputs.
- Final code-side validation for this investigation passed in workflow run [#53249465331](https://github.com/kvaldes84/3DS/actions/runs/53249465331), commit `8c02a95345f67b8b434343cf40eaf7a451eb6fcc`. Both the full geometry/render/audio audit job and clean devkitPro build/package job succeeded. Artifacts: SD package `18445694086`, build `18446326517`, shadow probe `18446705102` (all expire 2027-01-16).
- This build is a candidate for the next consolidated Azahar test; it is not yet visually confirmed. The user has asked to defer verification until code-side changes are complete.


## Owner runtime feedback and corrective work — 2027-01-02

Owner tested the latest candidate on Azahar and a physical New Nintendo 3DS XL:
- Azahar loaded a build that appeared to be an older game version with newer rendering changes. Startup from paint selection took a long time.
- Laguna Seca still shows brown ground polygons overlapping portions of the road and large missing terrain parcels that leave trees/scenery apparently floating.
- Physical New Nintendo 3DS XL reached the paint-selection flow but did not complete the transition into the race. Exact failure point is not yet known; synchronous initialization cost and linear-memory pressure are both candidates.

Corrections now added to PR #54 branch:
- source/environment.c: Laguna terrain now recursively refines only cells near the road exclusion corridor rather than discarding each entire 33–36 m parcel. At the final roughly 9 m cell scale, cells within the corridor are excluded while surrounding land remains continuous. The ground surface is placed 0.08 m below the shared ground-height field to avoid z-fighting/road overlap.
- source/track.c: Laguna's 96 road probes used by track_ground_height are now cached once per track lifecycle. Previously each terrain/scenery height query called track_sample 96 times; the new path performs those track samples once and then uses cached coordinate comparisons.
- source/render.c: static environment shadow bake resolution reduced from 1024x1024 (4 MiB RGBA8) to 512x512 (1 MiB), cutting the CPU pixel clear/raster workload and texture memory by 75% while retaining a useful ground-shadow map.
- tools/audit_scene_visibility.py: expanded to assert adaptive terrain, cached ground probes, and the 512x512 static shadow target.

Research checked: official devkitPro Citro3D texture allocator/source, PICA200 hardware notes, Homebrew Launcher entrypoint behavior, New 3DS CPU/memory references, and a recent clean-room New 3DS racing port's measured linear-heap constraints. These support treating linear-memory budget and synchronous CPU generation as separate concerns; neither has yet been proven to be the exact physical-console failure. The app already enables New 3DS speedup through osSetSpeedupEnable(true).

The PC report that an old game build loaded alongside new rendering changes is not yet explained. Artifact identity and the exact installed .3dsx need to be verified against the next workflow's commit and package contents before another test.

These changes are not yet CI-validated and are not visually/runtime verified. No new test request is made at this point.


- Workflow #53252732749 passed completely on commit 8b366e1757c60ebe7c75b6b6c43c257a03456339, including the adaptive terrain, cached Laguna ground probes, and 512x512 static shadow map. Artifacts from that intermediate commit: ArcadeRacer-SD-Package 18447511384 and ArcadeRacer-build 18447950594. These are superseded by the current shoulder-clearance patch and should not be used for the next runtime test.
- Further source review identified a direct shoulder overlap: Laguna road/shoulder geometry extends to 9 m from the centreline, but grass began at 7.5 m and gravel runoff began at 7.7 m, both above the road surface. Both now begin at 9.5 m, outside the paved shoulder. The audit checks this clearance. Workflow for latest commit 899d712361b6bcfd849f5390463cab8f4363e84f is pending; use only its artifacts after it passes.
- Offline geometry estimate for the adaptive Laguna terrain patch: approximately 9,756 terrain vertices for the refined grid cells, below the 81,920-vertex environment ceiling before other scenery is counted. This is a geometric estimate, not a runtime measurement.


- Latest corrective build [workflow #53252936592](https://github.com/kvaldes84/3DS/actions/runs/53252936592) passed on commit ee6e9bd574cce58bb12f68070ad8d1a8ccd666eb. All geometry, NSX, audio, shadow, cached-ground, adaptive-terrain, shoulder-clearance, PICA state, and shader audits passed; clean devkitPro build and all three artifact uploads succeeded.
- Current artifacts from that run: SD package 18446743853; standalone build 18447666686; PICA shadow probe 18446928327. Expires 2027-01-16.
- This is the first build candidate containing all reported Laguna ground fixes and the startup-cost reductions. It has not yet been visually or physically verified. Next user runtime test should use this exact workflow artifact, replacing any older ArcadeRacer folder/package to avoid accidentally launching stale files.


## Performance research checked — 2027-01-02

- Official devkitPro graphics examples demonstrate indexed geometry, persistent linear vertex/index buffers and explicit attribute layouts. They are the primary reference for Citro3D buffer usage: https://github.com/devkitPro/3ds-examples/tree/master/graphics and https://github.com/devkitPro/3ds-examples/blob/master/graphics/gpu/loop_subdivision/source/main.c.
- The Citro3D attribute-loader implementation and API define how attribute formats and register permutations are configured: https://github.com/devkitPro/citro3d/blob/master/source/attribs.c and https://github.com/devkitPro/citro3d/blob/master/include/c3d/attribs.h.
- PICA200 hardware references document its limited programmable vertex/geometry stages and the importance of exact vertex alignment/stride. This is why packed-vertex or GPU-instancing redesigns were not introduced without a separate verified prototype: https://zitrus.gasinfinity.dev/docs/3ds/pica200/ and https://3dbrew.org/wiki/GPU/Pitfalls.
- The official libctru header documents `osSetSpeedupEnable`; the project already enables New 3DS speedup. https://github.com/devkitPro/libctru/blob/master/libctru/include/3ds/os.h.
- Community examples reviewed: CTR 3D racing port (New 3DS with stereoscopic 3D, reported 30 FPS) https://gbatemp.net/threads/release-ctr-3d-crash-team-racing-for-the-new-nintendo-3ds-family-of-systems.684475/; Mario Kart 64 3DS port (reported course-dependent frame rate and render-distance settings) https://gbatemp.net/threads/release-mario-kart-64-3ds-port-complete.685070/; RubyDung native port (reported 60 FPS on Old and New 3DS for a much simpler scene) https://gbatemp.net/threads/release-rd-132211-old-minecraft-ported-to-the-3ds.680316/.
- GBAtemp's Unity-specific 3DS development thread discusses memory and shadow trade-offs, but those engine-specific recommendations are treated as anecdotal context, not native Citro3D rules: https://gbatemp.net/threads/first-attempt-at-3ds-unity-development-some-tips-and-tricks-ive-discovered.678859/.
- Community frame-rate reports are not directly comparable benchmarks. They reinforce that full-scene complexity, render distance, stereo and hardware model must be measured on this game rather than inferred from another port.


## Master roadmap execution update — 2027-01-02

The complete roadmap is now tracked in `05-master-roadmap.md`; implementation progress and verification gates are recorded in `06-roadmap-execution-log.md`.

### Stage 1 architecture change

- Added `source/game.h` and `source/game.c` as the owner of menu/loading/racing/paused/results/exit states, fixed-step simulation orchestration, camera/audio updates, drawing and gameplay subsystem cleanup.
- `source/app.c` now owns only libctru startup/shutdown, `aptMainLoop()`, input scanning, frame timing and calls into the game manager.
- Added `source/diagnostics.h` and `source/diagnostics.c`. The monitor records full-frame, update and render-submission durations, rolling frame averages, 60/30 FPS budget overruns and simulation-step counts using the documented libctru `TickCounter` API. Render timing includes CPU submission and synchronization; it is not an independent GPU timer.
- Added `tools/audit_game_architecture.py` and `tools/audit_performance_monitor.py` to CI.
- PR #57 contains this change set and is stacked on the current implementation branch. CI validation is pending; no runtime claim is made.
- The owner requested one consolidated emulator/hardware verification only after all roadmap implementation and internal checks are complete.

### Roadmap status

- Stage 0 — Integrated Baseline: repository and active feature stack audited; integration/merge readiness remains open.
- Stage 1 — Architecture: in progress; CI and cleanup review pending.
- Stages 2–12: remain open as detailed in `06-roadmap-execution-log.md`.


## Latest roadmap milestone — Stage 1

- Game-state ownership and application-loop separation are implemented in PR #57.
- Performance diagnostics use libctru `TickCounter` and record frame, update and render-submission durations, rolling average, FPS-budget overruns and simulation-step counts.
- CI workflow [#53257726963](https://github.com/kvaldes84/3DS/actions/runs/53257726963) passed all source audits and the clean devkitPro build/package job.
- Artifacts: `ArcadeRacer-build` 18448054640; `ArcadeRacer-SD-Package` 18448244197; `PICA200-ShadowMap-Probe` 18448638350 (expire 2027-01-16).
- Stage 1 implementation/CI acceptance is complete. Runtime behavior remains unverified until the final consolidated owner test.
- Stage 2 design is documented in `docs/vehicle-dynamics-design.md`; implementation is next.


## Stage 2 vehicle dynamics — implementation and CI pass

- Replaced the distance/lateral-only prototype with a grip-limited dynamic bicycle model in track-relative coordinates.
- Added independent body heading, yaw rate, lateral velocity, steering angle, slip angle, grip and drift telemetry.
- Added Y-button handbrake with reduced grip and controlled slip; A/B/X and steering controls remain intact.
- Added road/shoulder/off-road grip selection and elevation-aware gravity acceleration.
- Player model and chase camera now consume the independent body heading; front wheels use the calculated steering angle.
- Tire scrub audio and rear-wheel smoke effects now respond to slip/drift telemetry.
- Host C tests link the production vehicle source and passed in workflow #53258124314.
- Clean devkitPro build and all existing audits passed in the same workflow. Runtime handling/tuning remains unverified until the final consolidated owner test.


## Stage 2 CI evidence

- Workflow: [#53258124314](https://github.com/kvaldes84/3DS/actions/runs/53258124314)
- Tested commit: `3f8352d1e33f52858cf795cbd1ed432c6ace31cd`
- Host dynamics tests: passed (acceleration/braking, independent heading, curve tracking, grip cap, handbrake drift/recovery, grade response, lap rollover and long-run finite-state bounds).
- Clean devkitPro build and all source audits: passed.
- Artifacts: `ArcadeRacer-build` 18449343988; `ArcadeRacer-SD-Package` 18450205144; `PICA200-ShadowMap-Probe` 18449905723 (expire 2027-01-16).
- Linker emitted two existing devkitPro `crtn.o` executable-stack metadata warnings; no C compilation errors were reported.
- Runtime handling, visual drift quality, stereo and physical performance remain for consolidated final verification.


## Stage 3 collision system — implementation and CI pass

- Dedicated OBB/SAT collision subsystem added for player/opponent and opponent/opponent contacts.
- Added closing-speed impulses, positional separation, one-shot collision event aggregation and collision audio forwarding.
- Added shoulder-edge recovery and an outer shoulder barrier response.
- Removed the old NPC-owned collision-audio detector so contact handling has one owner.
- Host collision tests and CI validation are being added. Runtime impact feel and visible barrier alignment remain pending.


- Stage 3 implementation commit: `b21d7ce085fda9adf0859aaef0e2ef45a4f2cadd`; collision host tests and CI audits are now queued for validation.


## Stage 3 CI evidence

- Workflow: [#53258748143](https://github.com/kvaldes84/3DS/actions/runs/53258748143)
- Tested code commit: `3bf36ad93dbe90db3f78afd9d5cf910c02b75342`.
- Host collision tests and collision integration audit: passed.
- All existing audits and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18449981314; `ArcadeRacer-SD-Package` 18449088485; `PICA200-ShadowMap-Probe` 18449552282 (expire 2027-01-16).
- Visible barrier geometry and runtime impact feel remain pending Stage 7 and final consolidated verification.


## Stage 4 race framework — implementation and CI pass

- Added a three-lap single-race flow with starting grid, countdown, checkpoints, lap/race timing, standings, finish and restart.
- Added results presentation on the bottom screen.
- The countdown holds player and opponent simulation until GO; race audio begins at GO.
- Host race tests and CI integration are being added. Runtime flow remains pending consolidated verification.


## Stage 4 CI evidence

- Workflow: [#53259349091](https://github.com/kvaldes84/3DS/actions/runs/53259349091)
- Tested commit: `35a9e7273d59ac65fa0783504292f967168ed8f2`.
- Host race-framework tests, collision tests, vehicle dynamics tests, all static audits and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18450151135; `ArcadeRacer-SD-Package` 18449148885; `PICA200-ShadowMap-Probe` 18449842005 (expire 2027-01-16).
- Runtime race flow, countdown readability, handling and AI balance remain for consolidated final verification.


## Stage 5 opponent AI — implementation and CI pass

- NPC-only AI now has distinct driving profiles, curvature-preview racing lines, corner braking, overtaking/defending, time-to-collision following and recovery.
- Player vehicle physics, collision subsystem, track generation, rendering, menus and audio are not modified by this stage.
- Host NPC tests and CI integration are being added. Runtime opponent quality remains pending consolidated verification.


- Stage 5 implementation commit: `cd769f55545b21c9b1c78c06be5452ddaf6f3070`; production NPC AI host tests and static audit are queued for validation.


## Stage 5 CI evidence

- Workflow: [#53259925155](https://github.com/kvaldes84/3DS/actions/runs/53259925155)
- Tested commit: `40c19e6ae1451973baa1ce1a3c3ab01a905875ff`.
- Production NPC AI host tests, curvature-sampling audit, all prior audits and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18450212592; `ArcadeRacer-SD-Package` 18451005411; `PICA200-ShadowMap-Probe` 18449569075 (expire 2027-01-16).
- Runtime opponent race quality, passing balance and corner-braking feel remain for consolidated final verification.


## Stage 6 — Vehicle platform (implementation and CI passed)

- Added data-driven definitions for NSX, Aero GT and Rally Compact, including handling values and collision dimensions.
- Added a vehicle-selection page between circuit selection and paint selection.
- Added a reusable full-mesh/LOD mesh descriptor and player renderer path for selectable models. NPC render data remains independently based on the existing NSX model.
- Added two original procedural vehicle designs, generated by `tools/asset_pipeline/generate_original_vehicle_models.py`.
- Updated player collision bounds to use the selected vehicle's dimensions.
- Added host tests for model definitions, selection persistence through grid initialization, generated mesh index/part integrity, LODs and distinct acceleration profiles.
- Stage 6 CI/build verification is pending. No emulator or physical-hardware verification has been performed for these vehicles.


### Stage 6 CI evidence

- Workflow: [#53262043803](https://github.com/kvaldes84/3DS/actions/runs/53262043803)
- Tested commit: `a362bac200ac78d376eee2e46f7589100a41f4f6`.
- Vehicle platform host tests, vehicle integration audit, all existing audits/regression tests and clean devkitPro build/package: passed.
- Artifacts: `ArcadeRacer-build` 18451590537; `ArcadeRacer-SD-Package` 18450927831; `PICA200-ShadowMap-Probe` 18451262901 (expire 2027-01-16).
- Two linker warnings originate from the toolchain's `crtn.o` missing `.note.GNU-stack`; no project compiler errors or new source warnings were reported.
- Runtime model appearance, collision feel and vehicle balance remain for consolidated emulator verification.


## Stage 7 — Track route pipeline implemented; content expansion in progress

- Established JSON route source files for North Ridge Circuit, Long Beach 1983 and Laguna Seca 1987, preserving their current control points.
- Added a deterministic route pipeline that validates coordinate consistency, winding, closed Catmull-Rom spline length, runtime sample spacing, self-intersections and elevation grade, then generates the C control-point header.
- Changed `track.c` to consume the generated route header rather than owning the route coordinates.
- Updated the North Ridge and Laguna Seca geometry audits to read the route source files; Long Beach audit now also checks 3D/runtime coordinate consistency.
- Integrated route generation into `make` and CI.
- Existing circuits and environments are not yet visually/runtime revalidated after the route-data migration. A new original desert circuit and environment remain planned within this stage.


### Stage 7 route-pipeline CI evidence

- Workflow: [#53262834443](https://github.com/kvaldes84/3DS/actions/runs/53262834443)
- Tested commit: `9d3b8968a9f02998937d4d6111628d5a6d2906f3`.
- All three JSON route sources passed the shared validator and route-specific audits.
- North Ridge: 3,969.3m, 7.18m maximum sample gap, 69.9m minimum radius.
- Long Beach 1983: 3,275.0m, 2.24m maximum sample gap, 31.3m minimum radius.
- Laguna Seca 1987: 3,058.0m, 5.56m maximum sample gap, 26.4m minimum radius, 0.123 maximum control-point grade.
- Clean devkitPro build and package: passed.
- Artifacts: `ArcadeRacer-build` 18451172718; `ArcadeRacer-SD-Package` 18451801168; `PICA200-ShadowMap-Probe` 18451686543 (expire 2027-01-16).
- Existing circuit runtime regression and the planned new desert circuit/environment remain.


### Mesa Run expansion

- Added the original 20-point Mesa Run Desert Circuit route (3,576.9m centreline, 12m road, 2m shoulders, elevated profile).
- Added menu selection and runtime track definition.
- Added a distinct desert ground profile, adaptive sand terrain, distant mesa silhouettes, rock formations and desert scrub, while retaining shared gravel runoff, safety barriers, pit/paddock and race signage.
- Added Mesa-specific route acceptance and static environment integration audits.
- Added a host integration test that builds track and environment meshes for all four circuits and checks ground geometry and shadow-caster registration. CI validation is pending.


### Stage 7 — Mesa and four-environment CI checkpoint

- Workflow: [#53264475398](https://github.com/kvaldes84/3DS/actions/runs/53264475398)
- Tested commit: `f9f4fb0788d0a528a481adb5ba1e814a42f0d91c`.
- Mesa route acceptance, desert integration audit, all prior route/vehicle/render audits and the clean devkitPro build/package passed.
- Host integration test successfully built all four track/environment combinations and confirmed ground geometry and shadow casters:
  - North Ridge: 23,448 vertices.
  - Long Beach: 77,484 vertices (4,436 below the 81,920-vertex allocation).
  - Laguna Seca: 61,812 vertices.
  - Mesa Run: 30,006 vertices.
- Long Beach had previously reached the environment vertex cap before completing construction. Reduced distant building detail, terrain subdivision, street markings, fence density and one grandstand. The complete environment now builds with headroom.
- Artifacts: `ArcadeRacer-build` 18451209024; `ArcadeRacer-SD-Package` 18452495609; `PICA200-ShadowMap-Probe` 18452375769 (expire 2027-01-16).
- Emulator visuals, handling, camera framing and full-scene performance remain unverified until the consolidated final test pass.


## Previous roadmap execution update — 2027-01-02

- This earlier checkpoint was superseded by the Stage 11 updates above. The active branch now includes weather, V8 Grand Tourer, six-paint customization, save v3 migration and multiplayer feasibility research.
- Workflow [#53303802792](https://github.com/kvaldes84/3DS/actions/runs/53303802792) passed all source audits and the clean devkitPro build/package.
- Artifacts: `ArcadeRacer-build` 18468142192; `ArcadeRacer-SD-Package` 18468501315; `PICA200-ShadowMap-Probe` 18468266288.
- Stage 10 code includes four modes, configurable active NPC count, championship heat/points progression, versioned CRC-checked SD saves, per-mode record persistence and saved record display in the menu.
- Host race tests cover Single Race, Time Trial, Championship configuration and Endless behavior. Host save tests cover record updates, selected vehicle/paint, unlock flags, CRC validation, reload persistence and corrupt-file recovery.
- No emulator or physical New Nintendo 3DS XL verification is claimed. The one consolidated runtime test remains deferred until the remaining roadmap implementation and internal checks are complete.
