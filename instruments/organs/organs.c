/* SPDX-License-Identifier: GPL-3.0-only */
/* ORGANS IMPLANT: ten organs for fm1-dock, made for Emuwave, each one transplanted into an organ of the body.
 *
 *   HEART      a tonewheel drawbar organ: sine drawbars, the key click, the percussion, the turning speaker
 *   LARYNX     an Italian combo organ, bright and reedy, as on "Walk of Life" (an accordion played on an organ)
 *   LUNGS      a cathedral's pipe organ: the principal chorus, the chiff of each pipe, the wind, a huge stone room
 *   DIAPHRAGM  a harmonium: free reeds, the bellows pumped by feet, never quite even
 *   EAR        a chapel's small positive organ: stopped flutes, close and sweet
 *   EYE        a theatre organ: the tibia and its deep tremulant, the silent pictures' organ
 *   NOSE       a sixties combo organ, thin and nasal, for the garage
 *   STOMACH    a steam calliope: whistles, steam, a little out of tune
 *   GUTS       a seventies home organ, with its rhythm box (bossa, waltz, cha-cha...)
 *   BRAIN      a string machine: the organ turning into a synthesizer, its ensemble
 * One engine plays them all: eight stops (16' 8' 5 1/3' 4' 2 2/3' 2' 1 3/5' 1', each 0..8 as drawbars are) of the
 * organ's own pipe or wheel (a sine, a principal, a stopped flute, a reed, a square ...), summed into band-limited
 * wavetables whenever a stop moves; the key click or the pipe's chiff, the percussion, vibrato and tremulant, the
 * turning speaker (horn and drum, slow and fast, with their inertia), an ensemble, a drive, the room.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          play; OCT- / OCT+ the octave
 *   EDIT STOPS    16', 8', 5 1/3', 4'                                   ALGORITHM is the swell pedal
 *   GLO STOPS     2 2/3', 2', 1 3/5', 1'                                SELECT transplants another organ (the type)
 *   ENV VOICE     ATTACK, RELEASE, CHIFF (the key click on wheels), PERC
 *   LFO MOTION    VIBRATO, RATE, ROTOR, ENSEMBLE
 *   FX ROOM       REVERB, SIZE, DRIVE, TONE
 *   SEQ RHYTHM    RHYTHM, TEMPO, DRUMS, WIND
 *   PLAY          the rhythm box runs or stops; SEL: the speaker slow / fast; REC: HOLD; ARP: the next rhythm
 *   PRESETS       the ten organs, then USER 1-4; SAVE: the sound into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 the speaker fast (64 up), CC 7 volume, CC 11 the swell, CC 64 sustain, PC the
 * sound; start / continue / stop and the clock (F8) run the rhythm box.
 *
 * The screen: each organ is an anatomical plate (painted with ChatGPT's image generator, organs_art.h), alive: the
 * heart beats with the speaker, the larynx trembles, the lungs breathe as you hold, the diaphragm pumps, the ear
 * rings, the eye blinks behind its curtains, the nose sniffs, the stomach gurgles and steams, the guts squeeze to the
 * beat, the brain sparks. A new organ comes in as a transplant.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "organs_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define NV 10
#define BLK 16
#define PI 3.14159265f
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f

/* ------------------------------------------------------------------------------------------------ the organs */
enum { T_HEART, T_LARYNX, T_LUNGS, T_DIAPHRAGM, T_EAR, T_EYE, T_NOSE, T_STOMACH, T_GUTS, T_BRAIN, N_TYPE };
enum { W_SINE, W_COMBO, W_PIPE, W_REED, W_FLUTE, W_TIBIA, W_NASAL, W_CALLIOPE, W_HOME, W_SAW };
#define F_CLICK 1u                              /* CHIFF is the key click (a wheel organ), not a pipe's chiff */
#define F_TREM 2u                               /* the vibrato brings a tremulant with it */
#define F_BELLOWS 4u                            /* the wind is pumped: the level breathes, unevenly */
#define F_WOBBLE 8u                             /* each pipe a little out of tune, and drifting */
typedef struct { const char *organ, *inst, *fig; uint8_t wave, flags; uint16_t accent; } type_t;
static const type_t TYPES[N_TYPE] = {
    {"HEART", "TONEWHEEL ORGAN", "I", W_SINE, F_CLICK, HB_RGB(230, 70, 60)},
    {"LARYNX", "ITALIAN COMBO", "II", W_COMBO, 0, HB_RGB(240, 90, 90)},
    {"LUNGS", "CATHEDRAL PIPES", "III", W_PIPE, 0, HB_RGB(240, 200, 80)},
    {"DIAPHRAGM", "HARMONIUM", "IV", W_REED, F_BELLOWS, HB_RGB(210, 80, 80)},
    {"EAR", "CHAPEL ORGAN", "V", W_FLUTE, 0, HB_RGB(240, 170, 90)},
    {"EYE", "THEATRE ORGAN", "VI", W_TIBIA, F_TREM, HB_RGB(240, 200, 90)},
    {"NOSE", "GARAGE COMBO", "VII", W_NASAL, 0, HB_RGB(255, 140, 50)},
    {"STOMACH", "STEAM CALLIOPE", "VIII", W_CALLIOPE, F_WOBBLE, HB_RGB(240, 190, 70)},
    {"GUTS", "HOME ORGAN", "IX", W_HOME, F_CLICK, HB_RGB(240, 150, 120)},
    {"BRAIN", "STRING MACHINE", "X", W_SAW, 0, HB_RGB(170, 120, 255)},
};

/* ------------------------------------------------------------------------------------------------ the patch */
enum { RH_OFF, RH_ROCK, RH_BOSSA, RH_WALTZ, RH_SWING, RH_SLOW, RH_MARCH, RH_CHACHA, RH_DISCO, N_RH };
typedef struct {
    uint8_t s16, s8, s5, s4;                    /* the stops, 0..8 */
    uint8_t s3, s2, s1h, s1;
    uint8_t attack, release, chiff, perc;
    uint8_t vibrato, rate, rotor, ensemble;
    uint8_t reverb, size, drive, tone;
    uint8_t rhythm, tempo, drums, wind;
    uint8_t type, pad[3];
    char name[12];
} patch_t;
#define N_PRESETS 10
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* 16 8  5  4   3  2  1h 1   atk rel chf prc  vib rat rot ens  rev siz drv ton  rhythm      bpm drm wnd  type */
    {8, 8, 8, 0,  0, 0, 0, 0,  0,  6,  45, 55,  0,  50, 85, 25,  20, 40, 30, 75,  RH_ROCK,   104, 70, 0,  T_HEART, {0}, "HEART"},
    {0, 8, 0, 6,  0, 5, 0, 3,  2,  8,  0,  0,   22, 72, 0,  40,  25, 35, 12, 85,  RH_ROCK,   172, 70, 0,  T_LARYNX, {0}, "LARYNX"},
    {6, 8, 0, 6,  4, 5, 0, 3,  38, 34, 55, 0,   0,  30, 0,  0,   85, 95, 0,  70,  RH_WALTZ,  76,  55, 22, T_LUNGS, {0}, "LUNGS"},
    {0, 8, 0, 4,  0, 0, 0, 0,  45, 26, 12, 0,   0,  40, 0,  20,  30, 40, 6,  55,  RH_WALTZ,  92,  60, 28, T_DIAPHRAGM, {0}, "DIAPHRAGM"},
    {0, 8, 0, 6,  0, 4, 3, 0,  26, 22, 65, 0,   0,  40, 0,  0,   45, 50, 0,  65,  RH_WALTZ,  84,  55, 18, T_EAR, {0}, "EAR"},
    {7, 8, 0, 7,  3, 5, 0, 2,  14, 32, 0,  0,   60, 46, 0,  12,  50, 62, 0,  70,  RH_SWING,  112, 65, 0,  T_EYE, {0}, "EYE"},
    {0, 8, 0, 7,  0, 0, 0, 4,  1,  5,  0,  0,   30, 66, 0,  0,   20, 30, 28, 90,  RH_ROCK,   132, 75, 0,  T_NOSE, {0}, "NOSE"},
    {0, 8, 0, 3,  0, 0, 0, 0,  20, 16, 35, 0,   16, 55, 0,  0,   25, 45, 10, 75,  RH_MARCH,  116, 70, 45, T_STOMACH, {0}, "STOMACH"},
    {4, 8, 0, 6,  0, 4, 0, 0,  3,  15, 12, 40,  35, 50, 35, 20,  30, 40, 0,  70,  RH_BOSSA,  112, 75, 0,  T_GUTS, {0}, "GUTS"},
    {4, 8, 0, 6,  0, 0, 0, 0,  55, 50, 0,  0,   10, 50, 0,  85,  55, 70, 0,  60,  RH_DISCO,  118, 70, 0,  T_BRAIN, {0}, "BRAIN"},
};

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
FI int32_t ifloor(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }
FI float frac(float x) { return x - (float)ifloor(x); }
FI float em1(float x)                          /* 1 - e^-x. By its series when x is small: fexp2 is 0.08 % off just under 0,
                                                 * which made every time over 30 ms come out as 30 ms */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float k_of_s(float sec)
{
    if (sec < 0.0001f) return 1.0f;
    return em1(1.0f / (sec * SR));
}
FI float fsqrt(float x)
{
    fu_t u;
    if (x <= 0.0f) return 0.0f;
    u.f = x;
    u.i = 0x1FBD1DF5 + (u.i >> 1);
    u.f = 0.5f * (u.f + x / u.f);
    return 0.5f * (u.f + x / u.f);
}
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
static uint32_t seed = 19631008u;
FI float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
FI float dnz(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }

