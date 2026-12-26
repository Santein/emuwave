/* SPDX-License-Identifier: GPL-3.0-only */
/* WALK OF LIFE: a generative garden for fm1-dock, made for Emuwave.
 *
 * The music writes itself. Four walkers cross a landscape, each on a loop of its own length, and each loop is a walk:
 * a row of cells, every cell a height (a step on the scale, near the one before it), a chance to sound and a force.
 * ROOTS (a round bass, two bars of eighths), PETALS (plucked strings, a bar of sixteenths), STARS (FM bells, twenty
 * sixteenths: they drift against the bar) and CLOUDS (a pad, a chord each half note, four bars). Every time a walker's
 * loop comes round, some of its cells are born again, near their neighbours: the tune repeats and changes slowly.
 *
 * You steer it. A key under middle C sets the key (the scale's root), two or more held together make the chord the
 * walkers walk on, and the walk starts. From middle C up you play the PETALS yourself, and each note you play is
 * written into their loop, where it stays until it mutates away. The four knobs: GROWTH (how many cells sound),
 * MUTATION (how fast the loops change), SEASON (register and brightness, from winter to summer) and WIND (swing,
 * space, and the wind itself). The same SEED always grows the same garden.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          under C4: the key, or the chord; from C4 up: the PETALS, by hand
 *   KNOB1..4      GROWTH, MUTATION, SEASON, WIND            ALGORITHM: TEMPO   SELECT: the SCALE
 *   PLAY          the walk starts or stops       REC  FREEZE (the loops stop changing)
 *   SEQ           a NEW SEED: a new garden       SEL  LEAP (every loop changes a lot, once)
 *   EDIT          the ORCHESTRA (GARDEN NIGHT GLASS)       FX  the PLACE (MEADOW WOODS VALLEY CAVE)
 *   LFO           the FOOTSTEPS on or off        ENV  HOLD (the chord under C4 keeps sounding)
 *   PRESETS       ten scenes, then USER 1-4; SAVE: the scene AND its garden as it is now into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 a gust of wind, CC 64 sustain, CC 7 volume, PC the scene; start / stop and clock.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define BLK 16
#define PI 3.14159265f
#define SPLIT 60u                               /* middle C: under it the key or the chord, from it the PETALS */
#define FI static inline __attribute__((always_inline))
#define FLUSH(x) do { if ((x) < 1e-15f && (x) > -1e-15f) (x) = 0.0f; } while (0)

/* ------------------------------------------------------------------------------------------------ the scene */
enum { W_ROOTS, W_PETALS, W_STARS, W_CLOUDS, NW };
enum { SC_MAJOR, SC_LYDIAN, SC_MIXO, SC_DORIAN, SC_MINOR, SC_PENTA, SC_MPENTA, SC_IN, N_SCALE };
enum { OR_GARDEN, OR_NIGHT, OR_GLASS, N_ORCH };
enum { PL_MEADOW, PL_WOODS, PL_VALLEY, PL_CAVE, N_PLACE };
#define B(x) (1u << (x))
static const uint16_t SCALE_M[N_SCALE] = {
    B(0) | B(2) | B(4) | B(5) | B(7) | B(9) | B(11),     /* MAJOR */
    B(0) | B(2) | B(4) | B(6) | B(7) | B(9) | B(11),     /* LYDIAN */
    B(0) | B(2) | B(4) | B(5) | B(7) | B(9) | B(10),     /* MIXOLYDIAN */
    B(0) | B(2) | B(3) | B(5) | B(7) | B(9) | B(10),     /* DORIAN */
    B(0) | B(2) | B(3) | B(5) | B(7) | B(8) | B(10),     /* MINOR */
    B(0) | B(2) | B(4) | B(7) | B(9),                    /* PENTATONIC */
    B(0) | B(3) | B(5) | B(7) | B(10),                   /* MINOR PENTATONIC */
    B(0) | B(1) | B(5) | B(7) | B(8),                    /* IN (the Japanese scale) */
};
typedef struct {
    uint8_t growth, mutation, season, wind;     /* the four knobs, 0..100 */
    uint8_t tempo, scale, orch, place;
    uint8_t steps, key, pad[2];                 /* steps: the footsteps; key: the root, 0..11 */
    uint32_t seed;                              /* the garden's seed, 1..9999 */
    char name[13];
} patch_t;
#define N_PRESETS 10
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* grow mut  seas wind  bpm  scale       orch        place       steps key       seed  */
    {55, 25, 60, 35,  92, SC_MAJOR,  OR_GARDEN, PL_MEADOW, 1, 2,  {0, 0}, 1985, "STROLL"},
    {35, 20, 78, 55,  72, SC_LYDIAN, OR_GLASS,  PL_VALLEY, 0, 4,  {0, 0}, 612,  "DAWN"},
    {45, 30, 28, 45,  76, SC_DORIAN, OR_NIGHT,  PL_WOODS,  0, 9,  {0, 0}, 4242, "NOCTURNE"},
    {70, 40, 55, 30, 104, SC_PENTA,  OR_GARDEN, PL_MEADOW, 1, 7,  {0, 0}, 77,   "TRAIL"},
    {30, 15, 8,  60,  66, SC_IN,     OR_GLASS,  PL_CAVE,   0, 2,  {0, 0}, 1201, "SNOW"},
    {50, 45, 35, 55,  84, SC_MINOR,  OR_NIGHT,  PL_WOODS,  1, 0,  {0, 0}, 3110, "LEAVES"},
    {40, 35, 70, 70,  80, SC_MIXO,   OR_GLASS,  PL_VALLEY, 0, 5,  {0, 0}, 909,  "SEASIDE"},
    {90, 70, 72, 20, 132, SC_MAJOR,  OR_GARDEN, PL_MEADOW, 1, 10, {0, 0}, 5150, "ANTS"},
    {30, 10, 45, 40,  60, SC_IN,     OR_GARDEN, PL_CAVE,   0, 2,  {0, 0}, 108,  "ZEN"},
    {60, 55, 88, 30, 100, SC_LYDIAN, OR_GLASS,  PL_VALLEY, 0, 11, {0, 0}, 2718, "FIREFLIES"},
};

/* the garden: each walker's loop of cells */
#define MAXC 32
typedef struct { int8_t h; uint8_t p, v, pad; } cell_t;       /* h the height, p < the threshold: it sounds */
typedef struct { cell_t c[NW][MAXC]; } garden_t;
static const uint8_t W_LEN[NW] = {16, 16, 20, 8};             /* cells a loop */
static const uint8_t W_DIV[NW] = {2, 1, 1, 8};                /* sixteenths a cell */
static const int8_t W_LO[NW] = {-3, -2, 1, -2}, W_HI[NW] = {5, 9, 11, 4}, W_MID[NW] = {0, 3, 6, 1};
static const int8_t W_BASE[NW] = {36, 60, 72, 48};            /* the C each walker counts from */

/* ------------------------------------------------------------------------------------------------ small maths */
typedef union { float f; int32_t i; } fu_t;
FI float fexp2(float x)                         /* 2^x, x within +-30 */
{
    int32_t ip;
    float fr, p;
    fu_t u;
    if (x < -30.0f) return 0.0f;
    if (x > 30.0f) x = 30.0f;
    ip = (int32_t)x;
    if ((float)ip > x) ip--;
    fr = x - (float)ip;
    p = 1.0f + fr * (0.6931472f + fr * (0.2402265f + fr * (0.0555041f + fr * 0.0096181f)));
    u.f = p;
    u.i += ip << 23;
    return u.f;
}
FI float note_hz(float n) { return 440.0f * fexp2((n - 69.0f) * (1.0f / 12.0f)); }
FI float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
FI float sat(float x)                           /* a soft clip: x - 4/27 x^3, flat at +-1.5 */
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - 0.148148f * x * x * x;
}
FI float fsin1(float t)                         /* sin(2 pi t) for t in [0, 1) */
{
    float x = t < 0.25f ? t * 4.0f : t < 0.75f ? 2.0f - t * 4.0f : t * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}
FI float wrap1(float t) { return t >= 1.0f ? t - 1.0f : t; }
FI float frac(float t) { return t - (float)(int32_t)t; }   /* t >= 0 */
FI int32_t ifloor(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }
FI float em1(float x)                          /* 1 - e^-x. By its series when x is small: fexp2 is 0.08 % off just under 0,
                                                 * which made every time over 30 ms come out as 30 ms */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float k_of_s(float sec)                      /* a one-pole's coefficient for a time constant */
{
    if (sec < 0.0001f) return 1.0f;
    return em1(1.0f / (sec * SR));
}
FI float k_of_hz(float hz)                      /* a one-pole lowpass at hz */
{
    float k = hz * (2.0f * PI / SR);
    return k > 0.9f ? 0.9f : k;
}
FI float decay_of(float t60)                    /* a per-sample factor that falls 60 dB in t60 s */
{
    return 1.0f - em1(6.90776f / (t60 * SR));
}
static uint32_t seed = 19851985u;
FI float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
FI uint32_t pc12(int32_t n) { return (uint32_t)(((n % 12) + 12) % 12); }
typedef struct { float c1, c2, g, y1, y2; } reso_t;
static void reso_set(reso_t *q, float f, float tau)
{
    float r = 1.0f - 1.0f / (tau * SR), w = f * ISR;
    q->c1 = 2.0f * r * fsin1(wrap1(w + 0.25f));
    q->c2 = r * r;
    q->g = fsin1(w);
}
FI float reso_run(reso_t *q, float x)
{
    float y = q->c1 * q->y1 - q->c2 * q->y2 + x * q->g;
    q->y2 = q->y1;
    q->y1 = y;
    return y;
}

/* ------------------------------------------------------------------------------------------------ the strings */
/* a plucked string (Karplus-Strong): a delay line of one period, a loss that darkens it each time round, and a pick
 * that pushes a period of band-passed noise into it */
