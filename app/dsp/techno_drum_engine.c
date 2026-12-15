/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "techno_drum_engine.h"
#include "leaf_adapter.h"
#include "techno_event_queue.h"
#include "fm1_block.h"
#include "../../third_party/LEAF/leaf/leaf.h"

#include <math.h>
#include <string.h>

enum {
    P_MODEL = 0, P_WAVE, P_TUNE, P_DECAY, P_ATTACK, P_TONE, P_NOISE,
    P_NOISE_COLOR, P_PITCH_ENV, P_PITCH_DECAY, P_FILTER_TYPE,
    P_FILTER_CUTOFF, P_FILTER_RESONANCE, P_FILTER_ENV, P_FILTER_DECAY,
    P_BODY, P_METAL, P_TRANSIENT, P_SUB, P_FM_AMOUNT, P_FM_RATIO,
    P_DRIVE, P_PAN, P_REVERB_SEND, P_DELAY_SEND, P_LEVEL, P_ACCENT,
    P_VELOCITY_SENS, P_PHASE_START, P_RING_MOD, P_OUTPUT_MODE, P_RESERVED
};

struct drum_params {
    uint8_t raw[TECHNO_DRUM_PARAM_BYTES];
    uint8_t model;
    uint8_t wave;
    uint8_t filter_type;
    Lfloat base_hz;
    Lfloat decay_coeff;
    Lfloat attack_coeff;
    Lfloat attack_samples;
    Lfloat pitch_amount;
    Lfloat pitch_decay_coeff;
    Lfloat cutoff_hz;
    Lfloat resonance;
    Lfloat filter_env_amount;
    Lfloat filter_decay_coeff;
    Lfloat tone;
    Lfloat noise;
    Lfloat body;
    Lfloat metal;
    Lfloat transient;
    Lfloat sub;
    Lfloat fm_amount;
    Lfloat fm_ratio;
    Lfloat drive;
    Lfloat pan_left;
    Lfloat pan_right;
    Lfloat level;
    Lfloat accent_amount;
    Lfloat velocity_sens;
    Lfloat burst_decay_coeff;
    Lfloat noise_color_coeff;
    Lfloat ring_mod;
    uint8_t noise_highpass;
    uint8_t output_mode;
    uint32_t burst_spacing;
};

struct drum_voice {
    tPBPulse pulse;
    tPBTriangle triangle;
    tPBSaw saw;
    tNoise noise;
    tSVF filter;
    tExpSmooth gain_smooth;
    struct drum_params params[2];
    volatile uint8_t active_params;
    volatile uint8_t pending_params;
    volatile uint8_t pending_valid;
    uint8_t active;
    uint8_t burst_count;
    uint32_t burst_timer;
    uint32_t age;
    Lfloat amp_env;
    Lfloat pitch_env;
    Lfloat filter_env;
    Lfloat transient_env;
    Lfloat burst_env;
    Lfloat noise_lowpass;
};

static struct drum_voice voices[TECHNO_DRUM_TRACKS];
static volatile uint8_t drum_ready;
static uint32_t drum_sample_rate;

static const uint8_t default_params[TECHNO_DRUM_PARAM_BYTES] = {
    0, 0, 64, 90, 0, 80, 20, 64,
    72, 64, 0, 90, 24, 50, 64, 90,
    0, 50, 80, 0, 64, 20, 64, 0,
    0, 100, 80, 100, 0, 0, 0, 0
};

static inline void drum_barrier(void)
{
    __asm__ volatile("" ::: "memory");
}

static Lfloat map_log(uint8_t value, Lfloat minimum, Lfloat maximum)
{
    Lfloat position = (Lfloat)value * (1.0f / 127.0f);
    return minimum * expf(logf(maximum / minimum) * position);
}

static Lfloat map_unit(uint8_t value)
{
    return (Lfloat)value * (1.0f / 127.0f);
}

static SVFType map_filter_type(uint8_t value)
{
    switch (value & 3U) {
        case 1: return SVFTypeHighpass;
        case 2: return SVFTypeBandpass;
        case 3: return SVFTypeNotch;
        default: return SVFTypeLowpass;
    }
}