/* ------------------------------------------------------------------------------------------------ the tables */
/* one period of the 16' (so every stop is a whole harmonic of it), at five bandwidths: a voice reads the one whose
 * top harmonic stays under the ear's. Built in the main loop into the table not playing, then swapped */
#define TL 1024u
#define NLV 5
#define NH 128u
static float tabA[NLV][TL + 1u], tabB[NLV][TL + 1u];
static float (*volatile tab_front)[TL + 1u] = tabA;
static float sintab[TL];
static const uint16_t LV_TOP[NLV] = {128, 64, 32, 16, 8};
static const uint8_t STOP_MUL[8] = {1, 2, 3, 4, 6, 8, 10, 16};       /* 16' 8' 5 1/3' 4' 2 2/3' 2' 1 3/5' 1' */
static float wave_h(uint32_t w, uint32_t k)    /* harmonic k of one pipe (or wheel) of the organ */
{
    float fk = (float)k, ik = 1.0f / fk;
    switch (w) {
    case W_SINE: return k == 1u ? 1.0f : 0.0f;
    case W_TIBIA: return k == 1u ? 1.0f : k == 2u ? 0.1f : k == 3u ? 0.05f : 0.0f;
    case W_CALLIOPE: return k == 1u ? 1.0f : k == 2u ? 0.35f : k == 3u ? 0.18f : k == 4u ? 0.08f : k == 5u ? 0.04f : 0.0f;
    case W_PIPE: if (k > 14u) return 0.0f; return ik * fsqrt(ik) * (k & 1u ? 1.0f : 0.75f);
    case W_FLUTE: if (k > 9u) return 0.0f; return k & 1u ? ik * ik : k == 2u ? 0.08f : 0.0f;
    case W_COMBO: if (k > 48u) return 0.0f; return k & 1u ? ik : 0.45f * ik;
    case W_NASAL: if (k > 40u) return 0.0f; return ik * (k >= 4u && k <= 10u ? 2.4f : 1.0f);
    case W_REED: { float s; if (k > 48u) return 0.0f; s = fsin1(frac(fk * 0.06f)); return fabsf_(s) * ik * 1.6f; }
    case W_HOME: return k == 1u ? 1.0f : (k & 1u) && k <= 15u ? 0.3f * ik : 0.0f;
    case W_SAW: if (k > 64u) return 0.0f; return ik;
    default: return 0.0f;
    }
}
static const float DB_AMP[9] = {0.0f, 0.0884f, 0.125f, 0.177f, 0.25f, 0.354f, 0.5f, 0.707f, 1.0f};   /* 3 dB a step */
static uint32_t built_sig = ~0u;
static void build_tables(const uint8_t *stops, uint32_t wave)
{
    float A[NH + 1u], peak = 0.0001f, total = 0.0f, g;
    float (*t)[TL + 1u] = tab_front == tabA ? tabB : tabA;
    uint32_t s, k, n, i, lv;
    for (n = 0; n <= NH; n++) A[n] = 0.0f;
    for (s = 0; s < 8u; s++) {
        float a = DB_AMP[stops[s] > 8u ? 8u : stops[s]];
        if (a <= 0.0f) continue;
        total += a;
        for (k = 1; STOP_MUL[s] * k <= NH; k++) {
            float h = wave_h(wave, k);
            if (h != 0.0f) A[STOP_MUL[s] * k] += a * h;
        }
    }
    for (lv = 0; lv < NLV; lv++) {
        uint32_t top = LV_TOP[lv];
        float *tt = t[lv];
        for (i = 0; i < TL; i++) {
            float x = 0.0f;
            for (n = 1; n <= top; n++) if (A[n] != 0.0f) x += A[n] * sintab[(n * i) & (TL - 1u)];
            tt[i] = x;
            if (!lv && fabsf_(x) > peak) peak = fabsf_(x);
        }
    }
    g = (0.62f + 0.38f * clampf(total * 0.5f, 0.0f, 1.0f)) / peak;    /* more stops a little louder, never over */
    if (total <= 0.0f) g = 0.0f;
    for (lv = 0; lv < NLV; lv++) {
        for (i = 0; i < TL; i++) t[lv][i] *= g;
        t[lv][TL] = t[lv][0];
    }
    tab_front = t;
}

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
typedef struct {
    float ph, inc0, inc, amp, perc, nz, drift, det;
    uint32_t lv, age;
    uint8_t stage, key;                          /* stage: 0 off, 1 attack, 2 held, 4 release */
} voice_t;
static voice_t vo[NV];
static uint32_t age_ctr;
static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float ka, kr, chiff, kperc, perc, knz, vib, vrate, rotor, ens, rev, fb, drive, tone, step_inc, drums, wind;
    uint32_t type, flags, rhythm, spb;
} D;

enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_FAST };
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

static uint8_t held[128], n_held;
static uint32_t phys[4], n_phys, hold, latch, ped;
static volatile uint32_t run, fast, step = 63u, bar;
static float step_ph, step_len = 1.0f;
static uint32_t clk_cnt, clk_seen, pending_steps, sample_ctr;
static float vgain = 0.16f;                     /* the voices' sum: a little less as a chord fills (an eight-note chord, clean) */
static float bend, chvol = 1.0f, swell = 1.0f, swell_s = 1.0f, vib_ph, bel = 1.0f, bel_t = 1.0f;
static uint32_t bel_cnt;
static float tone_l, wn_a, wn_b, dc_xl, dc_yl, dc_xr, dc_yr, ck_lp;
/* the turning speaker: the horn (over 800 Hz, through a short delay for its Doppler) and the drum */
#define HN_N 128u
static float hn_buf[HN_N];
static uint32_t hn_w;
static float xo_lo, horn_ph, drum_ph, horn_hz = 0.8f, drum_hz = 0.7f;
/* the ensemble: three taps swinging slow and fast */
#define EN_N 1024u
static float en_buf[EN_N];
static uint32_t en_w;
static float en_ph1, en_ph2;
/* the room: four combs and two allpasses a side, at half rate */
#define CB_N 2048u
static float cb[4][CB_N];
static uint32_t cb_len[4], cb_w;
static float cb_lp[4];
static const uint16_t CB_BASE[4] = {1116, 1188, 1277, 1356};
#define AP_N 512u
static float ap[4][AP_N];
static const uint16_t AP_LEN[4] = {278, 220, 290, 232};
static uint32_t ap_w[4], half;
static float rv_acc, rv_l, rv_r;
/* the rhythm box */
static float k_ph, k_pe, k_amp, k_g;
static float s_p1, s_tone, s_nz, s_lp, s_bp, s_g;
static float h_amp, h_lp, h_lp2, h_g, h_k;
static float c_ph, c_amp, c_g;

static volatile float vis_amp, vis_peak, vis_beat, vis_horn, vis_bel, vis_on;
static volatile uint32_t vis_step, vis_count;