#define KS_N 1024u
#define KS_M (KS_N - 1u)
typedef struct { float d, g, s, y1, exa, exk, exl, exl2; uint32_t w, exn; } ks_t;
FI float ks_d(float hz, float s)
{
    float d = SR / hz - s;
    while (d > (float)(KS_N - 8u)) d *= 0.5f;
    return d < 2.0f ? 2.0f : d;
}
static void ks_decay(ks_t *k, float hz, float t60)
{
    k->g = 1.0f - em1(6.90776f / (hz * t60));        /* 60 dB in t60 s: a pass a period */
    if (k->g > 0.9999f) k->g = 0.9999f;
}
static void ks_pluck(ks_t *k, float *b, float hz, float s, float t60, float amp, float bright)
{
    uint32_t i, n;
    k->s = s;
    k->d = ks_d(hz, s);
    ks_decay(k, hz, t60);
    n = (uint32_t)k->d + 3u;
    for (i = 0; i <= n; i++) b[(k->w - i) & KS_M] = 0.0f;
    k->y1 = k->exl = k->exl2 = 0.0f;
    k->exn = (uint32_t)k->d;
    if (k->exn < 8u) k->exn = 8u;
    k->exk = clampf(bright, 0.05f, 1.0f);
    k->exa = amp * 1.6f / (0.2f + 0.8f * k->exk);
}
FI float ks_run(ks_t *k, float *b)
{
    uint32_t w = k->w, i = (uint32_t)k->d;
    float f = k->d - (float)i, y0 = b[(w - i) & KS_M], y1 = b[(w - i - 1u) & KS_M], y, z;
    y = y0 + f * (y1 - y0);
    z = k->g * (y + k->s * (k->y1 - y));
    k->y1 = y;
    if (k->exn) {
        k->exl += k->exk * (noise() - k->exl);
        k->exl2 += 0.03f * (k->exl - k->exl2);
        z += (k->exl - k->exl2) * k->exa;
        k->exn--;
    }
    b[w & KS_M] = z;
    k->w = w + 1u;
    return z;
}

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float step_inc, swm[2], growth, season, wind, ks_s, ks_t60, ks_br, fm_ratio, fm_index, fm_t60, pad_det, pad_k,
          bass_saw, bass_k, rv, rv_fb, echo, ec_fb, wind_lvl, petal_g, star_g, cloud_g, root_g;
    int32_t reg[NW];
    uint32_t scale, orch, steps, ec_len, thr[NW], pm;
} D;

/* the event queue: the main loop writes, render reads */
enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_REGEN, EV_GARDEN, EV_KEY, EV_FREEZE, EV_LEAP };
static struct { uint8_t k, a, b; } evq[64];
static volatile uint32_t evw, evr;
static void push(uint32_t k, uint32_t a, uint32_t b)
{
    uint32_t w = evw;
    if (w - evr >= 64u) return;
    evq[w & 63u].k = (uint8_t)k;
    evq[w & 63u].a = (uint8_t)a;
    evq[w & 63u].b = (uint8_t)b;
    evw = w + 1u;
}

/* the garden (render writes it; the screen and SAVE read it) */
static garden_t G, g_stage;
static uint32_t grng = 1u;
FI uint32_t grand(void) { uint32_t x = grng; x ^= x << 13; x ^= x >> 17; x ^= x << 5; grng = x; return x; }
static volatile uint32_t gen_rev, frozen, run;
/* the harmony: the chord under C4 (latched), its root, the notes it allows (bit = pitch class) */
static uint8_t chord[8], n_chord;
static volatile uint32_t cur_root = 2, cur_mask = 0xAB5u, chord_mode;
static uint32_t phys[4], n_phys, latch, ped;   /* the keys under C4 down now; HOLD's latch; the sustain pedal */
/* the clock */
static uint32_t tick = ~0u, clk_cnt, clk_seen, pending_steps, sample_ctr;
static float step_ph;

/* the voices */
#define NPV 6                                   /* PETALS: plucked strings */
typedef struct { ks_t k; float hz, amp, pl, pr, lev; uint8_t on, key, hand, held; uint32_t age; } pv_t;
static pv_t pv[NPV];
static float ksb[NPV][KS_N];
#define NSV 4                                   /* STARS: two-operator FM bells */
typedef struct { float cph, mph, cinc, minc, env, edec, ix, idec, amp, pl, pr; uint8_t on, key; uint32_t age; } sv_t;
static sv_t sv[NSV];
#define NCV 7                                   /* CLOUDS and the chord's pad: two saws each */
typedef struct { float p1, p2, i1, i2, a, b, c, d, env, amp, rate; uint8_t on, key, src, gate, sus; uint32_t age; } cv_t;
static cv_t cv[NCV];
static struct { float ph, inc, tgt, env, lp1, lp2, amp; uint32_t gate, on; } bs;   /* ROOTS */
static uint32_t cl_gate;                        /* samples the clouds' chord still holds */
static uint32_t age_ctr;
/* the footsteps, the wind */
static float th_ph, th_f, th_env, th_g, cr_env, cr_g;
static reso_t cr_q, wd_q;
static float wd_ph, wd_ph2, gust;
/* the place: an echo at half rate in 16 bits, a reverb */
#define EC_N 16384u
static int16_t ec_l[EC_N], ec_r[EC_N];
static uint32_t ec_w;
static float ec_ol, ec_or, ec_sl, ec_sr, ec_acc;
static float rv_c0[1557], rv_c1[1617], rv_c2[1491], rv_c3[1422], rv_a0[556], rv_a1[441], rv_a2[579], rv_a3[464];
static float *const RV_CB[4] = {rv_c0, rv_c1, rv_c2, rv_c3};
static float *const RV_AB[4] = {rv_a0, rv_a1, rv_a2, rv_a3};
static const uint16_t RV_C[4] = {1557, 1617, 1491, 1422}, RV_A[4] = {556, 441, 579, 464};
static uint32_t rv_ci[4], rv_ai[4], half;
static float rv_lp[4], rv_acc, rv_ol, rv_or, rv_sl, rv_sr;
static float bend, chvol = 1.0f, lim_env, lim_g = 1.0f;

/* what the screen shows: the notes just played (render writes, draw reads), where each walker is */
typedef struct { uint8_t w, note, vel, x; } vis_t;
static vis_t visq[32];
static volatile uint32_t visw;
static volatile float vis_x[NW], vis_peak;
static volatile uint32_t vis_tick, vis_cell[NW];
static void vis_push(uint32_t w, uint32_t note, uint32_t vel, uint32_t x)
{
    uint32_t i = visw & 31u;
    visq[i].w = (uint8_t)w; visq[i].note = (uint8_t)note; visq[i].vel = (uint8_t)vel; visq[i].x = (uint8_t)x;
    visw = visw + 1u;
}

/* ------------------------------------------------------------------------------------------------ derived */
/* the threshold a cell's p must be under to sound, for each walker, from GROWTH */
static uint32_t thr_of(uint32_t w, uint32_t growth)
{
    uint32_t g = growth > 100u ? 100u : growth;
    switch (w) {
    case W_ROOTS: return 40u + g * 150u / 100u;
    case W_PETALS: return g * 235u / 100u;
    case W_STARS: return g * g * 200u / 10000u;
    default: return 60u + g * 130u / 100u;
    }
}
static void derive(void)
{
    const patch_t *p = &P;
    float s, sw, bpm = (float)(p->tempo < 40u ? 40u : p->tempo > 180u ? 180u : p->tempo);
    uint32_t w;
    D.scale = p->scale < N_SCALE ? p->scale : 0u;
    D.orch = p->orch < N_ORCH ? p->orch : 0u;
    D.steps = p->steps ? 1u : 0u;
    D.growth = (float)p->growth * 0.01f;
    D.season = s = (float)p->season * 0.01f;
    D.wind = (float)p->wind * 0.01f;
    for (w = 0; w < NW; w++) D.thr[w] = thr_of(w, p->growth);
    D.pm = (uint32_t)p->mutation * (uint32_t)p->mutation / 100u;    /* of 256, a cell a loop: up to 39 % */
    D.reg[W_ROOTS] = 0;
    D.reg[W_PETALS] = D.reg[W_STARS] = ifloor((s - 0.5f) * 6.0f + 0.5f);
    D.reg[W_CLOUDS] = ifloor((s - 0.5f) * 4.0f + 0.5f);
    sw = 0.5f + 0.12f * D.wind;                 /* the swing of the sixteenths */
    D.swm[0] = 0.5f / sw;
    D.swm[1] = 0.5f / (1.0f - sw);
    D.step_inc = bpm * 4.0f / 60.0f / SR;
    switch (D.orch) {                           /* the strings' loss and ring, the bells' ratio, the pad, the bass */
    case OR_NIGHT:
        D.ks_s = 0.32f; D.ks_t60 = 1.5f; D.ks_br = 0.35f + 0.4f * s;
        D.fm_ratio = 1.0f; D.fm_index = 0.6f + 0.6f * s; D.fm_t60 = 2.2f;
        D.pad_det = 0.0035f; D.pad_k = k_of_hz(250.0f * fexp2(s * 2.6f));
        D.bass_saw = 0.12f; D.bass_k = k_of_hz(260.0f + 400.0f * s);
        break;
    case OR_GLASS:
        D.ks_s = 0.04f; D.ks_t60 = 2.8f; D.ks_br = 0.55f + 0.45f * s;
        D.fm_ratio = 2.76f; D.fm_index = 0.9f + 1.1f * s; D.fm_t60 = 3.6f;
        D.pad_det = 0.009f; D.pad_k = k_of_hz(500.0f * fexp2(s * 2.8f));
        D.bass_saw = 0.3f; D.bass_k = k_of_hz(380.0f + 700.0f * s);
        break;
    default:
        D.ks_s = 0.12f; D.ks_t60 = 2.0f; D.ks_br = 0.45f + 0.5f * s;
        D.fm_ratio = 3.5f; D.fm_index = 0.7f + 0.9f * s; D.fm_t60 = 2.6f;
        D.pad_det = 0.006f; D.pad_k = k_of_hz(350.0f * fexp2(s * 2.7f));
        D.bass_saw = 0.35f; D.bass_k = k_of_hz(320.0f + 600.0f * s);
        break;
    }
    switch (p->place < N_PLACE ? p->place : 0u) {
    case PL_WOODS: D.rv = 0.32f; D.rv_fb = 0.84f; D.echo = 0.2f; D.ec_fb = 0.3f; break;
    case PL_VALLEY: D.rv = 0.42f; D.rv_fb = 0.88f; D.echo = 0.34f; D.ec_fb = 0.45f; break;
    case PL_CAVE: D.rv = 0.75f; D.rv_fb = 0.92f; D.echo = 0.1f; D.ec_fb = 0.2f; break;
    default: D.rv = 0.14f; D.rv_fb = 0.78f; D.echo = 0.0f; D.ec_fb = 0.0f; break;
    }
    D.rv += 0.3f * D.wind;
    {                                           /* the echo: a dotted eighth at half rate, within its line */
        float len = 0.75f * 60.0f / bpm * (SR * 0.5f);
        D.ec_len = len > (float)(EC_N - 4u) ? EC_N - 4u : (uint32_t)len;
    }
    D.wind_lvl = D.wind > 0.3f ? (D.wind - 0.3f) * 0.11f : 0.0f;
    D.petal_g = 0.34f; D.star_g = 0.15f; D.cloud_g = 0.085f; D.root_g = 0.42f;
}

