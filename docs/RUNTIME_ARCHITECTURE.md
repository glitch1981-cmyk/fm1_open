# Techno Workstation runtime architecture

Status: implementation boundary derived from the V14 source audit; hardware timing and DSP load remain validation gates.

## Product topology

- Project track mapping: tracks 1–5 are the five independent universal Drum engines; track 6 is the LEAF Bass engine; track 7 is the official V14 DX7 Synth; track 8 is the MIDI sequence/output track.
- All five Drum tracks use the same configurable engine architecture; they are not permanently assigned to kick, snare, hat, tom or percussion.
- The Bass engine has a 303-style performance mode (accent, slide/tie, gate and resonant filter) while keeping the oscillator/filter architecture configurable.
- One shared event clock/scheduler, mixer and shared FX bus. MIDI input remains available for live performance.

## Audio integration boundary

The V14 audio ISR remains the hardware owner:

1. V14 receives a 128-frame stereo block.
2. `fm1_engine_render` renders the official native engine. The workstation configures one native DX7 track in PLAY role; all other native sound tracks are disabled so the old 808/303/PSG/pluck/sample voices do not duplicate the LEAF instruments.
3. The application LEAF renderer adds the five Drum engines and Bass engine to the same signed 24-bit/Q23 working buffer.
4. The shared LEAF FX bus processes the combined workstation mix.
5. Existing `fm1_output_mix` applies the V14 master level, USB/Bluetooth mix, clipping and USB recording. The hardware DMA path remains unchanged.

The LEAF adapter will convert between LEAF float samples and V14 Q23 once at the application boundary. It will use fixed, preallocated buffers and will not allocate, free, access Flash, call UI APIs or perform MIDI transport inside the audio ISR.

The audio ISR returns before rendering while `mute_depth` is nonzero. V14 Flash operations are documented to silence audio. The LEAF render call must remain behind that same early-return gate; do not move it into the pre-mute path.

## Engine responsibilities

### LEAF Drum engines

Each of the five tracks owns independent synthesis state and parameters. The common engine can select algorithms/layers (tonal oscillator, noise, resonator/filter, transient and drive) without hard-wiring one drum identity to one track. LEAF's built-in 808 kick/snare/hi-hat/cowbell models are optional reference building blocks only; they do not define the five track identities.

Initial primitive candidates from the pinned LEAF source:
- band-limited pulse/triangle/saw oscillators: `tPBPulse`, `tPBTriangle`, `tPBSaw`;
- noise source: `tNoise`;
- resonant filter: `tSVF`;
- parameter smoothing: `tExpSmooth`.

These choices avoid making table-heavy oscillator/envelope modules mandatory in the first build. Final module selection depends on source dependency analysis and target measurements.

### LEAF Bass engine

A dedicated mono engine with pulse/saw/sub layers, resonant filter, amplitude and filter contours, accent, glide/slide and controlled saturation. LEAF remains the DSP implementation; the 303-style behavior is a parameter/trigger model, not a separate hard-coded native instrument.

### Official DX7 Synth engine

Retain the official V14 DX7 voice engine and factory/user voice library. The public V14 API provides `fm1_midi_post` for queuing local short MIDI messages into the instrument engine, and track roles provide a PLAY mode for live notes across project changes. The scheduler will send DX7 note-on/off events from control-task context to the selected PLAY track; never call `fm1_midi_post` from the audio ISR.

This path is not yet proven sample-accurate. Measure queue-to-audio latency and jitter on the device. If block-level MIDI delivery is unsuitable, stop and inspect the SDK's supported event interface rather than inventing a private ABI.

## Sequencer and event timing

- Use one workstation clock and event compiler for Drum, Bass, Synth and MIDI modes.
- Drum mode follows the XOX/909-style trigger workflow: step grid, velocity/accent, probability, swing and performance fills.
- Bass mode follows the 303-style note workflow: pitch, gate, accent, slide/tie and rests.
- Synth mode sends note/velocity/gate/chord events to the official DX7 PLAY track; support sustained notes and multi-bar lengths.
- MIDI mode sends timestamped-by-scheduler events to the selected output ports using the V14 control-task MIDI queues.
- LEAF Drum/Bass events use a bounded 64-entry single-producer/single-consumer queue with absolute audio-frame timestamps. The queue and 32-bit rendered-frame clock are now implemented; the audio clock advances only after a rendered block, and queue overflow is counted without blocking. The event consumer/engine dispatch is the next implementation stage.
- DX7 and external MIDI messages use their documented control-task APIs and therefore require a measured lookahead/block-quantization policy.

## UI boundary

Use the real V14 panel APIs: 240 x 240 RGB565 display, seven encoders, 14 panel buttons, 27 note keys and 41 LEDs. Preserve the physical MASTER knob as global output level. Use the existing screen callback entry points and nonblocking display DMA; the UI/control task owns all panel reads, LED writes and display submissions.

The UI will present the five Drum tracks, Bass, DX7 Synth, shared FX and sequencer modes without requiring audio-thread work. LED step/trigger/record/mute/solo state is driven from the same scheduler state that feeds the audio event queue.

## Persistent projects

Keep the existing V14 Flash allocation and V4 project ABI intact. The current `struct groove_project` already provides eight 64-step tracks, eight 223-byte per-track presets (each with 210 data bytes), sequence options and parameter locks in its 4,064-byte payload. Use that existing payload and the current `groove_project_scratch/save_slot/load_slot` APIs; do not create a second raw Flash store. A TWS1 marker in the reserved MIDI-track data area will identify the workstation layout, subject to validation against the sealed project validator. Preserve the sample bank, DX7 voice library and tuning areas.

## Validation gates before claiming a working firmware

1. Build LEAF with the exact V14 PI32v2 toolchain and verify link size/section placement.
2. Measure static SRAM, LEAF pool high-water mark, stack headroom, ROM growth and runtime heap.
3. Confirm native DX7 PLAY-track note injection through `fm1_midi_post`, including note-off and panic behavior.
4. Measure DX7 queue latency/jitter and LEAF event timing against the 128-frame deadline.
5. Run worst-case five-Drum + Bass + DX7 + FX load; inspect `fm1_audio_stats` overruns and peak ticks.
6. Verify output headroom, no clicks on parameter changes, MIDI routing, USB/Bluetooth mixing and master level.
7. Test on a physical FM-1. A successful host build or source audit is not a hardware test.

## Build integration constraint

The official `sdk/Build.ps1` is itself listed in `sdk/manifest.json`; changing it would invalidate the V14 SDK integrity check. Do not edit the SDK script or manifest. The build script already compiles application C files recursively under `app/` (excluding the existing `app/synth/` subtree). LEAF will therefore be compiled through small application wrapper translation units under `app/dsp/` that include selected C sources from the pinned `third_party/LEAF` submodule. This preserves the official SDK payload and lets the existing build identity hash the application wrappers. The dependency commit remains fixed by the Git submodule pointer and a matching project-side revision marker.

The firmware source-distribution step must include the pinned submodule contents; a plain GitHub source archive does not guarantee that submodule files are present. Local builds must initialize the submodule before invoking the official V14 build script. This port is now present as 13 wrapper translation units under `app/dsp/leaf_sources`; the adapter initializes a small smoke-test object set from `groove_screen_init`, records pool usage, and exposes a disabled-by-default test signal path. The test signal is not an instrument engine and must remain disabled outside diagnostics.