static void decode_params(struct drum_params *out,
                          const uint8_t raw[TECHNO_DRUM_PARAM_BYTES])
{
    memcpy(out->raw, raw, TECHNO_DRUM_PARAM_BYTES);
    out->model = (uint8_t)(raw[P_MODEL] & 7U);
    out->wave = (uint8_t)(raw[P_WAVE] & 3U);
    out->filter_type = (uint8_t)(raw[P_FILTER_TYPE] & 3U);
    out->base_hz = map_log(raw[P_TUNE], 24.0f, 1200.0f);
    {
        Lfloat decay = map_log(raw[P_DECAY], 0.025f, 4.0f);
        out->decay_coeff = expf(-10.0f / (decay * (Lfloat)drum_sample_rate));
    }
    {
        Lfloat attack = raw[P_ATTACK] ? map_log(raw[P_ATTACK], 0.0005f, 0.05f) : 0.0f;
        out->attack_samples = attack * (Lfloat)drum_sample_rate;
        out->attack_coeff = attack > 0.0f
            ? 1.0f - expf(-5.0f / (attack * (Lfloat)drum_sample_rate)) : 1.0f;
    }
    out->pitch_amount = map_unit(raw[P_PITCH_ENV]) * 5.0f;
    {
        Lfloat time = map_log(raw[P_PITCH_DECAY], 0.005f, 0.5f);
        out->pitch_decay_coeff = expf(-4.0f / (time * (Lfloat)drum_sample_rate));
    }
    out->cutoff_hz = map_log(raw[P_FILTER_CUTOFF], 35.0f, 18000.0f);
    out->resonance = 0.5f + map_unit(raw[P_FILTER_RESONANCE]) * 7.5f;
    out->filter_env_amount = map_unit(raw[P_FILTER_ENV]) * 4.0f;
    {
        Lfloat time = map_log(raw[P_FILTER_DECAY], 0.01f, 2.0f);
        out->filter_decay_coeff = expf(-4.0f / (time * (Lfloat)drum_sample_rate));
    }
    out->tone = map_unit(raw[P_TONE]);
    out->noise = map_unit(raw[P_NOISE]);
    out->body = map_unit(raw[P_BODY]);
    out->metal = map_unit(raw[P_METAL]);
    out->transient = map_unit(raw[P_TRANSIENT]);
    out->sub = map_unit(raw[P_SUB]);
    out->fm_amount = map_unit(raw[P_FM_AMOUNT]) * 4.0f;
    out->fm_ratio = 0.5f + map_unit(raw[P_FM_RATIO]) * 7.5f;
    out->drive = map_unit(raw[P_DRIVE]) * 2.0f;
    {
        Lfloat pan = map_unit(raw[P_PAN]);
        out->pan_left = sqrtf(1.0f - pan);
        out->pan_right = sqrtf(pan);
    }
    out->level = map_unit(raw[P_LEVEL]);
    out->accent_amount = map_unit(raw[P_ACCENT]) * 0.5f;
    out->velocity_sens = map_unit(raw[P_VELOCITY_SENS]);
    out->burst_decay_coeff = expf(-6.0f / (0.018f * (Lfloat)drum_sample_rate));
    {
        Lfloat noise_cutoff = map_log(raw[P_NOISE_COLOR], 45.0f, 12000.0f);
        out->noise_color_coeff = 1.0f - expf(-6.2831853f * noise_cutoff /
                                             (Lfloat)drum_sample_rate);
    }
    out->noise_highpass = raw[P_NOISE_COLOR] >= 64U;
    out->ring_mod = map_unit(raw[P_RING_MOD]);
    out->output_mode = (uint8_t)(raw[P_OUTPUT_MODE] & 3U);
    if (out->output_mode == 1U) {
        out->pan_left = 0.70710678f;
        out->pan_right = 0.70710678f;
    } else if (out->output_mode == 2U) {
        out->pan_left = 1.0f;
        out->pan_right = 0.0f;
    } else if (out->output_mode == 3U) {
        out->pan_left = 0.0f;
        out->pan_right = 1.0f;
    }
    out->burst_spacing = (uint32_t)(0.012f * (Lfloat)drum_sample_rate);
}

void techno_drum_engine_default_params(uint8_t params[TECHNO_DRUM_PARAM_BYTES])
{
    if (params) memcpy(params, default_params, TECHNO_DRUM_PARAM_BYTES);
}

