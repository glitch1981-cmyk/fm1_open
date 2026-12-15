/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef TECHNO_CLOCK_H
#define TECHNO_CLOCK_H

#include <stdint.h>

/* Counts successfully rendered audio frames. Paused/muted blocks do not
 * advance the workstation transport clock. 32-bit wrap is intentional. */
extern volatile uint32_t techno_audio_frame_counter;

static inline uint32_t techno_audio_clock_read(void)
{
    return techno_audio_frame_counter;
}

static inline void techno_audio_clock_advance(uint32_t frames)
{
    techno_audio_frame_counter += frames;
}

#endif
