/* SPDX-License-Identifier: GPL-3.0-only WITH GPL-3.0-linking-exception */
#include "techno_bass_engine.h"
#include "leaf_adapter.h"
#include "techno_event_queue.h"
#include "fm1_block.h"
#include "../../third_party/LEAF/leaf/leaf.h"

#include <math.h>
#include <string.h>

enum {
    B_MODEL = 0, B_WAVE, B_TUNE, B_OCTAVE, B_SUB_LEVEL, B_CUTOFF,
    B_RESONANCE, B_ENV_MOD, B_FILTER_DECAY, B_AMP_ATTACK, B_AMP_DECAY,
    B_ACCENT_AMOUNT, B_SLIDE_TIME, B_GLIDE_MODE, B_OVERDRIVE,
    B_FILTER_TYPE, B_NOISE_LEVEL, B_FINE_TUNE, B_LFO_RATE, B_LFO_DEPTH,
    B_LFO_TARGET, B_PAN, B_REVERB_SEND, B_DELAY_SEND, B_LEVEL,
    B_VELOCITY_SENS, B_ACCENT_FILTER, B_ACCENT_AMP, B_PULSE_WIDTH,
    B_SUB_TUNE, B_OUTPUT_MODE, B_RESERVED
};

struct bass_params {
    uint8_t raw[TECHNO_BASS_PARAM_BYTES];
    uint8_t model, wave, glide_mode, filter_type, lfo_target, output_mode;
    Lfloat tune_ratio, octave_ratio, sub_level, cutoff_hz, resonance;
    Lfloat env_mod, filter_decay_coeff, attack_coeff, attack_samples;
    Lfloat release_coeff, accent_amount, slide_coeff, overdrive, noise_level;
    Lfloat fine_ratio, lfo_rate, lfo_depth, pan_left, pan_right, level;
    Lfloat velocity_sens, accent_filter, accent_amp, pulse_width, sub_tune;
    Lfloat reverb_send, delay_send;
};

struct bass_voice {
    tPBPulse pulse;
    tPBSaw saw;
    tPBTriangle triangle;
    tDiodeFilter diode;
    tLadderFilter ladder;
    tSVF svf;
    tNoise noise;
    tCycle lfo;
    tExpSmooth gain_smooth;
    struct bass_params params[2];
    volatile uint8_t active_params;
    volatile uint8_t pending_params;
    volatile uint8_t pending_valid;
    uint8_t active;
    uint8_t gate_on;
    uint8_t accent;
    uint8_t note;
    uint32_t age;
    Lfloat current_hz;
    Lfloat target_hz;
    Lfloat amp_env;
    Lfloat filter_env;
    Lfloat lfo_value;
};

static struct bass_voice bass;
static Lfloat note_frequency[128];
static uint32_t bass_sample_rate;
static volatile uint8_t bass_ready;

static const uint8_t default_params[TECHNO_BASS_PARAM_BYTES] = {
    0, 0, 64, 64, 24, 48, 64, 64,
    64, 0, 80, 80, 64, 1, 24, 0,
    0, 64, 24, 20, 0, 64, 0, 0,
    100, 100, 80, 80, 64, 64, 0, 0
};

static inline void bass_barrier(void)
{
    __asm__ volatile("" ::: "memory");
}

static Lfloat map_unit(uint8_t value)
{
    return (Lfloat)value * (1.0f / 127.0f);
}

static Lfloat map_log(uint8_t value, Lfloat minimum, Lfloat maximum)
{
    Lfloat position = map_unit(value);
    return minimum * expf(logf(maximum / minimum) * position);
}

