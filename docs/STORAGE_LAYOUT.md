# V14 persistent storage map

Baseline: `m-vave/fm1_open` V14 commit `4d266850f8a46bd5154a0d495c1f60317156c9f7`.

The user Flash partition is 536,576 bytes = 131 sectors of 4,096 bytes. V14 allocates the entire partition; there is no unassigned sector range for a new workstation database.

## Sector map

| Sector(s) | Byte range | Size | Existing use |
|---|---:|---:|---|
| 0–15 | 0–65,535 | 16 sectors | 16 project slots; sector 15 also stores device settings |
| 16 | 65,536–69,631 | 1 sector | Shared staging/journal sector for transactional project/tuning updates |
| 17–125 | 69,632–516,095 | 109 sectors | Sample bank region; maximum sample-bank payload is bounded before the library area |
| 126–129 | 516,096–532,479 | 4 sectors | Independent FM/DX voice library |
| 130 | 532,480–536,575 | 1 sector | Per-project tuning tables |

Verified constants in `app/instrument.h`:

- `GROOVE_PROJECT_SLOTS = 16`
- `GROOVE_PROJECT_BYTES = 4064`
- `GROOVE_SAMPLE_OFFSET = 69632`
- `GROOVE_SAMPLE_BYTES = 466944`
- `GROOVE_FLASH_BYTES = 536576`
- `GROOVE_TUNING_OFFSET = GROOVE_FLASH_BYTES - 4096`
- `GROOVE_LIBRARY_OFFSET = GROOVE_TUNING_OFFSET - 4 * 4096`
- `GROOVE_SAMPLE_LIMIT = GROOVE_LIBRARY_OFFSET - GROOVE_SAMPLE_OFFSET`

The project manager in `app/project.c` uses one sector per project plus the shared staging sector. A project record is exactly 4,096 bytes: 20-byte header, 4,064-byte project payload and 12-byte device-settings area. Writes are staged, CRC-checked and committed before the destination record is replaced. The sample bank has its own header/CRC/commit protocol. The library and tuning areas have independent storage logic.

## Consequence for the workstation

Do not allocate a new raw Flash range on top of the existing map. Doing so would overlap projects, samples, the voice library or tuning data.

Preferred direction: keep the existing V14 V4 project ABI and use its 4,064-byte payload for workstation state. The current structure already contains eight 64-step tracks, eight 223-byte presets with 210 data bytes each, sequence options and parameter locks. A detailed track/field map is recorded in `docs/PROJECT_DATA_MAP.md`. This reuses the existing project manager and staging/CRC/commit discipline while preserving sample, voice-library and tuning storage. The custom marker and parameter interpretation must pass the sealed SDK validator and save/load tests before relying on them.

If the required project state cannot fit in 4,064 bytes, stop and redesign the storage map explicitly; do not silently reduce sample/library capacity or overwrite existing user data.

## Validation status

This map is source-derived. It has not yet been checked against a physical device's existing Flash contents. Before any storage-format change, export/backup projects, sample bank, voice library and tuning data, and test interrupted-write recovery on a disposable device image or device.
