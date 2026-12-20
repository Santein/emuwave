/* SPDX-License-Identifier: GPL-3.0-only */
/* CONTINUE?: a chiptune game played with the keys, for fm1-dock, made for Emuwave.
 *
 * The screen is the instrument and the level is the song. A hero runs a level of thirty-two columns (two bars of
 * sixteenths) round and round. A key sounds at once and leaves a block where the hero is; next lap the hero lands on
 * it and it sounds again. Four heroes run together, and they are the four channels of an old console: two pulses, a
 * mole under the ground (the stepped triangle, the bass) and a robot (the noise, the drums). You drive one of them.
 *
 * Bugs come to eat the music. The first bite moves a block to a near note the level already uses, the second eats it;
 * playing that note (in any octave, its keys blink) squashes the bug and mends the block. Notes and squashed bugs give
 * power, and power is timbre: a second voice, an echo, the echo an octave up. Stop playing and the bugs empty the
 * level: CONTINUE? counts down from nine while the song winds down. A key brings all of it back at once.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   SELECT the hero     ALGORITHM its suit (its sound)      PRESETS the world, 1-1 to 1-4 (from the next lap)
 *   KNOB1 GRAVITY       KNOB2 DANGER (the bugs)             KNOB3 SPEED       KNOB4 GLITCH (a badly seated cartridge)
 *   PLAY  start, pause; on the title, the last game         REC   whether the keys leave blocks
 *   SCL   the world upside down: the tune inverted          ARP   the heroes turn round: the tune backwards
 *   GLO   the STAR: twice as fast for four bars, bugs die   SEQ   the SWARM: the level eaten now
 *   EDIT  the BOMB: this hero's blocks go                   SAVE  the four worlds and the suits
 *   FX    mends everything the bugs have done
 * MIDI: notes, the pitch wheel, CC 1 vibrato, CC 7 volume, CC 64 sustain, PC the world; clock, start and stop.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"

#define SR 44100.0f
#define BLK 32u
#define TICK_BLKS 23u                           /* 23 x 32 samples: 59.9 ticks a second, a television's frames */
#define COLS 32
#define FI static inline __attribute__((always_inline))
#define FLUSH(x) do { if ((x) < 1e-15f && (x) > -1e-15f) (x) = 0.0f; } while (0)

static const hb_host_t *H;

/* ------------------------------------------------------------------------------------------------ the level */
enum { H_A, H_B, H_MOLE, H_BOT, NH };
#define NW 4
#define MAXLEN 16u
typedef struct { uint8_t n[4], len, hp, pad[2]; } cell_t;    /* notes as they sound the right way up, 0 none */
typedef struct { cell_t c[NH][COLS]; } world_t;
typedef struct { world_t w[NW]; uint8_t suit[NH]; } game_t;
static game_t G, S;                             /* the live level, and all that was ever written in it */
static game_t last;                             /* the game before: PLAY on the title */
static uint32_t have_last;
typedef struct { uint8_t grav, danger, speed, glitch, hero, oct, pad[2]; uint32_t hi; } set_t;
static struct { uint32_t magic; set_t s; } set;
#define P set.s
#define SET_MAGIC 0x31544E43u                   /* "CNT1" */
#define BANK_MAGIC 0x32544E43u
static struct { uint32_t magic; game_t g; } bank;

enum { ST_TITLE, ST_RUN, ST_PAUSE, ST_CONT, ST_OVER };
static volatile uint32_t state;
static uint32_t world, want_world, rec_on = 1, flip, flip_s[NH];
static int32_t col, dir = 1;
static float sf;                                /* how far into the step, 0..1 */
static uint32_t step_cnt, steps, idle, star, swarm;
static uint32_t score, combo;
static float energy;
static uint32_t st_t;                           /* ticks in CONT and OVER */
static int32_t cc_col;
static volatile uint32_t hit_t[NH];             /* bumped at each note: the screen's bounce */
static volatile uint8_t hit_c[NH];

/* ------------------------------------------------------------------------------------------------ small maths */
typedef union { float f; int32_t i; } fu_t;
FI float fexp2(float x)
{
    int32_t ip;
    float fr;
    fu_t u;
    if (x < -30.0f) return 0.0f;
    if (x > 30.0f) x = 30.0f;
    ip = (int32_t)x;
    if ((float)ip > x) ip--;
    fr = x - (float)ip;
    u.f = 1.0f + fr * (0.6931472f + fr * (0.2402265f + fr * (0.0555041f + fr * 0.0096181f)));
    u.i += ip << 23;
    return u.f;
}
FI float note_hz(float n) { return 440.0f * fexp2((n - 69.0f) * (1.0f / 12.0f)); }
FI float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
static uint32_t rs = 0x1985u;
static uint32_t rnd(void) { rs ^= rs << 13; rs ^= rs >> 17; rs ^= rs << 5; return rs; }
FI float rndf(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }
FI float fsin1(float t)
{
    float x = t < 0.25f ? t * 4.0f : t < 0.75f ? 2.0f - t * 4.0f : t * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * (x < 0.0f ? -x : x) * (x < 0.0f ? -x : x));
}

/* ------------------------------------------------------------------------------------------------ the voices */
typedef struct { uint16_t inc16; float inc, vol; } ech_t;
typedef struct {
    uint8_t n[4], cnt, on, live, suit;
    int32_t gate;                               /* steps left; < 0: until let go */
    uint32_t age, rel;
    float last, inc, duty, vol, ph, amp;        /* the main oscillator */
    float ainc, aduty, avol, aph, aamp;         /* the second: detune, echo, sound effects */
} voice_t;
static voice_t V[NH];
static ech_t ech[2][64];
static uint32_t tick_n, tick_blk;
static float tri_tab[33], saw_tab[33];   /* the running sums of 32-step, 4-bit waves */
static const float *mole_tab = tri_tab;
static struct { float ph, inc, f1, k, vol, dec, amp; } kd;             /* the drum on the triangle */
static struct { uint32_t lfsr, shrt; float ph, rate, rmul, vol, dec, amp; } nz = {1u, 0u, 0, 0, 1, 0, 0, 0};
enum { FX_NONE, FX_STOMP, FX_BITE, FX_POWER, FX_COUNT, FX_PAUSE, FX_STAR, FX_FLIP, FX_EAT };
static uint32_t fx_type, fx_age, fx_note = 72;
static float bend, modw, chvol = 1.0f;
static uint32_t ped;

static void sfx(uint32_t t) { if (fx_type == FX_POWER && t == FX_BITE) return; fx_type = t; fx_age = 0; }
static void trig(uint32_t h, const uint8_t *n, int32_t gate, uint32_t live)
{
    voice_t *v = &V[h];
    uint32_t i, c = 0;
    for (i = 0; i < 4u; i++) if (n[i]) v->n[c++] = n[i];
    v->cnt = (uint8_t)c;
    for (; c < 4u; c++) v->n[c] = 0;
    v->gate = gate;
    v->live = (uint8_t)live;
    v->on = v->cnt ? 1u : 0u;
    v->age = 0;
    v->rel = 0;
}

