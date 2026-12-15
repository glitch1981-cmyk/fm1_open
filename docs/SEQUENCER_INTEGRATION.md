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

No `groove_*` control API is called from the audio ISR. The compiler runs in `groove_screen_control()` and places only Drum/Bass events into the SPSC audio queue.

## Timing and event routing

- Observe the native transport's `play_step` changes as the common musical phase reference. This preserves V14's internal/external clock and swing behavior rather than maintaining a competing free-running clock.
- Timestamp custom Drum/Bass events with the rendered audio-frame counter. The audio ISR applies them at their frame within the next 128-frame block.
- DX7 and MIDI remain sequenced by V14's own engine. Do not call `fm1_midi_post` from the audio ISR; its API explicitly requires control-task context.
- The MIDI router's `groove_midi_note` is an audio-side queued output path owned by V14, so custom code must not create a competing producer for its internal lanes.
- On stop, reset or project switch, request a DSP panic and discard pending custom audio events before starting the next arrangement.

## Step semantics

- Drum: a nonzero-velocity step triggers the corresponding universal Drum engine. Note is available for per-step pitch/tune offset; velocity controls dynamics.
- Bass: note-on uses the step note/velocity; tie/slide flags preserve the monophonic voice; gate schedules note-off; accent derives from the velocity/accent mapping.
- Probability is resolved in the control task using a deterministic per-track PRNG before enqueueing.
- Parameter locks are read from the V14 lock table and translated into bounded parameter-update events. The first compiler pass must not silently ignore unsupported lock targets.
- Ratchet/flam behavior is an explicit follow-up: do not overload native step fields until the storage encoding and UI representation are fixed.

## Validation gates

- Verify the native play-step phase continues to advance for tracks with role OFF.
- Measure control-poll-to-audio-event latency on FM-1.
- Verify custom Drum/Bass remain aligned with native DX7/MIDI under internal tempo, swing, tempo edits, stop/start and external MIDI clock.
- Verify no duplicate native rendering on tracks 1–6.
- Verify pending events are discarded safely on stop, panic and project switch.
