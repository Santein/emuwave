/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VOLT_ENGINES_H
#define VOLT_ENGINES_H
#include "pcm.h"

enum {
    ANALOG,
    PWM,
    HARD_SYNC,
    WAVEFOLD,
    FM,
    FM_FEEDBACK,
    FM_PARALLEL,
    FM_STACK,
    STRING_PLUCK,
    KARPLUS,
    REED_GUIDE,
    MODAL_BELL,
    WAVE,
    PHASE_DISTORTION,
    ADDITIVE,
    RING_MOD,
    FILTERED_NOISE,
    SAMPLE_ATTACK,
    CRUSH,
    PCM
};
static float saw(float p, float step) { return p * 2 - 1; }
#define GUIDE_SIZE 1024u
typedef struct {
    float phase, second, third, feedback, memory, playhead;
    uint32_t write;
    uint8_t mode;
    int16_t guide[GUIDE_SIZE];
} Oscillator;

static float advance(float phase, float step)
{
    phase += step;
    return phase - (float)(int32_t)phase;
}

static float wavetable(float phase, float tone)
{
    static const int8_t soft[32] = {
        0, 29,  53,  70,  78,  79,  77,  74,  73,  74,  77,  79,  78,  70,  53,  29,
        0, -29, -53, -70, -78, -79, -77, -74, -73, -74, -77, -79, -78, -70, -53, -29,
    };
    static const int8_t bright[32] = {
        0, 81,  104, 75,  46,  54,  78,  84,  66,  50,  53,  75,  91,  72,  37,   11,
        0, -11, -37, -72, -91, -75, -53, -50, -66, -84, -78, -54, -46, -75, -104, -81,
    };
    float position = phase * 32.0f;
    unsigned i = (unsigned)position & 31u, j = (i + 1u) & 31u;
    float f = position - (float)(unsigned)position;
    float a = soft[i] + (soft[j] - soft[i]) * f;
    float b = bright[i] + (bright[j] - bright[i]) * f;
    return (a + (b - a) * tone) * (1.0f / 100.0f);
}

static void reset_oscillator(Oscillator *o)
{
    o->mode = NO_KEY;
    o->phase = o->third = o->feedback = o->memory = o->playhead = 0.0f;
    o->second = 0.22f;
    o->write = 0;
}

static void select_engine(Oscillator *o, uint8_t engine)
{
    if (o->mode == engine)
        return;
    o->mode = engine;
    o->playhead = o->feedback = o->memory = 0.0f;
    if (engine == STRING_PLUCK || engine == KARPLUS || engine == REED_GUIDE) {
        float grain = 0.0f;
        for (unsigned i = 0; i < GUIDE_SIZE; ++i) {
            grain += 0.63f * (noise() - grain);
            o->guide[i] = (int16_t)(19000.0f * grain);
        }
        o->write = 0;
    }
}

static float tube(Oscillator *o, float step, float tone, uint8_t reed)
{
    float delay = 1.0f / step - 0.42f;
    if (delay > 1019.0f)
        delay = 1019.0f;
    unsigned whole = (unsigned)delay;
    float frac = delay - (float)whole;
    unsigned i = (o->write - whole) & (GUIDE_SIZE - 1u), j = (i - 1u) & (GUIDE_SIZE - 1u);
    float edge = o->guide[i] + frac * (o->guide[j] - o->guide[i]);
    float reflected = edge * (1.0f / 32768.0f);
    o->memory += (0.50f + 0.41f * tone) * (reflected - o->memory);
    float value = (0.994f + 0.004f * tone) * o->memory;
    if (reed) {
        float pressure = reflected + 0.031f * noise();
        value = pressure * (1.12f - 0.43f * pressure * pressure);
        o->feedback += 0.004f * (value - o->feedback);
        value -= o->feedback;
    }
    value = value < -0.99f ? -0.99f : value > 0.99f ? 0.99f : value;
    o->guide[o->write++ & (GUIDE_SIZE - 1u)] = (int16_t)(value * 32767.0f);
    return reflected;
}

static float sampled(const int8_t *sample, unsigned length, float position)
{
    unsigned i = (unsigned)position;
    if (i >= length - 1u)
        return 0.0f;
    return (sample[i] + (position - (float)i) * (sample[i + 1u] - sample[i])) * (1.0f / 127.0f);
}

