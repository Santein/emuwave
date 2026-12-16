/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VOLT_SQUAD_AUDIO_H
#define VOLT_SQUAD_AUDIO_H

#define GUITARS 2
#define KEYTARS 3
#define PERFORMANCE_SAMPLES 7938u

static float frequency(int note)
{
    static const float octave[] = {
        8.1758f,  8.6620f,  9.1770f,  9.7227f,  10.3009f, 10.9134f,
        11.5623f, 12.2499f, 12.9783f, 13.7500f, 14.5676f, 15.4339f,
    };
    if (note < 24)
        note = 24;
    if (note > 103)
        note = 103;
    return octave[note % 12] * (float)(1u << (note / 12));
}

static float sine(float phase)
{
    phase -= (float)(int32_t)phase;
    if (phase < 0)
        phase += 1;
    float x = phase < 0.25f ? 4.0f * phase : phase < 0.75f ? 2.0f - 4.0f * phase : 4.0f * phase - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}

static float clip(float x)
{
    if (x > 1.4f)
        return 1.0f;
    if (x < -1.4f)
        return -1.0f;
    return x * (1.0f - 0.1457726f * x * x);
}

static uint32_t rng = 0x7d31ca34u;
static float noise(void)
{
    rng = 1664525u * rng + 1013904223u;
    return (float)(int32_t)rng * (1.0f / 2147483648.0f);
}

typedef struct {
    uint8_t key, held;
    float env, velocity;
} Gate;

#include "engines.h"
typedef struct {
    Gate gate;
    Oscillator osc;
    float pitch, target, attack, filter;
    uint8_t stage;
} Voice;
static Voice guitar[2][2], bass[2], sax[2], keytar[2][3], kit;
static uint8_t last_note[5];
static float drum_attack;
static uint32_t flam;
static uint16_t attacks[PARTS];
static uint16_t drum_attacks[3]; /* left hand, right hand, foot */
static float wheel = 1.0f, gain_cc = 1.0f;

enum { KICK, SNARE, CLOSED_HAT, OPEN_HAT, LOW_TOM, HIGH_TOM, CRASH, DRUMS };
typedef struct {
    float envelope, phase;
    uint8_t source;
} Drum;
static Drum drums[DRUMS];
static float noise_low;

static Gate attack(uint8_t key, uint8_t velocity, float env)
{
    return (Gate){key, 1, env, 0.15f + (0.85f / 127.0f) * velocity};
}

static uint8_t sounding(const Gate *gate) { return gate->held || gate->env >= 0.00015f; }

static uint8_t can_steal(const Gate *candidate, const Gate *current)
{
    if (candidate->held != current->held)
        return !candidate->held;
    return candidate->env < current->env;
}

static uint8_t drum_key(uint8_t note)
{
    switch (note % 12u) {
    case 0:
    case 11:
        return KICK;
    case 1:
    case 2:
        return SNARE;
    case 3:
    case 4:
        return CLOSED_HAT;
    case 5:
        return LOW_TOM;
    case 6:
    case 7:
        return HIGH_TOM;
    case 8:
    case 9:
        return OPEN_HAT;
    default:
        return CRASH;
    }
}

static void drum_hit(uint8_t drum, uint8_t velocity, uint8_t source)
{
    unsigned kind = project.variant[LIME];
    if (kind == 1 && drum == KICK)
        flam = (uint32_t)(RATE * 7.5f / project.tempo);
    if (kind == 2)
        drum = drum % 2 ? LOW_TOM : HIGH_TOM;
    float dyn = project.expression[LIME] * .01f;
    if (source == LOOP && !project.loop[LIME].count)
        velocity = velocity * project.backing / 100;
    if (!velocity)
        return;
    drum_attack = 0;
    kit.gate = attack(36 + drum * 5, velocity, 1);
    kit.pitch = frequency(kit.gate.key) / RATE;
    reset_oscillator(&kit.osc);
    last_note[LIME] = drum;
    if (drum == CLOSED_HAT)
        drums[OPEN_HAT].envelope *= 0.17f;
    drums[drum] = (Drum){(velocity * (1.0f / 127.0f)) * (1 - dyn + dyn * velocity / 127.0f), 0.0f, source};
    uint8_t limb = drum == KICK ? 2 : drum == SNARE || drum == LOW_TOM ? 0 : 1;
    drum_attacks[limb] = attacks[LIME] = PERFORMANCE_SAMPLES;
}

static void show_note(uint8_t part) { attacks[part] = PERFORMANCE_SAMPLES; }