/* ------------------------------------------------------------------------------------------------ the garden */
static const int8_t WALK[16] = {-3, -2, -2, -1, -1, -1, -1, 0, 0, 1, 1, 1, 1, 2, 2, 3};
static const int8_t ROOT_H[8] = {0, 0, 0, 4, 4, -3, 2, 5};    /* the bass leans on the root and the fifth */
static int8_t clamp_h(uint32_t w, int32_t h)
{
    if (h > W_HI[w]) h = 2 * W_HI[w] - h;      /* off the edge: back the other way */
    if (h < W_LO[w]) h = 2 * W_LO[w] - h;
    if (h > W_HI[w]) h = W_HI[w];
    return (int8_t)h;
}
static uint8_t cell_p(uint32_t w, uint32_t i)   /* a cell's chance: the bar's strong places sound more often */
{
    uint32_t pos = i * W_DIV[w], r = grand() >> 24;
    if (w == W_ROOTS && i == 0u) return 0;
    if ((pos & 15u) == 0u) return (uint8_t)(r / 5u);
    if ((pos & 7u) == 0u) return (uint8_t)(r / 3u);
    if ((pos & 3u) == 0u) return (uint8_t)(20u + r / 2u);
    if ((pos & 1u) == 0u) return (uint8_t)(50u + r * 3u / 4u);
    return (uint8_t)(90u + (r * 164u >> 8));
}
static void cell_new(uint32_t w, uint32_t i, int32_t prev)
{
    cell_t *c = &G.c[w][i];
    int32_t h;
    uint32_t v;
    if (w == W_ROOTS) h = ROOT_H[grand() >> 29];
    else {
        h = prev + WALK[grand() >> 28];
        if ((grand() >> 29) == 0u) h += h > W_MID[w] ? -1 : 1;   /* a pull home now and then */
    }
    c->h = clamp_h(w, h);
    c->p = cell_p(w, i);
    v = 64u + (grand() >> 26) + (c->p < 60u ? 14u : 0u);
    c->v = (uint8_t)(v > 127u ? 127u : v);
}
static void garden_grow(uint32_t sd)
{
    uint32_t w, i;
    grng = sd * 2654435761u + 0x9E3779B9u;
    if (!grng) grng = 1u;
    for (i = 0; i < 4u; i++) grand();
    for (w = 0; w < NW; w++) {
        int32_t h = W_MID[w];
        for (i = 0; i < MAXC; i++) { cell_new(w, i, h); h = G.c[w][i].h; }
    }
    gen_rev++;
}
static void garden_mutate(uint32_t w, uint32_t pm)
{
    uint32_t i, n = W_LEN[w];
    if (!pm) return;
    for (i = 0; i < n; i++)
        if ((grand() >> 24) < pm)
            cell_new(w, i, (G.c[w][(i + n - 1u) % n].h + G.c[w][(i + 1u) % n].h) / 2);
    if (w != W_ROOTS && (grand() >> 24) < pm / 4u) {   /* now and then the whole walk steps up or down */
        int32_t d = (grand() >> 31) ? 1 : -1;
        for (i = 0; i < n; i++) G.c[w][i].h = clamp_h(w, G.c[w][i].h + d);
    }
    gen_rev++;
}
static void garden_fix(garden_t *g)             /* a garden read from flash, inside its ranges */
{
    uint32_t w, i;
    for (w = 0; w < NW; w++)
        for (i = 0; i < MAXC; i++) {
            cell_t *c = &g->c[w][i];
            c->h = clamp_h(w, c->h < -20 ? -20 : c->h > 20 ? 20 : c->h);
            if (c->v < 1u || c->v > 127u) c->v = 100;
        }
}

/* ------------------------------------------------------------------------------------------------ the harmony */
FI uint32_t inmask(int32_t n) { return (cur_mask >> pc12(n)) & 1u; }
static int32_t snap(int32_t t)                  /* the nearest note the harmony allows, the lower on a tie */
{
    int32_t d;
    for (d = 0; d < 7; d++) {
        if (inmask(t - d)) return t - d;
        if (inmask(t + d)) return t + d;
    }
    return t;
}
static int32_t nxt(int32_t t)                   /* the next allowed note above t */
{
    int32_t d;
    for (d = 1; d < 13; d++) if (inmask(t + d)) return t + d;
    return t + 12;
}
static int32_t note_of(uint32_t w, int32_t h)   /* a height to a note: seven steps an octave, then onto the harmony */
{
    int32_t hh = h + D.reg[w], q, n;
    q = hh >= 0 ? hh * 12 / 7 : -((-hh * 12 + 6) / 7);
    n = snap(W_BASE[w] + (int32_t)cur_root + q);
    return n < 24 ? 24 : n > 108 ? 108 : n;
}
static void harmony(void)
{
    uint32_t i, m = 0, lo = 127;
    if (n_chord >= 2u) {
        uint32_t best = 0, bs_ = 0;
        for (i = 0; i < n_chord; i++) { m |= 1u << pc12(chord[i]); if (chord[i] < lo) lo = chord[i]; }
        best = pc12((int32_t)lo);
        for (i = 0; i < 12u; i++) {             /* the root: the note with a fifth and a third over it, else the lowest */
            uint32_t sc;
            if (!((m >> i) & 1u)) continue;
            sc = ((m >> ((i + 7u) % 12u)) & 1u) * 2u + ((m >> ((i + 4u) % 12u)) & 1u) + ((m >> ((i + 3u) % 12u)) & 1u);
            if (sc > bs_ || (sc == bs_ && i == pc12((int32_t)lo))) { bs_ = sc; best = i; }
        }
        cur_root = best;
        chord_mode = 1;
    } else {
        uint32_t r = n_chord ? pc12(chord[0]) : cur_root, s = SCALE_M[D.scale];
        cur_root = r;
        m = ((s << r) | (s >> (12u - r))) & 0xFFFu;
        chord_mode = 0;
    }
    cur_mask = m;
}

/* ------------------------------------------------------------------------------------------------ the voices */
static void petal_on(uint32_t note, float vel, uint32_t hand)
{
    uint32_t j, pick = 0, oldest = ~0u;
    pv_t *v;
    float pan;
    for (j = 0; j < NPV; j++) {
        if (!pv[j].on) { pick = j; break; }
        if (pv[j].age < oldest) { oldest = pv[j].age; pick = j; }
    }
    v = &pv[pick];
    v->hz = note_hz((float)note);
    ks_pluck(&v->k, ksb[pick], v->hz, D.ks_s, D.ks_t60, 0.5f + 0.5f * vel, D.ks_br * (0.7f + 0.3f * vel));
    v->amp = vel;
    pan = clampf(((float)note - 66.0f) * 0.03f, -0.6f, 0.6f) - 0.15f;
    v->pl = 0.5f - 0.5f * pan; v->pr = 0.5f + 0.5f * pan;
    v->on = 1; v->key = (uint8_t)note; v->hand = (uint8_t)hand; v->held = (uint8_t)hand;
    v->lev = 1.0f;
    v->age = ++age_ctr;
}
static void petal_release(pv_t *v) { v->held = 0; ks_decay(&v->k, v->hz, 0.35f); }
static void star_on(uint32_t note, float vel)
{
    uint32_t j, pick = 0;
    float lo = 9.0f, hz = note_hz((float)note), pan;
    sv_t *v;
    for (j = 0; j < NSV; j++) {
        if (!sv[j].on) { pick = j; break; }
        if (sv[j].env < lo) { lo = sv[j].env; pick = j; }
    }
    v = &sv[pick];
    v->cinc = hz * ISR;
    v->minc = hz * D.fm_ratio * ISR;
    if (v->minc >= 0.45f) v->minc = 0.45f;
    v->cph = v->mph = 0.0f;
    v->env = 1.0f;
    v->edec = decay_of(D.fm_t60 * (1.2f - clampf(((float)note - 72.0f) * 0.015f, 0.0f, 0.6f)));
    v->ix = D.fm_index * (0.6f + 0.6f * vel);
    v->idec = decay_of(D.fm_t60 * 0.35f);
    v->amp = vel;
    pan = ((float)(note % 7u) - 3.0f) * 0.15f + 0.2f;
    v->pl = 0.5f - 0.5f * pan; v->pr = 0.5f + 0.5f * pan;
    v->on = 1; v->key = (uint8_t)note;
    v->age = ++age_ctr;
}
static void pad_on(uint32_t note, float vel, uint32_t src)
{
    uint32_t j, pick = 0, oldest = ~0u;
    float hz = note_hz((float)note);
    cv_t *v;
    for (j = 0; j < NCV; j++) {                 /* a free one, else the oldest let go, else the oldest */
        uint32_t a = cv[j].age + (cv[j].gate ? 0x40000000u : 0u);
        if (!cv[j].on) { pick = j; oldest = 0; break; }
        if (a < oldest) { oldest = a; pick = j; }
    }
    v = &cv[pick];
    if (!v->on) { v->p1 = 0.0f; v->p2 = 0.37f; v->a = v->b = v->c = v->d = 0.0f; v->env = 0.0f; }
    v->i1 = hz * (1.0f - D.pad_det) * ISR;
    v->i2 = hz * (1.0f + D.pad_det) * ISR;
    v->amp = (src ? 0.75f : 1.0f) * (0.55f + 0.45f * vel);
    v->rate = (float)BLK / ((src ? 0.12f : 0.9f) * SR);
    v->on = 1; v->gate = 1; v->sus = 0; v->key = (uint8_t)note; v->src = (uint8_t)src;
    v->age = ++age_ctr;
}
static void pad_off(cv_t *v) { v->gate = 0; v->sus = 0; v->rate = (float)BLK / ((v->src ? 0.6f : 1.6f) * SR); }
static void root_on(uint32_t note, float vel, uint32_t gate)
{
    bs.tgt = note_hz((float)note) * ISR;
    if (!bs.on || bs.env < 0.05f) bs.inc = bs.tgt;
    bs.amp = 0.55f + 0.45f * vel;
    bs.gate = gate;
    bs.on = 1;
}
static void step_thud(float g) { th_ph = 0.0f; th_f = 110.0f; th_env = 1.0f; th_g = g; }
static void step_crunch(float g) { cr_env = 1.0f; cr_g = g; }
static void all_voices_off(void)
{
    uint32_t j;
    for (j = 0; j < NPV; j++) if (pv[j].on) petal_release(&pv[j]);
    for (j = 0; j < NCV; j++) if (cv[j].on) pad_off(&cv[j]);
    bs.gate = 0;
    cl_gate = 0;
}

