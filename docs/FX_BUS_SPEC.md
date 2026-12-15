# Shared FX bus specification

Status: candidate inventory. Final topology, algorithms and parameter ranges depend on measured CPU, ROM and SRAM headroom on FM-1.

## Required shared effects

1. Delay — tempo sync, note division, feedback, filtering, stereo offset and return level.
2. Reverb — room/plate-style algorithm, decay/size, damping, pre-delay and return level.
3. Drive — soft saturation/wavefolding with pre/post level.
4. Compressor — threshold, ratio, attack, release and makeup/output.
5. Filter — global low-pass/high-pass/resonant sweep.
6. Chorus/modulation — rate, depth, delay and mix.

## LEAF candidates

- Delay: `tDelay` / `tTapeDelay`.
- Reverb: `tDattorroReverb` or `tNReverb`.
- Drive: `tWavefolder` and related distortion primitives.
- Dynamics: `tCompressor` with explicit table/configuration audit.
- Filter: `tSVF`, `tDiodeFilter`, `tLadderFilter`.
- Modulation: LEAF chorus/effect modules where their table and memory dependencies are acceptable.

## Routing

- Each of the five Drum tracks and Bass track has independent reverb and delay sends.
- DX7 Synth is mixed with the LEAF engines before the shared bus, so the workstation FX can process all sources.
- The V14 native master/output mixer remains last in the chain and owns the physical MASTER control, USB/Bluetooth mix, recording and final Q23 clipping.
- Disable native duplicate sends/effects where necessary to avoid double processing.

## Resource rules

- No delay/reverb buffer sizes are fixed until SRAM and pool high-water measurements are available.
- No dynamic allocation or buffer resizing in the audio ISR.
- Use a bounded fixed memory pool and preallocated delay buffers.
- Benchmark each effect alone, then combinations, then the full five-Drum + Bass + DX7 load.
- Preserve headroom; do not run the shared bus at unity gain if summed tracks can clip.
