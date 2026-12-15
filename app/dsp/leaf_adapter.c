/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "leaf_adapter.h"
#include "leaf_revision.h"
#include "fm1_block.h"
#include "../../third_party/LEAF/leaf/leaf.h"

#define TECHNO_LEAF_POOL_BYTES 8192U

static LEAF leaf_instance;
static char leaf_memory[TECHNO_LEAF_POOL_BYTES] __attribute__((aligned(8)));
static tPBPulse test_pulse;
static tNoise test_noise;
static tSVF test_svf;
static tDiodeFilter test_diode;
static tLadderFilter test_ladder;
static tExpSmooth test_envelope;

static volatile uint8_t leaf_ready;
static volatile uint8_t test_enabled;
static int init_status = -32768;
static uint32_t initialized_rate;
static uint32_t pool_used_bytes;
static uint32_t pool_size_bytes;
static uint32_t random_state = 0x9e3779b9U;

static Lfloat techno_random01(void)
{
    uint32_t x = random_state;
    x ^= x << 13;
    x ^= x >> 17;
    x ^= x << 5;
    random_state = x;
    return (Lfloat)(x >> 8) * (1.0f / 16777216.0f);
}

static int techno_finite_sample(Lfloat value)
{
    return value == value && value <= 16.0f && value >= -16.0f;
}

int techno_leaf_init(uint32_t sample_rate)
{
    if (init_status != -32768)
        return initialized_rate == sample_rate ? init_status : -2;
    if (sample_rate < 8000U || sample_rate > 96000U) {
        init_status = -1;
        return init_status;
    }

    initialized_rate = sample_rate;
    LEAF_init(&leaf_instance, (Lfloat)sample_rate, leaf_memory,
              sizeof leaf_memory, techno_random01);

    tPBPulse_init(&test_pulse, &leaf_instance);
    tNoise_init(&test_noise, WhiteNoise, &leaf_instance);
    tSVF_init(&test_svf, SVFTypeLowpass, 1400.0f, 0.707f, &leaf_instance);
    tDiodeFilter_init(&test_diode, 1400.0f, 0.10f, &leaf_instance);
    tLadderFilter_init(&test_ladder, 1400.0f, 0.10f, &leaf_instance);
    tExpSmooth_init(&test_envelope, 0.0f, 0.01f, &leaf_instance);

    tPBPulse_setFreq(test_pulse, 440.0f);
    tPBPulse_setWidth(test_pulse, 0.5f);
    tExpSmooth_setDest(test_envelope, 1.0f);

    /* Exercise the selected oscillator, noise, filter and smoothing paths
       before audio can consume these objects. This is a control-task test. */
    for (unsigned i = 0; i < 32U; ++i) {
        Lfloat sample = tPBPulse_tick(test_pulse);
        sample += 0.025f * tNoise_tick(test_noise);
        sample = tSVF_tick(test_svf, sample);
        sample = tDiodeFilter_tick(test_diode, sample);
        sample = tLadderFilter_tick(test_ladder, sample);
        sample *= tExpSmooth_tick(test_envelope);
        if (!techno_finite_sample(sample)) {
            init_status = -3;
            return init_status;
        }
    }

    pool_used_bytes = (uint32_t)leaf_pool_get_used(&leaf_instance);
    pool_size_bytes = (uint32_t)leaf_pool_get_size(&leaf_instance);
    if (!pool_used_bytes || pool_used_bytes > pool_size_bytes) {
        init_status = -4;
        return init_status;
    }

    leaf_ready = 1U;
    init_status = 0;
    return 0;
}

int techno_leaf_ready(void) { return leaf_ready != 0U; }
struct LEAF *techno_leaf_instance(void) { return &leaf_instance; }
void techno_leaf_refresh_pool_stats(void)
{
    if (!leaf_ready) return;
    pool_used_bytes = (uint32_t)leaf_pool_get_used(&leaf_instance);
    pool_size_bytes = (uint32_t)leaf_pool_get_size(&leaf_instance);
}
int techno_leaf_init_status(void) { return init_status; }
uint32_t techno_leaf_pool_used(void) { return pool_used_bytes; }
uint32_t techno_leaf_pool_size(void) { return pool_size_bytes; }
const char *techno_leaf_revision(void) { return TECHNO_LEAF_REVISION; }

void techno_leaf_test_enable(int enabled)
{
    test_enabled = (uint8_t)(leaf_ready && enabled);
}

void techno_leaf_render_test(int32_t *output, unsigned frames)
{
    if (!leaf_ready || !test_enabled || !output || frames != FM1_BLOCK_FRAMES)
        return;

    for (unsigned i = 0; i < frames; ++i) {
        Lfloat sample = tPBPulse_tick(test_pulse);
        sample = tSVF_tick(test_svf, sample);
        sample *= tExpSmooth_tick(test_envelope) * 0.02f;
        int32_t q23 = (int32_t)(sample * 8388607.0f);
        output[i * 2U] += q23;
        output[i * 2U + 1U] += q23;
    }
}