static void part_on(uint8_t part, uint8_t key, uint8_t velocity, uint8_t source)
{
    if (!velocity)
        return;
    show_note(part);
    last_note[part] = key;
    if (part == LIME) {
        drum_hit(drum_key(key), velocity, source);
        return;
    }
    Voice *v = part == RUBY    ? guitar[source]
               : part == AMBER ? keytar[source]
               : part == AZURE ? &bass[source]
                               : &sax[source];
    int count = part == AMBER ? 3 : part == RUBY ? 2 : 1;
    Voice *slot = v;
    for (int i = 0; i < count; i++) {
        if (v[i].gate.key == key && sounding(&v[i].gate)) {
            slot = v + i;
            break;
        }
        if (can_steal(&v[i].gate, &slot->gate))
            slot = v + i;
    }
    int pitch = key;
    if (part == RUBY && key > 48 && project.variant[0] != 1)
        pitch -= 12;
    if (part == AZURE && key > 51)
        pitch -= 12;
    if (part == VIOLET && project.variant[4] == 1)
        pitch += 7;
    slot->target = frequency(pitch) / RATE;
    int glide = count == 1 && slot->gate.held;
    if (!glide)
        slot->pitch = slot->target;
    slot->gate = attack(key, velocity, glide ? slot->gate.env : 0);
    slot->stage = 0;
    slot->attack = 1;
    slot->filter = 0;
    reset_oscillator(&slot->osc);
}

static void key_off(Gate *v, uint8_t key)
{
    if (v->key == key)
        v->held = 0;
}

static void part_off(uint8_t part, uint8_t key, uint8_t source)
{
    switch (part) {
    case RUBY:
        for (uint8_t i = 0; i < GUITARS; ++i)
            key_off(&guitar[source][i].gate, key);
        break;
    case AZURE:
        key_off(&bass[source].gate, key);
        break;
    case AMBER:
        for (uint8_t i = 0; i < KEYTARS; ++i)
            key_off(&keytar[source][i].gate, key);
        break;
    case VIOLET:
        key_off(&sax[source].gate, key);
        break;
    }
}

static void release_part(uint8_t part, uint8_t source)
{
    switch (part) {
    case RUBY:
        for (uint8_t i = 0; i < GUITARS; ++i)
            guitar[source][i].gate.held = 0;
        break;
    case AZURE:
        bass[source].gate.held = 0;
        break;
    case AMBER:
        for (uint8_t i = 0; i < KEYTARS; ++i)
            keytar[source][i].gate.held = 0;
        break;
    case VIOLET:
        sax[source].gate.held = 0;
        break;
    case LIME:
        for (uint8_t i = 0; i < DRUMS; ++i)
            if (drums[i].source == source)
                drums[i].envelope = 0;
        break;
    }
}

static void drum_sample(float tone, float *l, float *r)
{
    static const float hz[DRUMS] = {48, 170, 0, 0, 103, 158, 0};
    static const float decay[DRUMS] = {0.99929f, 0.99912f, 0.9964f, 0.99936f, 0.99948f, 0.99929f, 0.99979f};
    float n = noise();
    noise_low += 0.18f * (n - noise_low);
    for (uint8_t i = 0; i < DRUMS; ++i) {
        Drum *d = &drums[i];
        if (d->envelope < 0.0002f)
            continue;
        d->phase = advance(d->phase, (hz[i] * (.6f + project.character[2] * .008f) +
                                      d->envelope * (i == KICK ? 83.0f : 45.0f)) /
                                         RATE);
        float s = sine(d->phase), t = 0;
        if (i == KICK)
            t = 0.28f * s + 0.048f * n * d->envelope;
        else if (i == SNARE)
            t = 0.12f * s + (0.12f + 0.12f * tone) * n;
        else if (i == LOW_TOM || i == HIGH_TOM)
            t = 0.23f * s + 0.06f * noise_low;
        else
            t = (n - noise_low) * (i == CRASH ? 0.083f : 0.064f) * (0.9f + 0.6f * tone);
        if (project.variant[2] == 3)
            t = .65f * t + .1f * (s > 0 ? 1 : -1);
        t *= d->envelope;
        *l += t * (i == OPEN_HAT || i == HIGH_TOM ? 0.65f : 1.0f);
        *r += t * (i == CLOSED_HAT || i == LOW_TOM ? 0.65f : 1.0f);
        d->envelope *= decay[i];
    }
}

typedef struct {
    uint8_t note, hundredths;
} CueNote;
static const CueNote shift_score[] = {{51, 10}, {58, 12}, {64, 15}, {63, 10}, {75, 38}};
static uint8_t cue_kind, cue_index;
static uint32_t cue_age, cue_end, cue_at;
static float cue_phase, cue_inc, cue_noise;

