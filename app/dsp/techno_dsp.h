/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef TECHNO_DSP_H
#define TECHNO_DSP_H

#include <stdint.h>

int techno_dsp_init(void);
void techno_dsp_render_q23(int32_t *q23_stereo, unsigned frames,
                           uint32_t block_start_frame);
void techno_dsp_panic(void);

#endif