/* the drums, by pitch class: noise from r0 falling by rm a tick, and the triangle from f0 to f1 */
typedef struct { float rate, rmul, vol, dec; uint8_t shrt; float f0, f1, kvol, kdec; } drum_t;
static const drum_t DRUM[12] = {
    {0.10f, 0.60f, 0.45f, 0.40f, 0,  190.0f, 48.0f, 1.00f, 0.84f},      /* C   kick */
    {0.20f, 0.60f, 0.40f, 0.45f, 0,  110.0f, 36.0f, 1.00f, 0.92f},      /* C#  the big kick */
    {0.62f, 0.94f, 0.85f, 0.80f, 0,  230.0f, 120.0f, 0.55f, 0.55f},     /* D   snare */
    {0.90f, 0.97f, 0.75f, 0.70f, 0,  0.0f, 0.0f, 0.0f, 0.0f},           /* D#  clap */
    {3.00f, 1.00f, 0.42f, 0.50f, 0,  0.0f, 0.0f, 0.0f, 0.0f},           /* E   hat */
    {3.00f, 1.00f, 0.40f, 0.87f, 0,  0.0f, 0.0f, 0.0f, 0.0f},           /* F   open hat */
    {0.80f, 1.00f, 0.50f, 0.75f, 1,  0.0f, 0.0f, 0.0f, 0.0f},           /* F#  metal */
    {0.30f, 0.80f, 0.15f, 0.60f, 0,  330.0f, 165.0f, 0.95f, 0.88f},     /* G   high tom */
    {0.30f, 0.80f, 0.15f, 0.60f, 0,  250.0f, 125.0f, 0.95f, 0.88f},     /* G#  middle tom */
    {0.30f, 0.80f, 0.15f, 0.60f, 0,  180.0f, 90.0f, 0.95f, 0.88f},      /* A   low tom */
    {0.04f, 1.14f, 0.60f, 0.90f, 1,  900.0f, 60.0f, 0.70f, 0.86f},      /* A#  zap */
    {1.60f, 0.99f, 0.65f, 0.955f, 0, 0.0f, 0.0f, 0.0f, 0.0f},           /* B   crash */
};
static void drum(uint32_t pc, uint32_t kit, float vel)
{
    const drum_t *d = &DRUM[pc % 12u];
    float nd = d->dec, kdc = d->kdec, rm = 1.0f;
    if (kit == 2u) { nd = 1.0f - (1.0f - nd) * 0.5f; kdc = 1.0f - (1.0f - kdc) * 0.55f; rm = 0.7f; }
    if (kit == 3u) { nd *= 0.8f; kdc *= 0.85f; rm = 1.5f; }
    if (d->vol * vel > 0.1f && d->vol * vel >= nz.vol * 0.5f) {
        nz.rate = d->rate * rm;
        nz.rmul = d->rmul;
        nz.vol = d->vol * vel;
        nz.dec = nd;
        nz.shrt = d->shrt || kit == 1u;
        if (nz.shrt) nz.lfsr = 1u;
    }
    if (d->kvol > 0.0f) {
        float k = kit == 3u ? 1.6f : kit == 2u ? 0.85f : 1.0f;
        kd.inc = d->f0 * k / SR;
        kd.f1 = d->f1 * k / SR;
        kd.vol = d->kvol * vel;
        kd.dec = kdc;
        kd.ph = 0.0f;
    }
}

/* one television frame of a melodic voice: its suit decides the duty, the arpeggio, the level (sixteen of them) */
static void voice_tick(uint32_t h)
{
    voice_t *v = &V[h];
    uint32_t a = v->age, lvl = (uint32_t)energy, i;
    float n, vol = 1.0f, duty = 0.25f, vib = 0.0f, t, g = ((float)P.grav - 50.0f) * 0.02f;
    if (!v->cnt) { v->vol = 0.0f; v->avol = 0.0f; goto echo; }
    i = v->cnt > 1u ? (a / (h == H_MOLE ? 4u : 2u)) % v->cnt : 0u;
    n = (float)v->n[i] + bend;
    if (P.glitch > 55u && rndf() < (float)(P.glitch - 55u) * 0.004f) n += (rnd() & 1u) ? 12.0f : -7.0f;
    t = (float)a;
    if (h != H_MOLE) {
        switch (v->suit) {
        case 0:                                 /* KNIGHT: a lead, thin then full, its vibrato late */
            duty = a < 3u ? 0.125f : 0.25f;
            vol = a < 2u ? 1.0f : 0.80f - (t < 60.0f ? t : 60.0f) * 0.004f;
            vib = t > 18.0f ? 0.22f : 0.0f;
            break;
        case 1:                                 /* COIN: a flick an octave up, then it rings away */
            duty = 0.5f;
            if (a < 2u) n += 12.0f;
            vol = 1.0f - t * 0.045f;
            if (vol < 0.0f) vol = 0.0f;
            break;
        case 2: {                               /* GHOST: the pulse never stands still */
            uint32_t k = (a / 5u) % 6u;
            duty = k < 4u ? 0.125f + 0.125f * (float)k : 0.625f - 0.125f * (float)(k - 1u);
            vol = a < 4u ? 0.4f + 0.12f * t : 0.85f;
            vib = 0.10f;
            break;
        }
        default:                                /* LASER: it falls into the note, and buzzes */
            duty = (a & 1u) ? 0.125f : 0.5f;
            if (a < 4u) n += 19.0f - 5.0f * t;
            vol = 0.95f - (t < 30.0f ? t : 30.0f) * 0.016f;
            break;
        }
    } else {
        mole_tab = tri_tab;
        switch (v->suit) {
        case 0: vol = 1.0f; break;              /* DIGGER: the round bass */
        case 1: if ((a / 5u) & 1u) n += 12.0f; break;       /* HOPPER: octaves */
        case 2: if (a < 4u) n += 24.0f - 6.0f * t; vol = t < 40.0f ? 1.0f - t * 0.02f : 0.2f; break;    /* DRUMMER */
        default: mole_tab = saw_tab; vol = 0.85f - (t < 30.0f ? t : 30.0f) * 0.012f; break;             /* POCKET */
        }
    }
    vib += modw * 0.6f;
    if (g > 0.06f) {                            /* heavy: the note falls, more the longer it lasts */
        float q = t * 0.05f;
        if (q > 2.0f) q = 2.0f;
        n -= (g - 0.06f) * 10.0f * q * q;
    } else if (g < -0.06f) {                    /* light: it floats up into place and sways */
        float q = -g - 0.06f;
        n -= q * 7.0f * fexp2(-t * 0.18f);
        vib += q * 0.7f;
    }
    if (vib > 0.0f) {
        float p = t * 0.095f;
        p -= (float)(int32_t)p;
        n += vib * fsin1(p);
    }
    if (!v->on) {
        float r = 1.0f - (float)v->rel * (h == H_MOLE ? 0.34f : 0.16f);
        vol = r > 0.0f ? vol * r : 0.0f;
        if (r <= 0.0f) v->cnt = 0;
        v->rel++;
    }
    vol = (float)(int32_t)(clampf(vol, 0.0f, 1.0f) * 15.0f + 0.5f) * (1.0f / 15.0f);   /* a console's sixteen levels */
    v->inc = note_hz(clampf(n, 12.0f, 118.0f)) / SR;
    v->duty = duty;
    v->vol = vol;
    v->age++;
echo:
    if (h >= 2u) return;
    ech[h][tick_n & 63u].inc = v->inc;
    ech[h][tick_n & 63u].vol = v->vol;
    v->aduty = duty;
    if (lvl == 0u || state != ST_RUN) v->avol = 0.0f;
    else if (lvl == 1u) { v->ainc = v->inc * 1.0065f; v->avol = v->vol * 0.65f; }
    else {                                      /* the echo: three steps late */
        uint32_t d = 2700u / (P.speed ? P.speed : 140u);
        const ech_t *e;
        if (d > 60u) d = 60u;
        e = &ech[h][(tick_n - d) & 63u];
        v->ainc = e->inc * (lvl >= 3u && e->inc < 0.1f ? 2.0f : 1.0f);
        v->avol = e->vol * 0.42f;
        v->aduty = 0.5f;
    }
}
static void fx_tick(void)                       /* a sound effect steals the second pulse's second voice */
{
    static const uint8_t STOMP[4] = {0, 7, 12, 19}, POW[6] = {0, 7, 12, 19, 24, 31}, STAR[8] = {0, 4, 7, 12, 16, 19, 24, 28};
    voice_t *v = &V[H_B];
    uint32_t a = fx_age++;
    float n = (float)fx_note, vol = 0.0f, d = 0.5f;
    switch (fx_type) {
    case FX_STOMP: if (a < 10u) { n += (float)STOMP[a < 8u ? a / 2u : 3u]; vol = 1.0f - 0.06f * (float)a; } break;
    case FX_BITE: if (a < 5u) { n = 52.0f - 4.0f * (float)a; vol = 0.5f; d = 0.125f; } break;
    case FX_EAT: if (a < 12u) { n = 60.0f - 2.5f * (float)a; vol = (a & 2u) ? 0.25f : 0.7f; d = 0.125f; } break;
    case FX_POWER: if (a < 18u) { n += (float)POW[a / 3u] - 12.0f; vol = 0.8f; d = 0.25f; } break;
    case FX_COUNT: if (a < 5u) { n = 84.0f; vol = 0.5f; } break;
    case FX_PAUSE: if (a < 14u) { n = (a / 3u) & 1u ? 79.0f : 84.0f; vol = 0.6f; } break;
    case FX_STAR: if (a < 24u) { n += (float)STAR[a / 3u] - 12.0f; vol = 0.9f; d = 0.125f; } break;
    case FX_FLIP: if (a < 12u) { n = (flip ? 60.0f : 84.0f) + (flip ? 2.0f : -2.0f) * (float)a; vol = 0.6f; } break;
    default: break;
    }
    if (vol <= 0.0f) { fx_type = FX_NONE; return; }
    while (n > 108.0f) n -= 12.0f;
    v->ainc = note_hz(n) / SR;
    v->avol = vol * 0.9f;
    v->aduty = d;
}