/* ------------------------------------------------------------------------------------------------ the voices */
static void derive(void)
{
    const patch_t *p = &P;
    uint32_t bpm = p->tempo < 40u ? 40u : p->tempo, i;
    float a = (float)p->attack * 0.01f, r = (float)p->release * 0.01f, sz;
    D.type = p->type < N_TYPE ? p->type : 0u;
    D.flags = TYPES[D.type].flags;
    D.ka = k_of_s((0.0015f + 0.6f * a * a) * 0.33f) * 1.0f;
    D.kr = k_of_s((0.008f + 1.5f * r * r) * 0.33f);
    D.chiff = (float)p->chiff * 0.01f;
    D.knz = k_of_s(D.flags & F_CLICK ? 0.0025f : 0.03f);
    D.perc = (float)p->perc * 0.009f;
    D.kperc = k_of_s(0.12f + (float)p->perc * 0.003f);
    D.vib = (float)p->vibrato * 0.0035f;                      /* semitones, up to 0.35 */
    D.vrate = 4.5f + (float)p->rate * 0.035f;                  /* 4.5 .. 8 Hz */
    D.rotor = (float)p->rotor * 0.01f;
    D.ens = (float)p->ensemble * 0.008f;
    D.rev = (float)p->reverb * 0.0075f;
    sz = 0.5f + (float)p->size * 0.009f;
    for (i = 0; i < 4u; i++) { cb_len[i] = (uint32_t)((float)CB_BASE[i] * sz * 0.62f); if (cb_len[i] > CB_N - 1u) cb_len[i] = CB_N - 1u; }
    D.fb = 0.72f + (float)p->size * 0.0024f;
    D.drive = (float)p->drive * 0.01f;
    D.tone = em1(2.0f * PI * (300.0f * fexp2((float)p->tone * 0.06f)) * ISR);
    if (D.tone > 1.0f) D.tone = 1.0f;
    D.rhythm = p->rhythm < N_RH ? p->rhythm : 0u;
    D.spb = D.rhythm == RH_WALTZ || D.rhythm == RH_SWING || D.rhythm == RH_SLOW ? 3u : 4u;
    D.step_inc = (float)bpm * (float)D.spb / 60.0f * ISR;
    D.drums = (float)p->drums * 0.01f;
    D.wind = (float)p->wind * 0.01f;
}
static uint32_t gated(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NV; i++) if (vo[i].stage == 1u || vo[i].stage == 2u) n++;
    return n;
}
static void v_start(voice_t *v, uint32_t note, uint32_t vel)
{
    uint32_t legato = gated();
    v->key = (uint8_t)note;
    v->age = ++age_ctr;
    if (v->stage == 0u) { v->ph = 0.0f; v->amp = 0.0f; }
    v->stage = 1;
    v->nz = D.chiff * (D.flags & F_CLICK ? 0.9f : 0.55f) * (0.7f + 0.3f * (float)vel * (1.0f / 127.0f));
    v->perc = legato ? 0.0f : D.perc;            /* the percussion fires only on a fresh chord, as on the wheels */
    v->det = D.flags & F_WOBBLE ? noise() * 0.012f : 0.0f;
    v->drift = 0.0f;
    vis_on = 1.0f;
}
static void trig(uint32_t note, uint32_t vel)
{
    uint32_t i, best = 0, bestage = ~0u;
    if (note > 127u) return;
    for (i = 0; i < NV; i++) if (vo[i].key == note && vo[i].stage) { v_start(&vo[i], note, vel); return; }
    for (i = 0; i < NV; i++) if (!vo[i].stage) { v_start(&vo[i], note, vel); return; }
    for (i = 0; i < NV; i++) if (vo[i].stage == 4u && vo[i].age < bestage) { best = i; bestage = vo[i].age; }
    if (bestage == ~0u)
        for (i = 0; i < NV; i++) if (vo[i].age < bestage) { best = i; bestage = vo[i].age; }
    v_start(&vo[best], note, vel);
}
static void untrig(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].key == note && vo[i].stage && vo[i].stage != 4u) vo[i].stage = 4;
}
static void all_voices_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 4;
}
static void held_add(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < n_held; i++) if (held[i] == note) return;
    if (n_held < 128u) held[n_held++] = (uint8_t)note;
}
static void held_del(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < n_held; i++)
        if (held[i] == note) { held[i] = held[--n_held]; return; }
}
FI uint32_t phys_has(uint32_t n) { return phys[n >> 5] >> (n & 31u) & 1u; }

/* ------------------------------------------------------------------------------------------------ the rhythm box */
enum { DRM_KICK, DRM_SNARE, DRM_HAT, DRM_CLAVE };
static void hit(uint32_t which, float g)
{
    switch (which) {
    case DRM_KICK: k_ph = 0.0f; k_pe = 1.0f; k_amp = 1.0f; k_g = g; vis_beat = 1.0f; break;
    case DRM_SNARE: s_tone = 1.0f; s_nz = 1.0f; s_g = g; break;
    case DRM_HAT: h_amp = 0.6f; h_k = k_of_s(0.03f); h_g = g; break;
    case DRM_CLAVE: c_ph = 0.0f; c_amp = 1.0f; c_g = g; break;
    default: break;
    }
}
/* a character a step: X a beat, x a soft one; kick, snare, hat, clave (the clave is the cowbell's and the rim's) */
typedef struct { const char *k, *s, *h, *c; uint8_t len; } pattern_t;
static const pattern_t RHYTHMS[N_RH] = {
    {"", "", "", "", 16},
    {"X.....x.X.x.....", "....X.......X...", "X.x.X.x.X.x.X.x.", "................", 16},   /* ROCK */
    {"X..xX..xX..xX..x", "................", "xxxxxxxxxxxxxxxx", "X..X..X...X.X...", 16},   /* BOSSA NOVA */
    {"X.....", "..x.x.", "x.x.x.", "......", 6},                                           /* WALTZ: 3/4 */
    {"X..x..X..x..", "...x.....x..", "X..X.xX..X.x", "............", 12},                  /* SWING: in triplets */
    {"X.....X..x..", "...X.....X..", "xxxxxxxxxxxx", "............", 12},                  /* SLOW ROCK: 12/8 */
    {"X...X...X...X...", "X.xxX.x.X.xxX.xx", "................", "................", 16},   /* MARCH */
    {"X.......X.......", "....x.....X.X...", "X.x.X.x.X.x.X.x.", "x...x...x...x...", 16},   /* CHA-CHA */
    {"X...X...X...X...", "....X.......X...", ".x.x.x.x.x.x.x.x", "......x.......x.", 16},   /* DISCO */
};
static const char *const RH_N[N_RH] = {"OFF", "ROCK", "BOSSA", "WALTZ", "SWING", "SLOW ROCK", "MARCH", "CHA-CHA", "DISCO"};
static void drums_step(uint32_t s)
{
    const pattern_t *q = &RHYTHMS[D.rhythm];
    const char *ln[4];
    uint32_t i;
    float g = D.drums;
    if (!q->len || g <= 0.0f) return;
    s %= q->len;
    vis_step = s;
    ln[0] = q->k; ln[1] = q->s; ln[2] = q->h; ln[3] = q->c;
    for (i = 0; i < 4u; i++) {
        char c = ln[i][s];
        if (c == 'X') hit(i, g);
        else if (c == 'x') hit(i, g * 0.5f);
    }
}
static void on_step(void)
{
    step = step + 1u;
    if (RHYTHMS[D.rhythm].len && step % RHYTHMS[D.rhythm].len == 0u) bar++;
    if (run) drums_step(step);
}

