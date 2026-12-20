/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOMENICA_AUDIO_H
#define DOMENICA_AUDIO_H

#define RATE 44100.0f
#define FX_VOICES 9
#define FX_QUEUE 64u
#define ROOM_SIZE 4096u

enum { SFX_FLICK, SFX_SLIDE, SFX_CLACK, SFX_BALL, SFX_POST, SFX_NET, SFX_WHISTLE, SFX_ROAR, SFX_STING };
enum { PLASTIC, LEATHER, RADIO, MODEL_COUNT };
typedef struct { uint8_t kind, velocity, pan; } Sound;
static Sound sounds[FX_QUEUE];
static volatile uint32_t sound_write, sound_read;
static uint32_t audio_seed;
static volatile uint8_t audio_run, midi_volume;
static float crowd_fade, rumble, air, room_tone;
static uint16_t crowd_clock;
static uint32_t room_at;
static int16_t room[ROOM_SIZE];

typedef struct {
    uint8_t kind;
    uint32_t age, duration;
    float phase, rate, level, noise, pan, decay;
} Effect;
static Effect effects[FX_VOICES];

static void sound_event(uint8_t kind, uint8_t velocity, uint8_t pan)
{
    uint32_t index = sound_write;
    if (index - sound_read >= FX_QUEUE) return;
    sounds[index % FX_QUEUE] = (Sound){kind, velocity, pan};
    __asm__ volatile("" ::: "memory");
    sound_write = index + 1u;
}

static float noise(void)
{
    audio_seed = audio_seed * 1664525u + 1013904223u;
    return (float)(int32_t)audio_seed * (1.0f / 2147483648.0f);
}

static float sine(float phase)
{
    phase -= (float)(uint32_t)phase;
    float x = phase < 0.25f ? phase * 4.0f :
              phase < 0.75f ? 2.0f - phase * 4.0f : phase * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}

static float step(float *phase, float rate)
{
    *phase += rate;
    if (*phase >= 1.0f) *phase -= 1.0f;
    return sine(*phase);
}

static float limit(float x)
{
    if (x > 1.0f) x = 1.0f;
    if (x < -1.0f) x = -1.0f;
    return x * (1.0f - 0.21f * x * x);
}

static void effect_start(Sound input, uint8_t model, uint8_t tail)
{
    static const uint16_t duration[] = {2700, 6700, 2600, 4300, 11200, 11500, 16400, 65500, 57600};
    static const uint16_t freq[] = {1130, 75, 710, 134, 1010, 92, 2670, 176, 466};
    Effect *slot = &effects[0];
    for (uint8_t i = 0; i < FX_VOICES; ++i) {
        Effect *voice = &effects[i];
        if (!voice->duration) { slot = voice; break; }
        if (voice->level < slot->level) slot = voice;
    }
    uint32_t time = duration[input.kind];
    if (input.kind < SFX_WHISTLE) time += time * tail / 150u;
    float rate = (float)freq[input.kind];
    if (input.kind < SFX_NET && model == LEATHER) rate *= (input.kind == SFX_BALL ? 0.62f : 0.80f);
    if (input.kind < SFX_POST && model == RADIO) rate *= 1.19f;
    rate *= 0.96f + 0.00072f * input.velocity;
    float level = input.velocity * (1.0f / 127.0f);
    *slot = (Effect){.kind = input.kind, .duration = time, .rate = rate / RATE, .level = level,
                     .pan = input.pan * (1.0f / 127.0f), .decay = 1.0f - 3.2f / time};
}