/* ------------------------------------------------------------------------------------------------ the oscillators */
FI float pulse(float *php, float inc, float rinc, float d)      /* a band-limited pulse without its DC */
{
    float ph = *php + inc, y, t;
    if (ph >= 1.0f) ph -= 1.0f;
    *php = ph;
    y = (ph < d ? 1.0f : -1.0f) - (2.0f * d - 1.0f);
    if (ph < inc) { t = ph * rinc - 1.0f; y -= t * t; }
    else if (ph > 1.0f - inc) { t = (ph - 1.0f) * rinc + 1.0f; y += t * t; }
    t = ph - d;
    if (t < 0.0f) t += 1.0f;
    if (t < inc) { t = t * rinc - 1.0f; y += t * t; }
    else if (t > 1.0f - inc) { t = (t - 1.0f) * rinc + 1.0f; y -= t * t; }
    return y;
}
FI float tabint(const float *tb, float p)
{
    float x = p * 32.0f;
    int32_t i = (int32_t)x;
    if (i > 31) i = 31;
    return tb[i] + (x - (float)i) * (tb[i + 1] - tb[i]);
}
FI float stepped(const float *tb, float *php, float inc, float rinc)    /* a 32-step wave, averaged over the sample */
{
    float p0 = *php, p1 = p0 + inc, y;
    if (p1 >= 1.0f) { p1 -= 1.0f; y = tb[32] - tabint(tb, p0) + tabint(tb, p1); }
    else y = tabint(tb, p1) - tabint(tb, p0);
    *php = p1;
    return y * rinc;
}
static void build_tab(float *t, uint32_t kind)
{
    uint32_t i;
    float s = 0.0f;
    for (i = 0; i < 32u; i++) {
        float v = kind == 0u ? (i < 16u ? 15.0f - 2.0f * (float)i + 0.0f : 2.0f * (float)(i - 16u) - 15.0f)
                             : 15.0f - 2.0f * (float)(i / 2u);
        t[i] = s;
        s += v * (1.0f / 15.0f) * (1.0f / 32.0f);
    }
    t[32] = s;
}

/* ------------------------------------------------------------------------------------------------ the game */
#define NBUG 8
typedef struct { uint8_t on, hero, c, st; int32_t t; float x; } bug_t;      /* st 0 walks, 1 bites, 2 squashed */
static bug_t bug[NBUG];
static uint32_t skip_c[NH];                     /* a block just left ahead of the hero: not again this lap */
static struct { uint8_t note, down; uint32_t t; } held[8];
static uint32_t nheld, blk_n, t_press;
static struct { uint32_t on, h, c, len, t; int32_t d; uint8_t n[4]; } rc;
static void start_run(void);

