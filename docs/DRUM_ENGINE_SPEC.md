# Universal Drum Engine specification

Status: initial parameter contract for implementation. Sound quality, CPU load, filter stability and parameter curves require listening tests and measurement on FM-1.

## Track model

Tracks 1–5 are five independent instances of the same universal, synthesis-based Drum engine. No track is permanently Kick, Snare, Hat, Tom or Clap. Every track can select any model and has its own oscillator, noise, filter, envelope and parameter state.

One retriggerable voice per track is the initial voice policy. Clap and metallic models may create multiple internal transients from one trigger. Sequencer ratchets retrigger the same engine. No sample playback is required for the core instrument.

## LEAF signal building blocks

- Oscillator layer: `tPBPulse`, `tPBTriangle`, `tPBSaw`.
- Noise/transient layer: `tNoise`.
- General tone shaping: `tSVF`.
- Nonlinear/analog filter options: `tDiodeFilter`, `tLadderFilter`.
- Parameter smoothing: `tExpSmooth`.
- Short amplitude/pitch/filter contours are computed in the engine state; avoid table-heavy ADSR modules until their ROM cost is measured.

The oscillator, noise, filter and envelope state is independent per Drum track. LEAF's built-in 808 models are optional references only, not the fixed identity of any track.

## Model selector

All five tracks share these selectable model families:

| Value | Model | Main sound path |
|---:|---|---|
| 0 | Tonal kick | Oscillator with pitch drop, sub/body and transient |
| 1 | Tom / tuned percussion | Tuned oscillator, pitch contour and resonant filter |
| 2 | Snare | Tonal body plus noise transient and band shaping |
| 3 | Clap | Multi-burst noise envelope, tone/body layer |
| 4 | Hat / cymbal | High-frequency noise and metallic partials |
| 5 | Metallic percussion | Inharmonic oscillator/metal layer and resonator |
| 6 | FM percussion | Modulated oscillator with transient and filter |
| 7 | Hybrid / custom | User-controlled blend of tonal, noise and resonator layers |

Model value is stored as 0–7 in a byte that remains within the V14 0–127 project-data range.

## Per-track parameter map

The initial schema occupies bytes 0–31 of the track's 210-byte `preset.data` area. Every value is stored as 0–127; the model/filter/wave selectors use only a subrange.

| Offset | Parameter | Purpose |
|---:|---|---|
| 0 | MODEL | Model family 0–7 |
| 1 | OSC_WAVE | Pulse / triangle / saw / blended |
| 2 | TUNE | Base pitch |
| 3 | DECAY | Main amplitude decay |
| 4 | ATTACK | Transient rise |
| 5 | TONE | Tonal layer balance |
| 6 | NOISE_LEVEL | Noise layer balance |
| 7 | NOISE_COLOR | Noise colour |
| 8 | PITCH_ENV | Pitch contour amount |
| 9 | PITCH_DECAY | Pitch contour time |
| 10 | FILTER_TYPE | SVF / diode / ladder / bypass |
| 11 | FILTER_CUTOFF | Base cutoff |
| 12 | FILTER_RESONANCE | Resonance |
| 13 | FILTER_ENV | Filter contour amount |
| 14 | FILTER_DECAY | Filter contour time |
| 15 | BODY | Fundamental/body weight |
| 16 | METAL | Metallic/inharmonic layer |
| 17 | TRANSIENT | Click/noise attack |
| 18 | SUB | Sub layer |
| 19 | FM_AMOUNT | Modulation depth |
| 20 | FM_RATIO | Modulator ratio |
| 21 | DRIVE | Per-track saturation |
| 22 | PAN | Stereo position |
| 23 | REVERB_SEND | Shared reverb send |
| 24 | DELAY_SEND | Shared delay send |
| 25 | LEVEL | Engine output trim |
| 26 | ACCENT_AMOUNT | Accent response |
| 27 | VELOCITY_SENS | Velocity response |
| 28 | PHASE_START | Phase/reset behavior |
| 29 | RING_MOD | Ring/modulation layer |
| 30 | OUTPUT_MODE | Mono/stereo/resonator routing |
| 31 | RESERVED | Future schema-compatible field |

The V14 `preset.volume` remains the track fader; byte 25 is the engine's internal trim. Per-step velocity/accent and parameter locks remain separate from the static track preset.

## Parameter mapping

Use nonlinear mappings in control context, not per-sample calls to `powf`:

- Tune and cutoff: logarithmic frequency curves, with model-specific safe limits.
- Attack and decay: exponential time curves with bounded minimum/maximum values.
- Resonance, drive, body, noise and layer balances: normalized 0–127 curves.
- Accent and velocity: scale envelope depth, transient and filter contour without changing the saved base preset.

Exact Hz/ms ranges are implementation constants to be measured and auditioned; do not present the raw 0–127 value as Hz or milliseconds.

## Trigger contract

A Drum trigger contains track index 0–4, velocity, accent flags and an absolute audio-frame timestamp. The audio renderer applies the trigger at the corresponding sample offset. Probability is decided by the control-task sequencer before the event is queued. A dropped event increments the queue overflow counter; the audio thread never blocks.

## Validation gates

- Verify every track has independent LEAF objects and state.
- Test all eight models on all five tracks.
- Verify retrigger, ratchet, accent, velocity and parameter-lock behavior.
- Measure worst-case render time for five simultaneous voices.
- Check no NaNs, runaway resonance, DC offset or clipping.
- Confirm parameter updates are click-free and no allocation occurs in the audio ISR.
