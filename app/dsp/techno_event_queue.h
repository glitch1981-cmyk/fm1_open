/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#ifndef TECHNO_EVENT_QUEUE_H
#define TECHNO_EVENT_QUEUE_H

#include <stdint.h>

#define TECHNO_EVENT_QUEUE_CAPACITY 64U
#define TECHNO_EVENT_QUEUE_MASK (TECHNO_EVENT_QUEUE_CAPACITY - 1U)

enum techno_event_type {
    TECHNO_EVENT_DRUM_TRIGGER = 1,
    TECHNO_EVENT_BASS_NOTE_ON,
    TECHNO_EVENT_BASS_NOTE_OFF,
    TECHNO_EVENT_DX7_NOTE_ON,
    TECHNO_EVENT_DX7_NOTE_OFF,
    TECHNO_EVENT_MIDI_OUT,
    TECHNO_EVENT_PARAMETER,
    TECHNO_EVENT_PANIC
};

enum techno_track_index {
    TECHNO_TRACK_DRUM_1 = 0,
    TECHNO_TRACK_DRUM_2,
    TECHNO_TRACK_DRUM_3,
    TECHNO_TRACK_DRUM_4,
    TECHNO_TRACK_DRUM_5,
    TECHNO_TRACK_BASS,
    TECHNO_TRACK_DX7,
    TECHNO_TRACK_MIDI
};

enum techno_event_flags {
    TECHNO_EVENT_ACCENT = 1U << 0,
    TECHNO_EVENT_SLIDE = 1U << 1,
    TECHNO_EVENT_TIE = 1U << 2,
    TECHNO_EVENT_RATCHET = 1U << 3
};

struct techno_event {
    uint32_t frame;
    uint8_t type;
    uint8_t track;
    uint8_t note;
    uint8_t velocity;
    uint8_t flags;
    uint8_t reserved[3];
};

struct techno_event_queue {
    struct techno_event events[TECHNO_EVENT_QUEUE_CAPACITY];
    volatile uint32_t write_index;
    volatile uint32_t read_index;
    volatile uint32_t dropped;
};

extern struct techno_event_queue techno_audio_event_queue;

void techno_event_queue_init(struct techno_event_queue *queue);
/* Single control-task producer, single audio-ISR consumer. Returns 1 on
 * success, 0 when full, and -1 for invalid arguments. Never blocks. */
int techno_event_queue_push(struct techno_event_queue *queue,
                            const struct techno_event *event);
int techno_event_queue_peek(const struct techno_event_queue *queue,
                            struct techno_event *event);
int techno_event_queue_pop(struct techno_event_queue *queue,
                           struct techno_event *event);
void techno_event_queue_stats(const struct techno_event_queue *queue,
                              uint32_t *pending, uint32_t *dropped);

/* Valid for event horizons shorter than 2^31 audio frames. */
static inline int techno_frame_before(uint32_t a, uint32_t b)
{
    return (int32_t)(a - b) < 0;
}

#endif