FI uint32_t empty(const cell_t *c) { return !(c->n[0] | c->n[1] | c->n[2] | c->n[3]); }
static uint32_t count_cells(const world_t *w)
{
    uint32_t h, c, n = 0;
    for (h = 0; h < NH; h++) for (c = 0; c < COLS; c++) n += !empty(&w->c[h][c]);
    return n;
}
static uint32_t count_hero(const world_t *w, uint32_t h)
{
    uint32_t c, n = 0;
    for (c = 0; c < COLS; c++) n += !empty(&w->c[h][c]);
    return n;
}
static uint32_t turned(uint32_t h, uint32_t n)  /* a note as it sounds now, and (the same thing) as it is written */
{
    int32_t v = (int32_t)n;
    if (!n || !flip || h == H_BOT) return n;
    v = (int32_t)flip_s[h] - v;
    while (v < 24) v += 12;
    while (v > 108) v -= 12;
    return (uint32_t)v;
}
static void set_flip(void)
{
    /* the axis: of the twelve mirrors, the one under which the level's notes fall best onto themselves, so a tune in C
     * major upside down is still in C major */
    uint32_t hist[12], h, c, i, s, best = 0, bs = 4;
    for (i = 0; i < 12u; i++) hist[i] = 0;
    for (h = 0; h < 3u; h++) for (c = 0; c < COLS; c++) for (i = 0; i < 4u; i++) {
        uint32_t n = S.w[world].c[h][c].n[i];
        if (n) hist[n % 12u]++;
    }
    for (s = 0; s < 12u; s++) {
        uint32_t v = 0;
        for (i = 0; i < 12u; i++) {
            uint32_t a = hist[i], b = hist[(s + 12u - i) % 12u];
            v += a < b ? a : b;
        }
        if (v > best) { best = v; bs = s; }
    }
    for (h = 0; h < 3u; h++) {
        uint32_t sum = 0, n = 0, mid;
        for (c = 0; c < COLS; c++) for (i = 0; i < 4u; i++) { uint32_t k = S.w[world].c[h][c].n[i]; if (k) { sum += k; n++; } }
        mid = n ? 2u * sum / n : h == H_MOLE ? 86u : 144u;
        while (mid % 12u != bs) mid++;
        if (n && mid > 2u * sum / n + 6u) mid -= 12u;
        flip_s[h] = mid;
    }
}
static void zap_cell(cell_t *c) { c->n[0] = c->n[1] = c->n[2] = c->n[3] = 0; c->len = 0; c->hp = 0; }
static void power(float d)
{
    uint32_t a = (uint32_t)energy;
    energy = clampf(energy + d, 0.0f, 3.99f);
    if ((uint32_t)energy > a) sfx(FX_POWER);
}
static void place(uint32_t h, uint32_t c, uint32_t len, const uint8_t *n)    /* a block, into the level and its copy */
{
    uint32_t i, k;
    cell_t q;
    for (k = 0; k < 4u; k++) q.n[k] = n[k] ? (uint8_t)turned(h, n[k]) : 0u;
    q.len = (uint8_t)len; q.hp = 2; q.pad[0] = q.pad[1] = 0;
    for (i = 0; i < len; i++) { zap_cell(&G.w[world].c[h][(c + i) & 31u]); zap_cell(&S.w[world].c[h][(c + i) & 31u]); }
    G.w[world].c[h][c & 31u] = q;
    S.w[world].c[h][c & 31u] = q;
}
static void rec_write(void) { place(rc.h, rc.d > 0 ? rc.c : (rc.c + 33u - rc.len) & 31u, rc.len, rc.n); }
static void mend(void)
{
    uint32_t i;
    G.w[world] = S.w[world];
    for (i = 0; i < NBUG; i++) if (bug[i].on) { bug[i].st = 2; bug[i].t = 12; }
}
static void stomp(uint32_t note)                /* the bug on this note's block, if there is one */
{
    uint32_t i, k;
    for (i = 0; i < NBUG; i++) {
        bug_t *b = &bug[i];
        const cell_t *s;
        if (!b->on || b->st == 2u) continue;
        s = &S.w[world].c[b->hero][b->c];
        for (k = 0; k < 4u; k++) if (s->n[k] && (turned(b->hero, s->n[k]) + 120u - note) % 12u == 0u) break;
        if (k == 4u) continue;
        b->st = 2; b->t = 12;
        G.w[world].c[b->hero][b->c] = *s;
        combo++;
        score += 100u * (combo > 9u ? 9u : combo);
        fx_note = 60u + note % 12u + 12u;
        sfx(FX_STOMP);
        power(0.35f);
    }
}
static void live_voice(uint32_t retrig)         /* what is held sounds: the newest key first, then the rest going up */
{
    uint8_t n[4] = {0, 0, 0, 0};
    uint32_t i, j, c = 0, from = nheld > 4u ? nheld - 4u : 0u;
    voice_t *v = &V[P.hero];
    if (!nheld) return;
    n[c++] = held[nheld - 1u].note;
    for (i = from; i + 1u < nheld; i++) n[c++] = held[i].note;
    for (i = 2; i < c; i++) {
        uint8_t x = n[i];
        for (j = i; j > 1u && n[j - 1u] > x; j--) n[j] = n[j - 1u];
        n[j] = x;
    }
    if (retrig) trig(P.hero, n, -1, 1);
    else { for (i = 0; i < 4u; i++) v->n[i] = n[i]; v->cnt = (uint8_t)c; }
}
static uint32_t played(uint32_t h, uint32_t note)      /* a key's note for this hero: the mole two octaves down */
{
    if (h == H_BOT) return 36u + note % 12u;
    if (h == H_MOLE) { note = note > 48u ? note - 24u : 24u + note % 12u; while (note > 67u) note -= 12u; }
    while (note < 24u) note += 12u;
    while (note > 108u) note -= 12u;
    return note;
}
static void note_on(uint32_t note, uint32_t vel)
{
    uint32_t h = P.hero, i, joined = nheld && blk_n - t_press < 90u, c;
    int32_t at;
    note = played(h, note);
    if (state == ST_TITLE || state == ST_OVER) start_run();
    else if (state == ST_CONT) {                /* all of it back at once, from the top */
        mend();
        col = dir > 0 ? 31 : 0;
        step_cnt = 0x7FFFFFFFu;
        state = ST_RUN;
        energy = energy < 1.0f ? 1.0f : energy;
        fx_note = 60u + note % 12u;
        sfx(FX_STAR);
        drum(11, 0, 0.9f);
        rc.on = 0;
        idle = 0; swarm = 0;
        goto sound;
    }
    idle = 0; swarm = 0;
    if (state == ST_RUN) {
        stomp(note);
        score += 10u;
        power(0.05f);
        at = sf < 0.5f ? col : col + dir;
        c = (uint32_t)(at + 32) & 31u;
        if (rec_on) {
            if (joined && rc.on && rc.h == h) { /* a chord: into the same block */
                for (i = 0; i < 4u; i++) if (!rc.n[i] || rc.n[i] == note) { rc.n[i] = (uint8_t)note; break; }
            } else {
                if (rc.on) rec_write();
                rc.on = 1; rc.h = h; rc.c = c; rc.len = 1; rc.t = steps; rc.d = dir;
                rc.n[0] = (uint8_t)note; rc.n[1] = rc.n[2] = rc.n[3] = 0;
                if (at != col) { skip_c[h] = c; rc.t = steps + 1u; }
            }
            rec_write();
        }
    }
sound:
    for (i = 0; i < nheld; i++) if (held[i].note == note) break;
    if (i == nheld) {
        if (nheld == 8u) { for (i = 1; i < 8u; i++) held[i - 1u] = held[i]; nheld = 7; }
        i = nheld++;
    }
    held[i].note = (uint8_t)note; held[i].down = 1; held[i].t = blk_n;
    hit_c[h] = 255; hit_t[h]++;
    if (h == H_BOT) drum(note % 12u, G.suit[H_BOT], 0.55f + (float)vel * 0.0036f);
    else {
        V[h].suit = G.suit[h];
        live_voice(!joined);
    }
    t_press = blk_n;
}
static void note_gone(uint32_t i)
{
    uint32_t k;
    for (k = i + 1u; k < nheld; k++) held[k - 1u] = held[k];
    nheld--;
    if (!nheld) {
        rc.on = 0;
        if (P.hero != H_BOT && V[P.hero].live) { V[P.hero].on = 0; V[P.hero].rel = 0; }
    } else if (P.hero != H_BOT) live_voice(0);
}
static void note_off(uint32_t note)
{
    uint32_t i, h = P.hero;
    note = played(h, note);
    for (i = 0; i < nheld; i++) if (held[i].note == note) {
        if (ped) held[i].down = 0;
        else note_gone(i);
        return;
    }
}
static void all_off(void)
{
    uint32_t h;
    nheld = 0; rc.on = 0;
    for (h = 0; h < NH; h++) { V[h].on = 0; V[h].rel = 0; }
}
static void clear_bugs(void) { uint32_t i; for (i = 0; i < NBUG; i++) bug[i].on = 0; }
static void start_run(void)                     /* a new game: empty levels, the first note makes the first block */
{
    uint32_t w, h, c;
    for (w = 0; w < NW; w++) for (h = 0; h < NH; h++) for (c = 0; c < COLS; c++) {
        zap_cell(&G.w[w].c[h][c]);
        zap_cell(&S.w[w].c[h][c]);
    }
    clear_bugs();
    score = 0; combo = 0; energy = 0.0f; idle = 0; swarm = 0; star = 0; flip = 0; dir = 1;
    world = want_world;
    col = 0; step_cnt = 0; sf = 0.0f;
    for (h = 0; h < NH; h++) skip_c[h] = 99;
    state = ST_RUN;
}

