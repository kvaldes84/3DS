# Audio and Presentation System

## Race audio

The game uses libctru NDSP with stereo output. Short PCM loops for engine, opponent engine, ambience, tire scrub, crowd and road noise are generated once during audio initialization and reused without per-frame allocation. Collision impacts use a separate non-looping PCM one-shot with stereo pan and a retrigger guard.

## Original procedural race music

An original four-bar synth cue is generated as an eight-second, 22,050 Hz mono PCM loop during initialization. It uses a repeating A-minor / F / C / G progression, a lead arpeggio, bass, chord tones and simple kick/snare/hat accents. It uses no third-party or copyrighted composition or recording.

The same original cue plays on a quieter dedicated NDSP channel while the title/menu is open, then fades out before track loading. A separate race channel starts the cue at race start, pauses/resumes with all race audio, and is cleared during race shutdown. Its PCM buffer is allocated through libctru's linear allocator and freed only after NDSP shuts down. A short end-to-start blend reduces loop-boundary clicks.

## Runtime behaviour and limits

- No audio sample generation or memory allocation occurs in the per-frame audio update.
- Engine pitch/volume follows player speed.
- Nearby opponent engine audio is attenuated and panned by relative lane.
- Tire scrub responds to steering demand and drift at speed.
- Road noise responds to speed and off-road position.
- Collision sound uses the collision system's one-shot intensity and pan.
- Pause/resume applies to the complete race mix, including music.
- Race stop clears all channel buffers and restores the master volume.

A single procedural cue now covers the menu and race. A more varied multi-track soundtrack and authored venue-specific themes remain presentation work. The procedural cue is an original functional soundtrack bed, not a substitute for final authored music production.
