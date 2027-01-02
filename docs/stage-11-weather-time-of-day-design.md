# Stage 11 — Weather and Time-of-Day Architecture

## Decision

Implement weather and time-of-day as a data-driven environment presentation subsystem. Keep it independent of vehicle dynamics, race rules, and track generation. The first implementation provides deterministic circuit presets and a bounded runtime environment state. Weather-driven handling changes are deliberately deferred until the visual system is integrated and its values can be tested against the existing vehicle model.

This is an implementation sequence, not a feature ceiling. Dynamic weather transitions, wet-surface grip, precipitation audio, additional weather types and race-format integration remain planned extensions.

## Existing integration points

- `source/game.c`: owns the race lifecycle and fixed-step update orchestration.
- `source/track.c` / `source/track.h`: expose selected circuit identity and track state.
- `source/render.c`: owns the sky gradient, road/world rendering, existing effect buffer, lighting and dynamic shadow map.
- `source/environment.c`: builds static terrain/scenery vertex colours and static shadow data once during track initialization.
- `source/audio.c`: owns NDSP playback and race ambience.
- `source/vehicle.c`: owns player dynamics and surface grip. Do not modify this subsystem in the initial visual-weather milestone.

The current renderer uses a 12-vertex sky gradient with three circuit palettes, a fixed directional lighting basis, pre-baked static environment shadows and one 128-vertex transient effect batch. The current effect batch is regenerated per frame and already carries speed streaks, headlight beams, tire smoke and dust.

## Candidate implementation approaches

### A. Presentation-only weather and time presets — selected first

Store a compact environment profile with time-of-day, cloud cover, precipitation intensity and ambient tint. Update sky vertex colours and a small bounded set of precipitation sprites through existing renderer buffers. Use the existing road/world render passes and preserve the current shadow direction.

Advantages:
- Minimal new memory and no new render target or draw pass.
- Existing stereo renderer naturally draws the same weather state in both eyes.
- Can be disabled per profile and compared against the clear baseline.
- Avoids changing vehicle grip or collision behaviour while visual correctness is being established.

Limitations:
- Static environment vertex colours and baked shadows do not change with sun position.
- This first version is a stylized atmosphere system, not a physically complete day/night lighting simulation.
- Rain streaks are visible precipitation, not a fully simulated wet road.

### B. Full dynamic lighting and weather

Rebuild or dynamically relight terrain/scenery, change the directional shadow projection, animate road material response, and add precipitation, mist and weather audio.

Advantages:
- Greater visual range and stronger weather identity.
- Can support changing sun direction and wet-surface reflections/lighting.

Costs and risks:
- Reworking static shadow baking and all affected environment colours.
- More CPU work and potential GPU state complexity.
- Wet-road material may compete for limited PICA200 texture stages and memory.
- Must be measured with stereo and all eight cars.

### C. Pre-rendered weather/sky assets

Use small licensed/original textures and prebuilt sky/particle assets.

Advantages:
- Predictable CPU cost and straightforward visual authoring.
- Could produce richer cloud and sky silhouettes.

Costs and risks:
- Additional texture memory, upload and sampling.
- Texture-stage contention with the existing road normal map, asphalt and shadow map.
- Less flexible for smooth transitions unless several assets are maintained.

Approach A is the first implementation. Approaches B and C remain valid follow-up options if measured results justify them.

## Initial data model

Use a fixed-size environment state with:
- `time_of_day`: normalized phase in a documented range.
- `cloud_cover`: normalized amount.
- `rain_intensity`: normalized precipitation.
- `ambient_tint[3]`: linear RGB multiplier.
- `sky_top[3]` and `sky_horizon[3]`: linear RGB endpoints.
- A deterministic circuit preset identifier.

No heap allocation is required. Values are clamped at the environment API boundary. Updates are fixed-step and deterministic for a given preset and elapsed race time. Pause freezes the environment clock; restarting a race restores the preset's initial state.

## First milestone acceptance criteria

1. New `environment_state` module owns profile selection, initialization, fixed-step update and read-only state access.
2. Clear presets reproduce the current daytime appearance.
3. At least one overcast and one rain preset produce visibly distinct sky/precipitation states.
4. Precipitation uses a fixed particle pool and existing effect-buffer/render submission path; no per-frame heap allocation, new render target or additional render pass.
5. The same state is used for both stereo eyes; no eye-dependent randomization.
6. Weather updates stop while paused and reset deterministically on race restart.
7. Vehicle physics, collision behaviour, track geometry, race timing and save format remain unchanged in this first milestone.
8. Host tests cover clamping, deterministic updates, pause freeze, reset and preset bounds.
9. CI runs the host tests, source audit and clean devkitPro build/package.
10. No FPS or visual-quality claim is made without emulator/physical hardware measurement.

## Follow-up sequence

1. Add the environment-state module and host tests.
2. Integrate sky palette and precipitation into the existing renderer.
3. Add a minimal menu/race preset selection path only after rendering is stable.
4. Add weather-aware road grip and audio as separately tested changes.
5. Revisit dynamic sun/shadow direction and wet-road material only after measuring the full-scene New 3DS budget.
6. Continue the roadmap's additional vehicle/circuit, race-format and multiplayer feasibility work; weather does not block those investigations.

## Verification boundary

Host tests establish deterministic state logic and bounds. CI establishes compilation and package creation. Only Azahar and New Nintendo 3DS XL testing can establish visible precipitation, stereo quality, visual contrast, frame pacing, memory headroom and the appearance of the final lighting/shadow combination.
