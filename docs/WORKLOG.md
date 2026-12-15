# Techno Workstation Git worklog

Working repository: `glitch1981-cmyk/fm1_open`  
Only working branch: `techno-workstation-v14`  
Base: official `m-vave/fm1_open` V14 commit `4d266850f8a46bd5154a0d495c1f60317156c9f7`

## Current state — 2026-12-15

- The V14 source baseline and project rules are recorded.
- Official LEAF is pinned as a submodule at `b15fafff98ee28f23dab41c7c6ea0eae2bc393be`; no LEAF fork or upstream modification.
- V14 audio, panel, SDK boundary, storage allocation and LEAF source structure have been audited.
- A first LEAF port smoke-test adapter is present. It initializes from the screen startup path, tests selected oscillator/noise/filter/smoother objects in control-task context and records pool usage. A low-level test tone hook exists but is disabled by default.
- A host smoke-test source and GitHub Actions workflow are committed. GitHub Actions run #6 passed on commit `ba7f2663`; it compiled the pinned LEAF adapter and five Drum engines, ran their host smoke test, compiled the scheduler queue test and ran it. This is host-GCC validation only, not a PI32 firmware build or FM-1 hardware test. No PI32 firmware build, package build or physical FM-1 test has been completed. Do not treat the smoke-test source as verified runtime behavior.

## Completed commits

| Commit | Stage |
| --- | --- |
| `ce4fd548` | Establish project rules and the single working branch. |
| `da0dbe0b` | Record the initial V14 and LEAF source audit. |
| `59e122a2` | Pin official LEAF as a Git submodule; no fork. |
| `4b0696f6` | Clarify the LEAF dependency and engine implications. |
| `1b6c7cfc`, `40c62e22` | Map the full V14 user Flash allocation and correct the record-size description. |
| `2ffe36bf`, `15d8c6e7` | Define the runtime boundary and preserve the integrity-protected V14 build script/manifest. |
| `59e520d4` | Record LEAF submodule build instructions, startup smoke-test status and worklog. |
| `467d9342` | Add a host smoke-test harness and workflow for the pinned LEAF adapter; no workflow result yet. |
| `85ce821f` | Map the 5 Drum + Bass + DX7 Synth + MIDI tracks onto the existing V14 V4 project payload. |
| `7001a882` | Add the bounded SPSC event queue and rendered-frame clock foundation. |
| `f0cd6a63` | Record the scheduler foundation and update the Git worklog. |
| `ddf66f86` | Add the initial LEAF application wrappers, license notices, startup smoke test and disabled test-signal hook. |
| `467d9342` | Add a host smoke-test harness and workflow for the pinned LEAF adapter; no workflow result yet. |

## Fixed engineering constraints

- Do not modify the official upstream repository.
- Do not modify `sdk/Build.ps1`, `sdk/manifest.json` or the sealed native engine archive.
- Keep all work on `techno-workstation-v14`.
- Keep the V14 board DMA, panel, MIDI and storage services as the hardware foundation.
- Use LEAF as the primary DSP library for the five universal Drum engines, Bass engine and shared FX; retain the official V14 DX7 engine for the Synth track.
- Preserve the existing Flash allocation. Workstation project payload must fit the existing 4,064-byte project slot unless a storage redesign is explicitly approved.
- Record every implementation stage and test result here. A source inspection, host check, PI32 build and physical FM-1 test are separate validation levels.

## Open validation gates

1. Build with the exact JieLi PI32v2 toolchain required by V14.
2. Confirm the LEAF submodule is present in the source package and the wrapper files compile cleanly.
3. Measure linked ROM, static SRAM, runtime heap, LEAF pool high-water mark and stack headroom.
4. Confirm the actual physical sample rate and reconcile the 44,100/44,118 Hz declarations.
5. Measure audio callback time/overruns under increasing LEAF load.
6. Verify official DX7 PLAY-track note injection and MIDI queue latency/jitter.
7. Test audio, panel, LED, display, storage recovery and MIDI on a physical FM-1.


## Project storage decision

The existing V14 V4 project structure is retained: eight 64-step tracks and eight 210-byte parameter payloads fit the approved workstation topology. Track mapping and the TWS1 marker proposal are documented in `docs/PROJECT_DATA_MAP.md`. The marker and custom field ranges remain validation gates because the project validator is in the sealed SDK.


## Scheduler foundation

- Added a fixed 64-entry SPSC event queue with absolute frame timestamps, FIFO ordering, wrap-safe frame comparison and overflow accounting.
- Added a 32-bit rendered-frame clock. It advances by 128 frames after a successful audio block and pauses when the audio callback exits through its mute gate.
- Added host tests for queue fill/overflow/refill/FIFO wrap and audio-frame counter wrap. The GitHub Actions workflow now includes this test, and GitHub Actions run #6 completed successfully.


## Sound-engine specification stage