static float effect_sample(Effect *e, float raw, uint8_t model)
{
    if (e->age >= e->duration) { e->duration = 0; return 0.0f; }
    uint32_t age = e->age++;
    float p = (float)age / (float)e->duration;
    float remaining = 1.0f - p;
    float env = e->level * remaining;
    float sample = 0.0f;
    e->noise += 0.13f * (raw - e->noise);
    float bright = raw - e->noise;
    switch (e->kind) {
    case SFX_FLICK: {
        float resonator = step(&e->phase, e->rate * (1.0f - 0.24f * p));
        sample = 0.17f * resonator + 0.15f * bright * remaining;
        e->level *= e->decay;
        break;
    }
    case SFX_SLIDE:
        sample = 0.37f * e->noise + 0.10f * bright * sine(p * 7.0f);
        e->level *= e->decay;
        break;
    case SFX_CLACK: {
        float resonator = step(&e->phase, e->rate);
        sample = 0.18f * resonator + 0.11f * sine(e->phase * 2.83f) + 0.22f * bright * remaining;
        e->level *= e->decay;
        break;
    }
    case SFX_BALL: {
        float pulse = step(&e->phase, e->rate * (1.65f - 0.96f * p));
        float attack = age < 400u ? 1.0f - (float)age / 400.0f : 0.0f;
        sample = (model == LEATHER ? 0.49f : 0.33f) * pulse +
                 (0.25f * bright + 0.52f * e->noise) * attack;
        e->level *= e->decay;
        break;
    }
    case SFX_POST: {
        float ring = step(&e->phase, e->rate);
        sample = 0.27f * ring + 0.14f * sine(e->phase * 2.07f) + 0.04f * bright * remaining;
        e->level *= e->decay;
        break;
    }
    case SFX_NET: {
        float strand = sine(p * 17.0f);
        sample = (0.50f * e->noise + 0.23f * bright) * (0.52f + 0.48f * strand * strand);
        e->level *= e->decay;
        break;
    }
    case SFX_WHISTLE: {
        float vibrato = sine(p * 39.0f);
        float pipe = step(&e->phase,e->rate * (1.0f + 0.029f * vibrato));
        sample = 0.36f * pipe + 0.10f * sine(e->phase * 2.0f) + 0.042f * bright;
        if (p < 0.025f) env *= p * 40.0f;
        if (p > 0.39f && p < 0.51f) env *= 0.025f;
        break;
    }
    case SFX_ROAR: {
        float voice = step(&e->phase, e->rate);
        float formant = (0.43f + 0.29f * voice + 0.28f * sine(e->phase * 4.0f));
        sample = 0.65f * e->noise + 0.16f * bright * formant +
                 0.075f * sine(p * 226.0f) * sine(p * 49.0f + 0.14f);
        if (p < 0.065f) env *= p * (1.0f / 0.065f);
        break;
    }
    case SFX_STING: {
        /* Original broadcast signature from Domenica, played only on HOME + ARP. */
        static const uint16_t hz[] = {349,466,587,523,0,784,698};
        static const uint16_t ends[] = {7056,15435,22491,27783,30429,41013,57600};
        uint8_t n = 0;
        while (n < 6 && age >= ends[n]) ++n;
        if (hz[n]) {
            uint32_t t = age - (n ? ends[n-1] : 0);
            float horn = step(&e->phase, hz[n] / RATE);
            float attack = t < 156u ? t * (1.0f / 156.0f) : 1.0f;
            float release = ends[n] - age > 760u ? 1.0f : (ends[n] - age) * (1.0f / 760.0f);
            sample = (0.23f * horn + 0.11f * sine(e->phase * 2.0f) + 0.07f * sine(e->phase * 3.0f)) *
                     attack * release;
            env = e->level;
        }
        break;
    }
    }
    return env * sample;
}

#include "music.h"

static void render(int32_t *out, uint32_t frames)
{
    music_block();
    uint8_t model = settings.model, tail = settings.tail;
    while (sound_read != sound_write) {
        uint32_t i = sound_read;
        __asm__ volatile("" ::: "memory");
        Sound event = sounds[i % FX_QUEUE];
        __asm__ volatile("" ::: "memory");
        sound_read = i + 1u;
        effect_start(event, model, tail);
    }
    float ambient = (settings.switches & STADIUM) && audio_run ? settings.crowd * 0.0065f : 0.0f;
    float wet = settings.room * 0.0075f;
    float gain = midi_volume * (1.0f / 127.0f);
    float field_gain = 0.28f + settings.impact * 0.011f;
    uint8_t chant = settings.switches & CHANT;
    for (uint32_t i = 0; i < frames; ++i) {
        float raw = noise();
        crowd_fade += 0.0005f * (ambient - crowd_fade);
        air += 0.068f * (raw - air);
        rumble += 0.012f * (air - rumble);
        float pulse = chant ? 0.76f + 0.24f * sine(++crowd_clock * (1.0f / 16384.0f)) : 0.85f;
        float crowd = crowd_fade * pulse * (0.42f * air + 0.53f * rumble + 0.032f * (raw - air));
        float left = crowd, right = crowd;
        for (uint8_t n = 0; n < FX_VOICES; ++n) {
            Effect *e = &effects[n];
            if (!e->duration) continue;
            float sample = effect_sample(e, raw, model);
            if (e->kind < SFX_WHISTLE) sample *= field_gain;
            left += sample * (1.0f - 0.58f * e->pan);
            right += sample * (0.42f + 0.58f * e->pan);
        }
        if (settings.mode != MATCH) music_mix(&left,&right,raw);
        float middle = 0.5f * (left + right);
        room_tone += (model == RADIO ? 0.19f : 0.42f) * (middle - room_tone);
        if (model == RADIO) {
            left = 0.36f * left + 0.76f * room_tone;
            right = 0.36f * right + 0.76f * room_tone;
        }
        float l_reflect = room[(room_at - 1733u) % ROOM_SIZE] * (1.0f / 32768.0f);
        float r_reflect = room[(room_at - 3007u) % ROOM_SIZE] * (1.0f / 32768.0f);
        room[room_at++ % ROOM_SIZE] = (int16_t)(limit(room_tone + wet * 0.35f * r_reflect) * 32767.0f);
        out[2u * i] += (int32_t)(limit((left + wet * l_reflect) * gain) * 31500.0f);
        out[2u * i + 1u] += (int32_t)(limit((right + wet * r_reflect) * gain) * 31500.0f);
    }
}

static void reset_audio(void)
{
    for (uint8_t i = 0; i < FX_VOICES; ++i) effects[i].duration = 0;
    for (uint32_t i = 0; i < ROOM_SIZE; ++i) room[i] = 0;
    sound_read = sound_write = room_at = 0;
    crowd_fade = air = rumble = room_tone = 0.0f;
    crowd_clock = audio_run = 0;
    midi_volume = 127;
    music_reset();
    audio_seed = 0x29465c79u;
}

#endif
