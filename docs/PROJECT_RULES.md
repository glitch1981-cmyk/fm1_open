# Techno Workstation — Project Rules

## Source of truth
- Working repository: `glitch1981-cmyk/fm1_open`.
- Upstream source: `m-vave/fm1_open`.
- Baseline: official V14 release commit `4d266850f8a46bd5154a0d495c1f60317156c9f7`.
- The upstream repository is read-only for this project.
- All project changes are made only on `techno-workstation-v14`.

## Architecture
- FM1 Open V14 remains the firmware/platform foundation.
- LEAF is the primary DSP library. It is integrated as a DSP dependency through an adapter to the V14 audio path; it does not replace the firmware or board layer.
- Product target: a complete techno workstation for FM-1.
- Sound engines: five independent, configurable universal Drum tracks; one universal Bass engine; one universal Synth engine.
- Shared infrastructure: event scheduler, track sequencing, mixer, routing and shared effects.
- Sequencing modes must suit Drum, Bass, Synth and MIDI use cases.
- UI must use the actual FM-1 display, controls, keys and LEDs, with hardware capabilities verified against source and device behavior.

## Engineering rules
- Audit V14 and LEAF before implementation.
- Measure CPU, memory, latency and audio behavior on the actual target; do not infer resource limits.
- No dynamic allocation in the real-time audio callback.
- Keep DSP integration behind a narrow adapter and preserve the V14 board/audio interfaces unless an evidence-based change is required.
- Preserve applicable licenses, SDK terms, third-party notices and attribution.
- Every completed research or implementation stage must be documented in this repository and committed.
- Run relevant host tests and firmware builds before claiming success; distinguish simulator/build validation from real FM-1 hardware testing.
- Do not change the approved architecture or introduce additional engines/tracks without explicit approval.
- Do not work in other repositories or branches for this project.