int techno_drum_engine_init(void)
{
    if (drum_ready) return 0;
    if (!techno_leaf_ready()) return -1;
    drum_sample_rate = FM1_SAMPLE_RATE;
    LEAF *leaf = techno_leaf_instance();
    if (!leaf) return -2;

    for (unsigned i = 0; i < TECHNO_DRUM_TRACKS; ++i) {
        struct drum_voice *voice = &voices[i];
        tPBPulse_init(&voice->pulse, leaf);
        tPBTriangle_init(&voice->triangle, leaf);
        tPBSaw_init(&voice->saw, leaf);
        tNoise_init(&voice->noise, WhiteNoise, leaf);
        tSVF_init(&voice->filter, SVFTypeLowpass, 1800.0f, 0.707f, leaf);
        tExpSmooth_init(&voice->gain_smooth, 0.0f, 0.01f, leaf);
        decode_params(&voice->params[0], default_params);
        voice->params[1] = voice->params[0];
        voice->active_params = 0U;
        voice->pending_params = 0U;
        voice->pending_valid = 0U;
        voice->active = 0U;
        voice->burst_count = 0U;
        voice->burst_timer = 0U;
        voice->age = 0U;
        voice->amp_env = 0.0f;
        voice->pitch_env = 0.0f;
        voice->filter_env = 0.0f;
        voice->transient_env = 0.0f;
        voice->burst_env = 0.0f;
        voice->noise_lowpass = 0.0f;
    }

    techno_leaf_refresh_pool_stats();
    if (!techno_leaf_pool_used() || techno_leaf_pool_used() > techno_leaf_pool_size())
        return -3;

    drum_ready = 1U;
    return 0;
}

int techno_drum_engine_set_params(unsigned track,
                                  const uint8_t params[TECHNO_DRUM_PARAM_BYTES])
{
    if (!drum_ready || track >= TECHNO_DRUM_TRACKS || !params) return -1;
    for (unsigned i = 0; i < TECHNO_DRUM_PARAM_BYTES; ++i)
        if (params[i] > 127U) return -2;

    struct drum_voice *voice = &voices[track];
    uint8_t active = voice->active_params;
    uint8_t pending = (uint8_t)(active ^ 1U);
    decode_params(&voice->params[pending], params);
    drum_barrier();
    voice->pending_params = pending;
    voice->pending_valid = 1U;
    return 0;
}

void techno_drum_engine_trigger(unsigned track, uint8_t velocity, uint8_t flags)
{
    if (!drum_ready || track >= TECHNO_DRUM_TRACKS) return;
    struct drum_voice *voice = &voices[track];
    const struct drum_params *p = &voice->params[voice->active_params];

    Lfloat vel = (Lfloat)velocity * (1.0f / 127.0f);
    Lfloat gain = (1.0f - p->velocity_sens) + p->velocity_sens * vel;
    if (flags & TECHNO_EVENT_ACCENT) gain *= 1.0f + p->accent_amount;
    tExpSmooth_setDest(voice->gain_smooth, gain * p->level);

    voice->amp_env = p->attack_samples > 0.0f ? 0.0f : 1.0f;
    voice->pitch_env = 1.0f;
    voice->filter_env = 1.0f;
    voice->transient_env = 1.0f;
    voice->burst_env = 0.0f;
    voice->noise_lowpass = 0.0f;
    if (p->raw[P_PHASE_START] >= 64U)
        voice->pulse->phase = 0U;
    voice->burst_count = p->model == 3U ? 3U : 0U;
    voice->burst_timer = 0U;
    voice->age = 0U;
    voice->active = 1U;
    {
        Lfloat cutoff = p->cutoff_hz * (1.0f + p->filter_env_amount);
        if (cutoff < 20.0f) cutoff = 20.0f;
        if (cutoff > 18000.0f) cutoff = 18000.0f;
        tSVF_setFilterType(voice->filter, map_filter_type(p->filter_type));
        tSVF_setFreqAndQ(voice->filter, cutoff, p->resonance);
    }
}

