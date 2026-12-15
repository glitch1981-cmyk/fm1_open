/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef TECHNO_BASS_ENGINE_H
#define TECHNO_BASS_ENGINE_H

#include <stdint.h>

#define TECHNO_BASS_PARAM_BYTES 32U

int techno_bass_engine_init(void);
void techno_bass_engine_default_params(uint8_t params[TECHNO_BASS_PARAM_BYTES]);
int techno_bass_engine_set_params(const uint8_t params[TECHNO_BASS_PARAM_BYTES]);
void techno_bass_engine_note_on(uint8_t note, uint8_t velocity, uint8_t flags);
void techno_bass_engine_note_off(void);
void techno_bass_engine_apply_block(void);
void techno_bass_engine_render_sample(float *left, float *right);
void techno_bass_engine_panic(void);

#endif
