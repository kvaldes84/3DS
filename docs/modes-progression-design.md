# Modes and Progression — Implementation Design

Target hardware: New Nintendo 3DS XL. This design extends the existing fixed-step race/game manager without changing the default Single Race flow.

## Mode contracts

| Mode | Opponents | Race length | Finish condition | Primary record |
|---|---:|---:|---|---|
| Single Race | 7 | 3 laps | Finish line after lap 3 | Best finish/lap time, position and wins per circuit |
| Sprint | 7 | 1 lap | Finish line after lap 1 | Best finish time, position and wins per circuit |
| Time Trial | 0 | 1 lap | Finish line after lap 1 | Best lap and total time per circuit/vehicle |
| Championship | 7 | 3 laps per round | Five rounds, one per circuit | Total points and championship wins |
| Elimination | 7 initially | Up to 7 laps | Last-place racer removed after each player lap; race ends when one racer remains or player is eliminated | Best finishing position, winning time and wins per circuit |
| Drift Challenge | 0 | 1 lap | Finish line after lap 1 | Best score, best combo and run count per circuit |
| Endless | 7 | No lap limit | No finish; player exits manually | Maximum distance and elapsed time |

The selected circuit is the first Championship round. The remaining circuits follow in the fixed roster order, wrapping once, so every championship uses all five circuits exactly once. Championship points are 10, 8, 6, 5, 4, 3, 2 and 1 for positions 1–8.

Elimination uses stable racer IDs independent of the compact active-opponent array. The lowest-placed racer is removed after each completed player lap; the player's removal ends the race immediately. NPC tuning profiles and behaviour state move with the racer when the active array is compacted. Restart restores all seven rivals.

Drift Challenge uses the normal vehicle, track, camera and collision pipeline without NPC opponents. Sustained controlled drift earns score and a bounded combo multiplier. Collision contact immediately penalizes score and breaks the combo; spinout and off-road events apply penalties. The hazard penalty latch prevents repeated deductions during one continuous incident and resets when controlled drift is re-established.

Endless uses the selected closed circuit as a continuous loop, with distance accumulating across repeated laps. It has no countdown reset, lap finish, checkpoint requirement or automatic results state; the HUD reports distance and elapsed time. Opponents remain present so the mode retains the existing competitive driving systems.

## Architecture

- A shared `GameMode` enum is passed from menu selection to game and race managers.
- `race_init_mode()` configures lap count and opponent count; the existing `race_init()` remains a Single Race compatibility wrapper.
- NPC storage remains statically sized for seven rivals, but the active count is configurable. Time Trial and Drift Challenge use zero active opponents without a second AI implementation.
- Fixed-step vehicle, collision, camera and render systems remain shared. Race-specific completion/checkpoint logic is mode-aware.
- Championship heat transitions are owned by `game.c`, not by the renderer or HUD. A heat transition tears down track-dependent renderer/HUD resources before selecting and initializing the next track.
- Persistent records are owned by a separate save module. Gameplay systems report completed results; they do not write files directly.

## Persistent data

Save format v8 is versioned and CRC-32 checksummed. It stores:
- per-circuit Single Race best finish time, best position, best lap and wins;
- per-circuit/per-vehicle Time Trial best lap and total time;
- per-circuit Sprint best finish time, position and wins;
- per-circuit Elimination best finishing position, winning time and wins;
- per-circuit Drift Challenge best score, best combo and run count;
- Championship best cumulative points and championship wins;
- per-circuit Endless maximum distance and corresponding elapsed time;
- selected vehicle and each vehicle's selected paint;
- vehicle and paint unlock masks, including the two reward paint states.

Writes occur on result/record changes, not per frame. Save writes use a temporary file followed by rename so an interrupted write does not replace the previous valid save. Invalid, missing or unsupported save data loads safe defaults. Save failures must not block starting or completing a race. Versions 2–7 migrate to v8 while preserving compatible records and selection data.

## Progression rewards

The existing four vehicles and six original paints remain available from a fresh save. Two additional paint finishes provide non-blocking progression rewards:

- **Championship Gold:** unlocked for all four vehicles after the player wins a complete five-round Championship. Finishing individual heats or recording a high score does not grant it.
- **Drift Cyan:** unlocked for all four vehicles after the player achieves the maximum x5 Drift Challenge combo in any circuit.

The paint-selection page shows locked finishes, displays both reward conditions and skips locked finishes during left/right selection. Unlocks are persisted in the save file. No existing vehicle, circuit, mode or original paint is removed or gated.

These are the first implemented progression rewards. Additional progression tiers can be added later without changing the existing mode contracts.

## Progression status

The two achievement-based paint rewards are implemented. The original four vehicles and six paints remain available on a fresh save; Championship Gold and Drift Cyan are the only locked rewards. Save format v8 persists reward unlocks and migrates versions 2–7 while leaving the new paints locked. Host tests cover v7-to-v8 migration, default locked states, reward unlock persistence and all-vehicle unlock behaviour. Actual reward flow remains subject to emulator verification.

## Acceptance

- Single Race remains the default and preserves its current three-lap/eight-racer behaviour.
- Time Trial and Drift Challenge have no NPC opponents and complete after one valid lap.
- Championship runs all five circuits once, carries points across heats and produces a final championship result.
- Sprint runs one lap with the full seven-opponent field and stores records separately from Single Race.
- Elimination removes one last-place racer per completed player lap, preserves stable racer identities and ends immediately if the player is eliminated.
- Endless accumulates distance indefinitely and never triggers lap-based finish logic.
- Records survive application restart and corrupted/older save files fail safely.
- CI host tests cover mode configuration, race completion, points, record comparison, checksum and save serialization.
- Runtime verification remains consolidated at the end of the roadmap.
- Championship Gold and Drift Cyan unlock rules are implemented and host-tested; emulator verification of the reward flow remains.