/* an original tune, for whoever presses PLAY before playing anything: hero, column, length, notes */
static const uint8_t DEMO[][7] = {
    {0, 0, 0, 2, 76, 0, 0}, {0, 0, 2, 2, 79, 0, 0}, {0, 0, 4, 3, 84, 0, 0}, {0, 0, 7, 1, 83, 0, 0},
    {0, 0, 8, 2, 81, 0, 0}, {0, 0, 10, 1, 84, 0, 0}, {0, 0, 11, 4, 88, 0, 0},
    {0, 0, 16, 2, 84, 0, 0}, {0, 0, 18, 2, 81, 0, 0}, {0, 0, 20, 2, 77, 0, 0}, {0, 0, 22, 2, 81, 0, 0},
    {0, 0, 24, 2, 79, 0, 0}, {0, 0, 26, 1, 81, 0, 0}, {0, 0, 27, 1, 83, 0, 0}, {0, 0, 28, 3, 86, 0, 0},
    {0, 1, 0, 2, 60, 64, 67}, {0, 1, 3, 2, 60, 64, 67}, {0, 1, 6, 2, 60, 64, 67},
    {0, 1, 8, 2, 57, 60, 64}, {0, 1, 11, 2, 57, 60, 64}, {0, 1, 14, 2, 57, 60, 64},
    {0, 1, 16, 2, 57, 60, 65}, {0, 1, 19, 2, 57, 60, 65}, {0, 1, 22, 2, 57, 60, 65},
    {0, 1, 24, 2, 59, 62, 67}, {0, 1, 27, 2, 59, 62, 67}, {0, 1, 30, 2, 59, 62, 67},
    {0, 2, 0, 2, 36, 0, 0}, {0, 2, 3, 1, 36, 0, 0}, {0, 2, 4, 2, 48, 0, 0}, {0, 2, 6, 2, 43, 0, 0},
    {0, 2, 8, 2, 45, 0, 0}, {0, 2, 11, 1, 45, 0, 0}, {0, 2, 12, 2, 33, 0, 0}, {0, 2, 14, 2, 40, 0, 0},
    {0, 2, 16, 2, 41, 0, 0}, {0, 2, 19, 1, 41, 0, 0}, {0, 2, 20, 2, 29, 0, 0}, {0, 2, 22, 2, 36, 0, 0},
    {0, 2, 24, 2, 43, 0, 0}, {0, 2, 27, 1, 43, 0, 0}, {0, 2, 28, 2, 31, 0, 0}, {0, 2, 30, 2, 35, 0, 0},
    {0, 3, 0, 1, 36, 0, 0}, {0, 3, 2, 1, 40, 0, 0}, {0, 3, 4, 1, 38, 0, 0}, {0, 3, 6, 1, 40, 0, 0}, {0, 3, 7, 1, 36, 0, 0},
    {0, 3, 8, 1, 36, 0, 0}, {0, 3, 10, 1, 36, 40, 0}, {0, 3, 12, 1, 38, 0, 0}, {0, 3, 14, 1, 41, 0, 0},
    {0, 3, 16, 1, 36, 0, 0}, {0, 3, 18, 1, 40, 0, 0}, {0, 3, 20, 1, 38, 0, 0}, {0, 3, 22, 1, 40, 0, 0}, {0, 3, 23, 1, 36, 0, 0},
    {0, 3, 24, 1, 36, 0, 0}, {0, 3, 26, 1, 36, 40, 0}, {0, 3, 28, 1, 38, 0, 0}, {0, 3, 30, 1, 38, 0, 0}, {0, 3, 31, 1, 43, 0, 0},
    /* 1-2: the cave */
    {1, 0, 0, 3, 69, 0, 0}, {1, 0, 3, 3, 72, 0, 0}, {1, 0, 6, 2, 76, 0, 0}, {1, 0, 8, 3, 74, 0, 0}, {1, 0, 11, 5, 71, 0, 0},
    {1, 0, 16, 3, 72, 0, 0}, {1, 0, 19, 3, 69, 0, 0}, {1, 0, 22, 2, 65, 0, 0}, {1, 0, 24, 3, 68, 0, 0}, {1, 0, 27, 4, 71, 0, 0},
    {1, 1, 0, 6, 57, 60, 64}, {1, 1, 8, 6, 55, 59, 64}, {1, 1, 16, 6, 57, 60, 65}, {1, 1, 24, 6, 56, 59, 64},
    {1, 2, 0, 1, 45, 0, 0}, {1, 2, 2, 1, 45, 0, 0}, {1, 2, 3, 1, 33, 0, 0}, {1, 2, 6, 2, 45, 0, 0},
    {1, 2, 8, 1, 40, 0, 0}, {1, 2, 10, 1, 40, 0, 0}, {1, 2, 11, 1, 28, 0, 0}, {1, 2, 14, 2, 40, 0, 0},
    {1, 2, 16, 1, 41, 0, 0}, {1, 2, 18, 1, 41, 0, 0}, {1, 2, 19, 1, 29, 0, 0}, {1, 2, 22, 2, 41, 0, 0},
    {1, 2, 24, 1, 40, 0, 0}, {1, 2, 26, 1, 40, 0, 0}, {1, 2, 27, 1, 28, 0, 0}, {1, 2, 30, 2, 44, 0, 0},
    {1, 3, 0, 1, 37, 0, 0}, {1, 3, 4, 1, 40, 0, 0}, {1, 3, 8, 1, 39, 0, 0}, {1, 3, 12, 1, 40, 0, 0}, {1, 3, 14, 1, 42, 0, 0},
    {1, 3, 16, 1, 37, 0, 0}, {1, 3, 20, 1, 40, 0, 0}, {1, 3, 24, 1, 39, 0, 0}, {1, 3, 29, 1, 43, 0, 0}, {1, 3, 30, 1, 44, 0, 0}, {1, 3, 31, 1, 45, 0, 0},
};
static void load_game(const game_t *g)          /* g 0: the tune above */
{
    uint32_t i;
    start_run();
    if (g) { G = *g; S = *g; }
    else for (i = 0; i < sizeof DEMO / sizeof DEMO[0]; i++) {
        const uint8_t *d = DEMO[i];
        cell_t q = {{d[4], d[5], d[6], 0}, d[3], 2, {0, 0}};
        G.w[d[0]].c[d[1]][d[2]] = q;
        S.w[d[0]].c[d[1]][d[2]] = q;
    }
    col = 31;
    step_cnt = 0x7FFFFFFFu;
}