static void start_cue(uint8_t kind)
{
    cue_kind = kind;
    cue_index = 0;
    cue_age = cue_end = cue_at = 0;
    cue_phase = 0.0f;
    cue_noise = 1.0f;
}

static float cue_sample(void)
{
    if (!cue_kind)
        return 0.0f;
    if (cue_kind == IMPACT_CUE) {
        if (cue_age++ >= 16000u) {
            cue_kind = 0;
            return 0.0f;
        }
        cue_noise *= 0.99968f;
        cue_phase = advance(cue_phase, (47.0f + cue_noise * 154.0f) / RATE);
        return cue_noise * (0.28f * sine(cue_phase) + 0.22f * noise());
    }
    if (cue_age == cue_end) {
        if (cue_index >= sizeof shift_score / sizeof shift_score[0]) {
            cue_kind = 0;
            return 0.0f;
        }
        CueNote next = shift_score[cue_index++];
        cue_at = cue_age;
        cue_end = cue_at + next.hundredths * 441u;
        cue_inc = frequency(next.note) / RATE;
        cue_phase = 0;
    }
    uint32_t age = cue_age++ - cue_at;
    uint32_t tail = cue_end - cue_age;
    float e = age < 140u ? age * (1.0f / 140.0f) : tail < 1120u ? tail * (1.0f / 1120.0f) : 1.0f;
    cue_phase = advance(cue_phase, cue_inc);
    return e * (0.19f * sine(cue_phase) + 0.085f * sine(cue_phase * 2.0f) + 0.054f * sine(cue_phase * 4.0f));
}

typedef struct {
    float pitch, pan, level, tone, attack, decay, sustain, release, drive, expr, body, mod;
} Strip;
static Strip mix[5];
static float phases[5], mix_level[5], mix_tone[5], target_level[5];
static int16_t room[8192];
static uint32_t room_at;
static float chorus;

