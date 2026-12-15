# LEAF Bass Engine specification

Status: initial parameter contract. The default performance behavior is 303-style, but the engine remains a configurable bass synthesizer rather than a fixed sample or one-patch clone.

## Signal path

- One monophonic voice with pulse/saw/triangle oscillator selection.
- Sub/body layer with independent level.
- Resonant low-pass filter. `tDiodeFilter` is the first 303-character candidate; `tLadderFilter` and `tSVF` remain selectable alternatives after listening and CPU tests.
- Filter envelope and amplitude contour.
- Accent and legato slide/tie behavior driven by sequencer events.
- Optional saturation and shared FX sends.

LEAF objects are initialized in control context from the shared fixed pool. Audio processing is sample-by-sample and allocation-free.

## Per-track parameter map

The initial schema occupies bytes 0–31 of track 6's `preset.data` area. Values are stored as 0–127.

| Offset | Parameter | Purpose |
|---:|---|---|
| 0 | MODEL | Bass synthesis mode |
| 1 | OSC_WAVE | Pulse / saw / triangle |
| 2 | TUNE | Fine pitch |
| 3 | OCTAVE | Octave range |
| 4 | SUB_LEVEL | Sub/body layer |
| 5 | CUTOFF | Filter cutoff |
| 6 | RESONANCE | Filter resonance |
| 7 | ENV_MOD | Filter envelope amount |
| 8 | FILTER_DECAY | Filter contour time |
| 9 | AMP_ATTACK | Amplitude attack |
| 10 | AMP_DECAY | Amplitude decay/release |
| 11 | ACCENT_AMOUNT | Accent depth |
| 12 | SLIDE_TIME | Portamento/slide time |
| 13 | GLIDE_MODE | Legato/retrigger behavior |
| 14 | OVERDRIVE | Pre/post-filter saturation |
| 15 | FILTER_TYPE | Diode / ladder / SVF |
| 16 | NOISE_LEVEL | Optional noise component |
| 17 | FINE_TUNE | Fine tuning |
| 18 | LFO_RATE | Modulation rate |
| 19 | LFO_DEPTH | Modulation depth |
| 20 | LFO_TARGET | Pitch / cutoff / pulse width |
| 21 | PAN | Stereo position |
| 22 | REVERB_SEND | Shared reverb send |
| 23 | DELAY_SEND | Shared delay send |
| 24 | LEVEL | Engine output trim |
| 25 | VELOCITY_SENS | Velocity response |
| 26 | ACCENT_FILTER | Accent-to-filter amount |
| 27 | ACCENT_AMP | Accent-to-amplitude amount |
| 28 | PULSE_WIDTH | Pulse width |
| 29 | SUB_TUNE | Sub oscillator tuning |
| 30 | OUTPUT_MODE | Mono/stereo routing |
| 31 | RESERVED | Future schema-compatible field |

V14 `preset.volume` remains the track fader. The DX7 track's native preset data is not reused.

## Sequencer interaction

- Note-on: set pitch and velocity; accent raises the configured envelope/drive response.
- Slide/tie: keep the voice gate open and glide to the next pitch without retriggering the amplitude contour.
- Rest: release the gate using the configured decay/release.
- Probability and ratchets are decided by the shared scheduler.
- Parameter locks can change cutoff, resonance, envelope amount and accent per step.

## Validation gates

- Compare the diode-filter mode against the desired 303 character.
- Verify slide/tie continuity and accent response at high tempo.
- Measure worst-case render time with all five Drum engines active.
- Confirm no clicks on note changes, filter sweeps or parameter updates.


## Implementation status

The first LEAF Bass voice is now integrated into the shared DSP renderer. It includes pulse/saw/triangle selection, diode/ladder/SVF filtering, note-on/off, accent, slide/glide, LFO targets, sub/noise layers and overdrive. The host smoke test exercises note-on, slide and note-off events. Exact 303 tuning and target CPU headroom still require listening and FM-1 measurements.
