# Consolidated Emulator Test Plan

> Purpose: one consolidated runtime pass after implementation and CI completion.
> Build: latest successful `ArcadeRacer-build` artifact from workflow [#53328828524](https://github.com/kvaldes84/3DS/actions/runs/53328828524), artifact 18478745429.
> Emulator: Azahar or a compatible Citra-derived emulator.
> This plan is for runtime verification; it does not replace physical New Nintendo 3DS XL testing.

## 1. Install and boot

1. Download `ArcadeRacer-build` from the workflow run and extract it.
2. Open `ArcadeRacer.3dsx` in Azahar.
3. Confirm the title screen appears, the game accepts input, and the application exits cleanly.
4. Confirm the title/menu audio starts and stops cleanly when entering a race.

Record any black screen, missing geometry, crash or frozen input before continuing.

## 2. Vehicle and paint selection

- View all four vehicles: NSX, Aero GT, Rally Compact and V8 Grand Tourer.
- Confirm each model faces the correct direction and has aligned wheels, bodywork and collision silhouette.
- Confirm the six original paint finishes are initially selectable.
- Confirm Championship Gold and Drift Cyan are visibly marked locked on a fresh save and cannot be selected.
- Select a vehicle and paint, start a race, return to the menu and confirm the selection is retained.

## 3. Circuit smoke test

Load each circuit in Single Race and drive long enough to inspect the road, terrain, barriers, scenery and chase camera:

1. North Ridge Circuit
2. Long Beach 1983
3. Laguna Seca 1987
4. Mesa Run Desert Circuit
5. Silverpine Mountain Pass

For each, check that the road and scenery are visible, the car stays aligned to the road, barriers/collisions work, and no scenery or road geometry disappears.

## 4. Seven race modes

Test each mode at least once. Use a short drive to reach the finish or trigger the mode's defining behavior.

- **Single Race:** three laps, seven opponents, checkpoints, standings, finish screen and restart.
- **Sprint:** one lap, seven opponents, correct finish and separate Sprint record.
- **Time Trial:** no opponents, one lap, finish time and best-lap record.
- **Championship:** five rounds, all five circuits once, standings and cumulative points. Confirm the next-round flow.
- **Elimination:** seven opponents at the start; last-place racer removed at each completed lap; player elimination ends the run; restart restores the full field.
- **Drift Challenge:** solo one-lap run; sustained controlled drift increases score/combo; collision, spinout and off-road events penalize score; results and best-score record appear.
- **Endless:** no lap finish; distance and time continue; pause/resume and exit without an unintended results screen.

## 5. Weather and time of day

On at least one circuit, select each preset:

- Clear
- Overcast
- Rain
- Dusk
- Night

Check that the road and scenery remain visible, rain effects/audio are present only in Rain, wet grip feels different, and headlights/ambient lighting are appropriate at Night. Pause and resume during a race and confirm the day/night cycle does not jump while paused.

## 6. Audio, HUD and camera

- Check menu and race music transitions.
- Check engine, collision and rain ambience sounds.
- Pause and resume; audio should lower/restore without restarting or becoming stuck.
- Check minimap, speed, lap/position and mode-specific HUD.
- Check the chase camera through turns, elevation changes and collisions.
- Confirm the bottom screen remains legible and no menu text overlaps important controls.

## 7. Stereoscopic 3D

Test with the 3D slider at zero, a middle setting and maximum:

- Confirm both eyes render correctly when enabled.
- Confirm zero disables stereoscopic separation.
- Look for doubled geometry, excessive depth, flicker or eye strain.
- Repeat on Long Beach and Silverpine, which exercise different scenery and elevation profiles.

## 8. Persistence and stability

1. Complete at least one record-setting run in Drift Challenge and one conventional mode.
2. Achieve an x5 Drift Challenge combo and confirm Drift Cyan unlocks for all four vehicles.
3. Complete a five-round Championship win and confirm Championship Gold unlocks for all four vehicles.
4. Return to the title/menu and confirm saved records, unlocks and selected vehicle/paint remain.
5. Close and reopen the application; confirm the data persists.
6. Run repeated races and restarts. Watch for crashes, missing assets, stuck audio or progressively worsening frame pacing.

## 9. Performance observations

Pay particular attention to Long Beach with its dense environment and Silverpine with its larger shadow-caster count. Test a full opponent field in a conventional race.

Record any sustained slowdown, stutter, audio breakup, missing scenery or memory-related failure. Emulator frame rate is useful for comparison but is not proof of physical New 3DS XL performance.

## 10. Report format

For any failure, record:

- Circuit and game mode.
- Vehicle and weather preset.
- Last action that worked.
- What happened (crash, freeze, missing geometry, incorrect behavior, audio issue or slowdown).
- Whether it happens again after restarting.

A short screenshot or video is useful for visual problems. No source-code or compiler work is required from the tester.

## Acceptance boundary

A clean emulator pass establishes emulator runtime readiness only. Release certification still requires physical New Nintendo 3DS XL checks for frame pacing, memory headroom, stereoscopic comfort, input and audio, plus closure of the source-code licensing decision.