static float engine_sample(Oscillator *o, uint8_t engine, uint8_t stem, float step, float tone, float env,
                           const int8_t *sample, unsigned length, float sample_step)
{
    select_engine(o, engine);
    float previous = o->phase;
    o->phase = advance(o->phase, step);
    float p = o->phase;
    switch (engine) {
    case ANALOG:
        if (stem == AZURE)
            return 0.67f * sine(p) + 0.65f * saw(p, step);
        o->second = advance(o->second, step * (stem == AMBER ? 0.992f : 1.008f));
        return 0.52f * saw(p, step) + 0.48f * saw(o->second, step) + (stem == AMBER ? 0.43f * sine(p) : 0.0f);
    case PWM: {
        o->third = advance(o->third, 0.29f / RATE);
        float width = 0.27f + tone * 0.33f + 0.064f * sine(o->third);
        return (saw(p, step) - saw(advance(p, width), step)) * 0.77f;
    }
    case HARD_SYNC:
        if (p < previous)
            o->second = 0.0f;
        o->second = advance(o->second, step * (1.7f + 2.9f * tone));
        return 0.78f * saw(o->second, step) + 0.25f * sine(p);
    case WAVEFOLD: {
        float x = sine(p) * (1.1f + 2.3f * tone);
        if (x > 1.0f)
            x = 2.0f - x;
        if (x < -1.0f)
            x = -2.0f - x;
        if (x > 1.0f)
            x = 2.0f - x;
        return 0.80f * x;
    }
    case FM:
        o->second = advance(o->second, step * (stem == AMBER ? 1.501f : 2.01f));
        return 0.83f * sine(p + (0.03f + 0.46f * tone) * (0.55f + 0.45f * env) * sine(o->second));
    case FM_FEEDBACK:
        o->second = advance(o->second, step * 2.0f);
        o->feedback = sine(o->second + o->feedback * (0.08f + 0.31f * tone));
        return 0.81f * sine(p + (0.1f + 0.45f * tone) * o->feedback);
    case FM_PARALLEL: {
        o->second = advance(o->second, step * 2.003f);
        o->third = advance(o->third, step * 3.0f);
        float m = sine(o->third) * (0.07f + 0.32f * tone);
        return 0.58f * sine(p + m) + 0.29f * sine(o->second - 0.7f * m);
    }
    case FM_STACK:
        o->second = advance(o->second, step * 1.5f);
        o->third = advance(o->third, step * 3.0f);
        return 0.84f * sine(p + (0.09f + 0.39f * tone) * sine(o->second + 0.23f * sine(o->third)));
    case WAVE:
        o->second = advance(o->second, step * (stem == AMBER ? 0.991f : 1.005f));
        return 0.61f * wavetable(p, tone) + 0.32f * wavetable(o->second, 0.48f * tone);
    case PHASE_DISTORTION: {
        float breakpoint = 0.46f - 0.33f * tone;
        float bent =
            p < breakpoint ? 0.5f * p / breakpoint : 0.5f + 0.5f * (p - breakpoint) / (1.0f - breakpoint);
        return 0.84f * sine(bent);
    }
    case ADDITIVE:
        return 0.58f * sine(p) + 0.20f * sine(p * 2.0f) + 0.17f * tone * sine(p * 3.0f) +
               0.11f * tone * sine(p * 5.0f);
    case RING_MOD:
        o->second = advance(o->second, step * (2.0f + 0.023f * tone));
        return 0.78f * sine(p) * sine(o->second) + 0.25f * sine(p);
    case STRING_PLUCK:
        return 1.52f * tube(o, step, tone, 0);
    case KARPLUS: {
        float raw = tube(o, step, tone, 0);
        float body = raw - o->feedback;
        o->feedback = raw * .45f;
        return 1.65f * body + .28f * sine(p) * env;
    }
    case MODAL_BELL:
        o->second = advance(o->second, step * 2.76f);
        o->third = advance(o->third, step * 5.40f);
        return 0.52f * sine(p) + 0.31f * env * sine(o->second) + 0.20f * env * tone * sine(o->third);
    case REED_GUIDE:
        return 0.73f * tube(o, step, tone, 1) + 0.22f * sine(p);
    case FILTERED_NOISE:
        o->memory += (0.075f + 0.47f * tone) * (noise() - o->memory);
        return 0.59f * o->memory * (0.73f + 0.27f * sine(p)) + 0.23f * sine(p);
    case SAMPLE_ATTACK: {
        float hit = sampled(sample, length, o->playhead);
        if (o->playhead < length)
            o->playhead += sample_step;
        return hit * .84f + .52f * sine(p);
    }
    case CRUSH:
        if (!(o->write++ & 7))
            o->memory = (int)(sine(p) * 6 + 3 * saw(p, step)) * .117f;
        return o->memory;
    default: {
        float out = sampled(sample, length, o->playhead);
        if (o->playhead < (float)length)
            o->playhead += sample_step;
        return out;
    }
    }
}

#endif
