/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOMENICA_MUSIC_H
#define DOMENICA_MUSIC_H
#define POLYPHONY 10
#define ECHO_SIZE 16384u
enum { MUTE_ALL = 250, STOP_TRACK, STOP_KEY, PLAY_NOTE, GLIDE_NOTE };
typedef struct {
    uint8_t kind, key, side, engine, pitch, velocity, ticks;
} Trigger;
typedef struct {
    float phase, second, rate, target, amplitude, level, attack, decay, release, sustain, transient, color;
    uint32_t gate, age;
    uint8_t stage, key, side, engine;
} Voice;
static Voice voices[POLYPHONY];
static Trigger triggers[128];
static volatile uint32_t produced, consumed;
static int16_t echo[ECHO_SIZE];
static uint32_t head, echo_age;
static float lfo_phase, filter[2];
static void music_event(Trigger t)
{
    uint32_t at = produced;
    /* Leave room for key releases when a dense loop lands on one tick. */
    if (at - consumed >= (t.kind > STOP_KEY ? 96 : 128))
        return;
    triggers[at % 128] = t;
    __asm__ volatile("" ::: "memory");
    produced = at + 1;
}
static float frequency(unsigned pitch)
{
    static const float octave[] = {16.352f, 17.324f, 18.354f, 19.445f, 20.602f, 21.827f,
                                   23.125f, 24.5f,   25.957f, 27.5f,   29.135f, 30.868f};
    return octave[pitch % 12] * (1u << (pitch / 12)) * (0.5f / RATE);
}
static void start_voice(Trigger t)
{
    Voice *v = &voices[0];
    for (int i = 0; i < POLYPHONY; i++) {
        Voice *p = &voices[i];
        if (t.kind <= STOP_KEY) {
            if (p->stage && (t.kind == MUTE_ALL || (t.kind == STOP_KEY && p->key == t.key) ||
                             (t.kind == STOP_TRACK && p->key == 240 + t.side))) {
                p->stage = t.kind == MUTE_ALL && settings.mode == MATCH ? 0 : 3;
                if (t.kind != STOP_KEY)
                    p->release = 0.005f;
            }
            continue;
        }
        if (t.kind == GLIDE_NOTE && p->stage && p->key < 27 && p->side == t.side && p->engine == t.engine) {
            p->key = t.key;
            p->target = frequency(t.pitch);
            p->stage = 1;
            p->gate = 0;
            return;
        }
        if (!p->stage) {
            v = p;
            continue;
        }
        if (!v->stage)
            continue;
        if ((p->stage == 3 && v->stage != 3) || ((p->stage == 3) == (v->stage == 3) && p->age > v->age))
            v = p;
    }
    if (t.kind == MUTE_ALL) {
        echo_age = 0;
        filter[0] = filter[1] = 0;
    }
    if (t.kind <= STOP_KEY)
        return;
    float rate = frequency(t.pitch);
    const uint8_t *e = settings.env;
    *v = (Voice){.rate = rate,
                 .target = rate,
                 .amplitude = t.velocity * 0.00176f,
                 .stage = 1,
                 .key = t.key,
                 .side = t.side,
                 .engine = t.engine,
                 .gate = t.ticks * (110250u / settings.bpm),
                 .attack = 1.0f / (38 + 4 * e[0] * e[0]),
                 .decay = 1.0f / (160 + 6 * e[1] * e[1]),
                 .sustain = e[2] * 0.01f,
                 .release = 1.0f / (160 + 9 * e[3] * e[3]),
                 .transient = 1,
                 .color = 1};
}
static float timbre(Voice *v, float n, float mod)
{
    static const float tails[] = {.9996f,  .9997f, .9996f, .9998f, .9996f,  .99987f, .99993f,
                                  .9997f,  .9996f, .9995f, .9994f, .9998f,  .99967f, .99934f,
                                  .99925f, .9993f, .998f,  .9985f, .99985f, .9994f};
    float rate = v->rate * mod;
    float a = v->phase + rate;
    v->phase = a >= 1 ? a - 1 : a;
    float z = v->transient;
    v->transient *= tails[v->engine];
    float b = sine(a);
    switch (v->engine) {
    case 0:
        return limit(1.55f * b + .61f * sine(a * 2) + (.31f + z * .44f) * sine(a * 3)) + .06f * n * z;
    case 1:
        return .86f * step(&v->second, rate * (.5f - .045f * z)) + .26f * b + .21f * sine(2 * a);
    case 2:
        return .97f * step(&v->second, rate * .25f) + .29f * sine(v->second * 2) + .08f * b;
    case 3:
        return .53f * b + .44f * step(&v->second, rate * .993f) + .26f * sine(v->second * 3) +
               .21f * sine(a * 2);
    case 4:
        return .76f * b + .3f * sine(2 * a) + .27f * sine(3 * a) + .19f * sine(4 * a) + z * n * .09f;
    case 5:
        return sine(1 + a + .29f * z * sine(a * 2)) * v->color;
    case 6:
        return (.89f * b + .35f * z * step(&v->second, rate * 3.97f)) * v->color *
               (.86f + .14f * sine(v->age * .000126f));
    case 7:
        return ((a + v->second - 1) * .84f + .42f * b + .24f * step(&v->second, rate * 1.006f)) * (1 - z);
    case 8:
        return (.55f * b + .42f * step(&v->second, rate * 1.009f) + .19f * sine(3 * a) +
                .13f * sine(v->second * 5) + .028f * n) *
               (1 - z);
    case 9:
        return limit(2.1f * step(&v->second, rate * (.985f + .022f * n)) + .73f * sine(3 * a) +
                     .28f * sine(5 * a));
    case 10:
        return .63f * step(&v->second, rate * (4 + .08f * n + .1f * sine(v->age * .00018f))) + .06f * n;
    case 11:
        return (.63f * b + .29f * step(&v->second, rate * .98f) + .35f * sine(a * (z > .43f ? 4 : 2)) +
                .12f * n * z) *
               (.75f + .25f * sine(v->age * .000091f));
    case 12:
        return z * (1.55f * step(&v->second, rate * (.18f + .53f * z * z)) + .19f * n * z);
    case 13:
        return z * (.89f * n + .73f * step(&v->second, rate * .66f));
    case 14:
        return ((v->age < 320 || (v->age > 520 && v->age < 850) || (v->age > 1010 && v->age < 1330)) ? 1.08f
                                                                                                     : .36f) *
               z * (n + .42f * b);
    case 15:
        return z * (1.22f * step(&v->second, rate * .34f) + .7f * n * z);
    case 16:
        return z * (.81f * step(&v->second, rate * 4.31f) + .55f * sine(7 * a) + .45f * n);
    case 17:
        return z * (.59f * b + .83f * n) * (.6f + .4f * sine(.0007f * v->age));
    case 18:
        return z * (.61f * sine(a * 3) + .38f * step(&v->second, rate * 7.14f) + .36f * n * z * z * z);
    default:
        return z * (1.15f * step(&v->second, rate * (.44f + .55f * z)) + .57f * n * z);
    }
}
static void music_block(void)
{
    while (consumed != produced) {
        uint32_t i = consumed;
        __asm__ volatile("" ::: "memory");
        Trigger t = triggers[i % 128];
        __asm__ volatile("" ::: "memory");
        consumed = i + 1;
        start_voice(t);
    }
}
static void music_mix(float *left, float *right, float n)
{
    float bus[2] = {0, 0};
    const uint8_t *l = settings.lfo;
    float mod = step(&lfo_phase, (.1f + .12f * l[0]) / RATE);
    if (l[2] == 1)
        mod = lfo_phase * 2 - 1;
    if (l[2] == 2)
        mod = lfo_phase < .5f ? -1 : 1;
    if (l[2] == 3)
        mod = 1 - 4 * (lfo_phase < .5f ? .5f - lfo_phase : lfo_phase - .5f);
    mod *= l[1] * .01f;
    for (int i = 0; i < POLYPHONY; i++) {
        Voice *v = &voices[i];
        if (!v->stage)
            continue;
        if (v->gate && !--v->gate)
            v->stage = 3;
        if (v->stage == 1) {
            v->level += v->attack;
            if (v->level >= 1) {
                v->level = 1;
                v->stage = 2;
            }
        } else if (v->stage == 2)
            v->level += (v->sustain - v->level) * v->decay;
        else if ((v->level -= v->release) <= 0) {
            v->stage = 0;
            continue;
        }
        v->age++;
        v->rate += (v->target - v->rate) * .00091f;
        v->color *= .999978f;
        bus[v->side] += timbre(v, n, l[3] == 0 ? 1 + .045f * mod : 1) * v->amplitude * v->level;
        if (v->engine >= 12 && v->transient < .0005f)
            v->stage = 0;
    }
    float tone = (100 - settings.radio) * .0093f + .032f;
    if (l[3] == 2)
        tone *= .58f + .42f * mod;
    for (int s = 0; s < 2; s++) {
        float x = bus[s] * settings.volume[s] * .012f;
        if (l[3] == 1)
            x *= 1 - .5f * l[1] * .01f + .5f * mod;
        x = limit(x * (1 + settings.drive * .037f));
        filter[s] += tone * (x - filter[s]);
        bus[s] = filter[s];
    }
    unsigned interval = 661500u / settings.bpm;
    float reflected = echo_age >= interval ? echo[(head - interval) % ECHO_SIZE] * (1.0f / 32768) : 0;
    if (echo_age < ECHO_SIZE)
        echo_age++;
    echo[head++ % ECHO_SIZE] = (int16_t)(32767 * limit(.5f * (bus[0] + bus[1]) + .37f * reflected));
    float pan = l[3] == 3 ? .65f * mod : 0;
    *left += (bus[0] + .67f * bus[1]) * (1 - pan) + reflected * settings.delay * .007f;
    *right += (bus[1] + .67f * bus[0]) * (1 + pan) + reflected * settings.delay * .009f;
}
static void music_reset(void)
{
    for (int i = 0; i < POLYPHONY; i++)
        voices[i].stage = 0;
    for (unsigned i = 0; i < ECHO_SIZE; i++)
        echo[i] = 0;
    head = echo_age = produced = consumed = 0;
    filter[0] = filter[1] = lfo_phase = 0;
}
#endif