/* ------------------------------------------------------------------------------------------------ the walk */
static float samples_a_step(void) { return 1.0f / D.step_inc; }
static void play_cell(uint32_t w, uint32_t i, uint32_t len)
{
    const cell_t *c = &G.c[w][i];
    int32_t n;
    float vel;
    uint32_t x = i * 256u / len;
    if (c->p >= D.thr[w]) return;
    n = note_of(w, c->h);
    vel = (float)c->v * (1.0f / 127.0f);
    switch (w) {
    case W_ROOTS: root_on((uint32_t)n, vel, (uint32_t)(samples_a_step() * 1.7f)); break;
    case W_PETALS: petal_on((uint32_t)n, vel * 0.85f, 0); break;
    case W_STARS: star_on((uint32_t)n, vel); break;
    default: {                                  /* a chord: the note and the two above it */
        uint32_t j;
        int32_t a = n, b, d;
        for (j = 0; j < NCV; j++) if (cv[j].on && !cv[j].src) pad_off(&cv[j]);
        if (chord_mode) { b = nxt(a); d = nxt(b); }
        else { b = nxt(nxt(a)); d = nxt(nxt(b)); }
        pad_on((uint32_t)a, vel, 0); pad_on((uint32_t)b, vel, 0); pad_on((uint32_t)d, vel * 0.8f, 0);
        cl_gate = (uint32_t)(samples_a_step() * 7.5f);
        break;
    }
    }
    vis_push(w, (uint32_t)n, c->v, x);
}
static void on_step(void)
{
    uint32_t w, s;
    tick++;
    vis_tick = tick;
    for (w = 0; w < NW; w++) {
        uint32_t div = W_DIV[w], len = W_LEN[w], i;
        if (tick % div) continue;
        i = (tick / div) % len;
        vis_cell[w] = i;
        if (i == 0u && tick) { if (!frozen) garden_mutate(w, D.pm); }
        play_cell(w, i, len);
    }
    if (!D.steps) return;
    s = tick & 15u;                             /* the footsteps: a walk on the quarters, the gravel between */
    if ((s & 3u) == 0u) step_thud(s & 4u ? 0.7f : 1.0f);
    if ((s & 3u) == 2u && D.growth > 0.3f) step_crunch(0.8f);
    else if ((s & 1u) && D.growth > 0.7f && (grand() >> 30) == 0u) step_crunch(0.4f);
}
static void start_walk(void) { run = 1; tick = ~0u; step_ph = 0.999f; }

/* ------------------------------------------------------------------------------------------------ events */
FI uint32_t phys_has(uint32_t n) { return (phys[n >> 5] >> (n & 31u)) & 1u; }
static void chord_add(uint32_t n)
{
    uint32_t i;
    for (i = 0; i < n_chord; i++) if (chord[i] == n) return;
    if (n_chord < 8u) chord[n_chord++] = (uint8_t)n;
}
static void pads_let_go(void)                   /* the chord's pad: what no key, HOLD or pedal still holds */
{
    uint32_t j;
    for (j = 0; j < NCV; j++)
        if (cv[j].on && cv[j].src && cv[j].gate && cv[j].sus && !latch && !ped) pad_off(&cv[j]);
}
static void lead_into_loop(uint32_t note, uint32_t vel)   /* your note is written into the PETALS' loop */
{
    uint32_t i, best = 0, bd = ~0u;
    int32_t h;
    if (!run || tick == ~0u) return;
    i = tick % W_LEN[W_PETALS];
    for (h = W_LO[W_PETALS]; h <= W_HI[W_PETALS]; h++) {
        int32_t d = note_of(W_PETALS, h) - (int32_t)note;
        uint32_t a = (uint32_t)(d < 0 ? -d : d);
        if (a < bd) { bd = a; best = (uint32_t)(h - W_LO[W_PETALS]); }
    }
    G.c[W_PETALS][i].h = (int8_t)((int32_t)best + W_LO[W_PETALS]);
    G.c[W_PETALS][i].p = 0;
    G.c[W_PETALS][i].v = (uint8_t)(vel > 127u ? 127u : vel);
    gen_rev++;
}
static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, j;
        evr++;
        switch (k) {
        case EV_ON:
            if (a < SPLIT) {
                if (!n_phys) {                  /* a new chord: the old one goes (the pedal keeps its sound) */
                    n_chord = 0;
                    if (!ped) for (j = 0; j < NCV; j++) if (cv[j].on && cv[j].src) pad_off(&cv[j]);
                }
                if (!phys_has(a)) { phys[a >> 5] |= 1u << (a & 31u); n_phys++; }
                chord_add(a);
                harmony();
                pad_on(a, (float)b * (1.0f / 127.0f), 1);
                if (!run) start_walk();
                vis_push(W_CLOUDS, a, b, 255);
            } else {
                petal_on(a, (float)b * (1.0f / 127.0f), 1);
                lead_into_loop(a, b);
                vis_push(W_PETALS, a, b, 255);
            }
            break;
        case EV_OFF:
            if (a < SPLIT) {
                if (phys_has(a)) { phys[a >> 5] &= ~(1u << (a & 31u)); n_phys--; }
                for (j = 0; j < NCV; j++)
                    if (cv[j].on && cv[j].src && cv[j].gate && cv[j].key == a) {
                        if (latch || ped) cv[j].sus = 1; else pad_off(&cv[j]);
                    }
            } else {
                for (j = 0; j < NPV; j++)
                    if (pv[j].on && pv[j].hand && pv[j].held && pv[j].key == a) {
                        if (ped) pv[j].held = 2; else petal_release(&pv[j]);
                    }
            }
            break;
        case EV_HOLD:                           /* a: on or off; 2: from the pedal (CC 64), else ENV's latch */
            if (a & 2u) ped = a & 1u; else latch = a & 1u;
            if (!ped)
                for (j = 0; j < NPV; j++) if (pv[j].on && pv[j].held == 2u) petal_release(&pv[j]);
            pads_let_go();
            break;
        case EV_RUN:
            if (a) start_walk(); else run = 0;
            break;
        case EV_REGEN: garden_grow(P.seed); break;
        case EV_GARDEN: G = g_stage; gen_rev++; break;
        case EV_KEY: n_chord = 0; cur_root = a % 12u; harmony(); break;
        case EV_FREEZE: frozen = a ? 1u : 0u; break;
        case EV_LEAP: for (j = 0; j < NW; j++) garden_mutate(j, 110u); break;
        case EV_ALLOFF:
            all_voices_off();
            n_phys = 0;
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            break;
        default: (void)b; break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j, c;
    int midi_clk = sample_ctr - clk_seen < 22050u && clk_seen;
    float peak = 0.0f, bk = D.bass_k, pk = D.pad_k, fb = fexp2(bend * (1.0f / 12.0f)), wl = D.wind_lvl + gust * 0.12f;
    float th_k = 0.0f;

    /* the clock: the sixteenths, swung by the WIND */
    if (run && !midi_clk) {
        step_ph += D.step_inc * (float)n * D.swm[(tick + 1u) & 1u];
        while (step_ph >= 1.0f) { step_ph -= 1.0f; on_step(); }
    }
    if (run) {
        for (j = 0; j < NW; j++) {
            uint32_t lp = (uint32_t)W_LEN[j] * W_DIV[j];
            vis_x[j] = ((float)((tick == ~0u ? 0u : tick) % lp) + step_ph) / (float)lp;
        }
    }
    /* per block: the envelopes, the glide, the clouds' gate, the wind's colour */
    if (cl_gate) {
        if (cl_gate > n) cl_gate -= n;
        else { cl_gate = 0; for (j = 0; j < NCV; j++) if (cv[j].on && !cv[j].src) pad_off(&cv[j]); }
    }
    for (j = 0; j < NCV; j++) {
        cv_t *v = &cv[j];
        if (!v->on) continue;
        if (v->gate) { v->env += v->rate; if (v->env > 1.0f) v->env = 1.0f; }
        else { v->env -= v->rate * (0.2f + v->env); if (v->env <= 0.0005f) { v->on = 0; v->env = 0.0f; } }
    }
    if (bs.on) {
        bs.inc += (bs.tgt - bs.inc) * 0.25f;
        if (bs.gate) {
            if (bs.gate > n) bs.gate -= n; else bs.gate = 0;
            bs.env += (1.0f - bs.env) * 0.35f;
        } else {
            bs.env *= 0.93f;
            if (bs.env < 0.0005f) { bs.on = 0; bs.env = 0.0f; }
        }
    }
    gust *= 0.999f;
    if (wl > 0.0005f) {
        float f;
        wd_ph = wrap1(wd_ph + 0.07f * (float)n * ISR);
        wd_ph2 = wrap1(wd_ph2 + 0.23f * (float)n * ISR);
        f = 380.0f + 520.0f * (0.5f + 0.5f * fsin1(wd_ph)) + 220.0f * fsin1(wd_ph2);
        reso_set(&wd_q, f, 0.004f);
        wl *= 0.75f + 0.25f * fsin1(wd_ph2);
    }
    if (th_env > 0.0005f) th_k = 0.9993f;

    for (i = 0; i < n; i++) {
        float l = 0.0f, r = 0.0f, rin = 0.0f, ein = 0.0f, d, y;
        /* PETALS */
        for (j = 0; j < NPV; j++) {
            pv_t *v = &pv[j];
            if (!v->on) continue;
            y = ks_run(&v->k, ksb[j]) * v->amp * D.petal_g;
            l += y * v->pl; r += y * v->pr;
            ein += y; rin += y * 0.5f;
        }
        /* STARS */
        for (j = 0; j < NSV; j++) {
            sv_t *v = &sv[j];
            float m, t;
            if (!v->on) continue;
            m = fsin1(v->mph) * v->ix;
            t = v->cph + m;
            t -= (float)ifloor(t);
            y = fsin1(t) * v->env * v->amp * D.star_g;
            v->cph = wrap1(v->cph + v->cinc * fb);
            v->mph = wrap1(v->mph + v->minc * fb);
            v->env *= v->edec;
            v->ix *= v->idec;
            l += y * v->pl; r += y * v->pr;
            ein += y * 0.6f; rin += y * 0.8f;
        }
        /* CLOUDS and the chord */
        for (j = 0; j < NCV; j++) {
            cv_t *v = &cv[j];
            float e;
            if (!v->on) continue;
            v->p1 += v->i1 * fb; if (v->p1 >= 1.0f) v->p1 -= 1.0f;
            v->p2 += v->i2 * fb; if (v->p2 >= 1.0f) v->p2 -= 1.0f;
            v->a += pk * (v->p1 + v->p1 - 1.0f - v->a);
            v->b += pk * (v->a - v->b);
            v->c += pk * (v->p2 + v->p2 - 1.0f - v->c);
            v->d += pk * (v->c - v->d);
            e = v->env * v->amp * D.cloud_g;
            l += (v->b * 0.72f + v->d * 0.28f) * e;
            r += (v->b * 0.28f + v->d * 0.72f) * e;
            rin += (v->b + v->d) * e * 0.3f;
        }
        /* ROOTS */
        if (bs.on) {
            float p = bs.ph, tri = p < 0.5f ? 4.0f * p - 1.0f : 3.0f - 4.0f * p;
            bs.ph += bs.inc * fb; if (bs.ph >= 1.0f) bs.ph -= 1.0f;
            bs.lp1 += bk * (tri + D.bass_saw * (p + p - 1.0f) - bs.lp1);
            bs.lp2 += bk * (bs.lp1 - bs.lp2);
            y = bs.lp2 * bs.env * bs.amp * D.root_g;
            l += y; r += y;
            rin += y * 0.05f;
        }
        /* the footsteps */
        if (th_env > 0.0005f) {
            th_ph += th_f * ISR; if (th_ph >= 1.0f) th_ph -= 1.0f;
            th_f = 48.0f + (th_f - 48.0f) * th_k;
            y = fsin1(th_ph) * th_env * th_g * 0.3f;
            th_env *= 0.99982f;
            l += y; r += y;
        }
        if (cr_env > 0.0005f) {
            float z = noise();
            d = reso_run(&cr_q, z * (z > 0.25f || z < -0.25f ? 1.0f : 0.2f)) * cr_env * cr_g * 0.1f;
            cr_env *= 0.9991f;
            l += d * 0.8f; r += d * 1.2f;
            rin += d * 0.3f;
        }
        /* the wind */
        if (wl > 0.0005f) {
            d = reso_run(&wd_q, noise()) * wl;
            l += d * (0.6f + 0.4f * fsin1(wd_ph)); r += d * (0.6f - 0.4f * fsin1(wd_ph));
        }
        /* the place: its echo and its reverb, at half rate */
        ec_acc += ein * 0.5f;
        rv_acc += rin * 0.5f;
        if ((half ^= 1u) == 0u) {
            if (D.echo > 0.0f) {
                float in = ec_acc, rl, rr;
                uint32_t rd = (ec_w - D.ec_len) & (EC_N - 1u);
                rl = (float)ec_l[rd] * (1.0f / 32768.0f);
                rr = (float)ec_r[rd] * (1.0f / 32768.0f);
                ec_l[ec_w & (EC_N - 1u)] = (int16_t)(clampf(in + rr * D.ec_fb, -0.99f, 0.99f) * 32767.0f);
                ec_r[ec_w & (EC_N - 1u)] = (int16_t)(clampf(rl * D.ec_fb, -0.99f, 0.99f) * 32767.0f);
                ec_w++;
                ec_ol = rl; ec_or = rr;
            }
            {
                float in = rv_acc * 0.03f, acc = 0.0f, t;
                for (c = 0; c < 4u; c++) {
                    float *bb = RV_CB[c], yy = bb[rv_ci[c]], wv;
                    rv_lp[c] += 0.5f * (yy - rv_lp[c]);
                    wv = in + rv_lp[c] * D.rv_fb;
                    FLUSH(wv);
                    bb[rv_ci[c]] = wv;
                    if (++rv_ci[c] >= RV_C[c]) rv_ci[c] = 0;
                    acc += yy;
                }
                rv_ol = acc;
                for (c = 0; c < 2u; c++) {
                    float *bb = RV_AB[c], yy = bb[rv_ai[c]];
                    t = rv_ol;
                    bb[rv_ai[c]] = t + yy * 0.5f;
                    if (++rv_ai[c] >= RV_A[c]) rv_ai[c] = 0;
                    rv_ol = yy - t;
                }
                rv_or = acc;
                for (c = 2; c < 4u; c++) {
                    float *bb = RV_AB[c], yy = bb[rv_ai[c]];
                    t = rv_or;
                    bb[rv_ai[c]] = t + yy * 0.5f;
                    if (++rv_ai[c] >= RV_A[c]) rv_ai[c] = 0;
                    rv_or = yy - t;
                }
            }
            ec_acc = rv_acc = 0.0f;
        }
        if (D.echo > 0.0f) {
            ec_sl += (ec_ol - ec_sl) * 0.3f;
            ec_sr += (ec_or - ec_sr) * 0.3f;
            l += ec_sl * D.echo;
            r += ec_sr * D.echo;
        }
        rv_sl += (rv_ol - rv_sl) * 0.4f;
        rv_sr += (rv_or - rv_sr) * 0.4f;
        l += rv_sl * D.rv;
        r += rv_sr * D.rv;
        /* the limiter (its gain set a block late), then the soft clip */
        l *= lim_g * chvol;
        r *= lim_g * chvol;
        d = fabsf_(l) > fabsf_(r) ? fabsf_(l) : fabsf_(r);
        if (d > peak) peak = d;
        l = sat(l) * 30000.0f;
        r = sat(r) * 30000.0f;
        out[2 * i] += (int32_t)l;
        out[2 * i + 1u] += (int32_t)r;
    }
    /* the limiter: a peak that falls back in ~0.3 s, held under 0.85 */
    peak /= lim_g > 0.01f ? lim_g : 0.01f;
    lim_env = peak > lim_env ? peak : lim_env * 0.94f;
    lim_g = lim_env > 0.85f ? 0.85f / lim_env : 1.0f;
    vis_peak = peak;
    /* the voices that have died away, and the tiny values a decay leaves (denormals cost the chip a lot) */
    for (j = 0; j < NPV; j++) {
        pv_t *v = &pv[j];
        if (!v->on) continue;
        FLUSH(v->k.y1); FLUSH(v->k.exl); FLUSH(v->k.exl2);
        if (!v->k.exn) {
            float m = fabsf_(ksb[j][(v->k.w - 1u) & KS_M]) + fabsf_(ksb[j][(v->k.w - 7u) & KS_M]);
            v->lev = v->lev * 0.995f + m;
            if (v->lev < 0.0004f) v->on = 0;
        }
    }
    for (j = 0; j < NSV; j++) if (sv[j].on && sv[j].env < 0.0003f) sv[j].on = 0;
    for (j = 0; j < NCV; j++) { FLUSH(cv[j].a); FLUSH(cv[j].b); FLUSH(cv[j].c); FLUSH(cv[j].d); }
    FLUSH(bs.lp1); FLUSH(bs.lp2);
    FLUSH(cr_q.y1); FLUSH(cr_q.y2); FLUSH(wd_q.y1); FLUSH(wd_q.y2);
    for (c = 0; c < 4u; c++) FLUSH(rv_lp[c]);
    FLUSH(rv_ol); FLUSH(rv_or); FLUSH(rv_sl); FLUSH(rv_sr); FLUSH(ec_sl); FLUSH(ec_sr); FLUSH(lim_env);
    if (th_env <= 0.0005f) th_env = 0.0f;
    if (cr_env <= 0.0005f) cr_env = 0.0f;
    sample_ctr += n;
}
#ifdef WALK_PROFILE
static volatile uint32_t prof_now, prof_max;
#endif
static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
#ifdef WALK_PROFILE
    uint32_t t0 = H->ticks();