static Lfloat render_voice_sample(struct drum_voice *voice,
                                  const struct drum_params *p)
{
    if (!voice->active) {
        (void)tExpSmooth_tick(voice->gain_smooth);
        return 0.0f;
    }

    Lfloat pitch = 1.0f + voice->pitch_env * p->pitch_amount;
    Lfloat frequency = p->base_hz * pitch;
    if (frequency < 20.0f) frequency = 20.0f;
    if (frequency > 18000.0f) frequency = 18000.0f;

    Lfloat pulse = 0.0f, triangle = 0.0f, saw = 0.0f;
    Lfloat tonal = 0.0f, noise = 0.0f, metallic = 0.0f, sub = 0.0f;
    Lfloat modulator = 0.0f;
    Lfloat ring = 0.0f;
    Lfloat noise_raw = tNoise_tick(voice->noise);
    voice->noise_lowpass += p->noise_color_coeff *
                            (noise_raw - voice->noise_lowpass);
    Lfloat colored_noise = p->noise_highpass
        ? noise_raw - voice->noise_lowpass : voice->noise_lowpass;

    switch (p->model) {
        case 0: /* Tonal kick */
            tPBPulse_setFreq(voice->pulse, frequency);
            tPBTriangle_setFreq(voice->triangle, frequency);
            tPBSaw_setFreq(voice->saw, frequency * 0.5f);
            pulse = tPBPulse_tick(voice->pulse);
            triangle = tPBTriangle_tick(voice->triangle);
            sub = tPBSaw_tick(voice->saw);
            tonal = 0.65f * pulse + 0.35f * triangle;
            noise = colored_noise * voice->transient_env;
            break;
        case 1: /* Tuned tom */
            tPBTriangle_setFreq(voice->triangle, frequency);
            tPBPulse_setFreq(voice->pulse, frequency * 1.01f);
            triangle = tPBTriangle_tick(voice->triangle);
            pulse = tPBPulse_tick(voice->pulse);
            tonal = 0.8f * triangle + 0.2f * pulse;
            noise = 0.05f * colored_noise * voice->transient_env;
            break;
        case 2: /* Snare */
            tPBTriangle_setFreq(voice->triangle, frequency);
            tPBPulse_setFreq(voice->pulse, frequency * 1.5f);
            triangle = tPBTriangle_tick(voice->triangle);
            pulse = tPBPulse_tick(voice->pulse);
            tonal = 0.45f * triangle + 0.15f * pulse;
            noise = colored_noise * voice->transient_env;
            break;
        case 3: /* Clap: three noise bursts */
            tPBPulse_setFreq(voice->pulse, frequency);
            pulse = tPBPulse_tick(voice->pulse);
            if (voice->burst_count && voice->burst_timer == 0U) {
                voice->burst_env = 1.0f;
                voice->burst_count--;
                voice->burst_timer = p->burst_spacing;
            } else if (voice->burst_timer) {
                voice->burst_timer--;
            }
            voice->burst_env *= p->burst_decay_coeff;
            tonal = 0.12f * pulse;
            noise = colored_noise * voice->burst_env;
            break;
        case 4: /* Hat / cymbal */
            tPBSaw_setFreq(voice->saw, frequency * 3.7f);
            saw = tPBSaw_tick(voice->saw);
            noise = colored_noise;
            metallic = saw;
            break;
        case 5: /* Metallic inharmonic stack */
            tPBPulse_setFreq(voice->pulse, frequency);
            tPBTriangle_setFreq(voice->triangle, frequency * 1.4142f);
            tPBSaw_setFreq(voice->saw, frequency * 1.7321f);
            pulse = tPBPulse_tick(voice->pulse);
            triangle = tPBTriangle_tick(voice->triangle);
            saw = tPBSaw_tick(voice->saw);
            tonal = 0.25f * pulse + 0.35f * triangle + 0.25f * saw;
            metallic = 0.15f * (triangle + saw);
            noise = 0.08f * colored_noise;
            break;
        case 6: /* FM percussion */
            tPBSaw_setFreq(voice->saw, frequency * p->fm_ratio);
            modulator = tPBSaw_tick(voice->saw);
            tPBPulse_setFreq(voice->pulse,
                             frequency * (1.0f + p->fm_amount * modulator));
            tonal = tPBPulse_tick(voice->pulse);
            noise = 0.08f * colored_noise;
            break;
        default: /* Hybrid / custom */
            tPBPulse_setFreq(voice->pulse, frequency);
            tPBTriangle_setFreq(voice->triangle, frequency * 1.5f);
            tPBSaw_setFreq(voice->saw, frequency * 2.01f);
            pulse = tPBPulse_tick(voice->pulse);
            triangle = tPBTriangle_tick(voice->triangle);
            saw = tPBSaw_tick(voice->saw);
            tonal = 0.4f * pulse + 0.3f * triangle;
            metallic = 0.3f * saw;
            noise = colored_noise;
            ring = pulse * saw;
            break;
    }

    Lfloat sample = tonal * p->tone + noise * p->noise +
                    triangle * p->body + metallic * p->metal +
                    sub * p->sub + noise * p->transient + ring * p->ring_mod;
    sample *= 0.25f;

    Lfloat gain = tExpSmooth_tick(voice->gain_smooth);
    sample = tSVF_tick(voice->filter, sample);
    sample *= voice->amp_env * gain;

    if (p->drive > 0.001f) {
        Lfloat magnitude = fabsf(sample);
        sample = sample * (1.0f + p->drive) /
                 (1.0f + p->drive * magnitude);
    }

    if (voice->age < (uint32_t)p->attack_samples) {
        voice->amp_env += p->attack_coeff * (1.0f - voice->amp_env);
    } else {
        voice->amp_env *= p->decay_coeff;
    }
    voice->pitch_env *= p->pitch_decay_coeff;
    voice->filter_env *= p->filter_decay_coeff;
    voice->transient_env *= p->burst_decay_coeff;
    voice->age++;

    if (voice->amp_env < 0.00001f && voice->burst_count == 0U &&
        voice->burst_env < 0.00001f) {
        voice->active = 0U;
        tExpSmooth_setDest(voice->gain_smooth, 0.0f);
    }
    return sample;
}

