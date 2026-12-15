#include "dsp/leaf_adapter.h"
#include "dsp/techno_dsp.h"
#include "dsp/techno_drum_engine.h"
#include "dsp/techno_bass_engine.h"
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
        fprintf(stderr, "DSP init failed; LEAF pool %u/%u\n",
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
    }
    uint8_t bass_params[TECHNO_BASS_PARAM_BYTES];
    techno_bass_engine_default_params(bass_params);
    if (techno_bass_engine_set_params(bass_params) != 0) return 5;

    const struct techno_event events[] = {
        {.frame=0U,   .type=TECHNO_EVENT_DRUM_TRIGGER, .track=0U, .velocity=112U, .flags=TECHNO_EVENT_ACCENT},
        {.frame=16U,  .type=TECHNO_EVENT_BASS_NOTE_ON, .track=TECHNO_TRACK_BASS, .note=36U, .velocity=110U},
        {.frame=24U,  .type=TECHNO_EVENT_DRUM_TRIGGER, .track=1U, .velocity=112U},
        {.frame=48U,  .type=TECHNO_EVENT_DRUM_TRIGGER, .track=2U, .velocity=112U},
        {.frame=64U,  .type=TECHNO_EVENT_BASS_NOTE_ON, .track=TECHNO_TRACK_BASS, .note=43U, .velocity=100U, .flags=TECHNO_EVENT_SLIDE},
        {.frame=72U,  .type=TECHNO_EVENT_DRUM_TRIGGER, .track=3U, .velocity=112U},
        {.frame=96U,  .type=TECHNO_EVENT_DRUM_TRIGGER, .track=4U, .velocity=112U},
        {.frame=112U, .type=TECHNO_EVENT_BASS_NOTE_OFF, .track=TECHNO_TRACK_BASS}
    };
    for (unsigned i = 0; i < sizeof(events) / sizeof(events[0]); ++i)
        if (techno_event_queue_push(&techno_audio_event_queue, &events[i]) != 1) return 6;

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
        return 7;
    }

    uint32_t pending = 0, dropped = 0;
    techno_event_queue_stats(&techno_audio_event_queue, &pending, &dropped);
    if (pending != 0U || dropped != 0U) {
        fprintf(stderr, "Event queue not drained cleanly: pending=%u dropped=%u\n",
                pending, dropped);
        return 8;
    }

    printf("LEAF %s + five Drum engines and Bass: pool %u/%u bytes, Q23 peak %lld\n",
           techno_leaf_revision(), used, size, (long long)peak);
    return 0;
}