#endif
    if (derived_rev != patch_rev) {
        derived_rev = patch_rev;
        derive();
        harmony();
    }
    events();
    while (pending_steps) { pending_steps--; on_step(); }
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK);
#ifdef WALK_PROFILE
    {
        uint32_t pct = (H->ticks() - t0) * 100u / (n * 544u);
        prof_now = pct;
        if (pct > prof_max) prof_max = pct;
    }
#endif
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x31464C57u                   /* "WLF1" */
#define BANK_MAGIC 0x31424C57u                  /* "WLB1" */
static struct { uint32_t magic; uint8_t preset, oct, next, pad; patch_t p; } set;   /* next: the USER slot SAVE takes next */
static struct { uint32_t magic; uint8_t has[N_USER]; patch_t p[N_USER]; garden_t g[N_USER]; } bank;
static uint32_t dirty, t_save;
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[32];
    char *d = s;
    const char *a = "WALK OF LIFE ";
    while (*a) *d++ = *a++;
    a = P.name;
    while (*a && d < s + 31) *d++ = *a++;
    *d = 0;
    if (HB_HOST_HAS(H, sound_name)) H->sound_name(s);
}
static uint32_t need_full;
static void load_preset(uint32_t i)
{
    uint32_t u = (i - N_PRESETS) % N_USER;
    set.preset = (uint8_t)i;
    P = i < N_PRESETS ? PRESETS[i] : bank.p[u];
    P.name[12] = 0;
    set.p = P;
    push(EV_ALLOFF, 0, 0);
    push(EV_KEY, P.key, 0);
    if (i >= N_PRESETS && bank.has[u]) { g_stage = bank.g[u]; push(EV_GARDEN, 0, 0); }
    else push(EV_REGEN, 0, 0);
    show_name();
    need_full = 1;
    touched();
}
/* a scene read from flash, back inside its ranges: a bank written by another version, or damaged, must not index
 * past a table or wrap a tempo */
static void patch_fix(patch_t *p)
{
    if (p->growth > 100u) p->growth = 100;
    if (p->mutation > 100u) p->mutation = 100;
    if (p->season > 100u) p->season = 100;
    if (p->wind > 100u) p->wind = 100;
    if (p->tempo < 40u) p->tempo = 40;
    if (p->tempo > 180u) p->tempo = 180;
    if (p->scale >= N_SCALE) p->scale = 0;
    if (p->orch >= N_ORCH) p->orch = 0;
    if (p->place >= N_PLACE) p->place = 0;
    p->steps = p->steps ? 1u : 0u;
    p->key %= 12u;
    if (p->seed < 1u || p->seed > 9999u) p->seed = 1u + p->seed % 9999u;
    p->name[sizeof p->name - 1u] = 0;
}
/* SAVE from a factory scene: the first USER slot still as it came (its factory copy), then each in turn */
static uint32_t save_slot(void)
{
    uint32_t i, k;
    for (i = 0; i < N_USER; i++) {
        const uint8_t *a = (const uint8_t *)&bank.p[i], *b = (const uint8_t *)&PRESETS[i];
        if (bank.has[i]) continue;
        for (k = 0; k < sizeof(patch_t) && a[k] == b[k]; k++) {}
        if (k == sizeof(patch_t)) return i;
    }
    i = set.next % N_USER;                      /* kept with the settings: a restart goes on from here */
    set.next = (uint8_t)((i + 1u) % N_USER);
    return i;
}

/* ------------------------------------------------------------------------------------------------ colours */
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
typedef struct { uint8_t r, g, b; } rgb_t;
static const rgb_t W_COL[NW] = {{235, 150, 70}, {245, 110, 170}, {250, 225, 100}, {190, 220, 255}};
static const rgb_t PC_COL[12] = {                /* a flower's colour: its note's pitch class round the hues */
    {240, 70, 70}, {245, 120, 60}, {250, 175, 50}, {245, 225, 60}, {175, 230, 70}, {90, 215, 110},
    {70, 210, 190}, {80, 175, 245}, {110, 125, 250}, {160, 100, 245}, {215, 95, 230}, {245, 90, 160}};