void techno_drum_engine_render_q23(int32_t *output, unsigned frames,
                                   uint32_t block_start_frame)
{
    if (!drum_ready || !output || !frames || frames > FM1_BLOCK_FRAMES) return;

    for (unsigned track = 0; track < TECHNO_DRUM_TRACKS; ++track) {
        struct drum_voice *voice = &voices[track];
        uint8_t changed = 0U;
        if (voice->pending_valid) {
            drum_barrier();
            voice->active_params = voice->pending_params;
            voice->pending_valid = 0U;
            changed = 1U;
        }
        const struct drum_params *p = &voice->params[voice->active_params];
        if (voice->active || changed) {
            Lfloat env = voice->active ? voice->filter_env : 0.0f;
            Lfloat cutoff = p->cutoff_hz * (1.0f + env * p->filter_env_amount);
            if (cutoff < 20.0f) cutoff = 20.0f;
            if (cutoff > 18000.0f) cutoff = 18000.0f;
            tSVF_setFilterType(voice->filter, map_filter_type(p->filter_type));
            tSVF_setFreqAndQ(voice->filter, cutoff, p->resonance);
        }
    }

    struct techno_event next_event;
    int have_event = techno_event_queue_peek(&techno_audio_event_queue, &next_event);
    for (unsigned i = 0; i < frames; ++i) {
        uint32_t frame = block_start_frame + i;
        while (have_event == 1 && !techno_frame_before(frame, next_event.frame)) {
            struct techno_event event;
            (void)techno_event_queue_pop(&techno_audio_event_queue, &event);
            if (event.type == TECHNO_EVENT_DRUM_TRIGGER && event.track < TECHNO_DRUM_TRACKS)
                techno_drum_engine_trigger(event.track, event.velocity, event.flags);
            else if (event.type == TECHNO_EVENT_PANIC) {
                for (unsigned track = 0; track < TECHNO_DRUM_TRACKS; ++track) {
                    voices[track].active = 0U;
                    tExpSmooth_setDest(voices[track].gain_smooth, 0.0f);
                }
            }
            have_event = techno_event_queue_peek(&techno_audio_event_queue, &next_event);
        }

        Lfloat left = 0.0f, right = 0.0f;
        for (unsigned track = 0; track < TECHNO_DRUM_TRACKS; ++track) {
            struct drum_voice *voice = &voices[track];
            const struct drum_params *p = &voice->params[voice->active_params];
            Lfloat sample = render_voice_sample(voice, p);
            left += sample * p->pan_left;
            right += sample * p->pan_right;
        }

        int32_t left_q23 = (int32_t)(left * 8388607.0f);
        int32_t right_q23 = (int32_t)(right * 8388607.0f);
        output[i * 2U] += left_q23;
        output[i * 2U + 1U] += right_q23;
    }
}