static uint32_t near_note(uint32_t h, uint32_t n)       /* the nearest other note the level already uses */
{
    uint32_t mask = 0, k, c, i, d;
    for (k = 0; k < 3u; k++) for (c = 0; c < COLS; c++) for (i = 0; i < 4u; i++) {
        uint32_t x = S.w[world].c[k][c].n[i];
        if (x) mask |= 1u << (x % 12u);
    }
    if (h == H_BOT) return 36u + (n + 1u + rnd() % 11u) % 12u;
    for (d = 1; d < 8u; d++) {
        uint32_t up = rnd() & 1u;
        if (mask >> ((n + (up ? d : 120u - d)) % 12u) & 1u) return up ? n + d : n - d;
        if (mask >> ((n + (up ? 120u - d : d)) % 12u) & 1u) return up ? n - d : n + d;
    }
    return n + 12u <= 100u ? n + 12u : n - 12u;
}
static void bite(uint32_t h, uint32_t c)
{
    cell_t *q = &G.w[world].c[h][c];
    uint32_t i;
    if (empty(q)) return;
    if (q->hp > 1u) {
        q->hp = 1;
        for (i = 0; i < 4u; i++) if (q->n[i]) q->n[i] = (uint8_t)near_note(h, q->n[i]);
        sfx(FX_BITE);
    } else {
        zap_cell(q);
        combo = 0;
        energy = clampf(energy - 0.3f, 0.0f, 3.99f);
        sfx(FX_EAT);
    }
}
static void bugs_step(void)
{
    uint32_t i, k, total = count_cells(&G.w[world]);
    float p = (float)P.danger * 0.01f;
    p = p * p * 0.28f;
    if (idle > 128u) p *= 1.0f + (float)(idle - 128u) * 0.04f;
    if (swarm) {
        swarm++;
        for (k = 0; k < 2u && total; k++) {     /* two blocks a step go, the lowest music last */
            uint32_t h = rnd() % NH, c = rnd() & 31u, j;
            for (j = 0; j < NH * COLS && empty(&G.w[world].c[h][c]); j++) { c = (c + 1u) & 31u; if (!c) h = (h + 1u) % NH; }
            G.w[world].c[h][c].hp = G.w[world].c[h][c].hp > 1u && swarm < 24u ? 2u : 1u;
            bite(h, c);
        }
        p = 1.0f;
    }
    if (star) p = 0.0f;
    for (i = 0; i < NBUG; i++) {
        bug_t *b = &bug[i];
        cell_t *q;
        if (!b->on || b->st == 2u) continue;
        q = &G.w[world].c[b->hero][b->c];
        if (empty(q)) { b->on = 0; continue; }
        if (star) { b->st = 2; b->t = 12; *q = S.w[world].c[b->hero][b->c]; score += 100u; continue; }
        if (b->st == 0u) {
            float d = (float)b->c - b->x, v = swarm ? 1.2f : 0.35f;
            if (d > v) b->x += v;
            else if (d < -v) b->x -= v;
            else { b->x = (float)b->c; b->st = 1; b->t = 8; }
        } else if (--b->t <= 0) {
            b->t = 12;
            bite(b->hero, b->c);
        }
    }
    if ((total >= 6u || swarm) && total && rndf() < p)
        for (i = 0; i < NBUG; i++) if (!bug[i].on) {
            uint32_t h = rnd() % NH, c = rnd() & 31u, j;
            for (j = 0; j < NH * COLS && empty(&G.w[world].c[h][c]); j++) { c = (c + 1u) & 31u; if (!c) h = (h + 1u) % NH; }
            for (j = 0; j < NBUG; j++) if (bug[j].on && bug[j].hero == h && bug[j].c == c) break;
            if (j < NBUG) break;
            bug[i].hero = (uint8_t)h; bug[i].c = (uint8_t)c; bug[i].st = 0; bug[i].t = 0;
            bug[i].x = c < 16u ? (float)c + 11.0f : (float)c - 11.0f;
            bug[i].on = 1;
            break;
        }
    if (!total && count_cells(&S.w[world]) >= 4u && (swarm || idle > 24u)) {
        state = ST_CONT;
        st_t = 0; cc_col = -1; star = 0; swarm = 0;
        clear_bugs();
        all_off();
    }
}
static uint32_t gl_off, gl_left;
static void play_col(void)
{
    uint32_t h, c = (uint32_t)col;
    const world_t *w = &G.w[world];
    if (P.glitch > 4u) {                        /* a badly seated cartridge reads the wrong place for a moment */
        float g = (float)P.glitch * 0.01f;
        if (gl_left) gl_left--;
        else {
            gl_off = 0;
            if (rndf() < g * g * 0.5f) { gl_off = 1u + rnd() % (P.glitch > 50u ? 8u : 3u); gl_left = 1u + (rnd() & 3u); }
        }
        c = (c - gl_off) & 31u;
    } else gl_off = 0;
    for (h = 0; h < NH; h++) {
        const cell_t *q = &w->c[h][c];
        uint32_t k, cc = c;
        voice_t *v = &V[h];
        if (v->on && v->gate > 0 && --v->gate == 0) { v->on = 0; v->rel = 0; }
        if (dir < 0 && empty(q)) {              /* backwards a long block begins at its far end */
            for (k = 1; k < MAXLEN; k++) { q = &w->c[h][(c - k) & 31u]; if (!empty(q)) break; }
            if (k == MAXLEN || q->len != k + 1u) continue;
            cc = (c - k) & 31u;
        } else if (dir < 0 && q->len > 1u) continue;
        if (skip_c[h] == (uint32_t)col) { skip_c[h] = 99; continue; }
        if (h == P.hero && nheld && h != H_BOT) continue;       /* you come first */
        if (h == H_BOT) {
            for (k = 0; k < 4u; k++) if (q->n[k]) drum(q->n[k] % 12u, G.suit[H_BOT], 0.85f);
        } else {
            uint8_t n[4];
            for (k = 0; k < 4u; k++) n[k] = (uint8_t)turned(h, q->n[k]);
            v->suit = G.suit[h];
            trig(h, n, (int32_t)q->len, 0);
        }
        hit_c[h] = (uint8_t)cc; hit_t[h]++;
    }
    if (skip_c[P.hero] == (uint32_t)col) skip_c[P.hero] = 99;
    if (!(col & 3) && !count_hero(w, H_BOT) && V[H_A].cnt + V[H_B].cnt + V[H_MOLE].cnt + nheld == 0u)
        drum(4, 3, (col & 15) ? 0.30f : 0.55f);     /* the hero's footsteps keep the beat till the robot does */
    else if (!(col & 3) && !count_hero(w, H_BOT)) drum(4, 3, 0.30f);
}
static void on_step(void)
{
    col += dir;
    if (col > 31 || col < 0) {
        col &= 31;
        energy = clampf(energy - (idle > 32u ? 0.25f : 0.06f), 0.0f, 3.99f);
    }
    steps++;
    idle++;
    if (col == (dir > 0 ? 0 : 31) && want_world != world) {
        world = want_world;
        clear_bugs();
        rc.on = 0;
        if (flip) set_flip();
    }
    if (star) star--;
    if (rc.on && nheld && rc.h != H_BOT && (int32_t)(steps - rc.t) >= (int32_t)rc.len && rc.len < MAXLEN) {
        rc.len = steps - rc.t + 1u;             /* held: the block grows into a platform */
        if (rc.len > MAXLEN) rc.len = MAXLEN;
        rec_write();
    }
    play_col();
    bugs_step();
}
/* CONTINUE?: what the level was, at half speed, sinking, on the triangle alone */
static void cont_tick(void)
{
    uint32_t sec = st_t / 60u, every = 1800u / (P.speed ? P.speed : 140u), h, best = 0, bn = 0;
    if (st_t % 60u == 0u) sfx(FX_COUNT);
    if (st_t % (every ? every : 12u) == 0u) {
        const cell_t *q;
        for (h = 0; h < 3u; h++) { uint32_t n = count_hero(&S.w[world], h); if (n > bn) { bn = n; best = h; } }
        cc_col = (cc_col + 1) & 31;
        q = &S.w[world].c[best][cc_col];
        if (bn && !empty(q)) {
            uint8_t n[4] = {0, 0, 0, 0};
            int32_t x = (int32_t)q->n[0] - (best == H_MOLE ? 0 : 12) - (int32_t)sec / 2;
            n[0] = (uint8_t)(x < 24 ? 24 : x);
            V[H_MOLE].suit = 0;
            trig(H_MOLE, n, -1, 0);
        }
    }
    if (V[H_MOLE].age > every * 2u) V[H_MOLE].on = 0;
    if (++st_t >= 600u) {
        state = ST_OVER;
        st_t = 0;
        last = S;
        have_last = 1;
        if (score > P.hi) P.hi = score;
    }
}
static const uint8_t OVER_N[][3] = {            /* the end: a small tune of our own (length in ticks, pulse, triangle) */
    {10, 76, 45}, {10, 72, 0}, {10, 74, 41}, {10, 69, 0}, {12, 71, 40}, {12, 68, 0}, {16, 66, 38}, {16, 64, 0}, {60, 57, 33}};
static void over_tick(void)
{
    uint32_t i, t = 0;
    for (i = 0; i < sizeof OVER_N / 3u; i++) {
        if (t == st_t) {
            uint8_t a[4] = {OVER_N[i][1], 0, 0, 0}, b[4] = {OVER_N[i][2], 0, 0, 0};
            V[H_A].suit = 1; V[H_MOLE].suit = 0;
            trig(H_A, a, -1, 0);
            if (b[0]) trig(H_MOLE, b, -1, 0);
        }
        t += OVER_N[i][0];
    }
    if (st_t == t) all_off();
    if (++st_t > 480u) state = ST_TITLE;
}

