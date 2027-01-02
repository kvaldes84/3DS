# Race Framework — Stage 4 Design

> Status: Implemented; host race tests and clean devkitPro build passed. Runtime race-flow verification remains pending.
> Target: Three-lap single race, expandable to championships and time trials.

## Race flow

1. **Grid** — Reset player and seven opponents into a two-column staggered starting formation.
2. **Countdown** — Hold all vehicles stationary while displaying 3, 2, 1 and GO.
3. **Running** — Advance the fixed-step simulation, race timer, lap timer, checkpoint sequence and standings.
4. **Finish** — Complete the player's third lap, freeze race progression and calculate final standings.
5. **Results** — Display all eight racers, player finish time and gaps.
6. **Restart** — A restarts the same circuit and returns to the countdown. START exits to the Homebrew Launcher.

## Race rules

- Initial single-race format: three laps.
- Three intermediate checkpoints per lap at 25%, 50% and 75% of track distance; the start/finish line is the fourth checkpoint.
- A lap is recorded only after the checkpoint sequence and start/finish crossing.
- Current lap, last lap and best lap times are tracked.
- Race position is derived from each racer's unwrapped distance along the circuit.
- The player finishes after crossing the start/finish line for the third time.
- Final standings are sorted by progress at the finish.

## Architecture

- `race.c/h` owns countdown, checkpoint sequencing, timing, finish state and standings.
- `game.c` owns top-level game-state transitions, pause, results input and restart.
- `vehicle.c` and `npc.c` expose explicit starting-grid setters.
- `hud.c` displays countdown, position, lap/time data and results.
- The fixed-step simulation remains at 60 Hz. Countdown is frame-time driven and does not advance vehicle physics.

## Automated validation

The host C test harness links production `race.c` against deterministic vehicle, NPC and track stubs. It checks grid positions, countdown transitions, checkpoint progression, lap timing, finish, standings and restart.

## Acceptance criteria

- All racers remain stationary during countdown.
- GO starts simulation and audio.
- Checkpoints and laps advance in order.
- Race time, lap times and best lap remain finite and monotonic.
- The player finishes only after the required lap count.
- Standings are correctly ordered and stable.
- Results display and restart work without leaking resources or retaining previous race state.
- Host tests, all audits and clean devkitPro build pass.
- Runtime race flow and emulator behavior remain for consolidated final verification.
