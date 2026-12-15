/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "techno_dsp.h"
#include "techno_drum_engine.h"
#include "techno_bass_engine.h"
#include "techno_event_queue.h"
#include "fm1_block.h"

static volatile uint8_t dsp_ready;

int techno_dsp_init(void)
{
    if (dsp_ready) return 0;
    if (techno_drum_engine_init() != 0) return -1;
    if (techno_bass_engine_init() != 0) return -2;
    dsp_ready = 1U;
    return 0;
}

void techno_dsp_panic(void)
{
    techno_drum_engine_panic();
    techno_bass_engine_panic();
}

void techno_dsp_render_q23(int32_t *output, unsigned frames,
                           uint32_t block_start_frame)
{
    if (!dsp_ready || !output || !frames || frames > FM1_BLOCK_FRAMES) return;

    techno_drum_engine_apply_block();
    techno_bass_engine_apply_block();
    struct techno_event next_event;
    int have_event = techno_event_queue_peek(&techno_audio_event_queue, &next_event);

    for (unsigned i = 0; i < frames; ++i) {
        uint32_t frame = block_start_frame + i;
        while (have_event == 1 && !techno_frame_before(frame, next_event.frame)) {
            struct techno_event event;
            (void)techno_event_queue_pop(&techno_audio_event_queue, &event);
            if (event.type == TECHNO_EVENT_DRUM_TRIGGER &&
                event.track < TECHNO_DRUM_TRACKS) {
                techno_drum_engine_trigger(event.track, event.velocity, event.flags);
            } else if (event.type == TECHNO_EVENT_BASS_NOTE_ON &&
                       event.track == TECHNO_TRACK_BASS) {
                techno_bass_engine_note_on(event.note, event.velocity, event.flags);
            } else if (event.type == TECHNO_EVENT_BASS_NOTE_OFF &&
                       event.track == TECHNO_TRACK_BASS) {
                techno_bass_engine_note_off();
            } else if (event.type == TECHNO_EVENT_PANIC) {
                techno_dsp_panic();
            }
            have_event = techno_event_queue_peek(&techno_audio_event_queue, &next_event);
        }

        float left = 0.0f, right = 0.0f;
        techno_drum_engine_render_sample(&left, &right);
        techno_bass_engine_render_sample(&left, &right);
        output[i * 2U] += (int32_t)(left * 8388607.0f);
        output[i * 2U + 1U] += (int32_t)(right * 8388607.0f);
    }
}
