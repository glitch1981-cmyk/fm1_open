# Sequencer integration contract

Status: integration design based on the V14 public API. The event compiler is the next implementation stage.

## Division of responsibility

Keep the V14 native sequencer and binary engine responsible for:
- Transport, tempo and swing.
- The official DX7 Synth track and its factory/user voice library.
- The MIDI track, output channel/port configuration and MIDI routing.
- Existing note/chord/gate/tie/probability/parameter-lock storage and project compatibility.

The custom LEAF sequencer adapter is responsible only for:
- Five independent universal Drum tracks (tracks 0–4).
- One monophonic LEAF Bass track (track 5).
- Compiling their steps into the timestamped LEAF audio event queue.

This avoids reimplementing the opaque DX7 engine or duplicating the V14 MIDI router.

## Track map

| Track | Workstation role | Renderer |
|---:|---|---|
| 1–5 | Universal Drum 1–5 | LEAF Drum engines |
| 6 | Bass | LEAF Bass engine |
| 7 | DX7 Synth | Official V14 engine |
| 8 | MIDI | Official V14 sequencer + MIDI router |

The device/session roles for the first six tracks must be OFF so the native engine does not double-render the custom Drum/Bass sources. DX7 and MIDI remain on the native NORMAL path. The project rows remain stored and editable.

For custom Drum steps, use melodic note/velocity cells (a pitched source type such as PLUCK as the storage carrier) so the native 64-step note data remains usable while the native renderer is OFF. Bass uses the existing 303-compatible note, gate and tie data. DX7 and MIDI retain their native source types.

## Public V14 control APIs

The control-task compiler reads:
- `groove_get_view(track, step, &view)` for transport state, current play step and track length.
- `groove_sequence_read(track, first, cells, count)` for pattern cells.
- `groove_step_setting(track, step, setting)` for velocity, gate, probability, chord, tie and lock settings.
- `groove_sequence_options_copy(&options)` for global swing/chord/lock options.
- `groove_sequence_length(track)` and `groove_tempo_current()` for track timing context.

No `groove_*` control API is called from the audio ISR. The intended compiler host is the control task, adjacent to `groove_screen_control()`. This is not yet implemented. The header confirms the read APIs, but their implementation is inside the sealed native engine; the numeric setting IDs and exact timing semantics must be verified before the compiler can safely use them.

## Timing and event routing

- Use `groove_get_view()` to observe native `playing`, `play_step`, and `sequence_length`. This is only a phase observation, not a precise step-boundary timestamp: polling can miss short transitions and must be calibrated against the 128-frame audio callback before it can schedule events sample-accurately. Do not assume that a changed `play_step` gives the exact boundary frame.
- Timestamp custom Drum/Bass events with the rendered audio-frame counter. The audio ISR applies them at their frame within the next 128-frame block.
- DX7 and MIDI remain sequenced by V14's own engine. Do not call `fm1_midi_post` from the audio ISR; its API explicitly requires control-task context.
- The MIDI router's `groove_midi_note` is an audio-side queued output path owned by V14, so custom code must not create a competing producer for its internal lanes.
- On stop, reset or project switch, request a DSP panic and discard pending custom audio events before starting the next arrangement.

## Step semantics

- Drum: a nonzero-velocity step triggers the corresponding universal Drum engine. Note is available for per-step pitch/tune offset; velocity controls dynamics.
- Bass: note-on uses the step note/velocity; tie/slide flags preserve the monophonic voice; gate schedules note-off; accent derives from the velocity/accent mapping.
- Probability is stored in the documented melodic-cell bits, but the public header does not expose named setting IDs or a documented probability decode API. Decode and validate this against V14 UI behavior before implementation; do not guess the encoding.
- Parameter-lock records are present in `groove_sequence_options`, but target/parameter semantics are not yet mapped to LEAF controls. Keep them disabled in the first event-compiler pass until an explicit mapping table and validation exist.
- Ratchet/flam behavior is an explicit follow-up: do not overload native step fields until the storage encoding and UI representation are fixed.

## Validation gates

- Verify the native play-step phase continues to advance for tracks with role OFF.
- Measure control-poll-to-audio-event latency on FM-1.
- Verify custom Drum/Bass remain aligned with native DX7/MIDI under internal tempo, swing, tempo edits, stop/start and external MIDI clock.
- Verify no duplicate native rendering on tracks 1–6.
- Verify pending events are discarded safely on stop, panic and project switch.


## Source audit — compiler prerequisites (2026-12-15)

- Confirmed in `app/instrument.h`: eight tracks, 64 steps, `groove_view` transport fields, track roles NORMAL/PLAY/OFF, sequence read/view APIs, step-setting API, sequence options/locks, and the existing 128-frame audio integration.
- Confirmed in `app/board/audio.c`: the native engine renders first; the LEAF renderer is then mixed into the same Q23 block, and the audio-frame clock advances by one block.
- Confirmed in `app/screen.c`: `groove_screen_control()` polls the native transport and is the natural control-task integration point.
- The implementation of the native sequencer and its step-setting constants is not in the visible APP source; it belongs to the sealed native engine. The header documents melodic-cell bit fields and APIs, but does not publish numeric setting IDs or a precise play-step boundary callback.
- Therefore the event compiler is **not yet implemented**. A safe implementation must first map the setting IDs and verify step-boundary timing against the native UI/transport. A naive poll-on-step-change compiler could introduce jitter or miss steps and is not acceptable as sample-accurate scheduling.
- Also confirmed: roles can be set to OFF through the control API, preserving the project rows while preventing native instrument rendering; this still needs on-device validation with all custom tracks.
