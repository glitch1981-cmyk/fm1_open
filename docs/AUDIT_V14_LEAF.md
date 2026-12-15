# V14 + LEAF compatibility audit

Date: 2026-12-15

## Scope and baseline

- Working repository: `glitch1981-cmyk/fm1_open`.
- Working branch: `techno-workstation-v14`.
- Firmware baseline: official `m-vave/fm1_open` V14 commit `4d266850f8a46bd5154a0d495c1f60317156c9f7`.
- LEAF source: official `spiricom/LEAF`, branch `master`, audited HEAD `b15fafff98ee28f23dab41c7c6ea0eae2bc393be`.
- No upstream repository or other project branch was modified.

This is a source-level audit. It is not a firmware build, a resource measurement, or a test on a physical FM-1.

## V14 audio path — verified from source

Files: `sdk/include/fm1_block.h`, `sdk/include/fm1_engine_control.h`, `app/board/fm1_audio.h`, `app/board/audio.c`, `app/audio_output.c`, `sdk/include/fm1_audio_io.h`.

- Public block contract: 128 frames, 2 interleaved channels, 256 32-bit words.
- Public nominal sample rate: 44,100 Hz.
- PCM contract at the application boundary: signed Q23.
- The board adapter configures the WL82 ALNK0 path for 24-bit stereo and double-buffered DMA. The receive side supplies the interrupt clock; the source comment says there is no connected analogue input.
- The audio ISR renders exactly one 128-frame block, applies application-owned master/output mixing, and commits the block to the free DMA half.
- USB PCM is Q23; Bluetooth PCM is signed 16-bit. The application owns their mixing and USB capture output.
- The audio ISR records block count, short intervals, overruns and peak timer ticks. These diagnostics are available through `fm1_audio_stats_read`.

### Sample-rate discrepancy requiring measurement

`fm1_block.h` declares `FM1_SAMPLE_RATE = 44100`, while `app/board/fm1_audio.h` declares `FM1_AUDIO_HARDWARE_RATE = 44118` for the DMA timer calculation. The board source also programs an 11.2896 MHz / 256-fs clock route. These declarations are not sufficient to establish the actual converter sample rate. Do not hard-code LEAF timing from an assumption: measure the physical output clock/audio frequency on FM-1 and document the result before final tuning.

## V14 engine boundary — verified from build and API

Files: `sdk/include/fm1_engine_control.h`, `sdk/synth.json`, `sdk/Build.ps1`, `sdk/lib/libfm1_engine.a`.

- The existing native instrument engine is supplied as a prebuilt archive, `sdk/lib/libfm1_engine.a`; its implementation is not present as normal application source in this repository.
- `sdk/synth.json` marks the native audio API as sealed and fixes the block contract, API and DSP ABI.
- `sdk/Build.ps1` verifies the archive hash and links it as a whole archive. The firmware build rejects a changed SDK payload.
- The board ISR currently calls `fm1_engine_render(rendered, FM1_BLOCK_FRAMES)`; application output gain, USB/Bluetooth mixing and recording are outside that engine.
- The build script compiles C and assembly sources below `app/`, but deliberately excludes `app/synth/`. It uses PI32v2 clang, target CPU r3, `-O2`, `-ffunction-sections`, `-fdata-sections`, `-flto`, and section garbage collection at link time.
- The linker/build validation requires key audio and panel callbacks to reside in internal SRAM. The script also enforces a minimum 49,152-byte runtime heap.

Implication: LEAF must be integrated as an application-owned DSP renderer at the V14 audio boundary. It must not be represented as a replacement for the board layer or as source code for the sealed native SDK. The exact coexistence strategy with existing V14 instrument/UI control APIs remains an implementation decision to validate.

## FM-1 panel and display — verified from V14 API/source

Files: `sdk/include/fm1.h`, `app/board/fm1_input.h`, `app/board/panel.c`, `app/board/lcd.inc`.

- Display API: 240 x 240 pixels, native RGB565.
- Input API: 7 rotary encoders; 14 panel buttons; 27 note keys (F3–G5); one analogue master knob and battery reading.
- LED API addresses 41 indicators: 14 button indicators and 27 note-key indicators.
- Encoder reads return signed detents accumulated since the previous read. Keys and buttons are bitfields.
- The display supports synchronous blits and nonblocking DMA submission. DMA submission accepts up to 3,840 pixels (16 full-width rows); the supplied buffer is byte-swapped in place and remains borrowed until the transfer completes.
- Panel reads and screen operations are control-task APIs, not audio-ISR work.

