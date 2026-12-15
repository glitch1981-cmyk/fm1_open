/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "techno_event_queue.h"

_Static_assert((TECHNO_EVENT_QUEUE_CAPACITY & TECHNO_EVENT_QUEUE_MASK) == 0U,
               "event queue capacity must be a power of two");
_Static_assert(sizeof(struct techno_event) == 12U, "event layout");

struct techno_event_queue techno_audio_event_queue;

static inline void techno_queue_barrier(void)
{
    __asm__ volatile("" ::: "memory");
}

void techno_event_queue_init(struct techno_event_queue *queue)
{
    if (!queue) return;
    queue->write_index = 0U;
    queue->read_index = 0U;
    queue->dropped = 0U;
    techno_queue_barrier();
}

int techno_event_queue_push(struct techno_event_queue *queue,
                            const struct techno_event *event)
{
    if (!queue || !event) return -1;

    uint32_t write = queue->write_index;
    uint32_t read = queue->read_index;
    if ((uint32_t)(write - read) >= TECHNO_EVENT_QUEUE_CAPACITY) {
        queue->dropped = queue->dropped + 1U;
        return 0;
    }

    queue->events[write & TECHNO_EVENT_QUEUE_MASK] = *event;
    techno_queue_barrier();
    queue->write_index = write + 1U;
    return 1;
}

int techno_event_queue_peek(const struct techno_event_queue *queue,
                            struct techno_event *event)
{
    if (!queue || !event) return -1;

    uint32_t read = queue->read_index;
    techno_queue_barrier();
    uint32_t write = queue->write_index;
    if (read == write) return 0;

    *event = queue->events[read & TECHNO_EVENT_QUEUE_MASK];
    return 1;
}

int techno_event_queue_pop(struct techno_event_queue *queue,
                           struct techno_event *event)
{
    if (!queue || !event) return -1;

    uint32_t read = queue->read_index;
    techno_queue_barrier();
    uint32_t write = queue->write_index;
    if (read == write) return 0;

    *event = queue->events[read & TECHNO_EVENT_QUEUE_MASK];
    techno_queue_barrier();
    queue->read_index = read + 1U;
    return 1;
}

void techno_event_queue_stats(const struct techno_event_queue *queue,
                              uint32_t *pending, uint32_t *dropped)
{
    if (!queue) return;
    uint32_t write = queue->write_index;
    uint32_t read = queue->read_index;
    if (pending) *pending = (uint32_t)(write - read);
    if (dropped) *dropped = queue->dropped;
}
