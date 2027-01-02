# 04 — Current Project State

> Last updated: 2027-01-02

## Repository and target

- Repository: https://github.com/kvaldes84/3DS
- Default branch: main
- Active implementation branch: visual/pica-shadow-maestro-v2
- Current PR: [#46 — Integrate global static shadows with PICA200 Shadow Maestro](https://github.com/kvaldes84/3DS/pull/46)
- Target hardware: New Nintendo 3DS XL.
- Stack: C11, devkitPro/devkitARM, libctru, citro3d and citro2d.
- Primary output: .3dsx. CI also creates the matching .smdh, debug .elf and Homebrew Launcher SD package.
- All feature PRs remain draft/unmerged. The default branch has not been changed.

## Current implementation

### Application and gameplay

- libctru application lifecycle, Home Menu-aware loop, controller input, fixed 60 Hz vehicle/NPC simulation and stereo-aware chase camera.
- Selectable inland permanent circuit, provisional Long Beach street circuit and 1987 Laguna Seca route.
- Player NSX with paint selection, animated wheels, pop-up headlight pods, brake lights and contact shadow.
- Seven NSX opponents, giving eight racers including the player.
- Opponents use individual pace profiles, lane selection, passing attempts, collision-aware following and restrained defensive line choices.
- Deterministic corner errors give each opponent a short speed lift and small line deviation. The target lane is checked against the player and nearby opponents before the deviation is applied. The lateral controller returns the rival to its normal line.
- No rubberband speed boosts or changes to player handling.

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
- The former track-aligned L8 lightmap texture has been removed. Its subtle edge and curvature shading is now baked into road vertex colours during initialization.
- A 1024×1024 RGBA8 `GPU_TEX_SHADOW_2D` map is generated once for the selected circuit using a global light-space projection and simplified static caster footprints.
- PICA200 texture unit 0 performs the road's per-fragment shadow comparison. Unit 1 remains the bump normal map; unit 2 supplies asphalt albedo.
- Static environment shadows from suitable trees, city assets, grandstands and large structures are also baked into terrain/ground vertex colours during initialization. The environment shader adds no per-frame shadow texture sample.
- Road rendering retains four texture-environment stages and three texture units. The shadow comparison replaces the former lightmap sample; it adds no draw call or per-frame shadow pass.
- The shadow texture occupies 4 MiB of linear memory. Caster footprints are soft approximations from object bounds, not full mesh silhouettes. Dynamic vehicles retain their existing contact shadows.
- PICA200 hardware distance fog uses a precomputed exponential fog LUT matched to the chase-camera near/far planes. Fog colour follows the selected circuit's horizon palette; the same LUT is reused for both stereo eyes and disabled before HUD rendering.
- A lightweight screen-space sky gradient transitions from deep blue overhead to a pale horizon behind the trackside silhouette. North Ridge, Long Beach and Laguna Seca use distinct, environment-matched palettes. It uses 12 prebuilt vertices, one draw per eye, no texture and no additional render pass.
- Hardware fog blends distant scenery and road into each palette's horizon colour without an additional render pass or texture unit.

### Shadow Maestro integration

- The isolated diagnostic homebrew remains in `tests/shadowmap/`; CI builds it as a separate artifact.
- The integrated road path uses Citro3D's documented `C3D_TexInitWithParams` with `GPU_TEX_SHADOW_2D`, `C3D_TexShadowParams`, and the PICA vertex shader's `texcoord0w` depth reference.
- The static global light-space map is generated once at initialization from environment caster bounds. Road receivers use the hardware comparison; ground receivers use a CPU bake from the same map.
- The shadow map is reused by both stereo eyes. There is no shadow render pass or per-frame map generation.
- Limitations: caster silhouettes are approximated as soft footprints; this is not full geometry shadowing, and moving vehicles do not cast dynamic Maestro shadows.
- CI build and static audit are pending for PR #46. Visual appearance, terrain shadow quality and full-scene frame pacing remain unverified.

### NSX paint finish

- Adds a restrained chase-camera-biased clearcoat highlight to body-panel vertex colours during initialization.
- Applies the same highlight to player paint variants, all NPC paint variants and the far LOD, so the finish does not change at the LOD transition.
- The highlight is limited to NSX body panels; glass, tyres, wheels and other parts retain their existing colour treatment.
- The full-resolution NPC variant uses the existing per-vertex NSX part map and applies the highlight to both recoloured red panels and original non-red body trim.
- This is a baked vertex-colour approximation, not dynamic reflections. It adds no per-frame transform work, texture memory, shader stage, draw call or GPU pass.

### Opponent LOD and performance

- Full NSX mesh: 10,010 vertices / 6,949 triangles.
- Far NSX LOD: 3,499 vertices / 3,591 triangles (about 65% fewer vertices and 48% fewer triangles).
- LOD preserves the ten animated parts and pivots, paint variants, wheel rotation, steering, brake-light brightness and pop-up pod animation.
- Opponents switch to LOD beyond 105 m and return to full detail below 85 m. The hysteresis band avoids rapid switching. The player always uses the full mesh.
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
- Sounds are original procedural audio, not recorded vehicle or venue samples. A separate collision-event sound is not yet wired because the current player/NPC systems do not expose a distinct collision event.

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
23. PR #46 — [Integrate global static shadows with PICA200 Shadow Maestro](https://github.com/kvaldes84/3DS/pull/46)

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

Earlier PRs #9–#13 also passed their recorded CI builds.

Latest recorded successful artifacts before the current shadow integration are from PR #29:
- ArcadeRacer-build, artifact ID 18438351625.
- ArcadeRacer-SD-Package, artifact ID 18437737985.
- Both expire 2027-01-16.

PR #46 CI run #53234486446 is in progress. It includes the global shadow-map audit and the existing isolated shadow probe build.

CI confirms compilation, shader assembly, linking, geometry checks and package creation. It does not confirm visual correctness, audio quality or frame rate.

## Runtime and hardware verification

The owner has asked to defer all visual/runtime testing until the planned feature and visual updates are complete. No new Azahar or physical-hardware verification has been requested during this implementation sequence.

Still unverified:
- Continuous terrain/road integration and floating scenery in gameplay.
- Asphalt bump mapping, road lightmap appearance and stereo depth.
- LOD transition silhouette and animation continuity at 85–105 m.
- Opponent balance and controlled corner errors over a complete race.
- Audio quality, pause/resume and shutdown fade.
- Frame pacing with eight cars and stereoscopic 3D enabled.
- Physical New Nintendo 3DS XL performance.

A successful CI build does not prove correct runtime appearance or the 60 FPS target.

## Next work

1. Complete the remaining audio event/lifecycle work, especially a distinct collision event and its one-shot sound, without disturbing the current engine/ambience channels.
2. Finish the NPC challenge and race-balance review while preserving player physics.
3. Continue the remaining visual work and code review, including partial-initialization cleanup, buffer bounds, stereo depth and scene consistency.
4. Profile the complete eight-car scene with stereo off and on; the 60 FPS target remains unverified until measured.
5. Produce one consolidated .3dsx and SD package, then request the single consolidated Azahar and New Nintendo 3DS XL visual/runtime test.
