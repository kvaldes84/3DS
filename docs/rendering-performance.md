# Rendering Performance and Hardware Telemetry

## Measurement model

The application already measures total frame time, update time and render-path time with libctru tick counters. It maintains average, rolling-average and maximum timings, plus counts of frames exceeding the 16.67ms (60 FPS) and 33.33ms (30 FPS) budgets.

The render-path timer surrounds `game_draw`, including `C3D_FrameBegin(C3D_FRAME_SYNCDRAW)`, 3D rendering, the Citro2D HUD and `C3D_FrameEnd`. This is a useful combined CPU/frame-pacing measurement, but it is **not** an isolated PICA200 GPU timestamp.

## Per-frame render statistics

`RenderStats` records:
- draw calls and submitted triangles;
- visible NPC count split by full-detail and LOD;
- environment and track vertex counts;
- speed-effect vertices;
- environment shadow-caster count;
- dynamic car-shadow-map updates;
- stereo eyes rendered (one at zero slider, two otherwise).

Every `C3D_DrawArrays` and `C3D_DrawElements` call in `render.c` passes through the telemetry wrappers, so draw-call and triangle totals cover the renderer's submitted geometry.

## Memory

Every 60 frames, diagnostics sample:
- free application memory through `osGetMemRegionFree(MEMREGION_APPLICATION)`;
- free linear memory through `linearSpaceFree()`.

The same values are captured once when diagnostics reset, after game initialization and resource loading.

## Hardware limits and interpretation

The PICA200/citro3d interface used here does not provide a supported GPU timestamp-query path in this project. GPU cost is therefore assessed through submitted geometry, draw calls, stereo eye count, and measured frame pacing. A separate GPU-only time must not be inferred from `last_render_ms`.

The counters are development telemetry, not player-facing HUD content. Emulator timings are useful for regression comparisons but do not replace measurements on a New Nintendo 3DS XL.

## NPC visibility optimization

NPC track poses are sampled once per frame and tested in a conservative chase-camera frustum before their meshes and contact shadows are transformed. The cached visibility result is reused by both stereo eyes and the dynamic shadow pass. Race simulation, collision and opponent decision-making remain independent of render visibility.


## NPC transform metadata cache

The NPC mesh transform now uses a one-time per-vertex metadata cache. Each entry stores its part pivot and wheel/front-wheel/pod/taillamp flags. These values are derived from the validated full-detail and LOD part maps during renderer initialization. The per-frame transform no longer looks up a part object or repeats part-index classification for every vertex. This is a CPU-side optimization with no intended visual or gameplay change; the build audit verifies that the hot loop consumes the cached metadata.


## Memory high-water tracking

The diagnostics snapshot retains both the latest free application/linear memory values and the lowest free values observed since diagnostics reset. The low-water marks begin at the post-initialization baseline and update during the 60-frame sampling interval. This exposes sustained memory pressure and gradual leaks without adding per-frame allocator queries.