UI design should use the existing public API and the asynchronous display path for animated/step-based screens. Exact scan timing is not established by the visible API because the timer/device implementation is part of the fixed SDK.

## Flash/storage constraints — verified from API/build

Files: `sdk/include/fm1.h` and `sdk/Build.ps1` (the build script supplies the fixed partition size).

- The V14 user Flash partition is 536,576 bytes (131 x 4,096-byte sectors).
- The SDK explicitly warns that the same partition is already used by the instrument's projects and samples; it is not additional free storage.
- Flash read/write/erase are control-task-only. Writes and erases briefly silence audio. The raw API is not transactional.
- Any workstation project/pattern/preset format must be versioned, CRC-protected and designed around the existing V14 storage users. Two-sector or equivalent recovery strategy is required where previous data must survive an interrupted write.

## LEAF — source-level findings

Source: official `spiricom/LEAF`, audited at `b15fafff98ee28f23dab41c7c6ea0eae2bc393be`.

- LEAF is a no-dependency C audio library intended for embedded systems. Its objects process single-precision floating-point samples in the nominal range -1.0 to +1.0.
- `LEAF_init` takes a LEAF instance, sample rate, caller-owned memory pointer and size, and a random-number callback. The upstream README's older example mentions an audio-buffer-size argument, but the current header/source signature does not have that argument; use the current source signature.
- LEAF objects allocate their internal state from a caller-provided memory pool during object initialization. The normal configuration uses the pool allocator; `LEAF_USE_DYNAMIC_ALLOCATION` is not enabled in the upstream configuration. Object creation/freeing must therefore happen in setup/control context, never in the audio ISR.
- LEAF's current default configuration enables several table families (oversampling, filter tangent, ADSR, sine, triangle, square, sawtooth and minBLEP). The upstream `leaf-tables.c` source is about 4.36 MB. We must audit actual table dependencies and disable unused table families rather than importing the default table payload blindly.
- The upstream CMake project requests CMake 3.26 and builds a shared library for desktop use. That CMake project is not the FM-1 build system; V14 uses its own PI32v2 build script. LEAF source files must be compiled through the V14 toolchain with a deliberate source/include list.
- LEAF includes dedicated 808 kick, snare, hi-hat and cowbell models, but these are individual fixed models, not a complete universal drum-track architecture. The workstation's five tracks should remain configurable synthesis engines built from reusable primitives; LEAF's 808 models can be evaluated as optional building blocks, not assigned as fixed track identities.\n- Upstream repository license is MIT. The LEAF mempool implementation also carries a BSD-style notice in its source/header; preserve all relevant notices when vendoring or packaging.

## Initial integration constraints

1. Keep the V14 board DMA, IRQ, display, input, MIDI and storage APIs intact.
2. Put LEAF behind a small FM-1 adapter. Convert between LEAF float samples and V14 signed Q23 only at a defined boundary; do not repeatedly convert between formats inside individual voices.
3. Allocate and initialize all LEAF objects and fixed-size buffers before audio starts. No allocation, freeing, file/Flash access, blocking, display or MIDI transport calls from the audio ISR.
4. Use a statically reserved, aligned LEAF memory pool. Its size is not yet known; determine it from actual object inventories and high-water measurements.
5. Audit table guards and object dependencies before selecting LEAF compilation units. Do not compile the entire framework or include every table by default without measuring flash and SRAM impact.
6. Measure worst-case render time for the full planned workload (five independent universal Drum engines, one Bass engine, one Synth engine, mixer and shared FX) against the 128-frame deadline. Record CPU headroom and overrun counters.
7. Resolve the 44,100/44,118 sample-rate discrepancy on hardware before final oscillator, envelope and tempo calibration.
8. Preserve the V14 SDK manifest and sealed native archive. Any required build-script changes must be documented separately from SDK payload files.

## Not yet verified

- A successful PI32v2 build with LEAF.
- Actual free internal SRAM, static RAM headroom, LEAF pool size, flash image growth and CPU budget.
- Exact physical DAC sample rate and analog output behavior.
- Real-time behavior under simultaneous worst-case voices and effects.
- Physical FM-1 display/encoder/LED behavior under the proposed workstation UI.
- Final storage allocation alongside existing V14 projects and samples.

The official LEAF repository is pinned as a Git submodule at `third_party/LEAF`, commit `b15fafff98ee28f23dab41c7c6ea0eae2bc393be`. Upstream LEAF source files remain unmodified. A later implementation commit added application wrappers, a startup smoke-test adapter and a disabled-by-default audio test signal; this does not constitute a successful firmware build or hardware test.
