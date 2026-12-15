#include "dsp/techno_event_queue.h"
#include "dsp/techno_clock.h"

#include <stdint.h>
#include <stdio.h>

static int check(int condition, const char *message)
{
    if (!condition) {
        fprintf(stderr, "FAIL: %s\n", message);
        return 0;
    }
    return 1;
}

int main(void)
{
    struct techno_event_queue queue;
    techno_event_queue_init(&queue);

    for (uint32_t i = 0; i < TECHNO_EVENT_QUEUE_CAPACITY; ++i) {
        struct techno_event event = {
            .frame = 0xfffff000U + i * 128U,
            .type = TECHNO_EVENT_DRUM_TRIGGER,
            .track = (uint8_t)(i % 5U),
            .note = (uint8_t)(36U + i),
            .velocity = (uint8_t)(80U + (i % 48U)),
            .flags = (uint8_t)(i & TECHNO_EVENT_ACCENT)
        };
        if (!check(techno_event_queue_push(&queue, &event) == 1, "fill queue")) return 1;
    }

    struct techno_event overflow = {.frame=0U,.type=TECHNO_EVENT_PANIC};
    if (!check(techno_event_queue_push(&queue, &overflow) == 0, "full queue rejects")) return 2;

    uint32_t pending = 0, dropped = 0;
    techno_event_queue_stats(&queue, &pending, &dropped);
    if (!check(pending == 64U && dropped == 1U, "queue stats after overflow")) return 3;

    for (uint32_t i = 0; i < 32U; ++i) {
        struct techno_event event;
        if (!check(techno_event_queue_pop(&queue, &event) == 1, "pop first half")) return 4;
        if (!check(event.note == (uint8_t)(36U + i), "FIFO order first half")) return 5;
    }

    for (uint32_t i = 64U; i < 96U; ++i) {
        struct techno_event event = {
            .frame = 0xfffff000U + i * 128U,
            .type = TECHNO_EVENT_BASS_NOTE_ON,
            .track = TECHNO_TRACK_BASS,
            .note = (uint8_t)(24U + (i % 48U)),
            .velocity = 100U,
            .flags = TECHNO_EVENT_SLIDE
        };
        if (!check(techno_event_queue_push(&queue, &event) == 1, "refill wrapped queue")) return 6;
    }

    for (uint32_t i = 32U; i < 96U; ++i) {
        struct techno_event event;
        if (!check(techno_event_queue_pop(&queue, &event) == 1, "drain queue")) return 7;
        if (i < 64U) {
            if (!check(event.note == (uint8_t)(36U + i), "FIFO order old entries")) return 8;
        } else {
            if (!check(event.note == (uint8_t)(24U + (i % 48U)), "FIFO order wrapped entries")) return 9;
        }
    }
    if (!check(techno_event_queue_pop(&queue, &(struct techno_event){0}) == 0, "empty queue")) return 10;

    if (!check(techno_frame_before(0xfffffff0U, 0x00000010U), "frame compare across wrap")) return 11;
    techno_audio_frame_counter = 0xfffffff0U;
    techno_audio_clock_advance(32U);
    if (!check(techno_audio_clock_read() == 0x10U, "audio frame clock wrap")) return 12;

    printf("Scheduler queue smoke: FIFO, overflow, wrap and frame clock passed\n");
    return 0;
}
