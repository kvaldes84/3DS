# 04 — Current Project State

> Last updated: 2027-01-02

## Repository

- Repository: https://github.com/kvaldes84/3DS
- Default branch: `main`
- Active implementation branch: `audio/race-shutdown-fade-v2`
- Current PR: [#29 — Improve rival pace and fade race audio on shutdown](https://github.com/kvaldes84/3DS/pull/29)
- PR #29 is draft and unmerged. It is stacked on the validated opponent-LOD branch and includes the current visual, gameplay and audio changes.
- Build outputs are uploaded as Actions artifacts; they are not committed to the repository.

## Technical baseline

- C11, devkitPro/devkitARM, libctru, citro3d and citro2d.
- New Nintendo 3DS XL is the target device.
- Primary output: `.3dsx`.
- CI uses `devkitpro/devkitarm:latest`, runs a clean build, verifies `.3dsx`, `.smdh` and `.elf`, and uploads the build and SD-card package.
- The application uses a fixed 60 Hz simulation step, reverse-Z depth mapping, separate stereo eye targets, and skips the second eye when the 3D slider is zero.
- Player, NPC and shadow geometry transforms are computed once per frame and reused by both stereo eyes.
- The 60 FPS target with stereo enabled is not yet measured or claimed.

## Implemented systems in the current PR stack

### Application, tracks and player

- libctru application lifecycle, Home Menu loop, controller input, Circle Pad steering, fixed-step vehicle simulation and chase camera.
- Selectable permanent inland circuit, provisional Long Beach street circuit and 1987 Laguna Seca route.
- Player NSX with paint selection, animated wheels, pop-up headlight pods, brake lights, world-space headlight beams and contact shadow.
- Seven NSX opponents, giving eight racers including the player.

### Terrain and scene integration

- Shared ground-height authority for terrain and ground-conformed scenery.
- Adaptive terrain-cell subdivision near the circuit instead of deleting broad ground parcels; far terrain remains coarse.
- Long Beach ground parcels are refined near the road corridor to reduce overlapping brown ground planes and large terrain gaps.
- Player and opponent contact shadows conform to the sampled track up-vector.
- The original ground-overlap issue and floating scenery still require visual confirmation in Azahar; these are code-side corrections, not a verified visual fix.

### Road and lighting

- Procedural RGB565 asphalt albedo and a seamless 128×128 RGB8 tangent-space normal map.
- Dedicated PICA200 road vertex shader and hardware bump mapping.
- A track-aligned 128×128 L8 lightmap generated once from road curvature and lateral position.
- PICA200 depth fog blends distant geometry toward the sky colour without a full-screen pass.
- Road normals, lightmap and fog data are reused between stereo eyes. The road remains one draw per eye.
- The road shader and fog compile in CI; their visual appearance and GPU cost have not yet been measured on hardware.

### Opponents and performance

- Seven fixed-size NPC states with distinct pace profiles, preferred lanes, passing attempts, following limits and restrained defensive line choices.
- Rare, deterministic corner errors vary by driver: a short speed lift and small outward line error. A mistake is cancelled if the target lane is occupied by another rival or the player.
- The fastest rival is more consistent; midfield and rear drivers make more frequent/larger errors.
- No rubberband speed boosts. Player speed and handling are unchanged.
- Generated far-distance NSX LOD preserves the ten animated parts and pivots:
  - Full mesh: 10,010 vertices / 6,949 triangles.
  - Far LOD: 3,499 vertices / 4,377 triangles.
  - Opponents switch to LOD beyond 105 m and return to full detail below 85 m; the player always uses the full mesh.
- LOD generation is deterministic and checked in CI. The audit verifies geometry ranges, per-part isolation, finite data and normals.
- LOD reduces distant opponent vertex transforms and triangles. Actual full-scene frame time remains unmeasured.

### Audio and pause

- Procedural PCM16 loops for player engine, opponent engine, road/wind ambience, tire scrub and crowd murmur.
- Engine pitch and volume follow speed; opponent engine volume is distance-attenuated and panned.
- Road/wind ambience and tire-scrub pitch respond to vehicle speed; tire-scrub volume responds to steering demand and speed.
- The tire loop uses phase-aligned harmonics so the 200 ms buffer does not jump at the loop boundary.
- Audio buffers are allocated at initialization, flushed for DSP visibility, looped on NDSP channels and released after NDSP shutdown.
- Select pauses/resumes simulation and audio channels.
- Race shutdown fades master volume briefly before clearing audio buffers, including when paused. Master volume is restored after the race channels are cleared.
- Sounds are original procedural placeholders, not recorded vehicle or venue samples. No separate collision event sound is wired because the current player/NPC systems do not yet expose a collision event.

## CI status

- PR #24 road lightmap: successful audit and clean build.
- PR #25 PICA200 depth fog: successful audit and clean build.
- PR #26 distant-opponent LOD: successful audit and clean build, run [#53230455098](https://github.com/kvaldes84/3DS/actions/runs/53230455098).
- PR #27 opponent controlled corner errors: successful audit and clean build, run [#53230507993](https://github.com/kvaldes84/3DS/actions/runs/53230507993). Its work is now carried in PR #29.
- The earlier combined PR #28 was superseded because it was based on an outdated LOD asset. PR #29 is based on the latest validated LOD branch.
- PR #29 run [#53230858161](https://github.com/kvaldes84/3DS/actions/runs/53230858161) passed the NSX, LOD and track geometry audits and completed a clean devkitPro build. The later speed-responsive audio-pitch update requires a fresh CI run.

## Runtime and hardware verification

The owner has asked to defer visual testing until the feature and visual-enhancement updates are complete. No new emulator or physical-hardware verification has been requested during this implementation sequence.

Still unverified:
- Continuous terrain and road integration in all three environments.
- Floating scenery and brown-plane removal in actual gameplay.
- Road bump mapping, lightmap and fog appearance.
- LOD transition silhouette and animation continuity at 85–105 m.
- Opponent balance and controlled corner errors over a complete race.
- Audio quality, pause/resume and shutdown fade.
- Frame pacing with eight cars and stereoscopic 3D enabled.
- Physical New Nintendo 3DS XL stereo depth and performance.

A successful CI build proves compilation, linking, asset audits and packaging. It does not prove visual correctness, audio quality or 60 FPS on hardware.

## Next work

1. Finish the latest combined CI run and inspect its artifact outputs.
2. Complete code review of terrain, rendering, NPC and audio lifecycle changes.
3. Continue remaining visual and performance work without requesting interim user verification.
4. Prepare one consolidated `.3dsx` build for the owner's eventual Azahar and New Nintendo 3DS XL test.
5. Record visual/runtime findings only after that consolidated test.