- Drafted the common 32-control universal Drum schema, 303-style LEAF Bass schema and shared FX bus candidate inventory. These are implementation specifications, not yet validated DSP behavior or final CPU/resource measurements.


## First universal Drum engine implementation

- Added five identical, independent LEAF Drum engine instances with selectable model families and a common 32-byte 0–127 parameter contract.
- Connected the audio-frame event queue to the Drum renderer; timestamped triggers are applied at their sample offset inside the 128-frame block.
- Added a host smoke-test path for five simultaneous Drum tracks. The host smoke run #6 passed; PI32 firmware compilation and FM-1 hardware behavior remain unverified.
- Increased the provisional LEAF object pool to 8 KiB. The measured high-water value must come from the host smoke output and then the target link/runtime measurements; this is not a final memory budget.


## Drum engine refinement

- Added noise-colour shaping, pulse phase reset, ring modulation in Hybrid mode and explicit output routing modes.
- Reduced audio-block queue polling to one cached head event when no event is due; filter coefficient updates are skipped for inactive voices.
- The host smoke test now checks the five-engine mix and reports the post-initialization LEAF pool high-water value. GitHub Actions run #6 passed; FM-1 hardware behavior remains unverified.


## Drum host test correction

- Corrected the smoke test to report the post-Drum pool high-water value, verify all five model triggers are consumed and reject invalid output ranges.
- Updated the block-start filter application so parameter changes also update filter type for already-active voices.


## Drum engine audio-path refinement

- Applied the noise-colour stage consistently across the FM model.
- Kept the per-track gain smoother running while voices are idle and reset its target on panic, avoiding stale gain state on the next trigger.


## Host validation result

- GitHub Actions run [#6](https://github.com/glitch1981-cmyk/fm1_open/actions/runs/49493641688) completed with `success` at `ba7f2663`.
- Passed: LEAF adapter compile, five-Drum-engine host render smoke test, scheduler queue compile and FIFO/overflow/wrap/frame-clock smoke test.
- Scope: Ubuntu host GCC only. It does not prove PI32 toolchain compatibility, real-time deadline headroom, final SRAM/ROM usage or actual FM-1 audio output.


## DSP render orchestration

- Separated the five-voice Drum engine from the shared audio-event consumer.
- Added a central DSP block renderer so Drum and Bass engines can share one timestamped event queue and one Q23 mix point.
- Current orchestrator dispatches Drum triggers and panic; Bass dispatch is added in the next stage.


## DSP renderer CI correction

- The first central-renderer CI attempts (#7 and #8) failed during the LEAF/Drum compile step. Source review found that the refactor had removed `fm1_block.h` while the Drum initializer still uses `FM1_SAMPLE_RATE`; the include is restored in this commit. The next Actions run must confirm the correction.


## LEAF Bass Engine implementation

- Added one monophonic Bass voice with pulse/saw/triangle oscillator modes, diode/ladder/SVF filter selection, sub/noise layers, accent, slide/glide, LFO targets and overdrive.
- Extended the central DSP event consumer to dispatch timestamped Bass note-on/off events alongside the five Drum tracks.
- Host smoke test now exercises five Drum models plus Bass note, slide and note-off events. PI32 build and hardware validation remain pending.


## Central renderer host validation

- GitHub Actions run [#9](https://github.com/glitch1981-cmyk/fm1_open/actions/runs/49494219262) passed at `088a156c` after the renderer split and sample-rate include correction.
- Runs #7 and #8 failed at the compile step during that refactor; the missing declarations and sample-rate include were corrected before run #9.
- The Bass engine was added after run #9. Its combined Drum+Bass host validation is pending the next workflow run.


## Drum + Bass host validation

- GitHub Actions run [#10](https://github.com/glitch1981-cmyk/fm1_open/actions/runs/49494402390) passed at `a0c820a0` with the five Drum models, Bass note-on/slide/note-off events and shared DSP renderer.
- GitHub Actions run [#11](https://github.com/glitch1981-cmyk/fm1_open/actions/runs/49494487767) also passed at `015872d9` after the test output/documentation update.
- Both are host GCC tests. Neither is a PI32 firmware build or FM-1 hardware validation.


## Sequencer source audit — 2026-12-15

- Reviewed the current V14 public instrument contract, screen control loop, audio IRQ integration, and MIDI router.
- Verified that V14 exposes track role NORMAL/PLAY/OFF, transport view, step read, step-setting and sequence-options APIs. The audio block remains 128 frames and LEAF is mixed after the official engine render.
- Important correction: the event compiler described in the initial integration contract is still pending. The sealed native engine owns the implementation of step settings and timing; public headers do not provide numeric setting IDs or a sample-accurate step-boundary callback. Do not implement a polling approximation and label it sample-accurate.
- Next: map setting IDs and exact transport timing using official V14 UI/control behavior, then add a bounded control-task compiler and test its phase/latency. Only after that enable the six custom tracks with native roles OFF.
