/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef TECHNO_DRUM_ENGINE_H
#define TECHNO_DRUM_ENGINE_H

#include <stdint.h>

#define TECHNO_DRUM_TRACKS 5U
#define TECHNO_DRUM_PARAM_BYTES 32U

int techno_drum_engine_init(void);
void techno_drum_engine_default_params(uint8_t params[TECHNO_DRUM_PARAM_BYTES]);
int techno_drum_engine_set_params(unsigned track,
                                  const uint8_t params[TECHNO_DRUM_PARAM_BYTES]);
void techno_drum_engine_trigger(unsigned track, uint8_t velocity, uint8_t flags);
void techno_drum_engine_apply_block(void);
void techno_drum_engine_render_sample(float *left, float *right);
void techno_drum_engine_panic(void);

#endif