/* the seasons, dark to bright: the sky (top, horizon), the far hills, the near ones, the ground, the path, leaves */
typedef struct { rgb_t top, low, far, nearh, ground, path, leaf; } season_t;
static const season_t SEAS[4] = {
    {{60, 80, 125}, {185, 200, 222}, {140, 155, 185}, {200, 210, 228}, {226, 233, 242}, {165, 165, 178}, {225, 235, 245}},
    {{55, 38, 90}, {250, 160, 110}, {120, 70, 75}, {165, 92, 52}, {150, 102, 48}, {112, 82, 54}, {225, 110, 40}},
    {{55, 115, 210}, {180, 220, 250}, {90, 150, 125}, {88, 168, 82}, {112, 182, 72}, {190, 170, 122}, {120, 205, 90}},
    {{20, 60, 170}, {125, 192, 250}, {62, 122, 92}, {122, 160, 44}, {182, 190, 62}, {215, 192, 122}, {60, 150, 50}},
};
static const char *const SEASON_N[4] = {"WINTER", "AUTUMN", "SPRING", "SUMMER"};
FI uint16_t rgb565(int32_t r, int32_t g, int32_t b)
{
    r = r < 0 ? 0 : r > 255 ? 255 : r; g = g < 0 ? 0 : g > 255 ? 255 : g; b = b < 0 ? 0 : b > 255 ? 255 : b;
    return HB_RGB((uint32_t)r, (uint32_t)g, (uint32_t)b);
}
static rgb_t mixc(rgb_t a, rgb_t b, int32_t t)  /* t of 256 */
{
    rgb_t o;
    o.r = (uint8_t)(a.r + ((int32_t)(b.r - a.r) * t >> 8));
    o.g = (uint8_t)(a.g + ((int32_t)(b.g - a.g) * t >> 8));
    o.b = (uint8_t)(a.b + ((int32_t)(b.b - a.b) * t >> 8));
    return o;
}
FI uint16_t c565(rgb_t c) { return HB_RGB(c.r, c.g, c.b); }
FI uint16_t sw565(rgb_t c) { return SW(c565(c)); }

/* ------------------------------------------------------------------------------------------------ the landscape */
#define LY0 24                                  /* its top row on the screen */
#define LH 120                                  /* its rows */
#define HOR 58                                  /* the horizon */
#define PTH 90                                  /* the path's middle row */
#define SROWS 16
static uint16_t strip[240 * SROWS];
static uint8_t hill_f[240], hill_n[240], pth_y[240];
static rgb_t pal_sky[HOR], pal_ground[LH - HOR];
static rgb_t pc_far, pc_near, pc_path, pc_leaf, pc_dry, pc_stem;
static uint32_t pal_key = ~0u;
static void build_world(void)
{
    uint32_t x;
    for (x = 0; x < 240u; x++) {
        float t = (float)x * (1.0f / 240.0f);
        float f = 34.0f + 6.0f * fsin1(frac(t * 1.3f + 0.1f)) + 3.0f * fsin1(frac(t * 3.1f + 0.6f)) +
                  1.5f * fsin1(frac(t * 7.0f + 0.3f));
        float nh = 48.0f + 5.0f * fsin1(frac(t * 2.2f + 0.75f)) + 2.0f * fsin1(frac(t * 5.3f + 0.2f));
        float p = (float)PTH + 3.0f * fsin1(frac(t * 1.6f + 0.4f));
        hill_f[x] = (uint8_t)f;
        hill_n[x] = (uint8_t)(nh > (float)(HOR - 1) ? (float)(HOR - 1) : nh);
        pth_y[x] = (uint8_t)p;
    }
}
static void build_palette(uint32_t season, uint32_t orch)
{
    int32_t s = (int32_t)season * 3 * 256 / 100, k = s >> 8, t = s & 255;
    const season_t *a = &SEAS[k > 2 ? 2 : k], *b = &SEAS[k > 2 ? 3 : k + 1];
    rgb_t top, low, ground, night = {6, 8, 28};
    uint32_t y;
    if (k > 2) t = 255;
    top = mixc(a->top, b->top, t);
    low = mixc(a->low, b->low, t);
    ground = mixc(a->ground, b->ground, t);
    pc_far = mixc(a->far, b->far, t);
    pc_near = mixc(a->nearh, b->nearh, t);
    pc_path = mixc(a->path, b->path, t);
    pc_leaf = mixc(a->leaf, b->leaf, t);
    if (orch == OR_NIGHT) {                     /* the night: a dark sky, the land in moonlight */
        rgb_t moon = {40, 50, 90};
        top = mixc(top, night, 225);
        low = mixc(low, moon, 200);
        pc_far = mixc(pc_far, night, 170);
        pc_near = mixc(pc_near, night, 150);
        ground = mixc(ground, night, 140);
        pc_path = mixc(pc_path, night, 140);
        pc_leaf = mixc(pc_leaf, night, 90);
    } else if (orch == OR_GLASS) {              /* glass: everything a little paler, a little bluer */
        rgb_t ice = {200, 225, 250};
        top = mixc(top, ice, 50); low = mixc(low, ice, 60);
        pc_far = mixc(pc_far, ice, 50); pc_near = mixc(pc_near, ice, 40); ground = mixc(ground, ice, 40);
    }
    for (y = 0; y < HOR; y++) pal_sky[y] = mixc(top, low, (int32_t)(y * 256u / HOR));
    for (y = 0; y < LH - HOR; y++) {
        rgb_t dark = {(uint8_t)(ground.r * 3 / 5), (uint8_t)(ground.g * 3 / 5), (uint8_t)(ground.b * 3 / 5)};
        pal_ground[y] = mixc(ground, dark, (int32_t)(y * 200u / (LH - HOR)));
    }
    {
        rgb_t brown = {120, 88, 58}, green = {50, 110, 55};
        pc_dry = brown;
        pc_stem = orch == OR_NIGHT ? mixc(green, night, 120) : green;
    }
}