/* ------------------------------------------------------------------------------------------------ events */
enum { EV_ON, EV_OFF, EV_PLAY, EV_STAR, EV_SWARM, EV_FLIP, EV_TURN, EV_BOMB, EV_MEND, EV_HERO, EV_ALLOFF, EV_PED, EV_SUIT };
static struct { uint8_t t, a, b; } evq[128];
static volatile uint32_t ev_w, ev_r;
static void push(uint32_t t, uint32_t a, uint32_t b)
{
    uint32_t w = ev_w;
    if (w - ev_r >= 128u) return;
    evq[w & 127u].t = (uint8_t)t; evq[w & 127u].a = (uint8_t)a; evq[w & 127u].b = (uint8_t)b;
    ev_w = w + 1u;
}
static uint32_t ext_clk, clk_cnt, clk_blk, clk_steps;
static void events(void)
{
    while (ev_r != ev_w) {
        uint32_t t = evq[ev_r & 127u].t, a = evq[ev_r & 127u].a, b = evq[ev_r & 127u].b, c;
        ev_r++;
        switch (t) {
        case EV_ON: note_on(a, b); break;
        case EV_OFF: note_off(a); break;
        case EV_ALLOFF: all_off(); break;
        case EV_PED:
            ped = a;
            if (!ped) for (c = nheld; c-- > 0u;) if (!held[c].down) note_gone(c);
            break;
        case EV_PLAY:
            if (state == ST_RUN) { state = ST_PAUSE; all_off(); fx_note = 72; sfx(FX_PAUSE); }
            else if (state == ST_PAUSE) { state = ST_RUN; idle = 0; }
            else if (state == ST_CONT) { mend(); state = ST_RUN; idle = 0; col = dir > 0 ? 31 : 0; step_cnt = 0x7FFFFFFFu; }
            else {
                if (state == ST_OVER) all_off();
                load_game(have_last ? &last : 0);
            }
            break;
        case EV_STAR:
            if (state != ST_RUN) break;
            star = star ? 0u : 128u;
            if (star) { energy = energy < 3.0f ? 3.0f : energy; fx_note = 72; sfx(FX_STAR); }
            break;
        case EV_SWARM: if (state == ST_RUN && count_cells(&G.w[world])) { swarm = swarm ? 0u : 1u; star = 0; } break;
        case EV_FLIP:
            if (nheld) rc.on = 0;
            set_flip();
            flip = !flip;
            sfx(FX_FLIP);
            break;
        case EV_TURN: rc.on = 0; dir = -dir; col = (col + dir) & 31; for (c = 0; c < NH; c++) skip_c[c] = 99; break;
        case EV_BOMB:
            if (state == ST_RUN || state == ST_PAUSE)
                for (c = 0; c < COLS; c++) { zap_cell(&G.w[world].c[P.hero][c]); zap_cell(&S.w[world].c[P.hero][c]); }
            rc.on = 0;
            drum(11, 2, 1.0f); drum(1, 2, 1.0f);
            break;
        case EV_MEND: if (state == ST_RUN || state == ST_PAUSE) { mend(); fx_note = 72; sfx(FX_STOMP); } break;
        case EV_HERO:
            nheld = 0; rc.on = 0;
            if (V[P.hero].live) { V[P.hero].on = 0; V[P.hero].rel = 0; V[P.hero].live = 0; }
            P.hero = (uint8_t)a;
            break;
        case EV_SUIT: G.suit[P.hero] = S.suit[P.hero] = (uint8_t)a; V[P.hero].suit = (uint8_t)a; break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the sound */
static float hp_l, hp_r, hx_l, hx_r, lp_l, lp_r;
static void tick(void)
{
    uint32_t h, i;
    tick_n++;
    if (state == ST_CONT) cont_tick();
    else if (state == ST_OVER) over_tick();
    for (h = 0; h < 3u; h++) voice_tick(h);
    if (fx_type) fx_tick();
    kd.vol *= kd.dec;
    if (kd.vol < 0.02f) kd.vol = 0.0f;
    nz.vol *= nz.dec;
    if (nz.vol < 0.015f) nz.vol = 0.0f;
    nz.rate *= nz.rmul;
    nz.rate = clampf(nz.rate, 0.01f, 4.0f);
    for (i = 0; i < NBUG; i++) if (bug[i].on && bug[i].st == 2u && --bug[i].t <= 0) bug[i].on = 0;
}
static void block(int32_t *out, uint32_t n)
{
    uint32_t i, h;
    float r = 1.0f / (float)n, ra[2], rb[2], d1[2], d2[2], rm, dm, rk, dk, dn, vol = chvol * 11500.0f;
    if (state == ST_RUN) {
        float len = SR * 15.0f / (float)P.speed;
        if (star) len *= 0.5f;
        if (ext_clk && blk_n - clk_blk > 700u) ext_clk = 0;
        if (ext_clk) {
            while (clk_steps) { clk_steps--; on_step(); step_cnt = 0; if (star) { on_step(); } }
            sf = (float)step_cnt / len;
        } else {
            if ((float)step_cnt >= len) {
                step_cnt = step_cnt > 0x3FFFFFFFu ? 0u : step_cnt - (uint32_t)len;
                if ((float)step_cnt > len) step_cnt = 0;
                on_step();
            }
            sf = (float)step_cnt / len;
        }
        if (sf > 0.99f) sf = 0.99f;
        step_cnt += n;
    }
    if (++tick_blk >= TICK_BLKS) { tick_blk = 0; tick(); }
    for (h = 0; h < 2u; h++) {
        ra[h] = V[h].inc > 1e-6f ? 1.0f / V[h].inc : 0.0f;
        rb[h] = V[h].ainc > 1e-6f ? 1.0f / V[h].ainc : 0.0f;
        d1[h] = (V[h].vol - V[h].amp) * r;
        d2[h] = (V[h].avol - V[h].aamp) * r;
    }
    rm = V[H_MOLE].inc > 1e-6f ? 1.0f / V[H_MOLE].inc : 0.0f;
    dm = (V[H_MOLE].vol - V[H_MOLE].amp) * r;
    kd.inc += 0.055f * (kd.f1 - kd.inc);
    rk = kd.inc > 1e-6f ? 1.0f / kd.inc : 0.0f;
    dk = (kd.vol - kd.amp) * r;
    dn = (nz.vol - nz.amp) * r;
    for (i = 0; i < n; i++) {
        float a = 0.0f, b = 0.0f, m = 0.0f, L, R, y;
        if (V[0].amp > 0.0f || d1[0] > 0.0f) { V[0].amp += d1[0]; a = 0.36f * V[0].amp * pulse(&V[0].ph, V[0].inc, ra[0], V[0].duty); }
        if (V[0].aamp > 0.0f || d2[0] > 0.0f) { V[0].aamp += d2[0]; b = 0.24f * V[0].aamp * pulse(&V[0].aph, V[0].ainc, rb[0], V[0].aduty); }
        if (V[1].amp > 0.0f || d1[1] > 0.0f) { V[1].amp += d1[1]; b += 0.25f * V[1].amp * pulse(&V[1].ph, V[1].inc, ra[1], V[1].duty); }
        if (V[1].aamp > 0.0f || d2[1] > 0.0f) { V[1].aamp += d2[1]; a += 0.20f * V[1].aamp * pulse(&V[1].aph, V[1].ainc, rb[1], V[1].aduty); }
        if (V[2].amp > 0.0f || dm > 0.0f) { V[2].amp += dm; m = 0.50f * V[2].amp * stepped(mole_tab, &V[2].ph, V[2].inc, rm); }
        if (kd.amp > 0.0f || dk > 0.0f) { kd.amp += dk; m += 0.62f * kd.amp * stepped(tri_tab, &kd.ph, kd.inc, rk); }
        if (nz.amp > 0.0f || dn > 0.0f) {       /* the noise: a 15-bit register, its bits averaged over the sample */
            float ph = nz.ph + nz.rate, s = (nz.lfsr & 1u) ? 1.0f : -1.0f, c = 1.0f;
            while (ph >= 1.0f) {
                uint32_t f = (nz.lfsr ^ (nz.lfsr >> (nz.shrt ? 6 : 1))) & 1u;
                nz.lfsr = (nz.lfsr >> 1) | (f << 14);
                ph -= 1.0f;
                s += (nz.lfsr & 1u) ? 1.0f : -1.0f;
                c += 1.0f;
            }
            nz.ph = ph;
            nz.amp += dn;
            if (c > 1.0f) s /= c;
            m += 0.30f * nz.amp * s;
        }
        L = m + a + 0.45f * b;
        R = m + b + 0.45f * a;
        y = L - hx_l + 0.9945f * hp_l; hx_l = L; hp_l = y;      /* the console's own high-pass */
        lp_l += 0.78f * (y - lp_l);
        y = R - hx_r + 0.9945f * hp_r; hx_r = R; hp_r = y;
        lp_r += 0.78f * (y - lp_r);
        L = lp_l; R = lp_r;
        /* soft at the top: x / (1 + x^2 / 6), never flat */
        out[2u * i] += (int32_t)(vol * 1.5f * L / (1.0f + 0.16f * L * L));
        out[2u * i + 1u] += (int32_t)(vol * 1.5f * R / (1.0f + 0.16f * R * R));
    }
    for (h = 0; h < 2u; h++) { V[h].amp = V[h].vol; V[h].aamp = V[h].avol; }
    V[2].amp = V[2].vol; kd.amp = kd.vol; nz.amp = nz.vol;
    FLUSH(hp_l); FLUSH(hp_r); FLUSH(hx_l); FLUSH(hx_r); FLUSH(lp_l); FLUSH(lp_r);
    blk_n++;
}
static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
    events();
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK);
}

#include "screen.h"

/* ------------------------------------------------------------------------------------------------ the controls */
static void knob(uint8_t *v, int32_t arg, int32_t lo, int32_t hi)
{
    int32_t x = (int32_t)*v + arg;
    *v = (uint8_t)(x < lo ? lo : x > hi ? hi : x);
    touched();
}
static uint32_t base(void) { return 29u + 12u * P.oct; }
static void key_up(uint32_t k)
{
    if (k < 27u && key_held[k] != HB_NO_NOTE) { push(EV_OFF, key_held[k], 0); key_held[k] = HB_NO_NOTE; }
}
static void key_play(uint32_t note, uint32_t vel) { push(vel ? EV_ON : EV_OFF, note, vel); }
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: {
        uint32_t n, vel = arg > 0 ? (uint32_t)arg : 100u;
        if (id >= 27u) return;
        n = hb_key_note(H, base() + id, id, vel);
        key_held[id] = (uint8_t)n;
        if (n != HB_NO_NOTE) push(EV_ON, n, vel);
        return;
    }
    case HB_EV_KEY_UP: hb_key_note(H, base() + id, id, 0); key_up(id); return;
    case HB_EV_BTN_DOWN:
        switch (id) {
        case HB_BTN_PLAY: push(EV_PLAY, 0, 0); return;
        case HB_BTN_REC: rec_on = !rec_on; if (!rec_on) rc.on = 0; say(rec_on ? "BUILD: ON" : "BUILD: OFF, JUST PLAY"); return;
        case HB_BTN_SEL: push(EV_FLIP, 0, 0); say(flip ? "RIGHT WAY UP" : "UPSIDE DOWN!"); return;
        case HB_BTN_ARP: push(EV_TURN, 0, 0); say(dir > 0 ? "BACKWARDS!" : "FORWARDS"); return;
        case HB_BTN_GLO: push(EV_STAR, 0, 0); if (state == ST_RUN) say("STAR!"); return;
        case HB_BTN_SEQ: push(EV_SWARM, 0, 0); if (state == ST_RUN) say("SWARM! PLAY TO STOP IT"); return;
        case HB_BTN_EDIT: push(EV_BOMB, 0, 0); say("BOOM! THIS HERO'S GONE"); return;
        case HB_BTN_FX: push(EV_MEND, 0, 0); say("ALL MENDED"); return;
        case HB_BTN_SAVE:
            bank.magic = BANK_MAGIC;
            bank.g = state == ST_TITLE && have_last ? last : S;
            if (H->bank_save(&bank, sizeof bank) == 0) { last = bank.g; have_last = 1; say("SAVED IN THE CARTRIDGE"); }
            return;
        case HB_BTN_OCT_DOWN: if (P.oct > 0u) P.oct--; touched(); return;
        case HB_BTN_OCT_UP: if (P.oct < 4u) P.oct++; touched(); return;
        default: return;
        }
    case HB_EV_ENC: {
        int32_t d = arg > 0 ? 1 : -1;
        switch (id) {
        case HB_ENC_SELECT: {
            int32_t h = (int32_t)P.hero + d;
            h = h < 0 ? 0 : h > 3 ? 3 : h;
            push(EV_HERO, (uint32_t)h, 0);
            say_hero = 1; t_say = H->ms();
            touched();
            return;
        }
        case HB_ENC_ALGORITHM: {
            int32_t s = (int32_t)G.suit[P.hero] + d;
            push(EV_SUIT, (uint32_t)(s < 0 ? 0 : s > 3 ? 3 : s), 0);
            say_hero = 1; t_say = H->ms();
            return;
        }
        case HB_ENC_PRESETS: {
            int32_t w = (int32_t)want_world + d;
            want_world = (uint32_t)(w < 0 ? 0 : w > 3 ? 3 : w);
            say(want_world != world && state == ST_RUN ? "WARP ON THE NEXT LAP" : "WORLD");
            return;
        }
        case HB_ENC_KNOB1: knob(&P.grav, arg, 0, 100); return;
        case HB_ENC_KNOB2: knob(&P.danger, arg, 0, 100); return;
        case HB_ENC_KNOB3: knob(&P.speed, arg, 60, 220); return;
        case HB_ENC_KNOB4: knob(&P.glitch, arg, 0, 100); return;
        default: return;
        }
    }
    default: return;
    }
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    switch (st & 0xF0u) {
    case 0x90: push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = (float)((int32_t)(d1 | d2 << 7) - 8192) * (2.0f / 8192.0f); break;
    case 0xC0: if (d1 < NW) want_world = d1; break;
    case 0xB0:
        switch (d1) {
        case 1: modw = (float)d2 * (1.0f / 127.0f); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_PED, d2 >= 64u, 0); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:                                  /* the clock, in the audio interrupt (HB_F_MIDI_RT) */
        if (st == 0xF8u) {
            ext_clk = 1; clk_blk = blk_n;
            if (state == ST_RUN && ++clk_cnt >= 6u) { clk_cnt = 0; clk_steps++; }
        } else if (st == 0xFAu) {               /* step 0 on the first clock after Start */
            if (state == ST_TITLE || state == ST_OVER) load_game(have_last ? &last : 0);
            else state = ST_RUN;
            col = dir > 0 ? 31 : 0; clk_cnt = 5; clk_steps = 0; ext_clk = 1; clk_blk = blk_n; idle = 0;
        } else if (st == 0xFBu) { if (state == ST_PAUSE) state = ST_RUN; }
        else if (st == 0xFCu) { if (state == ST_RUN) { state = ST_PAUSE; push(EV_ALLOFF, 0, 0); } }
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }

/* a game read from flash, back inside its ranges */
static void game_fix(game_t *g)
{
    uint32_t w, h, c, i;
    for (h = 0; h < NH; h++) g->suit[h] &= 3u;
    for (w = 0; w < NW; w++) for (h = 0; h < NH; h++) for (c = 0; c < COLS; c++) {
        cell_t *q = &g->w[w].c[h][c];
        for (i = 0; i < 4u; i++) if (q->n[i] && (q->n[i] < 12u || q->n[i] > 120u)) q->n[i] = 0;
        if (empty(q)) zap_cell(q);
        else { if (q->len < 1u || q->len > MAXLEN) q->len = 1; q->hp = 2; }
    }
}
static int init(const hb_host_t *h)
{
    uint32_t i;
    static const uint8_t SUIT0[NH] = {0, 1, 0, 0};
    H = h;
    hb_play_entry(H, key_play);
    build_tab(tri_tab, 0);
    build_tab(saw_tab, 1);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (i = 0; i < NH; i++) { G.suit[i] = S.suit[i] = SUIT0[i]; skip_c[i] = 99; }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        P.grav = 50; P.danger = 30; P.speed = 138; P.glitch = 0; P.hero = 0; P.oct = 2; P.hi = 0;
    }
    if (P.grav > 100u) P.grav = 50;
    if (P.danger > 100u) P.danger = 30;
    if (P.speed < 60u || P.speed > 220u) P.speed = 138;
    if (P.glitch > 100u) P.glitch = 0;
    if (P.hero >= NH) P.hero = 0;
    if (P.oct > 4u) P.oct = 2;
    if (P.hi > 999999u) P.hi = 0;
    if (H->bank_load(&bank, sizeof bank) == 0 && bank.magic == BANK_MAGIC) {
        game_fix(&bank.g);
        last = bank.g;
        have_last = 1;
        for (i = 0; i < NH; i++) G.suit[i] = S.suit[i] = last.suit[i];
    }
    rs ^= H->rand() | 1u;
    if (!rs) rs = 1985u;
    state = ST_TITLE;
    need_full = 1;
    if (HB_HOST_HAS(H, sound_name)) H->sound_name("CONTINUE?");
    H->log("continue: ready");
    return 0;
}
static void release(void) { state = ST_TITLE; push(EV_ALLOFF, 0, 0); }

HB_DESC = {HB_ABI, "CONTINUE?", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