static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, i;
        evr++;
        switch (k) {
        case EV_ON:
            if (hold && !ped && !n_phys) {       /* a new chord after a latched one lets the old one go */
                for (i = 0; i < n_held; i++) untrig(held[i]);
                n_held = 0;
            }
            if (!phys_has(a)) { phys[a >> 5] |= 1u << (a & 31u); n_phys++; }
            held_add(a);
            trig(a, b);
            break;
        case EV_OFF:
            if (phys_has(a)) { phys[a >> 5] &= ~(1u << (a & 31u)); n_phys--; }
            if (hold) break;
            held_del(a);
            untrig(a);
            break;
        case EV_HOLD:                           /* a: on or off; 2: from the pedal (CC 64), else REC */
            if (a & 2u) ped = a & 1u; else latch = a & 1u;
            hold = latch | ped;
            if (!hold)
                for (i = 0; i < n_held;) {
                    if (phys_has(held[i])) { i++; continue; }
                    untrig(held[i]);
                    held_del(held[i]);
                }
            break;
        case EV_RUN:
            run = a;
            if (a) { step = ~0u; step_ph = 0.999f; bar = 0; }
            break;
        case EV_FAST: fast = a; break;
        case EV_ALLOFF:
            all_voices_off();
            n_held = 0;
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            n_phys = 0;
            break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
static void block(int32_t *out, uint32_t n, float (*tabs)[TL + 1u])
{
    uint32_t i, j, cnt = 0;
    float xb[BLK], nb[BLK], vm, vsin, trem, peak = 0.0f, asum = 0.0f, ht, dt, ka = D.ka, kr = D.kr, knz = 1.0f - D.knz,
          kp = 1.0f - D.kperc, wob = D.flags & F_WOBBLE ? 1.0f : 0.0f;
    int midi_clk = sample_ctr - clk_seen < 22050u && clk_seen;

    /* the block's motions: the vibrato (and its tremulant), the bellows, the speaker's speeds */
    vib_ph = wrap1(vib_ph + D.vrate * (float)BLK * ISR);
    vsin = fsin1(vib_ph);
    vm = 1.0f + 0.0578f * D.vib * vsin;          /* 2^(v/12) near 1 */
    trem = D.flags & F_TREM ? 1.0f - 1.6f * D.vib * (0.5f + 0.5f * vsin) : 1.0f;
    if (D.flags & F_BELLOWS) {
        if (++bel_cnt >= 900u) { bel_cnt = 0; bel_t = 0.72f + 0.28f * (0.5f + 0.5f * noise()); }   /* a push of the feet */
        bel += (bel_t - bel) * 0.012f;
    } else bel += (1.0f - bel) * 0.05f;
    ht = fast ? 6.7f : 0.8f;
    dt = fast ? 5.8f : 0.66f;
    horn_hz += (ht - horn_hz) * (ht > horn_hz ? 0.0125f : 0.009f);       /* the horn takes ~1.5 s, the drum ~4 s */
    drum_hz += (dt - drum_hz) * (dt > drum_hz ? 0.0042f : 0.0032f);
    swell_s += (swell - swell_s) * 0.08f;
    for (j = 0; j < NV; j++) {
        voice_t *w = &vo[j];
        float hz, top;
        if (!w->stage) continue;
        if (wob > 0.0f) w->drift += (noise() * 0.6f - w->drift) * 0.01f;
        hz = note_hz((float)w->key + bend + (w->det + w->drift * 0.25f) * wob * 1.0f);
        w->inc0 = hz * 0.5f * ISR;
        w->inc = w->inc0 * vm;
        top = 38000.0f / hz;
        w->lv = top >= 128.0f ? 0u : top >= 64.0f ? 1u : top >= 32.0f ? 2u : top >= 16.0f ? 3u : 4u;
    }
    if (!midi_clk)
        for (i = 0; i < n; i++) {
            step_ph += D.step_inc;
            if (step_ph >= step_len) { step_ph -= step_len; on_step(); }
        }

    for (i = 0; i < n; i++) { xb[i] = 0.0f; nb[i] = 0.0f; }
    for (j = 0; j < NV; j++) {
        voice_t *w = &vo[j];
        const float *t;
        float ph, inc, amp, perc, nz;
        uint32_t st = w->stage, clickk = D.flags & F_CLICK;
        if (!st) continue;
        t = tabs[w->lv];
        ph = w->ph; inc = w->inc; amp = w->amp; perc = w->perc; nz = w->nz;
        for (i = 0; i < n; i++) {
            float x, fr, s;
            uint32_t ii;
            if (st == 1u) { amp += (1.04f - amp) * ka; if (amp >= 1.0f) { amp = 1.0f; st = 2u; } }
            else if (st == 4u) { amp -= amp * kr; if (amp < 0.0002f) { amp = 0.0f; st = 0u; break; } }
            ph += inc; if (ph >= 1.0f) ph -= 1.0f;
            x = ph * (float)TL;
            ii = (uint32_t)x;
            fr = x - (float)ii;
            s = t[ii] + fr * (t[ii + 1u] - t[ii]);
            if (perc > 0.0004f) { s += perc * fsin1(frac(ph * 6.0f)); perc *= kp; }   /* the 2 2/3', fading */
            if (nz > 0.0004f) {
                float z = noise();
                nb[i] += clickk ? z * nz : z * nz * (0.4f + fsin1(frac(ph * 4.0f)));   /* the click, or the chiff */
                nz *= knz;
            }
            xb[i] += s * amp;
        }
        w->ph = ph; w->amp = amp; w->perc = perc; w->nz = nz; w->stage = (uint8_t)st;
        if (st) { cnt++; asum += amp; }
    }

    {
        float tg = cnt > 3u ? 0.16f / (1.0f + 0.07f * (float)(cnt - 3u)) : 0.16f;
        vgain += (tg - vgain) * 0.2f;
    }
    for (i = 0; i < n; i++) {
        float x = xb[i] * vgain, l, r, d, z;
        ck_lp += (nb[i] - ck_lp) * 0.5f;         /* (the click's top taken off) */
        x += ck_lp * 0.09f;
        /* the wind in the pipes, the steam in the whistles */
        if (D.wind > 0.0f && asum > 0.0f) {
            z = noise();
            wn_a += (z - wn_a) * 0.25f;
            wn_b += (z - wn_b) * 0.04f;
            x += (wn_a - wn_b) * D.wind * clampf(asum, 0.0f, 1.5f) * 0.06f;
        }
        x *= trem * bel * swell_s;
        if (D.drive > 0.0f) x = sat(x * (1.0f + 3.5f * D.drive)) * (1.0f / (1.0f + 1.6f * D.drive)) * (1.0f + 0.8f * D.drive);
        tone_l += (x - tone_l) * D.tone;
        x = tone_l;
        l = r = x;
        /* the turning speaker */
        if (D.rotor > 0.0f) {
            float hi, hs, hc, ds, dc, dl, dr, fr, tl, tr;
            uint32_t il, ir;
            xo_lo += (x - xo_lo) * 0.108f;
            hi = x - xo_lo;
            hn_buf[hn_w & (HN_N - 1u)] = hi;
            horn_ph = wrap1(horn_ph + horn_hz * ISR);
            drum_ph = wrap1(drum_ph + drum_hz * ISR);
            hs = fsin1(horn_ph); hc = fsin1(wrap1(horn_ph + 0.25f));
            ds = fsin1(drum_ph); dc = fsin1(wrap1(drum_ph + 0.25f));
            dl = 24.0f + 14.0f * hc;             /* the horn coming at the left microphone, then going */
            dr = 24.0f - 14.0f * hs;
            il = (uint32_t)dl; fr = dl - (float)il;
            tl = hn_buf[(hn_w - il) & (HN_N - 1u)] * (1.0f - fr) + hn_buf[(hn_w - il - 1u) & (HN_N - 1u)] * fr;
            ir = (uint32_t)dr; fr = dr - (float)ir;
            tr = hn_buf[(hn_w - ir) & (HN_N - 1u)] * (1.0f - fr) + hn_buf[(hn_w - ir - 1u) & (HN_N - 1u)] * fr;
            hn_w++;
            tl *= 0.62f + 0.38f * hs;
            tr *= 0.62f - 0.38f * hc;
            d = xo_lo;
            l = l * (1.0f - D.rotor) + (tl * 1.2f + d * (0.82f + 0.18f * ds)) * D.rotor;
            r = r * (1.0f - D.rotor) + (tr * 1.2f + d * (0.82f + 0.18f * dc)) * D.rotor;
        }
        /* the ensemble */
        if (D.ens > 0.0f) {
            float a1, a2, a3, t1, t2, t3, fr;
            uint32_t ia;
            en_buf[en_w & (EN_N - 1u)] = (l + r) * 0.5f;
            en_ph1 = wrap1(en_ph1 + 0.63f * ISR);
            en_ph2 = wrap1(en_ph2 + 5.9f * ISR);
            a1 = 300.0f + 90.0f * fsin1(en_ph1) + 6.0f * fsin1(en_ph2);
            a2 = 300.0f + 90.0f * fsin1(wrap1(en_ph1 + 0.3333f)) + 6.0f * fsin1(wrap1(en_ph2 + 0.3333f));
            a3 = 300.0f + 90.0f * fsin1(wrap1(en_ph1 + 0.6667f)) + 6.0f * fsin1(wrap1(en_ph2 + 0.6667f));
            ia = (uint32_t)a1; fr = a1 - (float)ia;
            t1 = en_buf[(en_w - ia) & (EN_N - 1u)] * (1.0f - fr) + en_buf[(en_w - ia - 1u) & (EN_N - 1u)] * fr;
            ia = (uint32_t)a2; fr = a2 - (float)ia;
            t2 = en_buf[(en_w - ia) & (EN_N - 1u)] * (1.0f - fr) + en_buf[(en_w - ia - 1u) & (EN_N - 1u)] * fr;
            ia = (uint32_t)a3; fr = a3 - (float)ia;
            t3 = en_buf[(en_w - ia) & (EN_N - 1u)] * (1.0f - fr) + en_buf[(en_w - ia - 1u) & (EN_N - 1u)] * fr;
            en_w++;
            l = l * (1.0f - 0.45f * D.ens) + (t1 + 0.5f * t2) * D.ens * 0.75f;
            r = r * (1.0f - 0.45f * D.ens) + (t3 + 0.5f * t2) * D.ens * 0.75f;
        }
        l *= chvol; r *= chvol;
        /* the rhythm box */
        if (k_amp > 0.0005f) {
            k_ph = wrap1(k_ph + (52.0f + 90.0f * k_pe) * ISR);
            k_pe *= 0.9985f;
            k_amp *= 0.99965f;
            d = fsin1(k_ph) * k_amp * k_g * 0.55f;
            l += d; r += d;
        }
        if (s_nz > 0.0005f) {
            float hp;
            z = noise();
            s_p1 = wrap1(s_p1 + 205.0f * ISR);
            d = fsin1(s_p1) * s_tone * 0.35f;
            s_tone *= 0.9988f;
            hp = z - s_lp - 0.8f * s_bp;
            s_bp += 0.35f * hp;
            s_lp += 0.35f * s_bp;
            d += s_bp * s_nz * 0.55f;
            s_nz *= 0.99955f;
            d *= s_g * 0.42f;
            l += d * 0.9f; r += d;
        }
        if (h_amp > 0.0005f) {
            z = noise();
            h_lp += (z - h_lp) * 0.5f;
            h_lp2 += ((z - h_lp) - h_lp2) * 0.65f;
            d = h_lp2 * h_amp * h_g * 0.22f;
            h_amp -= h_amp * h_k;
            l += d * 0.75f; r += d;
        }
        if (c_amp > 0.0005f) {                  /* the clave: a wooden ping */
            c_ph = wrap1(c_ph + 2480.0f * ISR);
            d = fsin1(c_ph) * c_amp * c_g * 0.22f;
            c_amp *= 0.9975f;
            l += d * 1.1f; r += d * 0.8f;
        }
        /* the room */
        rv_acc += (l + r) * 0.5f;
        if ((half ^= 1u) == 0u && D.rev > 0.0f) {
            float in = rv_acc * 0.12f, c[4], ol, orr;
            for (j = 0; j < 4u; j++) {
                float y = cb[j][(cb_w - cb_len[j]) & (CB_N - 1u)];
                cb_lp[j] += (y - cb_lp[j]) * 0.7f;
                cb[j][cb_w & (CB_N - 1u)] = in + cb_lp[j] * D.fb + DNZ;
                c[j] = y;
            }
            cb_w++;
            ol = c[0] - c[1] + c[2] - c[3];
            orr = c[0] + c[1] - c[2] - c[3];
            for (j = 0; j < 4u; j++) {
                float *v = j < 2u ? &ol : &orr, bo = ap[j][(ap_w[j] - AP_LEN[j]) & (AP_N - 1u)], vin = *v + bo * 0.5f;
                ap[j][ap_w[j] & (AP_N - 1u)] = vin;
                ap_w[j]++;
                *v = bo - vin * 0.5f;
            }
            rv_l = ol * D.rev;
            rv_r = orr * D.rev;
        }
        if (!half) rv_acc = 0.0f;
        if (D.rev > 0.0f) { l += rv_l; r += rv_r; }
        d = l - dc_xl + 0.9975f * dc_yl; dc_xl = l; dc_yl = d; l = d;
        d = r - dc_xr + 0.9975f * dc_yr; dc_xr = r; dc_yr = d; r = d;
        l = sat(l) * 30000.0f;
        r = sat(r) * 30000.0f;
        if (fabsf_(l) > peak) peak = fabsf_(l);
        out[2 * i] += (int32_t)l;
        out[2 * i + 1u] += (int32_t)r;
    }
    sample_ctr += n;
    vis_peak = peak * (1.0f / 30000.0f);
    vis_amp = asum;
    vis_count = cnt;
    vis_horn = horn_ph;
    vis_bel = bel;
    if (vis_beat > 0.0f) vis_beat *= 0.93f;
}
static void flush_states(void)
{
    uint32_t j;
    tone_l = dnz(tone_l); wn_a = dnz(wn_a); wn_b = dnz(wn_b); ck_lp = dnz(ck_lp); xo_lo = dnz(xo_lo);
    dc_xl = dnz(dc_xl); dc_yl = dnz(dc_yl); dc_xr = dnz(dc_xr); dc_yr = dnz(dc_yr);
    k_amp = dnz(k_amp); s_lp = dnz(s_lp); s_bp = dnz(s_bp); s_nz = dnz(s_nz); s_tone = dnz(s_tone);
    h_amp = dnz(h_amp); h_lp = dnz(h_lp); h_lp2 = dnz(h_lp2); c_amp = dnz(c_amp);
    rv_l = dnz(rv_l); rv_r = dnz(rv_r);
    for (j = 0; j < 4u; j++) cb_lp[j] = dnz(cb_lp[j]);
    for (j = 0; j < NV; j++) { vo[j].perc = dnz(vo[j].perc); vo[j].nz = dnz(vo[j].nz); }
    k_pe = dnz(k_pe);
    vis_beat = dnz(vis_beat);
}
static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
    float (*tabs)[TL + 1u] = tab_front;
    if (derived_rev != patch_rev) { derived_rev = patch_rev; derive(); }
    events();
    while (pending_steps) { pending_steps--; on_step(); }
    flush_states();
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK, tabs);
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x314E524Fu                   /* "ORN1" */
#define BANK_MAGIC 0x424E524Fu                  /* "ORNB" */
static struct { uint32_t magic; uint8_t preset, oct, page, next; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save, t_name, t_touch, t_trans;
enum { PG_LOW, PG_HIGH, PG_VOICE, PG_MOTION, PG_ROOM, PG_RHYTHM, N_PAGES };
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[40];
    char *d = s;
    const char *a = "ORGANS IMPLANT ";
    while (*a) *d++ = *a++;
    a = TYPES[P.type < N_TYPE ? P.type : 0].organ;
    while (*a && d < s + 39) *d++ = *a++;
    *d = 0;
    if (HB_HOST_HAS(H, sound_name)) H->sound_name(s);
}
static uint32_t shown_type = ~0u;
static void load_preset(uint32_t i)
{
    set.preset = (uint8_t)i;
    P = i < N_PRESETS ? PRESETS[i] : bank.p[(i - N_PRESETS) % N_USER];
    P.name[11] = 0;
    set.p = P;
    t_name = H->ms();
    show_name();
    touched();
}

