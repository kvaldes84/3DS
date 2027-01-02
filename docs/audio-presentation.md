# Audio and Presentation System

## Race audio

The game uses libctru NDSP with stereo output. Short PCM loops for engine, opponent engine, ambience, tire scrub, crowd and road noise are generated once during audio initialization and reused without per-frame allocation. Collision impacts use a separate non-looping PCM one-shot with stereo pan and a retrigger guard.

## Original procedural soundtrack

Three original eight-second, 22,050 Hz mono synth cues are generated from original procedural note, bass, pad and percussion patterns. The three arrangements use distinct harmonic progressions and rhythmic emphasis; they are not copies or recordings of third-party music.

- Cue 0 is used for the title/menu.
- The race cue is selected from the current circuit and race mode when a track loads.
- The selected cue is generated into the existing PCM buffer after menu music has faded and before the race countdown. The buffer is reused, so the soundtrack variation adds no second long-lived music allocation.
- Championship heat transitions prepare the next circuit/mode cue while the next track loads. Race restarts reuse the already prepared cue.
- The music buffer is cache-flushed before NDSP playback. The music channel pauses/resumes with the race mix and is cleared during race shutdown.

## Runtime behaviour and limits

- No audio sample generation or memory allocation occurs in the per-frame audio update.
- Engine pitch/volume follows player speed.
- Nearby opponent engine audio is attenuated and panned by relative lane.
- Tire scrub responds to steering demand and drift at speed.
- Road noise responds to speed and off-road position.
- Collision sound uses the collision system's one-shot intensity and pan.
- Rain ambience follows the selected weather preset.
- Pause/resume applies to the complete race mix, including music.
- Race stop clears all channel buffers and restores the master volume.

The soundtrack now has three procedural variations. Authored venue-specific themes, final mix review and runtime audio-quality verification remain presentation work. The procedural cues are original functional soundtrack beds, not a claim of final authored music production.