static void decode_params(struct bass_params *out,
                          const uint8_t raw[TECHNO_BASS_PARAM_BYTES])
{
    memcpy(out->raw, raw, TECHNO_BASS_PARAM_BYTES);
    out->model = (uint8_t)(raw[B_MODEL] & 3U);
    out->wave = (uint8_t)(raw[B_WAVE] % 3U);
    out->glide_mode = (uint8_t)(raw[B_GLIDE_MODE] & 3U);
    out->filter_type = (uint8_t)(raw[B_FILTER_TYPE] % 3U);
    out->lfo_target = (uint8_t)(raw[B_LFO_TARGET] % 3U);
    out->output_mode = (uint8_t)(raw[B_OUTPUT_MODE] & 3U);
    out->tune_ratio = exp2f(((Lfloat)raw[B_TUNE] - 64.0f) / 64.0f);
    out->octave_ratio = exp2f(((Lfloat)raw[B_OCTAVE] - 64.0f) / 32.0f);
    out->sub_level = map_unit(raw[B_SUB_LEVEL]);
    out->cutoff_hz = map_log(raw[B_CUTOFF], 35.0f, 16000.0f);
    out->resonance = 0.5f + map_unit(raw[B_RESONANCE]) * 8.5f;
    out->env_mod = map_unit(raw[B_ENV_MOD]) * 5.0f;
    {
        Lfloat time = map_log(raw[B_FILTER_DECAY], 0.01f, 2.0f);
        out->filter_decay_coeff = expf(-4.0f / (time * (Lfloat)bass_sample_rate));
    }
    {
        Lfloat attack = raw[B_AMP_ATTACK]
            ? map_log(raw[B_AMP_ATTACK], 0.0005f, 0.1f) : 0.0f;
        out->attack_samples = attack * (Lfloat)bass_sample_rate;
        out->attack_coeff = attack > 0.0f
            ? 1.0f - expf(-5.0f / (attack * (Lfloat)bass_sample_rate)) : 1.0f;
    }
    {
        Lfloat release = map_log(raw[B_AMP_DECAY], 0.02f, 4.0f);
        out->release_coeff = expf(-8.0f / (release * (Lfloat)bass_sample_rate));
    }
    out->accent_amount = map_unit(raw[B_ACCENT_AMOUNT]) * 0.6f;
    {
        Lfloat slide = raw[B_SLIDE_TIME]
            ? map_log(raw[B_SLIDE_TIME], 0.003f, 0.6f) : 0.0f;
        out->slide_coeff = slide > 0.0f
            ? 1.0f - expf(-1.0f / (slide * (Lfloat)bass_sample_rate)) : 1.0f;
    }
    out->overdrive = map_unit(raw[B_OVERDRIVE]) * 3.0f;
    out->noise_level = map_unit(raw[B_NOISE_LEVEL]);
    out->fine_ratio = exp2f(((Lfloat)raw[B_FINE_TUNE] - 64.0f) / 64.0f / 12.0f);
    out->lfo_rate = map_log(raw[B_LFO_RATE], 0.1f, 20.0f);
    out->lfo_depth = map_unit(raw[B_LFO_DEPTH]) * 0.5f;
    {
        Lfloat pan = map_unit(raw[B_PAN]);
        out->pan_left = sqrtf(1.0f - pan);
        out->pan_right = sqrtf(pan);
    }
    if (out->output_mode == 1U) {
        out->pan_left = out->pan_right = 0.70710678f;
    } else if (out->output_mode == 2U) {
        out->pan_left = 1.0f; out->pan_right = 0.0f;
    } else if (out->output_mode == 3U) {
        out->pan_left = 0.0f; out->pan_right = 1.0f;
    }
    out->level = map_unit(raw[B_LEVEL]);
    out->velocity_sens = map_unit(raw[B_VELOCITY_SENS]);
    out->accent_filter = map_unit(raw[B_ACCENT_FILTER]) * 5.0f;
    out->accent_amp = map_unit(raw[B_ACCENT_AMP]) * 0.6f;
    out->pulse_width = 0.05f + map_unit(raw[B_PULSE_WIDTH]) * 0.9f;
    out->sub_tune = 0.25f + map_unit(raw[B_SUB_TUNE]) * 0.75f;
    out->reverb_send = map_unit(raw[B_REVERB_SEND]);
    out->delay_send = map_unit(raw[B_DELAY_SEND]);
}

static void set_filter(Lfloat lfo_value)
{
    const struct bass_params *p = &bass.params[bass.active_params];
    Lfloat cutoff = p->cutoff_hz *
        (1.0f + bass.filter_env * p->env_mod + (Lfloat)bass.accent * p->accent_filter);
    if (p->lfo_target == 1U) cutoff *= 1.0f + lfo_value * p->lfo_depth * 2.0f;
    if (cutoff < 20.0f) cutoff = 20.0f;
    if (cutoff > 18000.0f) cutoff = 18000.0f;

    switch (p->filter_type) {
        case 1:
            tLadderFilter_setFreq(bass.ladder, cutoff);
            tLadderFilter_setQ(bass.ladder, p->resonance);
            break;
        case 2:
            tSVF_setFreqAndQ(bass.svf, cutoff, p->resonance);
            break;
        default:
            tDiodeFilter_setFreq(bass.diode, cutoff);
            tDiodeFilter_setQ(bass.diode, p->resonance);
            break;
    }
}