static uint8_t overdrive;
static void parameters(int frames)
{
    for (int i = 0; i < 5; i++) {
        Strip *c = &mix[i];
        uint8_t *l = project.lfo[i], *e = project.env[i];
        phases[i] = advance(phases[i], frames * (.15f + .12f * l[0]) / RATE);
        float f = phases[i], m = (l[2] == 0   ? sine(f)
                                  : l[2] == 1 ? 2 * f - 1
                                  : l[2] == 2 ? (f < .5f ? -1 : 1)
                                              : (f < .5f ? 4 * f - 1 : 3 - 4 * f)) *
                                 l[1] * .01f;
        c->pitch = 1 + (l[3] == 0 ? .04f * m : 0);
        c->pan = project.pan[i] * .01f;
        if (l[3] == 3)
            c->pan = .5f + .5f * m;
        c->tone = mix_tone[i] * (l[3] == 2 ? .6f + .4f * m : 1);
        c->level = l[3] == 1 ? 1 - .005f * l[1] + .5f * m : 1;
        c->attack = 1 / (24.f + 3.f * e[0] * e[0]);
        c->decay = 1 / (160.f + 4.f * e[1] * e[1]);
        c->release = 1 - 1 / (75.f + 2.f * e[3] * e[3]);
        c->sustain = e[2] * .01f;
        c->drive = 1 + project.drive[i] * .022f;
        c->expr = project.expression[i] * .01f;
        c->body = project.character[i] * .01f;
        c->mod = overdrive && project.boost ? .16f : 0;
    }
}
static float voice_sample(Voice *v, int p, float bend)
{
    Gate *g = &v->gate;
    if (!sounding(g))
        return 0;
    Strip *c = &mix[p];
    int k = project.variant[p];
    if (!g->held)
        g->env *= c->release;
    else if (!v->stage) {
        g->env += c->attack * (p == 3 && k == 2 ? .025f : 1);
        if (g->env >= 1) {
            g->env = 1;
            v->stage = 1;
        }
    } else
        g->env += c->decay * (c->sustain - g->env);
    v->pitch += (v->target - v->pitch) * (p == 1 && k == 3 ? .00024f : .015f) * (1 - .9f * c->expr);
    float step = v->pitch * bend * c->pitch;
    float raw = engine_sample(&v->osc, project.engine[p], p, step, c->tone, v->attack, electric_key,
                              PCM_LENGTH, step * 16);
    float a = v->osc.phase, b = sine(a), z = v->attack;
    v->attack *= p == 0 && k == 2 ? .99948f : .99987f;
    float x = raw * .74f + c->mod * sine(2 * a);
    switch (p) {
    case RUBY:
        v->filter = advance(v->filter, step * 1.4983f);
        x += k == 0   ? .48f * sine(v->filter)
             : k == 1 ? .36f * b + .16f * sine(a * 3)
             : k == 2 ? .25f * b
                      : .31f * b * z;
        x += z * c->body * .17f * sine(a * 4);
        x *= k == 2 ? z : 1 - c->expr * (1 - z);
        x = clip(x * (k == 3 ? .85f : 2.1f));
        break;
    case AZURE:
        x += .55f * b + (k == 0   ? .18f * sine(a * 3) * z
                         : k == 1 ? .52f * noise() * z * z
                         : k == 2 ? .45f * (2 * a - 1)
                                  : .16f * sine(a * 2));
        x += .18f * c->body * z * sine(5 * a);
        break;
    case AMBER:
        v->filter += (.04f + .47f * c->tone) * (x - v->filter);
        x += k == 0   ? .33f * b
             : k == 1 ? .27f * (sine(2 * a) + sine(3 * a))
             : k == 2 ? .46f * sine(a + .01f * z)
                      : .45f * (2 * a - 1);
        x += c->expr * .67f * (x - v->filter) + .19f * c->body * sine(a * 2);
        break;
    default:
        x += .42f * b + c->body * .11f * noise() * z + .23f * c->expr * sine(5 * a);
        x += k == 0   ? .24f * sine(a * 2)
             : k == 1 ? .25f * sine(a * 3)
             : k == 2 ? .29f * sine(1 + a + .2f * sine(3 * a))
                      : .26f * (2 * a - 1);
        break;
    }
    return x * g->env * g->velocity;
}
static void audio_mix(int32_t *out)
{
    if (flam && !--flam && project.variant[LIME] == 1) {
        drums[KICK].envelope = .74f;
        drums[KICK].phase = 0;
        attacks[LIME] = drum_attacks[2] = PERFORMANCE_SAMPLES;
    }
    float dl = 0, dr = 0;
    drum_sample(mix[2].tone, &dl, &dr);
    if (drum_attack < 1)
        drum_attack += mix[2].attack * 6;
    float bus[5] = {0, 0, (dl + dr) * 2.8f, 0, 0};
    if (kit.gate.env > .001f) {
        float step = kit.pitch * mix[2].pitch;
        bus[2] += .51f * kit.gate.velocity * kit.gate.env *
                  engine_sample(&kit.osc, project.engine[2], 2, step, mix[2].tone, kit.gate.env, kick_pcm,
                                DRUM_LENGTH, .091f);
        kit.gate.env *= .9991f + project.env[2][3] * .000004f + project.env[2][1] * .000004f;
    }
    bus[2] *= drum_attack * (.6f + .4f * mix[2].sustain);
    for (int s = 0; s < 2; s++) {
        float bend = s ? 1 : wheel;
        for (int k = 0; k < 2; k++)
            bus[0] += voice_sample(&guitar[s][k], 0, bend);
        bus[1] += voice_sample(&bass[s], 1, bend);
        for (int k = 0; k < 3; k++)
            bus[3] += voice_sample(&keytar[s][k], 3, bend);
        bus[4] += voice_sample(&sax[s], 4, bend);
    }
    float left = cue_sample(), right = left;
    for (int p = 0; p < 5; p++) {
        Strip *c = &mix[p];
        mix_level[p] += .003f * (target_level[p] - mix_level[p]);
        float x = clip(bus[p] * c->drive * .64f) * mix_level[p] * c->level * (p == 3 ? .24f : .34f);
        left += x * (1 - .69f * c->pan);
        right += x * (.31f + .69f * c->pan);
    }
    unsigned i = room_at++;
    uint8_t *fx = project.fx;
    chorus = advance(chorus, .57f / RATE);
    float echo = room[(i - 7319) % 8192] * (1.f / 32768), early = room[(i - 1301) % 8192] * (1.f / 32768);
    float doubler = room[(i - 480 - (int)(130 * sine(chorus))) % 8192] * (1.f / 32768);
    float feed = .31f + .09f * project.fx_type;
    if (project.fx_type == 1)
        early += .46f * room[(i - 3187) % 8192] * (1.f / 32768);
    if (project.fx_type == 2)
        echo = clip(echo * 1.52f);
    if (project.fx_type == 3)
        early += .55f * room[(i - 4643) % 8192] * (1.f / 32768);
    room[i % 8192] = (int16_t)(32767 * clip((left + right) * .43f + echo * feed + early * .24f));
    float wet = early * fx[0] * .009f + echo * fx[1] * .009f, wide = doubler * fx[2] * .006f;
    float drive = 1 + fx[3] * .024f;
    out[0] += (int32_t)(30000 * clip((left + wet + wide) * drive * gain_cc));
    out[1] += (int32_t)(30000 * clip((right + wet * .84f - wide) * drive * gain_cc));
}
#endif