/* ------------------------------------------------------------------------------------------------ the screen */
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu
#define C_BONE HB_RGB(235, 222, 196)
#define C_GREY HB_RGB(150, 140, 125)
#define C_DIM HB_RGB(55, 30, 28)
#define C_RED HB_RGB(200, 40, 45)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
#define PX0 20                                  /* the plate's window: x 20..220, rows 24..204 */
#define PW 200
#define PY0 24
#define PH 180
#define OV_Y 152                                /* the knobs, when they come up, from here down */
static uint16_t strip[PW * 20];
static uint16_t pal_now[3][16];                 /* the plate's colours this frame: as they are, lit, and lit more */
static int8_t row_off[PH];
static int16_t col_src[PW], row_src[PH];
static uint32_t splash_on, splash_t0, need_full;
static float an_a, an_on, an_breath, an_beat_ph, an_blink, an_steam[8][3];
static uint32_t blink_at;
static uint8_t spark_x[24], spark_y[24], spark_l[24];

static uint16_t lit(uint16_t c, float g)       /* c brighter (g > 1) or darker */
{
    float r = (float)(c >> 11) * g, gg = (float)((c >> 5) & 63u) * g, b = (float)(c & 31u) * g;
    uint32_t ri = r > 31.0f ? 31u : (uint32_t)r, gi = gg > 63.0f ? 63u : (uint32_t)gg, bi = b > 31.0f ? 31u : (uint32_t)b;
    return (uint16_t)(ri << 11 | gi << 5 | bi);
}
FI uint32_t art_px(uint32_t a, int32_t x, int32_t y)
{
    uint8_t b;
    if ((uint32_t)x >= ART_S || (uint32_t)y >= ART_S) return 0u;
    b = ART_PX[a][((uint32_t)y * ART_S + (uint32_t)x) >> 1];
    return x & 1 ? b & 15u : b >> 4;
}
/* the plate, alive, in the window's rows y0..y0+rows (rows within the plate's window) */
static void plate_rows(uint32_t a, uint32_t y0, uint32_t rows, uint32_t mode)
{
    uint32_t y, x;
    for (y = 0; y < rows; y++) {
        uint16_t *o = strip + y * PW;
        int32_t sy = row_src[y0 + y], off = row_off[y0 + y];
        if (sy < 0 || sy >= ART_S) { for (x = 0; x < PW; x++) o[x] = 0; continue; }
        for (x = 0; x < PW; x++) {
            int32_t sx = col_src[x] - off;
            uint32_t c = art_px(a, sx, sy), lv = 0;
            if (mode == 1u && c) {               /* the ear: rings travel out from the cochlea's centre */
                int32_t dx = sx - 128, dy = sy - 92, dd = (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
                int32_t ph = (dd - (int32_t)(H->ms() >> 3)) & 31;
                if (ph < 6) lv = an_a > 0.08f ? (ph < 3 ? 2u : 1u) : 0u;
            }
            o[x] = SW(pal_now[lv][c]);
        }
    }
}
static void plate_overlays(uint32_t a, uint32_t y0, uint32_t rows)
{
    uint32_t i, y;
    if (a == T_EYE && an_blink > 0.02f) {        /* the curtains of the lids close over the eye */
        int32_t lid = (int32_t)(an_blink * 70.0f);
        for (y = 0; y < rows; y++) {
            int32_t ry = (int32_t)(y0 + y), top = 22 + lid, bot = 158 - lid;
            if (ry < top || ry > bot) {
                uint32_t x;
                uint16_t *o = strip + y * PW;
                if (ry < 20 || ry > 160) continue;
                for (x = 14; x < PW - 14u; x++) {
                    uint32_t fold = (x / 9u) & 1u;
                    o[x] = SW(fold ? HB_RGB(150, 20, 30) : HB_RGB(120, 12, 22));
                }
                if (ry == top - 1 || ry == bot + 1) for (x = 14; x < PW - 14u; x++) o[x] = SW(HB_RGB(230, 180, 70));
            }
        }
    }
    if (a == T_STOMACH)                         /* steam out of the whistles */
        for (i = 0; i < 8u; i++) {
            float life = an_steam[i][2];
            int32_t sx, sy, r, dx, dy;
            if (life <= 0.0f) continue;
            sx = (int32_t)an_steam[i][0] - PX0 + 12;
            sy = (int32_t)an_steam[i][1];
            r = 2 + (int32_t)((1.0f - life) * 5.0f);
            for (dy = -r; dy <= r; dy++) {
                int32_t ry = sy + dy - (int32_t)y0;
                if (ry < 0 || ry >= (int32_t)rows) continue;
                for (dx = -r; dx <= r; dx++) {
                    int32_t rx = sx + dx;
                    if (rx < 0 || rx >= PW || dx * dx + dy * dy > r * r) continue;
                    strip[(uint32_t)ry * PW + (uint32_t)rx] = SW(lit(C_WHITE, 0.55f + 0.45f * life));
                }
            }
        }
    if (a == T_BRAIN)                           /* sparks across the folds */
        for (i = 0; i < 24u; i++) {
            int32_t ry = (int32_t)spark_y[i] - (int32_t)y0, rx = (int32_t)spark_x[i], k;
            uint16_t c;
            if (!spark_l[i] || ry < 0 || ry >= (int32_t)rows) continue;
            c = spark_l[i] > 2u ? C_WHITE : (i & 1u) ? HB_RGB(120, 255, 255) : HB_RGB(230, 120, 255);
            for (k = -2; k <= 2; k++) {
                if (rx + k >= 0 && rx + k < PW) strip[(uint32_t)ry * PW + (uint32_t)(rx + k)] = SW(c);
                if (ry + k >= 0 && ry + k < (int32_t)rows && (k == -1 || k == 1)) strip[(uint32_t)(ry + k) * PW + (uint32_t)rx] = SW(c);
            }
        }
}
/* this frame's motion of the organ in its plate: a scale about its centre, a row's sideways shift, the light */
static void animate(uint32_t a, uint32_t now, float dts)
{
    float amp = clampf(vis_amp * 0.5f + vis_peak * 0.6f, 0.0f, 1.0f), sx = 1.0f, sy = 1.0f, glow, t = (float)now * 0.001f;
    uint32_t i, y, k;
    int32_t x;
    float tr = (float)(now - t_trans);
    an_a += (amp - an_a) * (amp > an_a ? 0.5f : 0.12f);
    an_on = vis_on > an_on ? vis_on : an_on * 0.8f;
    vis_on = 0.0f;
    for (y = 0; y < PH; y++) row_off[y] = 0;
    switch (a) {
    case T_HEART: {                              /* it beats: slow with the speaker slow, racing with it fast */
        float hz = fast ? 2.3f : 1.05f, p, q;
        an_beat_ph = frac(an_beat_ph + hz * dts);
        p = an_beat_ph;
        q = (p < 0.12f ? 1.0f - p * 8.0f : 0.0f) + (p > 0.22f && p < 0.32f ? 0.6f * (1.0f - (p - 0.22f) * 10.0f) : 0.0f);
        sx = sy = 1.0f + q * (0.012f + 0.045f * an_a);
        break;
    }
    case T_LARYNX:                               /* the cords tremble with the sound */
        for (y = 60; y < 120u; y++) row_off[y] = (int8_t)(an_a * 2.0f * fsin1(frac((float)y * 0.06f + t * 9.0f)));
        sy = 1.0f + 0.02f * an_on;
        break;
    case T_LUNGS:                                /* they fill while you hold, and let go */
        an_breath += ((vis_count ? 1.0f : 0.0f) - an_breath) * (vis_count ? 0.025f : 0.04f);
        sx = 1.0f + 0.045f * an_breath + 0.006f * fsin1(frac(t * 0.25f));
        sy = 1.0f + 0.06f * an_breath + 0.008f * fsin1(frac(t * 0.25f));
        break;
    case T_DIAPHRAGM:                            /* the bellows pumped */
        sy = 1.0f + (1.0f - vis_bel) * 0.18f * (vis_count ? 1.0f : 0.3f) + 0.03f * an_on;
        sx = 1.0f + (1.0f - vis_bel) * 0.05f;
        break;
    case T_EYE:                                 /* it blinks now and then, and widens at a chord */
        if (!blink_at) blink_at = now + 2500u + H->rand() % 4000u;
        if (now >= blink_at) {
            uint32_t b = now - blink_at;
            an_blink = b < 120u ? (float)b * (1.0f / 120.0f) : b < 240u ? 1.0f - (float)(b - 120u) * (1.0f / 120.0f) : 0.0f;
            if (b >= 240u) { an_blink = 0.0f; blink_at = now + 2500u + H->rand() % 5000u; }
        }
        sx = sy = 1.0f + 0.03f * an_on;
        break;
    case T_NOSE:                                /* a sniff at each note */
        sx = 1.0f + 0.05f * an_on;
        sy = 1.0f - 0.015f * an_on;
        break;
    case T_STOMACH:                             /* a gurgle through it, and steam from the whistles */
        for (y = 30; y < PH; y++) row_off[y] = (int8_t)(an_a * 3.2f * fsin1(frac((float)y * 0.045f - t * 1.6f)));
        for (i = 0; i < 8u; i++) {
            if (an_steam[i][2] > 0.0f) {
                an_steam[i][1] -= 26.0f * dts;
                an_steam[i][0] += 6.0f * dts;
                an_steam[i][2] -= dts * 1.1f;
            } else if (an_a > 0.05f && (H->rand() & 7u) < (uint32_t)(an_a * 9.0f)) {
                an_steam[i][0] = 98.0f + (float)(H->rand() % 38u);
                an_steam[i][1] = 26.0f;
                an_steam[i][2] = 1.0f;
            }
        }
        break;
    case T_GUTS: {                              /* they squeeze along, to the rhythm box's beat */
        float ph = run ? (float)(vis_step & 15u) * (1.0f / 8.0f) : t * 0.6f, g = run ? 2.6f : 1.2f + 2.0f * an_a;
        for (y = 20; y < PH; y++) row_off[y] = (int8_t)(g * fsin1(frac((float)y * 0.035f - ph)));
        sy = 1.0f + 0.02f * vis_beat;
        break;
    }
    case T_BRAIN:                               /* sparks */
        for (i = 0; i < 24u; i++) {
            if (spark_l[i]) { spark_l[i]--; continue; }
            if (an_a > 0.04f && (H->rand() & 15u) < (uint32_t)(an_a * 20.0f)) {
                uint32_t tries;
                for (tries = 0; tries < 6u; tries++) {
                    uint32_t px = 20u + H->rand() % 136u, py = 20u + H->rand() % 110u;
                    if (art_px(T_BRAIN, (int32_t)px, (int32_t)py) > 6u) {
                        spark_x[i] = (uint8_t)(px + (PW - ART_S) / 2u);
                        spark_y[i] = (uint8_t)(py + (PH - ART_S) / 2u);
                        spark_l[i] = 4;
                        break;
                    }
                }
            }
        }
        sx = sy = 1.0f + 0.012f * an_on;
        break;
    default: break;
    }
    if (tr < 520.0f) {                          /* the transplant: it comes in small, swells past its place, settles */
        float u = tr * (1.0f / 520.0f), s = u < 0.7f ? 0.25f + 0.85f * u / 0.7f : 1.1f - 0.1f * (u - 0.7f) / 0.3f;
        sx *= s; sy *= s;
    }
    /* where each of the window's columns and rows reads the plate */
    for (x = 0; x < PW; x++) col_src[x] = (int16_t)(88 + ifloor(((float)x - 100.0f) / sx));
    for (y = 0; y < PH; y++) row_src[y] = (int16_t)(88 + ifloor(((float)y - 90.0f) / sy));
    glow = 0.86f + 0.32f * an_a;
    if (tr < 300.0f) glow += (300.0f - tr) * 0.004f;   /* the flash of the implant */
    for (k = 0; k < 16u; k++) {
        uint16_t c = ART_PAL[a][k];
        pal_now[0][k] = k ? lit(c, glow) : 0;
        pal_now[1][k] = k ? lit(c, glow + 0.35f) : 0;
        pal_now[2][k] = k ? lit(c, glow + 0.8f) : 0;
    }
}
static void draw_plate(uint32_t limit)
{
    static uint32_t last;
    uint32_t now = H->ms(), a = P.type < N_TYPE ? P.type : 0u, y, rows = limit;
    float dts = last ? (float)(now - last) * 0.001f : 0.04f;
    last = now;
    if (dts > 0.2f) dts = 0.2f;
    animate(a, now, dts);
    for (y = 0; y < rows; y += 20u) {
        uint32_t r = rows - y < 20u ? rows - y : 20u;
        plate_rows(a, y, r, a == T_EAR ? 1u : 0u);
        plate_overlays(a, y, r);
        H->blit(PX0, PY0 + (int32_t)y, PW, (int32_t)r, strip);
    }
}

/* ------------------------------------------------------------------------------------------------ the panel's text */
typedef struct { const char *name; uint8_t off, lo, hi; const char *const *names; } prm_t;
#define F_(f) ((uint8_t)__builtin_offsetof(patch_t, f))
static const prm_t PRM[N_PAGES][4] = {
    {{"16'", F_(s16), 0, 8, 0}, {"8'", F_(s8), 0, 8, 0}, {"5 1/3'", F_(s5), 0, 8, 0}, {"4'", F_(s4), 0, 8, 0}},
    {{"2 2/3'", F_(s3), 0, 8, 0}, {"2'", F_(s2), 0, 8, 0}, {"1 3/5'", F_(s1h), 0, 8, 0}, {"1'", F_(s1), 0, 8, 0}},
    {{"ATTACK", F_(attack), 0, 100, 0}, {"RELEASE", F_(release), 0, 100, 0}, {"CHIFF", F_(chiff), 0, 100, 0}, {"PERC", F_(perc), 0, 100, 0}},
    {{"VIBRATO", F_(vibrato), 0, 100, 0}, {"RATE", F_(rate), 0, 100, 0}, {"ROTOR", F_(rotor), 0, 100, 0}, {"ENSEMBL", F_(ensemble), 0, 100, 0}},
    {{"REVERB", F_(reverb), 0, 100, 0}, {"SIZE", F_(size), 0, 100, 0}, {"DRIVE", F_(drive), 0, 100, 0}, {"TONE", F_(tone), 0, 100, 0}},
    {{"RHYTHM", F_(rhythm), 0, N_RH - 1, RH_N}, {"TEMPO", F_(tempo), 60, 180, 0}, {"DRUMS", F_(drums), 0, 100, 0}, {"WIND", F_(wind), 0, 100, 0}},
};
#undef F_
static const char *const PAGE_N[N_PAGES] = {"STOPS LOW", "STOPS HIGH", "VOICE", "MOTION", "ROOM", "RHYTHM"};
static const char *const HINT_N[N_PAGES] = {"ALGO = SWELL", "SELECT = TRANSPLANT", "CHIFF = CLICK ON WHEELS",
                                            "SEL = ROTOR FAST", "", "PLAY RUN  ARP NEXT"};
static const uint16_t BAR_C[4] = {HB_RGB(230, 70, 60), HB_RGB(240, 200, 80), HB_RGB(235, 222, 196), HB_RGB(170, 120, 255)};
static char *put_u(char *p, uint32_t v)
{
    char t[10];
    uint32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static void value_text(char *d, const prm_t *q, uint32_t v)
{
    if (q->names) { put_s(d, q->names[v > q->hi ? q->hi : v]); return; }
    if (q->hi > 8u && !v && q->off != __builtin_offsetof(patch_t, tone) && q->off != __builtin_offsetof(patch_t, rate) &&
        q->off != __builtin_offsetof(patch_t, attack) && q->off != __builtin_offsetof(patch_t, release) &&
        q->off != __builtin_offsetof(patch_t, size)) { put_s(d, "OFF"); return; }
    put_u(d, v);
}
static uint32_t drawn_page = ~0u, drawn_vals[4], drawn_head = ~0u, drawn_cap = ~0u, t_frame, ov_on;
static void draw_head(void)
{
    char t[24], *p;
    const type_t *ty = &TYPES[P.type < N_TYPE ? P.type : 0];
    H->fill(0, 0, 240, 23, C_BLACK);
    H->text(4, 3, 140, 0, "ORGANS IMPLANT", ty->accent, 0);
    p = set.preset < N_PRESETS ? put_s(t, "") : put_s(t, "U");
    p = put_u(p, set.preset < N_PRESETS ? set.preset + 1u : set.preset - N_PRESETS + 1u);
    *p++ = ' ';
    put_s(p, set.preset < N_PRESETS ? ty->organ : P.name);
    H->text(130, 3, 106, 0, t, C_BONE, 2);
    H->fill(0, 22, 240, 2, C_DIM);
}
static void draw_caption(void)
{
    const type_t *ty = &TYPES[P.type < N_TYPE ? P.type : 0];
    char t[40], *p;
    H->fill(0, 204, 240, 36, C_BLACK);
    p = put_s(t, "FIG. ");
    p = put_s(p, ty->fig);
    p = put_s(p, "  ");
    put_s(p, ty->organ);
    H->text(0, 205, 240, 0, t, ty->accent, 1);
    if (hold) p = put_s(t, "HOLD   ");
    else t[0] = 0, p = t;
    if (run && P.rhythm) {
        p = put_s(p, RH_N[P.rhythm < N_RH ? P.rhythm : 0]);
        p = put_s(p, " ");
        put_u(p, P.tempo);
    } else if (P.rotor) put_s(p, fast ? "ROTOR FAST" : "ROTOR SLOW");
    else put_s(p, ty->inst);
    H->text(0, 222, 240, 0, t, C_GREY, 1);
}
static void draw_params(void)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        const prm_t *q = &PRM[set.page][k];
        int32_t x = 4 + (int32_t)k * 59, w;
        uint32_t v = ((const uint8_t *)&P)[q->off];
        char d[16];
        if (v == drawn_vals[k]) continue;
        drawn_vals[k] = v;
        value_text(d, q, v);
        H->fill(x, OV_Y + 22, 56, 46, C_BLACK);
        H->text(x, OV_Y + 22, 56, 0, q->name, C_GREY, 1);
        H->text(x, OV_Y + 40, 56, 0, d, C_WHITE, 1);
        w = (int32_t)((v - q->lo) * 52u / (uint32_t)(q->hi - q->lo));
        H->fill(x + 2, OV_Y + 60, 52, 5, C_DIM);
        H->fill(x + 2, OV_Y + 60, w, 5, BAR_C[k]);
    }
}
static void draw_overlay_frame(void)
{
    H->fill(0, OV_Y, 240, 240 - OV_Y, C_BLACK);
    H->fill(0, OV_Y, 240, 1, C_DIM);
    H->text(4, OV_Y + 3, 110, 0, PAGE_N[set.page], TYPES[P.type < N_TYPE ? P.type : 0].accent, 0);
    H->text(100, OV_Y + 3, 136, 0, HINT_N[set.page], C_GREY, 2);
    H->text(4, 222, 232, 0, swell < 0.995f ? "SWELL" : "", C_GREY, 0);
}
static uint8_t key_held[27];
static void leds(void)
{
    static const uint8_t PAGE_BTN[N_PAGES] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ};
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ, HB_BTN_PLAY,
                                   HB_BTN_REC, HB_BTN_ARP, HB_BTN_SAVE, HB_BTN_SEL, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    uint32_t i;
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = (ov_on && b == PAGE_BTN[set.page]) || (b == HB_BTN_PLAY && run) ||
                                   (b == HB_BTN_REC && hold) || (b == HB_BTN_SEL && fast);
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), key_held[i] != HB_NO_NOTE ? 1u : 0u);
}
static void draw_splash(uint32_t t)
{
    static uint32_t drawn;
    if (drawn) return;
    drawn = 1;
    H->fill(0, 0, 240, 240, C_BLACK);
    H->text(0, 70, 240, 1, "ORGANS", C_BONE, 1);
    H->text(0, 108, 240, 1, "IMPLANT", C_RED, 1);
    H->text(0, 160, 240, 0, "TEN ORGANS, TRANSPLANTED", C_GREY, 1);
    (void)t;
}
static void draw(uint32_t full)
{
    uint32_t now = H->ms(), cap, a = P.type < N_TYPE ? P.type : 0u, sig, i;
    hb_key0(H, (int32_t)(53u + 12u * set.oct) - 24);
    /* the tables: built again when a stop or the organ changed */
    sig = (uint32_t)a;
    for (i = 0; i < 8u; i++) sig = sig * 9u + ((const uint8_t *)&P)[i];
    if (sig != built_sig) { built_sig = sig; build_tables((const uint8_t *)&P, TYPES[a].wave); }
    if (splash_on) {
        if (now - splash_t0 < 1800u) { draw_splash(now - splash_t0); return; }
        splash_on = 0;
        full = 1;
        t_trans = now;
    }
    if (a != shown_type) { shown_type = a; t_trans = now; drawn_head = ~0u; drawn_cap = ~0u; }
    if (need_full) { need_full = 0; full = 1; }
    if (full) { H->fill(0, 0, 240, 240, C_BLACK); drawn_head = drawn_page = drawn_cap = ~0u; t_frame = 0; ov_on = 0; }
    if (drawn_head != set.preset + (a << 8) + ((uint32_t)P.name[0] << 16)) {
        drawn_head = set.preset + (a << 8) + ((uint32_t)P.name[0] << 16);
        draw_head();
    }
    /* the knobs come up over the plate for 3.5 s after one is touched */
    if (t_touch && now - t_touch < 3500u) {
        if (!ov_on || drawn_page != set.page) {
            uint32_t k;
            ov_on = 1;
            drawn_page = set.page;
            for (k = 0; k < 4u; k++) drawn_vals[k] = ~0u;
            draw_overlay_frame();
        }
        draw_params();
    } else if (ov_on) {
        ov_on = 0;
        drawn_cap = ~0u;
        H->fill(0, OV_Y, 240, 240 - OV_Y, C_BLACK);
    }
    if (!ov_on) {
        cap = a | run << 4 | fast << 5 | hold << 6 | (uint32_t)P.rhythm << 8 | (uint32_t)P.tempo << 12 | (P.rotor ? 1u : 0u) << 20;
        if (cap != drawn_cap) { drawn_cap = cap; draw_caption(); }
    }
    if (now - t_frame >= 40u) {
        t_frame = now;
        if (HB_HOST_HAS(H, blit)) draw_plate(ov_on ? (uint32_t)(OV_Y - PY0) : PH);
        leds();
    }
    if (dirty && now - t_save > 2000u && !vis_count) {
        set.magic = SET_MAGIC;
        set.p = P;
        H->save(&set, sizeof set);
        dirty = 0;
    }
}