int techno_bass_engine_init(void)
{
    if (bass_ready) return 0;
    if (!techno_leaf_ready()) return -1;
    bass_sample_rate = FM1_SAMPLE_RATE;
    LEAF *leaf = techno_leaf_instance();
    if (!leaf) return -2;

    tPBPulse_init(&bass.pulse, leaf);
    tPBSaw_init(&bass.saw, leaf);
    tPBTriangle_init(&bass.triangle, leaf);
    tDiodeFilter_init(&bass.diode, 1100.0f, 0.707f, leaf);
    tLadderFilter_init(&bass.ladder, 1100.0f, 0.707f, leaf);
    tSVF_init(&bass.svf, SVFTypeLowpass, 1100.0f, 0.707f, leaf);
    tNoise_init(&bass.noise, WhiteNoise, leaf);
    tCycle_init(&bass.lfo, leaf);
    tExpSmooth_init(&bass.gain_smooth, 0.0f, 0.01f, leaf);

    for (unsigned i = 0; i < 128U; ++i)
        note_frequency[i] = 440.0f * exp2f(((Lfloat)i - 69.0f) / 12.0f);

    decode_params(&bass.params[0], default_params);
    bass.params[1] = bass.params[0];
    bass.active_params = 0U;
    bass.pending_params = 0U;
    bass.pending_valid = 0U;
    bass.active = 0U;
    bass.gate_on = 0U;
    bass.accent = 0U;
    bass.note = 0U;
    bass.age = 0U;
    bass.current_hz = bass.target_hz = 110.0f;
    bass.amp_env = bass.filter_env = bass.lfo_value = 0.0f;
    tCycle_setFreq(bass.lfo, bass.params[0].lfo_rate);

    techno_leaf_refresh_pool_stats();
    if (!techno_leaf_pool_used() || techno_leaf_pool_used() > techno_leaf_pool_size())
        return -3;
    bass_ready = 1U;
    return 0;
}

void techno_bass_engine_default_params(uint8_t params[TECHNO_BASS_PARAM_BYTES])
{
    if (params) memcpy(params, default_params, TECHNO_BASS_PARAM_BYTES);
}

int techno_bass_engine_set_params(const uint8_t params[TECHNO_BASS_PARAM_BYTES])
{
    if (!bass_ready || !params) return -1;
    for (unsigned i = 0; i < TECHNO_BASS_PARAM_BYTES; ++i)
        if (params[i] > 127U) return -2;
    uint8_t active = bass.active_params;
    uint8_t pending = (uint8_t)(active ^ 1U);
    decode_params(&bass.params[pending], params);
    bass_barrier();
    bass.pending_params = pending;
    bass.pending_valid = 1U;
    return 0;
}

void techno_bass_engine_note_on(uint8_t note, uint8_t velocity, uint8_t flags)
{
    if (!bass_ready || note >= 128U) return;
    const struct bass_params *p = &bass.params[bass.active_params];
    Lfloat target = note_frequency[note] * p->tune_ratio *
                    p->octave_ratio * p->fine_ratio;
    if (target < 18.0f) target = 18.0f;
    if (target > 16000.0f) target = 16000.0f;

    uint8_t slide_flag = (uint8_t)(flags & (TECHNO_EVENT_SLIDE | TECHNO_EVENT_TIE));
    uint8_t slide = 0U;
    if (bass.active) {
        if (p->glide_mode == 0U) slide = 1U;
        else if (p->glide_mode == 1U && (slide_flag & TECHNO_EVENT_SLIDE)) slide = 1U;
        else if (p->glide_mode == 2U && (slide_flag & TECHNO_EVENT_TIE)) slide = 1U;
    }

    if (!slide) {
        bass.current_hz = target;
        bass.amp_env = p->attack_samples > 0.0f ? 0.0f : 1.0f;
        bass.filter_env = 1.0f;
        bass.age = 0U;
    }
    bass.target_hz = target;
    bass.active = 1U;
    bass.gate_on = 1U;
    bass.note = note;
    bass.accent = (flags & TECHNO_EVENT_ACCENT) ? 1U : 0U;

    Lfloat vel = (Lfloat)velocity * (1.0f / 127.0f);
    Lfloat gain = (1.0f - p->velocity_sens) + p->velocity_sens * vel;
    if (bass.accent) gain *= 1.0f + p->accent_amp;
    tExpSmooth_setDest(bass.gain_smooth, gain * p->level);
    tPBPulse_setWidth(bass.pulse, p->pulse_width);
    tCycle_setFreq(bass.lfo, p->lfo_rate);
    set_filter(bass.lfo_value);
}

void techno_bass_engine_note_off(void)
{
    if (!bass_ready) return;
    bass.gate_on = 0U;
}

void techno_bass_engine_apply_block(void)
{
    if (!bass_ready) return;
    uint8_t changed = 0U;
    if (bass.pending_valid) {
        bass_barrier();
        bass.active_params = bass.pending_params;
        bass.pending_valid = 0U;
        changed = 1U;
    }
    const struct bass_params *p = &bass.params[bass.active_params];
    tCycle_setFreq(bass.lfo, p->lfo_rate);
    Lfloat lfo = bass.lfo_value;
    if (p->lfo_target == 2U) {
        Lfloat width = p->pulse_width + lfo * p->lfo_depth * 0.8f;
        if (width < 0.05f) width = 0.05f;
        if (width > 0.95f) width = 0.95f;
        tPBPulse_setWidth(bass.pulse, width);
    } else {
        tPBPulse_setWidth(bass.pulse, p->pulse_width);
    }
    if (bass.active || changed) set_filter(lfo);
}