/* the things in it: trees (ROOTS) on the hills, flowers (PETALS) in the grass, stars (STARS), clouds (CLOUDS) */
#define N_PL 64
typedef struct { int16_t x, y; uint8_t w, h, life, born, note, pad; } plant_t;
static plant_t pl[N_PL];
static uint32_t vis_r, frame;
static uint8_t span[13][13];                    /* a disc of radius r: half its width dy rows from the middle */
static int32_t cloud_x[N_PL];                   /* the clouds drift: x in 1/16 pixel */
static void plant_add(uint32_t w, uint32_t note, uint32_t vel, uint32_t x8)
{
    uint32_t i, pick = 0, lo = 999;
    int32_t x = x8 == 255u ? 8 + (int32_t)((frame * 37u + note * 11u) % 224u) : (int32_t)(x8 * 240u >> 8);
    plant_t *p;
    if (w != W_CLOUDS)
        for (i = 0; i < N_PL; i++) {            /* the same walker at the same place: it blooms again */
            p = &pl[i];
            if (p->life && p->w == w && p->x - x < 3 && x - p->x < 3) {
                p->life = 255; p->born = 0; p->note = (uint8_t)note;
                return;
            }
        }
    for (i = 0; i < N_PL; i++) {
        if (!pl[i].life) { pick = i; break; }
        if (pl[i].life < lo) { lo = pl[i].life; pick = i; }
    }
    p = &pl[pick];
    p->w = (uint8_t)w; p->x = (int16_t)x; p->note = (uint8_t)note; p->life = 255; p->born = 0;
    switch (w) {
    case W_ROOTS: p->y = hill_n[x < 0 ? 0 : x > 239 ? 239 : x]; p->h = (uint8_t)(6u + (note > 30u ? (note - 30u) / 2u : 0u)); break;
    case W_PETALS: {
        uint32_t r = (uint32_t)x * 7u + note * 13u;
        p->y = (int16_t)((r & 1u) ? PTH + 9 + (int32_t)(r % 19u) : HOR + 6 + (int32_t)(r % (PTH - HOR - 12)));
        p->h = (uint8_t)(4u + (note > 56u ? (note - 56u) / 2u : 0u) + vel / 40u);
        if (p->y > PTH) p->h = (uint8_t)(p->h + 4u);
        break;
    }
    case W_STARS: {
        int32_t y = HOR - 10 - ((int32_t)note - 66) * 3 / 2;
        p->y = (int16_t)(y < 4 ? 4 : y > HOR - 8 ? HOR - 8 : y);
        p->h = (uint8_t)(1u + vel / 45u);
        break;
    }
    default:
        p->y = (int16_t)(8 + (int32_t)(note % 5u) * 5);
        p->h = (uint8_t)(5u + vel / 32u);
        cloud_x[pick] = x * 16;
        break;
    }
}
FI void spx(int32_t x, int32_t y, int32_t y0, uint16_t c)       /* a pixel into the strip (c swapped) */
{
    if (x < 0 || x > 239 || y < y0 || y >= y0 + SROWS) return;
    strip[(y - y0) * 240 + x] = c;
}
static void sdisc(int32_t cx, int32_t cy, int32_t r, int32_t y0, uint16_t c)
{
    int32_t y, x;
    if (r > 12) r = 12;
    if (cy + r < y0 || cy - r >= y0 + SROWS) return;
    for (y = cy - r; y <= cy + r; y++) {
        int32_t dy = y > cy ? y - cy : cy - y, h = span[r][dy];
        if (y < y0 || y >= y0 + SROWS) continue;
        for (x = cx - h; x <= cx + h; x++) if (x >= 0 && x < 240) strip[(y - y0) * 240 + x] = c;
    }
}
static void srect(int32_t x0, int32_t yt, int32_t w, int32_t h, int32_t y0, uint16_t c)
{
    int32_t x, y;
    for (y = yt; y < yt + h; y++) {
        if (y < y0 || y >= y0 + SROWS) continue;
        for (x = x0; x < x0 + w; x++) if (x >= 0 && x < 240) strip[(y - y0) * 240 + x] = c;
    }
}
static rgb_t life_col(rgb_t c, const plant_t *p, rgb_t to)   /* fresh: brighter; old: fading toward to */
{
    rgb_t white = {255, 255, 255};
    if (p->born < 6u) return mixc(c, white, (int32_t)(6u - p->born) * 30);
    if (p->life < 90u) return mixc(c, to, (int32_t)(90u - p->life) * 256 / 90);
    return c;
}
static void draw_plant(const plant_t *p, uint32_t idx, int32_t y0, uint32_t pass)
{
    int32_t gh, x = p->x, y = p->y, grow = p->born < 10u ? (int32_t)p->born + 1 : 11;
    switch (p->w) {
    case W_ROOTS: {                             /* a tree on the near hills */
        int32_t th, r;
        rgb_t leaf = life_col(pc_leaf, p, pc_dry), trunk = {90, 64, 44};
        if (pass != 0u) return;
        gh = (int32_t)p->h * grow / 11;
        th = gh / 2 + 2;
        r = 2 + gh / 3;
        srect(x, y - th, 2, th + 1, y0, sw565(trunk));
        sdisc(x + 1, y - th - r + 2, r, y0, sw565(leaf));
        break;
    }
    case W_PETALS: {                            /* a flower: in front of the path or behind it */
        int32_t sh, droop = p->life < 60u ? (60 - (int32_t)p->life) / 12 : 0;
        rgb_t head = life_col(PC_COL[p->note % 12u], p, pc_dry), stem = life_col(pc_stem, p, pc_dry), eye = {250, 230, 120};
        if ((y > PTH) != (pass == 2u)) return;
        sh = (int32_t)p->h * grow / 11 - droop;
        if (sh < 2) sh = 2;
        srect(x, y - sh, 1, sh, y0, sw565(stem));
        if (sh > 5) { spx(x - 1, y - sh / 2, y0, sw565(stem)); spx(x + 1, y - sh / 2 + 1, y0, sw565(stem)); }
        sdisc(x, y - sh, p->y > PTH ? 2 : 1, y0, sw565(head));
        if (p->y > PTH) spx(x, y - sh, y0, sw565(eye));
        break;
    }
    case W_STARS: {                             /* a star that twinkles, then fades into the sky */
        int32_t a = p->life > 200u ? 3 : p->life > 120u ? 2 : 1, k;
        rgb_t sky = pal_sky[y < 0 ? 0 : y >= HOR ? HOR - 1 : y], c = {255, 245, 190};
        uint16_t col;
        if (pass != 0u) return;
        c = mixc(sky, c, (int32_t)p->life);
        col = sw565(c);
        if (((frame + idx * 3u) & 7u) == 0u && a > 1) a--;
        spx(x, y, y0, col);
        for (k = 1; k <= a; k++) { spx(x - k, y, y0, col); spx(x + k, y, y0, col); spx(x, y - k, y0, col); spx(x, y + k, y0, col); }
        break;
    }
    default: {                                  /* a cloud: three puffs, drifting with the wind */
        int32_t cx = cloud_x[idx] / 16, r = (int32_t)p->h * grow / 11;
        rgb_t sky = pal_sky[y < 0 ? 0 : y >= HOR ? HOR - 1 : y], c = {250, 250, 255};
        uint16_t col;
        if (pass != 0u) return;
        c = mixc(sky, c, (int32_t)p->life * 3 / 4);
        col = sw565(c);
        sdisc(cx - r, y + 2, r * 2 / 3 + 1, y0, col);
        sdisc(cx, y, r, y0, col);
        sdisc(cx + r, y + 2, r * 2 / 3 + 1, y0, col);
        break;
    }
    }
}
static void draw_walker(uint32_t w, int32_t y0)
{
    int32_t x = (int32_t)(vis_x[w] * 240.0f), yf = pth_y[x < 0 ? 0 : x > 239 ? 239 : x] + 2 + (int32_t)w - 1, f;
    uint32_t lp = (uint32_t)W_LEN[w] * W_DIV[w];
    uint16_t c = sw565(W_COL[w]), dk = sw565(mixc(W_COL[w], pal_ground[0], 128));
    f = run ? (int32_t)((uint32_t)(vis_x[w] * (float)lp * 2.0f) & 1u) : 0;
    srect(x - 1, yf - 9, 3, 3, y0, c);          /* the head */
    srect(x, yf - 6, 1, 4, y0, c);              /* the body */
    spx(x - 1, yf - 5, y0, c); spx(x + 1, yf - 5, y0, c);
    if (f) { spx(x - 1, yf - 2, y0, dk); spx(x - 2, yf - 1, y0, dk); spx(x + 1, yf - 2, y0, dk); spx(x + 1, yf - 1, y0, dk); }
    else { spx(x, yf - 2, y0, dk); spx(x - 1, yf - 1, y0, dk); spx(x + 1, yf - 2, y0, dk); spx(x + 2, yf - 1, y0, dk); }
}
static void draw_landscape(void)
{
    int32_t y0, y, x;
    uint32_t i, w;
    for (y0 = 0; y0 < LH; y0 += SROWS) {
        int32_t rows = LH - y0 < SROWS ? LH - y0 : SROWS;
        for (y = y0; y < y0 + rows; y++) {     /* the sky, the hills, the ground and the path */
            uint16_t *row = &strip[(y - y0) * 240];
            if (y < HOR) {
                uint16_t sky = sw565(pal_sky[y]), far = sw565(pc_far), nr = sw565(pc_near);
                for (x = 0; x < 240; x++) row[x] = y >= hill_n[x] ? nr : y >= hill_f[x] ? far : sky;
            } else {
                uint16_t g = sw565(pal_ground[y - HOR]), g2 = sw565(mixc(pal_ground[y - HOR], pc_leaf, 70)), pa = sw565(pc_path);
                for (x = 0; x < 240; x++) {
                    int32_t d = y - (int32_t)pth_y[x];
                    if (d >= -3 && d <= 3) row[x] = pa;
                    else row[x] = (((uint32_t)x * 7u + (uint32_t)y * 13u) % 17u) == 0u ? g2 : g;
                }
            }
        }
        for (i = 0; i < N_PL; i++) if (pl[i].life) draw_plant(&pl[i], i, y0, 0);
        for (i = 0; i < N_PL; i++) if (pl[i].life) draw_plant(&pl[i], i, y0, 1);
        for (w = 0; w < NW; w++) draw_walker(w, y0);
        for (i = 0; i < N_PL; i++) if (pl[i].life) draw_plant(&pl[i], i, y0, 2);
        H->blit(0, LY0 + y0, 240, rows, strip);
    }
}
static void age_plants(void)
{
    uint32_t i;
    static const uint8_t RATE[NW] = {1, 2, 4, 2};
    for (i = 0; i < N_PL; i++) {
        plant_t *p = &pl[i];
        if (!p->life) continue;
        if (p->born < 255u) p->born++;
        if (p->w == W_ROOTS && (frame & 1u)) continue;
        p->life = p->life > RATE[p->w] ? (uint8_t)(p->life - RATE[p->w]) : 0u;
        if (p->w == W_CLOUDS) {
            cloud_x[i] += 2 + (int32_t)P.wind / 8;
            if (cloud_x[i] > 260 * 16) cloud_x[i] -= 300 * 16;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the panel */
static const char *const SCALE_N[N_SCALE] = {"MAJOR", "LYDIAN", "MIXOLYDIAN", "DORIAN", "MINOR", "PENTATONIC",
                                             "MINOR PENTA", "IN SCALE"};
static const char *const ORCH_N[N_ORCH] = {"GARDEN", "NIGHT", "GLASS"};
static const char *const PLACE_N[N_PLACE] = {"MEADOW", "WOODS", "VALLEY", "CAVE"};
static const char *const NOTE_N[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static char toast[24];
static uint32_t toast_until;
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char t[12];
    int32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static void say(const char *a, const char *b)
{
    char *p = put_s(toast, a);
    if (b) { *p++ = ' '; put_s(p, b); }
    toast_until = H->ms() + 1400u;
}
static uint32_t season_of(uint32_t v) { return v < 25u ? 0u : v < 50u ? 1u : v < 75u ? 2u : 3u; }
static uint32_t drawn_head = ~0u, drawn_info = ~0u, drawn_dna = ~0u, drawn_knobs = ~0u, t_frame;
static void draw_head(void)
{
    H->fill(0, 0, 240, LY0, C_BLACK);
    H->text(4, 4, 140, 0, "WALK OF LIFE", rgb565(200, 235, 160), 0);
    H->text(140, 4, 96, 0, P.name, rgb565(170, 175, 190), 2);
}
static void draw_info(uint32_t now)
{
    char s[40], *p = s;
    if (toast_until > now) p = put_s(p, toast);
    else {
        uint32_t i;
        p = put_s(p, NOTE_N[cur_root % 12u]);
        *p++ = ' ';
        if (chord_mode) {
            p = put_s(p, "CHORD");
            for (i = 0; i < n_chord && i < 4u; i++) { *p++ = ' '; p = put_s(p, NOTE_N[chord[i] % 12u]); }
        } else p = put_s(p, SCALE_N[P.scale < N_SCALE ? P.scale : 0]);
        if (frozen) p = put_s(p, "  FROZEN");
    }
    *p = 0;
    H->fill(0, 144, 240, 20, C_BLACK);
    H->text(4, 146, 160, 0, s, toast_until > now ? rgb565(255, 230, 140) : rgb565(220, 225, 235), 0);
    p = put_s(s, "SEED ");
    put_u(p, P.seed);
    H->text(164, 146, 72, 0, s, rgb565(140, 150, 170), 2);
}
static void draw_dna(void)                      /* each walker's loop: the cells that sound, their heights, where it is */
{
    uint32_t w, i;
    H->cv_begin(240, 40, C_BLACK);
    for (w = 0; w < NW; w++) {
        uint32_t n = W_LEN[w], cw = 226u / n, thr = thr_of(w, P.growth), at = vis_cell[w];
        int32_t y = (int32_t)w * 10;
        rgb_t col = W_COL[w], off = {38, 40, 50}, black = {0, 0, 0};
        H->cv_rect(2, y + 1, 6, 8, c565(col));
        for (i = 0; i < n; i++) {
            const cell_t *c = &G.c[w][i];
            int32_t x = 12 + (int32_t)(i * cw), hb = 2 + (c->h - W_LO[w]) * 6 / (W_HI[w] - W_LO[w] + 1);
            if (c->p < thr) H->cv_rect(x, y + 9 - hb, (int32_t)cw - 2, hb, c565(mixc(black, col, 90 + (int32_t)c->v)));
            else H->cv_rect(x, y + 8, (int32_t)cw - 2, 1, c565(off));
            if (run && i == at) H->cv_rect(x, y, (int32_t)cw - 2, 1, C_WHITE);
        }
    }
    H->cv_blit(0, 164);
}
static void draw_knobs(void)
{
    static const char *const KN[4] = {"GROWTH", "MUTATION", "SEASON", "WIND"};
    const uint8_t v[4] = {P.growth, P.mutation, P.season, P.wind};
    uint32_t k;
    H->cv_begin(240, 36, C_BLACK);
    for (k = 0; k < 4u; k++) {
        int32_t x = (int32_t)(k & 1u) * 120, y = (int32_t)(k >> 1) * 18, tw, bx, bw;
        const char *name = k == 2u ? SEASON_N[season_of(P.season)] : KN[k];
        rgb_t col = W_COL[k == 0u ? 1u : k == 1u ? 0u : k == 2u ? 2u : 3u], dim = {45, 48, 60};
        H->cv_text(x + 4, y + 1, 0, name, c565(col));
        tw = HB_HOST_HAS(H, text_w) ? H->text_w(0, name) : 8 * 8;
        bx = x + 4 + tw + 6;
        bw = x + 116 - bx;
        if (bw < 12) { bx = x + 104; bw = 12; }
        H->cv_rect(bx, y + 6, bw, 6, c565(dim));
        H->cv_rect(bx, y + 6, bw * v[k] / 100, 6, c565(col));
    }
    H->cv_blit(0, 204);
}
static uint8_t key_held[27];
static void leds(void)
{
    uint32_t i;
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_FX, HB_BTN_LFO, HB_BTN_ENV, HB_BTN_SEQ, HB_BTN_PLAY, HB_BTN_REC,
                                   HB_BTN_SEL, HB_BTN_SAVE, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = (b == HB_BTN_PLAY && run) || (b == HB_BTN_REC && frozen) ||
                                   (b == HB_BTN_LFO && P.steps) || (b == HB_BTN_ENV && latch);
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) {                 /* the keys: held lit, the harmony's notes glowing */
        uint32_t n = 29u + 12u * (set.oct < 5u ? set.oct : 2u) + i;
        H->led(HB_LED_KEY(i), key_held[i] != HB_NO_NOTE ? 1u : ((cur_mask >> (n % 12u)) & 1u) ? 2u : 0u);
    }
}
static void draw(uint32_t full)
{
    uint32_t now = H->ms(), k;
    hb_key0(H, (int32_t)(29u + 12u * (set.oct < 5u ? set.oct : 2u)));
    if (need_full) { need_full = 0; full = 1; }
    if (full) {
        H->fill(0, 0, 240, 240, C_BLACK);
        drawn_head = drawn_info = drawn_dna = drawn_knobs = ~0u;
        t_frame = 0;
    }
    k = set.preset | (uint32_t)(P.name[0] + P.name[1] * 7 + P.name[2] * 31) << 8;
    if (k != drawn_head) { drawn_head = k; draw_head(); }
    k = cur_root | cur_mask << 4 | chord_mode << 16 | frozen << 17 | P.scale << 18 | (toast_until > now) << 22 |
        ((uint32_t)(toast[0] + toast[2] * 3 + toast[5] * 7) << 23 ^ P.seed << 9 ^ (uint32_t)n_chord << 28);
    if (k != drawn_info) { drawn_info = k; draw_info(now); }
    k = gen_rev * 31u + vis_tick * 7u + P.growth * 131u + run * 977u;
    if (k != drawn_dna) { drawn_dna = k; draw_dna(); }
    k = P.growth | P.mutation << 7 | P.season << 14 | P.wind << 21;
    if (k != drawn_knobs) { drawn_knobs = k; draw_knobs(); }
    if (now - t_frame >= 50u) {
        uint32_t s = P.season | P.orch << 8;
        t_frame = now;
        frame++;
        if (s != pal_key) { pal_key = s; build_palette(P.season, P.orch); }
        while (vis_r != visw) {                 /* what was played since: into the landscape */
            vis_t e = visq[vis_r & 31u];
            if (visw - vis_r > 32u) vis_r = visw - 32u;
            else { vis_r++; plant_add(e.w, e.note, e.vel, e.x); }
        }
        age_plants();
        if (HB_HOST_HAS(H, blit)) draw_landscape();
        leds();
#ifdef WALK_PROFILE
        {
            char pt[24], *pp = put_s(pt, "CPU ");
            pp = put_u(pp, prof_now);
            pp = put_s(pp, " MAX ");
            put_u(pp, prof_max);
            H->text(4, 28, 150, 0, pt, C_WHITE, 0);
        }
#endif
    }
    if (dirty && now - t_save > 2000u) {
        set.magic = SET_MAGIC;
        set.p = P;
        set.p.key = (uint8_t)cur_root;
        H->save(&set, sizeof set);
        dirty = 0;
    }
}

/* ------------------------------------------------------------------------------------------------ the controls */
static void knob(uint8_t *v, int32_t arg, uint32_t lo, uint32_t hi)
{
    int32_t x = (int32_t)*v + arg;
    *v = (uint8_t)(x < (int32_t)lo ? lo : x > (int32_t)hi ? hi : (uint32_t)x);
    touched();
}
static void key_down(uint32_t k, uint32_t vel)
{
    uint32_t note = hb_key_note(H, 29u + 12u * (set.oct < 5u ? set.oct : 2u) + k, k, vel ? vel : 100u);
    if (k < 27u) key_held[k] = (uint8_t)note;
    if (note != HB_NO_NOTE) push(EV_ON, note, vel ? vel : 100u);
}
static void key_up(uint32_t k)
{
    if (k < 27u && key_held[k] != HB_NO_NOTE) { push(EV_OFF, key_held[k], 0); key_held[k] = HB_NO_NOTE; }
}
static void key_play(uint32_t note, uint32_t vel) { push(vel ? EV_ON : EV_OFF, note, vel); }
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    char num[8];
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: key_down(id, (uint32_t)arg); return;
    case HB_EV_KEY_UP: key_up(id); return;
    case HB_EV_BTN_DOWN:
        switch (id) {
        case HB_BTN_EDIT: P.orch = (uint8_t)((P.orch + 1u) % N_ORCH); say(ORCH_N[P.orch], 0); break;
        case HB_BTN_FX: P.place = (uint8_t)((P.place + 1u) % N_PLACE); say(PLACE_N[P.place], 0); break;
        case HB_BTN_LFO: P.steps ^= 1u; say(P.steps ? "FOOTSTEPS" : "NO FOOTSTEPS", 0); break;
        case HB_BTN_ENV: push(EV_HOLD, !latch, 0); say(latch ? "HOLD OFF" : "HOLD", 0); return;
        case HB_BTN_SEQ:
            P.seed = 1u + H->rand() % 9999u;
            push(EV_REGEN, 0, 0);
            put_u(num, P.seed);
            say("NEW SEED", num);
            break;
        case HB_BTN_SEL: push(EV_LEAP, 0, 0); say("LEAP!", 0); return;
        case HB_BTN_PLAY: push(EV_RUN, !run, 0); return;
        case HB_BTN_REC: push(EV_FREEZE, !frozen, 0); say(frozen ? "GROWING" : "FROZEN", 0); return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.p[u].key = (uint8_t)cur_root;
            bank.g[u] = G;
            bank.has[u] = 1;
            bank.magic = BANK_MAGIC;
            if (H->bank_save(&bank, sizeof bank) == 0) {
                set.preset = (uint8_t)(N_PRESETS + u);
                num[0] = 'U'; num[1] = (char)('1' + u); num[2] = 0;
                say("SAVED IN", num);
                need_full = 1;
            }
            break;
        }
        case HB_BTN_OCT_DOWN: if (set.oct > 0u) set.oct--; break;
        case HB_BTN_OCT_UP: if (set.oct < 4u) set.oct++; break;
        default: return;
        }
        touched();
        return;
    case HB_EV_ENC:
        switch (id) {
        case HB_ENC_PRESETS: {
            int32_t v = (int32_t)set.preset + (arg > 0 ? 1 : -1);
            load_preset((uint32_t)(v < 0 ? 0 : v > N_PRESETS + N_USER - 1 ? N_PRESETS + N_USER - 1 : v));
            return;
        }
        case HB_ENC_ALGORITHM:
            knob(&P.tempo, arg, 40, 180);
            put_u(num, P.tempo);
            say("TEMPO", num);
            return;
        case HB_ENC_SELECT: knob(&P.scale, arg > 0 ? 1 : -1, 0, N_SCALE - 1); say(SCALE_N[P.scale], 0); return;
        case HB_ENC_KNOB1: knob(&P.growth, arg, 0, 100); return;
        case HB_ENC_KNOB2: knob(&P.mutation, arg, 0, 100); return;
        case HB_ENC_KNOB3: knob(&P.season, arg, 0, 100); return;
        case HB_ENC_KNOB4: knob(&P.wind, arg, 0, 100); return;
        default: return;
        }
    default: return;
    }
}
static void midi(uint32_t st_, uint32_t d1, uint32_t d2)
{
    switch (st_ & 0xF0u) {
    case 0x90: push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = ((float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f)); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) load_preset(d1); break;
    case 0xB0:
        switch (d1) {
        case 1: gust = (float)d2 * (1.0f / 127.0f); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:                                  /* the clock, in the audio interrupt (HB_F_MIDI_RT) */
        if (st_ == 0xF8u) { clk_cnt++; clk_seen = sample_ctr ? sample_ctr : 1u; if (clk_cnt % 6u == 0u) pending_steps++; }
        else if (st_ == 0xFAu) {
            clk_seen = sample_ctr ? sample_ctr : 1u;   /* the clock leads from here: no step of our own before its first tick */
            run = 1; tick = ~0u; clk_cnt = 23u; pending_steps = 0;   /* step 0 on the first clock after Start */
        }
        else if (st_ == 0xFBu) { clk_seen = sample_ctr ? sample_ctr : 1u; run = 1; }
        else if (st_ == 0xFCu) run = 0;
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }

static int init(const hb_host_t *h)
{
    uint32_t i, r, dy;
    H = h;
    hb_play_entry(H, key_play);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (r = 0; r < 13u; r++)                   /* the discs' widths, without a square root */
        for (dy = 0; dy < 13u; dy++) {
            uint32_t x = 0;
            if (dy > r) { span[r][dy] = 0; continue; }
            while ((x + 1u) * (x + 1u) + dy * dy <= r * r + r) x++;
            span[r][dy] = (uint8_t)x;
        }
    reso_set(&cr_q, 2600.0f, 0.0015f);
    reso_set(&wd_q, 600.0f, 0.004f);
    for (i = 0; i < NPV; i++) pv[i].k.d = 100.0f;
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) { bank.p[i] = PRESETS[i]; bank.has[i] = 0; }
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) { patch_fix(&bank.p[i]); garden_fix(&bank.g[i]); bank.has[i] = bank.has[i] ? 1u : 0u; }
    patch_fix(&set.p);
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    P = set.p;
    derive();
    derived_rev = patch_rev;
    cur_root = P.key;
    harmony();
    if (set.preset >= N_PRESETS && bank.has[set.preset - N_PRESETS] &&
        bank.p[set.preset - N_PRESETS].seed == P.seed) G = bank.g[set.preset - N_PRESETS];
    else garden_grow(P.seed);
    run = 0; latch = ped = 0; n_phys = 0; n_chord = 0; dirty = 0; frozen = 0;
    build_world();
    need_full = 1;
    show_name();
    H->log("walkoflife: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "WALK OF LIFE", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
