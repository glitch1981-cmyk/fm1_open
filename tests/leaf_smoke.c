#include "dsp/leaf_adapter.h"
#include "dsp/techno_dsp.h"
#include "dsp/techno_drum_engine.h"
#include "dsp/techno_event_queue.h"
#include "fm1_block.h"

#include <stdint.h>
#include <stdio.h>

int main(void)
{
    int status = techno_leaf_init(FM1_SAMPLE_RATE);
    if (status != 0 || !techno_leaf_ready()) {
        fprintf(stderr, "LEAF init failed: %d\n", status);
        return 1;
    }

    if (techno_dsp_init() != 0) {
        fprintf(stderr, "Drum engine init failed; LEAF pool %u/%u\n",
                techno_leaf_pool_used(), techno_leaf_pool_size());
        return 2;
    }

    uint32_t used = techno_leaf_pool_used();
    uint32_t size = techno_leaf_pool_size();
    if (!used || used > size) {
        fprintf(stderr, "Invalid LEAF pool accounting: %u/%u\n", used, size);
        return 3;
    }

    techno_event_queue_init(&techno_audio_event_queue);
    for (unsigned track = 0; track < TECHNO_DRUM_TRACKS; ++track) {
        uint8_t params[TECHNO_DRUM_PARAM_BYTES];
        techno_drum_engine_default_params(params);
        params[0] = (uint8_t)track;
        if (techno_drum_engine_set_params(track, params) != 0) return 4;

        struct techno_event event = {
            .frame = track * 24U,
            .type = TECHNO_EVENT_DRUM_TRIGGER,
            .track = (uint8_t)track,
            .note = 0U,
            .velocity = 112U,
            .flags = (uint8_t)(track == 0U ? TECHNO_EVENT_ACCENT : 0U)
        };
        if (techno_event_queue_push(&techno_audio_event_queue, &event) != 1) return 5;
    }

    int32_t block[FM1_BLOCK_WORDS] = {0};
    techno_dsp_render_q23(block, FM1_BLOCK_FRAMES, 0U);

    int64_t peak = 0;
    for (unsigned i = 0; i < FM1_BLOCK_WORDS; ++i) {
        int64_t value = block[i];
        if (value < 0) value = -value;
        if (value > peak) peak = value;
    }
    if (!peak || peak >= 2000000000LL) {
        fprintf(stderr, "Drum render produced invalid output: %lld\n", (long long)peak);
        return 6;
    }

    uint32_t pending = 0, dropped = 0;
    techno_event_queue_stats(&techno_audio_event_queue, &pending, &dropped);
    if (pending != 0U || dropped != 0U) {
        fprintf(stderr, "Event queue not drained cleanly: pending=%u dropped=%u\n",
                pending, dropped);
        return 7;
    }

    printf("LEAF %s + five Drum engines: pool %u/%u bytes, Q23 peak %lld\n",
           techno_leaf_revision(), used, size, (long long)peak);
    return 0;
}