static Lfloat filter_tick(Lfloat input, const struct bass_params *p)
{
    switch (p->filter_type) {
        case 1: return tLadderFilter_tick(bass.ladder, input);
        case 2: return tSVF_tick(bass.svf, input);
        default: return tDiodeFilter_tick(bass.diode, input);
    }
}

void techno_bass_engine_render_sample(float *left, float *right)
{
    if (!bass_ready || !left || !right) return;
    if (!bass.active) {
        (void)tExpSmooth_tick(bass.gain_smooth);
        return;
    }

    const struct bass_params *p = &bass.params[bass.active_params];
    bass.lfo_value = tCycle_tick(bass.lfo);

    if (p->slide_coeff >= 1.0f) {
        bass.current_hz = bass.target_hz;
    } else {
        bass.current_hz += (bass.target_hz - bass.current_hz) * p->slide_coeff;
        if (fabsf(bass.target_hz - bass.current_hz) < 0.01f)
            bass.current_hz = bass.target_hz;
    }

    Lfloat frequency = bass.current_hz;
    if (p->lfo_target == 0U)
        frequency *= 1.0f + bass.lfo_value * p->lfo_depth * 0.1f;
    if (frequency < 18.0f) frequency = 18.0f;
    if (frequency > 18000.0f) frequency = 18000.0f;

    Lfloat main = 0.0f, sub = 0.0f;
    switch (p->wave) {
        case 1:
            tPBSaw_setFreq(bass.saw, frequency);
            main = tPBSaw_tick(bass.saw);
            break;
        case 2:
            tPBTriangle_setFreq(bass.triangle, frequency);
            main = tPBTriangle_tick(bass.triangle);
            break;
        default:
            if (p->model == 2U) {
                tPBSaw_setFreq(bass.saw, frequency * 2.0f);
                Lfloat mod = tPBSaw_tick(bass.saw);
                tPBPulse_setFreq(bass.pulse, frequency * (1.0f + 0.4f * mod));
            } else {
                tPBPulse_setFreq(bass.pulse, frequency);
            }
            main = tPBPulse_tick(bass.pulse);
            break;
    }

    if (p->wave == 2U) {
        tPBSaw_setFreq(bass.saw, frequency * p->sub_tune);
        sub = tPBSaw_tick(bass.saw);
    } else {
        tPBTriangle_setFreq(bass.triangle, frequency * p->sub_tune);
        sub = tPBTriangle_tick(bass.triangle);
    }
    Lfloat noise = p->noise_level > 0.001f
        ? tNoise_tick(bass.noise) * p->noise_level : 0.0f;

    Lfloat input = main + sub * p->sub_level + noise;
    if (p->model == 1U) input = 0.45f * main + 1.25f * sub + noise;
    else if (p->model == 2U) input = 0.8f * main + 0.15f * sub + noise;
    else if (p->model == 3U) input = 0.7f * main + 0.3f * sub + noise;

    Lfloat filtered = filter_tick(input, p);
    Lfloat gain = tExpSmooth_tick(bass.gain_smooth);

    if (bass.gate_on) {
        if (bass.age < (uint32_t)p->attack_samples)
            bass.amp_env += p->attack_coeff * (1.0f - bass.amp_env);
        else if (p->model == 3U)
            bass.amp_env *= p->release_coeff;
        else
            bass.amp_env = 1.0f;
    } else {
        bass.amp_env *= p->release_coeff;
    }
    bass.filter_env *= p->filter_decay_coeff;
    bass.age++;

    Lfloat sample = filtered * bass.amp_env * gain;
    if (p->overdrive > 0.001f) {
        Lfloat magnitude = fabsf(sample);
        sample = sample * (1.0f + p->overdrive) /
                 (1.0f + p->overdrive * magnitude);
    }
    *left += sample * p->pan_left;
    *right += sample * p->pan_right;

    if (!bass.gate_on && bass.amp_env < 0.00001f) {
        bass.active = 0U;
        tExpSmooth_setDest(bass.gain_smooth, 0.0f);
    }
}

void techno_bass_engine_panic(void)
{
    if (!bass_ready) return;
    bass.active = 0U;
    bass.gate_on = 0U;
    bass.amp_env = 0.0f;
    tExpSmooth_setDest(bass.gain_smooth, 0.0f);
}