/* ------------------------------------------------------------------------------------------------ the panel */
static void end_splash(void)
{
    if (!splash_on) return;
    splash_on = 0;
    need_full = 1;
    t_trans = H->ms();
}
static void edit(uint32_t k, int32_t arg)
{
    const prm_t *q = &PRM[set.page][k];
    uint8_t *b = (uint8_t *)&P;
    int32_t v;
    if (q->hi - q->lo <= 12) arg = arg > 0 ? 1 : arg < 0 ? -1 : 0;
    v = (int32_t)b[q->off] + arg;
    b[q->off] = (uint8_t)(v < q->lo ? q->lo : v > q->hi ? q->hi : v);
    t_touch = H->ms();
    touched();
}
static void key_down(uint32_t k, uint32_t vel)
{
    uint32_t note = hb_key_note(H, 53u + 12u * set.oct - 24u + k, k, vel ? vel : 100u);
    if (k < 27u) key_held[k] = (uint8_t)note;
    if (note != HB_NO_NOTE) push(EV_ON, note, vel ? vel : 100u);
}
static void key_up(uint32_t k)
{
    if (k < 27u && key_held[k] != HB_NO_NOTE) { push(EV_OFF, key_held[k], 0); key_held[k] = HB_NO_NOTE; }
}
static void key_play(uint32_t note, uint32_t vel) { push(vel ? EV_ON : EV_OFF, note, vel); }
static void page(uint32_t pg) { set.page = (uint8_t)pg; t_touch = H->ms(); }
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: end_splash(); key_down(id, (uint32_t)arg); return;
    case HB_EV_KEY_UP: key_up(id); return;
    case HB_EV_BTN_DOWN:
        if (splash_on) { end_splash(); return; }
        switch (id) {
        case HB_BTN_EDIT: page(PG_LOW); break;
        case HB_BTN_GLO: page(PG_HIGH); break;
        case HB_BTN_ENV: page(PG_VOICE); break;
        case HB_BTN_LFO: page(PG_MOTION); break;
        case HB_BTN_FX: page(PG_ROOM); break;
        case HB_BTN_SEQ: page(PG_RHYTHM); break;
        case HB_BTN_PLAY: push(EV_RUN, !run && P.rhythm, 0); break;
        case HB_BTN_REC: push(EV_HOLD, !latch, 0); break;
        case HB_BTN_SEL: push(EV_FAST, !fast, 0); return;
        case HB_BTN_ARP: P.rhythm = (uint8_t)(P.rhythm % (N_RH - 1u) + 1u); page(PG_RHYTHM); break;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            const char *nm = TYPES[P.type < N_TYPE ? P.type : 0].organ;
            uint32_t c = 0;
            if (set.preset < N_PRESETS) {        /* a factory organ saved: named after it */
                while (nm[c] && c < 11u) { P.name[c] = nm[c]; c++; }
                P.name[c] = 0;
            }
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "organs: saved" : "organs: save failed");
            t_name = H->ms();
            break;
        }
        case HB_BTN_OCT_DOWN: if (set.oct > 0u) set.oct--; break;
        case HB_BTN_OCT_UP: if (set.oct < 4u) set.oct++; break;
        default: return;
        }
        touched();
        return;
    case HB_EV_ENC:
        if (splash_on) { end_splash(); return; }
        switch (id) {
        case HB_ENC_PRESETS: {
            int32_t v = (int32_t)set.preset + (arg > 0 ? 1 : -1);
            load_preset((uint32_t)(v < 0 ? 0 : v > N_PRESETS + N_USER - 1 ? N_PRESETS + N_USER - 1 : v));
            return;
        }
        case HB_ENC_ALGORITHM: {                 /* the swell pedal */
            float s = swell + (float)arg * 0.02f;
            swell = clampf(s, 0.0f, 1.0f);
            t_touch = H->ms();
            return;
        }
        case HB_ENC_SELECT: {                    /* a transplant: this sound into another organ */
            int32_t v = (int32_t)P.type + (arg > 0 ? 1 : -1);
            P.type = (uint8_t)(v < 0 ? N_TYPE - 1 : v >= N_TYPE ? 0 : v);
            touched();
            show_name();
            return;
        }
        default:
            if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) edit(id - HB_ENC_KNOB1, arg);
            return;
        }
    default: return;
    }
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    switch (st & 0xF0u) {
    case 0x90: if (d2) end_splash(); push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = ((float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f)); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) load_preset(d1); break;
    case 0xB0:
        switch (d1) {
        case 1: if ((d2 >= 64u) != fast) push(EV_FAST, d2 >= 64u, 0); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 11: swell = (float)d2 * (1.0f / 127.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:
        if (st == 0xF8u) {
            clk_cnt++;
            clk_seen = sample_ctr ? sample_ctr : 1u;
            if (clk_cnt % (24u / (D.spb ? D.spb : 4u)) == 0u) pending_steps++;
        }
        else if (st == 0xFAu) {
            clk_seen = sample_ctr ? sample_ctr : 1u;   /* the clock leads from here: no step of our own before its first tick */
            run = P.rhythm ? 1u : 0u; step = ~0u; bar = 0; clk_cnt = 23u; pending_steps = 0;   /* step 0 on the first clock */
        }
        else if (st == 0xFBu) { clk_seen = sample_ctr ? sample_ctr : 1u; run = P.rhythm ? 1u : 0u; }
        else if (st == 0xFCu) run = 0;
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { if (vel) end_splash(); push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }

/* a sound read from flash, back inside its ranges */
static void patch_fix(patch_t *p)
{
    uint8_t *b = (uint8_t *)p;
    uint32_t g, r;
    for (g = 0; g < N_PAGES; g++)
        for (r = 0; r < 4u; r++) {
            const prm_t *q = &PRM[g][r];
            if (b[q->off] < q->lo) b[q->off] = q->lo;
            if (b[q->off] > q->hi) b[q->off] = q->hi;
        }
    if (p->type >= N_TYPE) p->type = 0;
    p->name[sizeof p->name - 1u] = 0;
}
/* SAVE from a factory sound: the first USER slot still as it came, then each in turn */
static uint32_t save_slot(void)
{
    uint32_t i, k;
    for (i = 0; i < N_USER; i++) {
        if (set.next >> (2u + i) & 1u) continue;   /* saved into: taken, even with a factory sound as it is */
        const uint8_t *a = (const uint8_t *)&bank.p[i], *b = (const uint8_t *)&PRESETS[i];
        for (k = 0; k < sizeof(patch_t) && a[k] == b[k]; k++) {}
        if (k == sizeof(patch_t)) { set.next |= (uint8_t)(4u << i); return i; }
    }
    i = set.next & 3u;                          /* kept with the settings: a restart goes on from here */
    set.next = (uint8_t)((set.next & ~3u) | ((i + 1u) & 3u) | 4u << i);
    return i;
}

static int init(const hb_host_t *h)
{
    uint32_t i;
    H = h;
    hb_play_entry(H, key_play);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (i = 0; i < TL; i++) sintab[i] = fsin1((float)i * (1.0f / (float)TL));
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) bank.p[i] = PRESETS[i];
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.page = PG_LOW;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.page >= N_PAGES) set.page = PG_LOW;
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    P = set.p;
    P.name[11] = 0;
    built_sig = ~0u;
    build_tables((const uint8_t *)&P, TYPES[P.type].wave);
    built_sig = ~0u;
    derive();
    derived_rev = patch_rev;
    run = 0; fast = 0; hold = latch = ped = 0; n_held = 0; n_phys = 0; dirty = 0; swell = swell_s = 1.0f;
    splash_on = 1;
    splash_t0 = H->ms();
    shown_type = ~0u;
    t_name = H->ms();
    show_name();
    H->log("organs: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "ORGANS IMPLANT", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
