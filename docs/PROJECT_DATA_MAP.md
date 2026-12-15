# Workstation project data map

Status: proposed field map based on the V14 V4 project ABI. The project struct size and fields are source-verified; the TWS1 marker and custom parameter interpretation still require validation against the sealed SDK validator and save/load behavior.

## Track mapping

| V14 track | Workstation role | Native V14 role |
|---|---|---|
| 1–5 | Five independent universal LEAF Drum engines | Source placeholder `GROOVE_808`, role OFF |
| 6 | LEAF Bass engine with 303-style mode | Source placeholder `GROOVE_303`, role OFF |
| 7 | Official DX7 Synth engine | `GROOVE_DX7`, role PLAY |
| 8 | MIDI sequence/output | Native audio role OFF; custom scheduler sends MIDI |

The role settings are device/session preferences and are not stored in projects. The DX7 track remains in PLAY mode so its timbre and held notes are independent of arrangement playback. The custom sequencer owns timing for all eight workstation tracks.

## Existing project payload

V14 `struct groove_project` is exactly 4,064 bytes and remains version 4. It contains:

- `step[8][64]`: 512 four-byte step cells.
- `preset[8]`: eight 223-byte track presets; each has 210 data bytes.
- Tempo, mute/solo, 12-byte name and four native effect values.
- Sequence options: 16 chord definitions, 16 parameter-lock records, swing/metronome/count-in.
- Per-track arpeggiator settings.

Use `groove_project_scratch()` only in control-task context to access the working project. Save and load through `groove_project_save_slot()` and `groove_project_load_slot()`; they retain the existing staging, CRC and commit process across 16 slots.

## Step-cell interpretation

- `note` and `velocity` retain their V14 meanings.
- `drums` remains the 16-bit drum pad mask on Drum tracks. The workstation maps a track trigger through its selected universal Drum algorithm; the per-track engine is not a fixed pad/voice.
- For pitched tracks, retain the V14 packed step metadata in `drums`: chord index, gate, probability, tie and alternate-tuning flags. Do not reinterpret these bits until the exact V14 encoding is implemented.
- Use the existing sequence chord table and parameter-lock records for chord and automation data where their semantics fit.

## Per-track and global parameters

The initial 32-byte universal Drum parameter map is in `docs/DRUM_ENGINE_SPEC.md`; the Bass parameter map is in `docs/BASS_ENGINE_SPEC.md`; shared effects are specified in `docs/FX_BUS_SPEC.md`.

- Tracks 1–5: store LEAF Drum parameters in their `preset.data[210]` areas. Keep every stored byte within the range accepted by the V14 validator (initially 0–127).
- Track 6: store LEAF Bass parameters in `preset.data[210]`; keep source type as valid `GROOVE_303` placeholder and native role OFF.
- Track 7: preserve DX7 program, controls, patch and voice-library semantics. Do not repurpose its native DX7 data bytes.
- Track 8: reserve `preset.data[0..3]` for ASCII `TWS1` project-layout marker (all bytes are 7-bit values); remaining bytes hold MIDI output settings and shared FX parameters. Keep a valid native source type while role OFF.
- The four V14 `effects[]` bytes remain valid native values; map the first global LEAF FX controls there only if their semantics remain compatible. Put additional FX state in the reserved Track 8 data area.

## Compatibility and validation requirements

1. Verify that `groove_project_valid()` accepts the TWS1 marker and all custom parameter bytes; the validator is in the sealed SDK.
2. Verify save/load/export/import preserves the marker and all custom data byte-for-byte.
3. Confirm project application does not overwrite the custom data or change the device/session track roles.
4. Add explicit migration/default initialization for projects without TWS1; never assume arbitrary V14 projects are already workstation projects.
5. Keep the payload at exactly the V14 V4 size. Do not change `struct groove_project`, `GROOVE_PROJECT_BYTES`, the project sector layout or sample/library/tuning offsets without an approved storage redesign.


## Sequencer integration

The custom compiler reads V14 step cells and transport state for tracks 1–6. The official DX7 Synth and MIDI tracks remain on the native V14 sequencer/MIDI path; see `docs/SEQUENCER_INTEGRATION.md` for timing, role and event-ownership rules.
