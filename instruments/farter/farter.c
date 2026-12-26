/* SPDX-License-Identifier: GPL-3.0-only */
/* HARDER BETTER FARTER STRONGER: a fart synthesizer for fm1-dock, made for Emuwave.
 *
 * Every fart is played, not sampled. A voice is a flap: a train of air pulses (how TIGHT the cheeks are sets how short
 * each puff is), jittered period by period (ROUGH), every other period weaker and longer (RATTLE: the flapping that
 * goes subharmonic), through a resonant low-pass (TONE and CHEEKS: the body that rings), with breath noise riding on
 * each opening (AIR: all the way up and it goes silent but deadly), wet crackles kicked into the same body and
 * bubbles (WET), an uneven flutter of the pressure (FLUTTER, the brrr-rr-r). The key sets the pitch, an octave down
 * (SIZE moves it from XS to XXL); the pressure has an attack (PUSH), runs out while the key is held (LUNGS), dies away
 * after it (TAIL) and sputters as it goes (SPUTTER, the pt-pt-pfft); the pitch moves along a SHAPE (FLAT RISE FALL
 * ARCH WOBBLE DRUNK) by BEND semitones at SPEED, and drops as the pressure does. BRAAP drives it. The ROOM: OPEN,
 * TILES (a bathroom), TUB (under water, all bubbles), CHAIR (leather: it squeaks) and CHURCH (the echo you dread).
 * A fart machine plays a beat (a fart kick, a wet slap and a squeak: ROBOT FUNK MARCH TRAP) and STUTTER chops the
 * held farts in time (8TH 16TH TRIPLET ROBO). Press a key harder (where the keys sense it) and it farts harder.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          play; OCT- / OCT+ the octave
 *   EDIT CHEEKS   TIGHT, TONE, CHEEKS, RATTLE                     ALGORITHM turns TONE on any page
 *   GLO PRESSURE  PUSH, LUNGS, TAIL, SPUTTER
 *   ENV SHAPE     SHAPE, BEND, SPEED, ROUGH                       SELECT turns BEND
 *   LFO JUICE     FLUTTER, AIR, WET, BRAAP
 *   FX ROOM       ROOM, MIX, SIZE, GLIDE (0: poly, more: one voice gliding)
 *   SEQ BEAT      BEAT, TEMPO, LEVEL, STUTTER
 *   PLAY          the beat runs or stops; ARP: the next STUTTER; REC: HOLD; SCL: one at random (a surprise)
 *   PRESETS       twelve, then USER 1-4; SAVE: the sound into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 bend, CC 74 tone, CC 71 cheeks, CC 64 hold, CC 7 volume, PC the sound;
 * start / continue / stop and the clock (F8) run the beat.
 *
 * The screen: flat shapes in electric blue, pink, coral, black and cream (zebra stripes, halftone dots), gooey
 * metaballs on a 4-pixel grid, drawn a strip at a time. At power-on they cover it all, then part to open on the name,
 * word by word, a fart a word: HARDER, BETTER, FARTER (big, its letters hopping on the flaps), STRONGER. Then the
 * panel: a pink pair of cheeks at the foot of the picture squish and jiggle with the sound, and every fart puffs a
 * cloud out of them (blue, zebra, black or dotted, by turns) that swells while it lasts, rises with the pitch, wobbles
 * with the flutter, and drifts off to melt into the shapes around; BRAAP shakes the picture, the beat bounces it.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "farter_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define NV 4
#define BLK 16
#define PI 3.14159265f
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f                               /* in each feedback loop: never down into denormals */

/* ------------------------------------------------------------------------------------------------ the patch */
enum { SH_FLAT, SH_RISE, SH_FALL, SH_ARCH, SH_WOBBLE, SH_DRUNK, N_SHAPE };
enum { RM_OPEN, RM_TILES, RM_TUB, RM_CHAIR, RM_CHURCH, N_ROOM };
enum { SZ_XS, SZ_S, SZ_M, SZ_L, SZ_XXL, N_SIZE };
enum { BT_OFF, BT_ROBOT, BT_FUNK, BT_MARCH, BT_TRAP, N_BEAT };
enum { SU_OFF, SU_8, SU_16, SU_TRIP, SU_ROBO, N_STUT };
typedef struct {
    uint8_t tight, tone, cheeks, rattle;
    uint8_t push, lungs, tail, sputter;
    uint8_t shape, bend, speed, rough;
    uint8_t flutter, air, wet, braap;
    uint8_t room, mix, size, glide;
    uint8_t beat, tempo, level, stutter;
    char name[13];
} patch_t;
#define N_PRESETS 12
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* tgt ton chk rat  psh lng tal spt  shape      bnd spd rgh  flt air wet brp  room       mix size    gli  beat      bpm lvl stutter */
    {45, 42, 55, 22,  6, 60, 35, 60,  SH_ARCH,   30, 40, 30,  35, 18, 15, 10,  RM_TILES,  20, SZ_M,   0,  BT_OFF,   112, 70, SU_OFF,  "FARTIE"},
    {88, 70, 82, 5,   14, 50, 25, 30,  SH_WOBBLE, 22, 62, 14,  12, 28, 0,  0,   RM_OPEN,   10, SZ_S,   0,  BT_OFF,   112, 70, SU_OFF,  "SQUEAKER"},
    {28, 34, 42, 55,  2, 70, 20, 40,  SH_FALL,   18, 30, 42,  22, 10, 10, 82,  RM_TILES,  25, SZ_L,   0,  BT_OFF,   112, 70, SU_OFF,  "THE BRAAP"},
    {60, 22, 20, 0,   40, 92, 70, 12,  SH_FLAT,   5, 20, 60,   12, 96, 5,  0,   RM_OPEN,   15, SZ_M,   0,  BT_OFF,   112, 70, SU_OFF,  "SNEAKY SBD"},
    {40, 30, 50, 40,  5, 50, 40, 85,  SH_DRUNK,  16, 50, 60,  50, 20, 92, 15,  RM_TILES,  20, SZ_M,   0,  BT_OFF,   112, 70, SU_OFF,  "WET ONE"},
    {50, 26, 60, 10,  10, 72, 50, 50,  SH_RISE,   12, 30, 30,  30, 0,  70, 0,   RM_TUB,    60, SZ_M,   0,  BT_OFF,   112, 70, SU_OFF,  "BATHTUB"},
    {55, 45, 50, 30,  1, 45, 15, 30,  SH_FALL,   10, 70, 40,  20, 15, 20, 30,  RM_OPEN,   15, SZ_M,   0,  BT_OFF,   130, 70, SU_16,   "MACHINE GUN"},
    {34, 56, 76, 72,  3, 45, 30, 70,  SH_FALL,   40, 45, 30,  42, 14, 0,  20,  RM_OPEN,   10, SZ_M,   0,  BT_OFF,   112, 70, SU_OFF,  "WHOOPEE"},
    {80, 66, 86, 20,  20, 60, 30, 40,  SH_RISE,   15, 25, 50,  25, 10, 0,  0,   RM_CHAIR,  50, SZ_S,   0,  BT_OFF,   112, 70, SU_OFF,  "LEATHER SEAT"},
    {25, 30, 46, 15,  10, 100, 30, 20, SH_FLAT,   0, 30, 15,   10, 5,  0,  40,  RM_CHURCH, 40, SZ_XXL, 30, BT_OFF,   100, 70, SU_OFF,  "TUBA"},
    {50, 50, 70, 0,   1, 100, 15, 0,   SH_FLAT,   0, 50, 0,    0, 0,  0,  60,   RM_TILES,  22, SZ_M,   0,  BT_ROBOT, 123, 70, SU_ROBO, "ROBOFARTER"},
    {36, 40, 55, 35,  2, 80, 25, 50,  SH_ARCH,   20, 45, 35,  30, 10, 20, 55,  RM_TILES,  25, SZ_L,   0,  BT_FUNK,  108, 80, SU_8,    "STRONGER"},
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
FI float sat(float x)                           /* a soft clip, flat at +-1.5 */
{
    if (x > 1.5f) return 1.0f;
    if (x < -1.5f) return -1.0f;
    return x - 0.148148f * x * x * x;
}
FI float fsin1(float t)                         /* sin(2 pi t), t in [0, 1) */
{
    float x = t < 0.25f ? t * 4.0f : t < 0.75f ? 2.0f - t * 4.0f : t * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}
FI float wrap1(float t) { return t >= 1.0f ? t - 1.0f : t; }
FI float frac1(float t) { return t - (float)(int32_t)t + (t < 0.0f ? 1.0f : 0.0f); }
FI float em1(float x)                          /* 1 - e^-x. By its series when x is small: fexp2 is 0.08 % off just under 0,
                                                 * which made every time over 30 ms come out as 30 ms */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float k_of_s(float sec)                      /* a one-pole's coefficient for a time constant in seconds */
{
    if (sec < 0.0001f) return 1.0f;
    return em1(1.0f / (sec * SR));
}
FI float kb_of_s(float sec)                     /* the same, for a step a block long */
{
    if (sec < 0.0001f) return 1.0f;
    return em1((float)BLK / (sec * SR));
}
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
static uint32_t seed = 0xF4A7u;
FI uint32_t rnd(void) { seed = seed * 1664525u + 1013904223u; return seed; }
FI float noise(void) { return (float)(int32_t)rnd() * (1.0f / 2147483648.0f); }   /* -1 .. 1 */
FI float unoise(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }      /* 0 .. 1 */

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
typedef struct {
    float ph, jit, ampj, note, target, inc;
    float press, lung, vel, aft, t;
    float lp, bp, g, q, nlp, nlo;
    float flut, flut_to, drunk, drunk_to;
    float chop;
    uint32_t odd, flut_n, drunk_n, chop_n, chop_open, auto_off, age, spawn;
    uint8_t stage, key;                         /* stage: 0 off, 1 held, 2 let go */
} voice_t;
static voice_t vo[NV];
static uint32_t age_ctr;

static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float duty, iduty, mean, rough, rat_t, rat_a, tone, q, qgain;
    float katk, kdrain, krel, sput;
    float bend, cspeed;
    float flut, flut_rate, air, voiced, wet, wet_p, drive, drive_n;
    float mix, size, kglide, step_inc, level, tub;
    uint32_t shape, room, mono, beat, stut;
} D;

enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_PRESS, EV_SURPRISE, EV_KICK };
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

static uint8_t mono_st[128], n_mono;
static uint32_t latched[4];                    /* a bit a note: what the hold keeps, however many */
static uint32_t phys[4], hold, latch, ped;          /* hold: REC's latch or the sustain pedal */
static volatile uint32_t run, step = 15u;
static float step_ph, su_ph, bend_wheel, wheel, chvol = 1.0f;
static uint32_t su_i, su_gate = 1u, clk_cnt, clk_seen, pending_steps, sample_ctr;

/* the fart machine: a kick, a slap, a squeak */
static float k_ph, k_f, k_amp, k_lp, s_amp, s_lp, s_bp, q_ph, q_f, q_amp;
/* bubbles */
static struct { float ph, f, a; } bub[3];
/* the room: four combs and an allpass a side, at half the rate */
#define RB 4096u
#define AB 1024u
static float cb[4][RB], ab[2][AB], cl[4], rv_in, rv_l, rv_r, rv_pl, rv_pr;
static uint32_t cw, aw, rv_half, rv_len[4];
static float rv_fb, rv_damp;
static float tub_lp_l, tub_lp_r, dc_xl, dc_yl, dc_xr, dc_yr;

/* what the screen shows, from render */
static volatile float vis_amp[NV], vis_peak, vis_beat, vis_flap;
static volatile uint8_t vis_note[NV];
static volatile uint32_t vis_spawn[NV], vis_step, vis_flaps;

/* ------------------------------------------------------------------------------------------------ deriving */
static const uint16_t ROOM_LEN[N_ROOM][4] = {
    {300, 340, 380, 420}, {557, 617, 691, 761}, {211, 253, 293, 331}, {379, 431, 467, 509}, {2203, 2557, 2909, 3299},
};
static const float ROOM_FB[N_ROOM] = {0.0f, 0.80f, 0.72f, 0.62f, 0.90f};
static const float ROOM_DAMP[N_ROOM] = {0.5f, 0.85f, 0.25f, 0.6f, 0.45f};
static const int8_t SIZE_SHIFT[N_SIZE] = {12, 5, 0, -7, -12};
static void derive(void)
{
    const patch_t *p = &P;
    uint32_t mono = p->glide > 0u, i;
    float air = (float)p->air * 0.01f;
    D.duty = 0.75f - (float)p->tight * 0.0062f;
    D.iduty = 1.0f / D.duty;
    D.mean = 0.5417f * D.duty;
    D.rough = (float)p->rough * 0.0030f;
    D.rat_t = (float)p->rattle * 0.0045f;
    D.rat_a = (float)p->rattle * 0.0080f;
    D.tone = 110.0f * fexp2((float)p->tone * 0.046f);       /* 110 Hz .. 2.7 kHz */
    D.q = 1.9f - (float)p->cheeks * 0.0172f;                /* the damping: 1.9 .. 0.18 */
    D.qgain = (0.35f + D.q * 0.45f) * (1.0f + 0.9f * (0.75f - D.duty) + (float)(100u - p->tone) * -0.004f + 0.25f);
    D.katk = kb_of_s(0.001f * fexp2((float)p->push * 0.086f));
    D.kdrain = p->lungs >= 100u ? 0.0f : (float)BLK / SR / (0.25f * fexp2((float)p->lungs * 0.06f));
    D.krel = kb_of_s(0.012f * fexp2((float)p->tail * 0.070f));
    D.sput = (float)p->sputter * 0.01f;
    D.bend = (float)p->bend * 0.24f;
    D.cspeed = 0.4f * fexp2((float)p->speed * 0.05f);
    D.flut = (float)p->flutter * 0.0095f;
    D.flut_rate = 7.0f + (float)p->flutter * 0.16f;
    D.air = air * 0.8f;
    D.voiced = air > 0.5f ? 1.0f - (air - 0.5f) * 1.84f : 1.0f;
    D.wet = (float)p->wet * 0.01f;
    D.wet_p = D.wet * D.wet * 0.0035f;
    D.drive = 1.0f + (float)p->braap * 0.10f;
    D.drive_n = 0.5f / sat(D.drive * 0.5f);
    D.mix = (float)p->mix * 0.01f;
    D.size = (float)SIZE_SHIFT[p->size < N_SIZE ? p->size : SZ_M];
    D.kglide = mono ? kb_of_s(0.004f * fexp2((float)p->glide * 0.075f)) : 1.0f;
    D.step_inc = (float)(p->tempo < 40u ? 40u : p->tempo) * 4.0f / 60.0f * ISR;
    D.level = (float)p->level * 0.01f;
    D.shape = p->shape < N_SHAPE ? p->shape : SH_FLAT;
    D.room = p->room < N_ROOM ? p->room : RM_OPEN;
    D.tub = D.room == RM_TUB ? 0.3f + 0.7f * D.mix : 0.0f;
    D.beat = p->beat < N_BEAT ? p->beat : BT_OFF;
    D.stut = p->stutter < N_STUT ? p->stutter : SU_OFF;
    for (i = 0; i < 4u; i++) rv_len[i] = ROOM_LEN[D.room][i];
    rv_fb = ROOM_FB[D.room];
    rv_damp = ROOM_DAMP[D.room];
    if (mono != D.mono) {
        for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 2;
        n_mono = 0;
    }
    D.mono = mono;
}

/* ------------------------------------------------------------------------------------------------ the voices */
static void squeak(float f)                     /* a squeak: the hat, and the leather chair's creak */
{
    q_ph = 0.0f;
    q_f = f;
    q_amp = 1.0f;
}
static void v_start(voice_t *v, uint32_t note, uint32_t vel, uint32_t legato)
{
    v->key = (uint8_t)note;
    v->target = (float)note;
    if (legato) return;
    if (!v->stage || !D.mono) v->note = (float)note;
    v->vel = 0.30f + 0.70f * (float)vel * (1.0f / 127.0f);
    v->aft = 0.0f;
    v->age = ++age_ctr;
    v->stage = 1;
    v->t = 0.0f;
    v->lung = 1.0f;
    v->chop = 1.0f;
    v->chop_n = 0;
    v->chop_open = 1;
    v->auto_off = 0;
    v->drunk = 0.0f;
    v->spawn++;
    if (D.room == RM_CHAIR && (rnd() & 1u)) squeak(900.0f + unoise() * 900.0f);
}
static voice_t *trig(uint32_t note, uint32_t vel)
{
    uint32_t i, best = 0, bestage = ~0u;
    if (D.mono) {
        voice_t *v = &vo[0];
        uint32_t legato = v->stage == 1u;
        for (i = 0; i < n_mono; i++) if (mono_st[i] == note) break;
        if (i == n_mono && n_mono < 128u) mono_st[n_mono++] = (uint8_t)note;
        v_start(v, note, vel, legato);
        return v;
    }
    for (i = 0; i < NV; i++) if (vo[i].key == note && vo[i].stage) { v_start(&vo[i], note, vel, 0); return &vo[i]; }
    for (i = 0; i < NV; i++) if (!vo[i].stage) { v_start(&vo[i], note, vel, 0); return &vo[i]; }
    for (i = 0; i < NV; i++) if (vo[i].stage == 2u && vo[i].age < bestage) { best = i; bestage = vo[i].age; }
    if (bestage == ~0u)
        for (i = 0; i < NV; i++) if (vo[i].age < bestage) { best = i; bestage = vo[i].age; }
    v_start(&vo[best], note, vel, 0);
    return &vo[best];
}
static void untrig(uint32_t note)
{
    uint32_t i, j;
    if (D.mono) {
        for (i = 0; i < n_mono; i++)
            if (mono_st[i] == note) {
                for (j = i; j + 1u < n_mono; j++) mono_st[j] = mono_st[j + 1u];
                n_mono--;
                break;
            }
        if (n_mono) { vo[0].key = mono_st[n_mono - 1u]; vo[0].target = (float)vo[0].key; }
        else if (vo[0].stage == 1u) vo[0].stage = 2;
        return;
    }
    for (i = 0; i < NV; i++) if (vo[i].key == note && vo[i].stage == 1u) vo[i].stage = 2;
}
static void all_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 2;
    n_mono = 0;
    latched[0] = latched[1] = latched[2] = latched[3] = 0;
}
FI uint32_t phys_has(uint32_t n) { return phys[n >> 5] >> (n & 31u) & 1u; }

/* ------------------------------------------------------------------------------------------------ the beat */
static const uint16_t BEATS[N_BEAT][3] = {     /* kick, slap, squeak: bit s = step s */
    {0, 0, 0},
    {0x1111, 0x1010, 0x4444},
    {0x0C49, 0x1010, 0xEEEE},
    {0x0101, 0xD010, 0x4444},
    {0x0481, 0x0100, 0xFFFF},
};
static const uint16_t ROBO = 0x76AD;            /* STUTTER ROBO: x.xx.x.x.xx.xxx. read from bit 0 */
static void kick(void) { k_ph = 0.0f; k_f = 95.0f; k_amp = 1.0f; vis_beat = 1.0f; }
static void on_step(void)
{
    uint32_t s = (step + 1u) & 15u;
    step = s;
    vis_step = s;
    if (!run || D.beat == BT_OFF) return;
    if (BEATS[D.beat][0] >> s & 1u) kick();
    if (BEATS[D.beat][1] >> s & 1u) { s_amp = 1.0f; vis_beat = 0.7f; }
    if (BEATS[D.beat][2] >> s & 1u) {
        float f = D.beat == BT_TRAP && (s & 3u) == 3u ? 1500.0f : (s & 1u) ? 1150.0f : 900.0f;
        squeak(f);
        q_amp = (s & 1u) ? 0.55f : 0.8f;
    }
}
/* STUTTER: the held farts open and shut in time; each opening starts the fart over */
static void stutter_tick(void)
{
    static const float MULT[N_STUT] = {0.0f, 2.0f, 4.0f, 3.0f, 4.0f};
    uint32_t i, open;
    if (D.stut == SU_OFF) { su_gate = 1u; return; }
    su_ph += MULT[D.stut] * (D.step_inc * 0.25f) * (float)BLK;
    if (su_ph >= 1.0f) {
        su_ph -= 1.0f;
        su_i = (su_i + 1u) & 15u;
        open = D.stut == SU_ROBO ? ROBO >> su_i & 1u : 1u;
        if (open) {
            su_gate = 1u;
            for (i = 0; i < NV; i++)
                if (vo[i].stage == 1u) { vo[i].t = 0.0f; vo[i].lung = 1.0f; vo[i].chop = 1.0f; vo[i].spawn++; }
        }
    }
    if (su_ph > 0.55f) su_gate = 0u;
}

static void latch_go(uint32_t but_phys)         /* what the hold kept goes, but for the keys still down */
{
    uint32_t i;
    for (i = 0; i < 128u; i++)
        if ((latched[i >> 5] >> (i & 31u) & 1u) && !(but_phys && phys_has(i))) untrig(i);
    latched[0] = latched[1] = latched[2] = latched[3] = 0;
}
static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, i;
        evr++;
        switch (k) {
        case EV_ON:
            if (hold && !ped && !(phys[0] | phys[1] | phys[2] | phys[3])) {   /* a new chord over the latched one */
                latch_go(0);
            }
            phys[a >> 5] |= 1u << (a & 31u);
            trig(a, b);
            if (hold) latched[a >> 5] |= 1u << (a & 31u);
            break;
        case EV_OFF:
            phys[a >> 5] &= ~(1u << (a & 31u));
            if (!hold) untrig(a);
            break;
        case EV_HOLD:                           /* a: on or off; 2: from the pedal (CC 64), else REC */
            if (a & 2u) ped = a & 1u; else latch = a & 1u;
            hold = latch | ped;
            if (hold) for (i = 0; i < 4u; i++) latched[i] |= phys[i];   /* the keys down already are held too */
            else latch_go(1);
            break;
        case EV_PRESS:
            for (i = 0; i < NV; i++) if (vo[i].stage == 1u && vo[i].key == a) vo[i].aft = (float)b * (1.0f / 127.0f);
            break;
        case EV_SURPRISE: {
            voice_t *v = trig(a, b);
            v->auto_off = (uint32_t)((0.15f + unoise() * 0.9f) * SR);
            v->drunk_to = noise();
            break;
        }
        case EV_RUN:
            run = a;
            if (a) { step = 15u; step_ph = 0.999f; su_ph = 0.999f; su_i = 15u; }
            break;
        case EV_KICK: kick(); break;
        case EV_ALLOFF:
            all_off();
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
/* a voice's slow part, once a block: the pitch along its shape, the pressure, the flutter, the sputter */
static void voice_block(voice_t *v)
{
    float c = 0.0f, x, semis, hz, target, k, fc;
    v->t += (float)BLK * ISR;
    if (v->auto_off) { if (v->auto_off > BLK) v->auto_off -= BLK; else { v->auto_off = 0; if (v->stage == 1u) v->stage = 2; } }
    v->note += (v->target - v->note) * D.kglide;
    x = v->t * D.cspeed;
    switch (D.shape) {
    case SH_RISE: x = clampf(x, 0.0f, 1.0f); c = x * (2.0f - x); break;
    case SH_FALL: x = clampf(x, 0.0f, 1.0f); c = -x * (2.0f - x); break;
    case SH_ARCH: c = x < 1.0f ? 4.0f * x * (1.0f - x) : -clampf(x - 1.0f, 0.0f, 1.0f); break;
    case SH_WOBBLE: c = fsin1(frac1(x)); break;
    case SH_DRUNK:
        if (v->drunk_n <= BLK) { v->drunk_to = noise(); v->drunk_n = (uint32_t)(SR / (1.0f + D.cspeed * 1.5f)); }
        else v->drunk_n -= BLK;
        v->drunk += (v->drunk_to - v->drunk) * 0.02f;
        c = v->drunk;
        break;
    default: break;
    }
    semis = v->note - 12.0f + D.size + c * D.bend + bend_wheel + wheel * 7.0f + v->aft * 2.0f;
    /* the pressure: in with PUSH, drained by LUNGS, out with TAIL; shut quickly when STUTTER shuts */
    if (v->stage == 1u) {
        v->lung -= D.kdrain;
        if (v->lung < 0.02f) { v->lung = 0.02f; v->stage = 2; }
    }
    target = v->stage == 1u && su_gate ? v->lung * v->vel * (1.0f + v->aft * 0.6f) : 0.0f;
    k = target > v->press ? D.katk : v->stage == 1u ? kb_of_s(0.008f) : D.krel;
    if (v->stage == 1u && !su_gate) k = 0.5f;
    v->press += (target - v->press) * k;
    if (v->stage == 2u && v->press < 0.0015f) { v->stage = 0; v->press = 0.0f; }
    /* SPUTTER: when it lets go or runs out of air, the flow chops into pfft-pt-pt */
    {
        float amt = D.sput * (v->stage == 2u ? 1.0f : clampf((0.45f - v->lung) * 3.0f, 0.0f, 1.0f));
        if (v->chop_n <= BLK) {
            v->chop_open = amt > 0.0f ? !v->chop_open : 1u;
            v->chop_n = (uint32_t)((v->chop_open ? 0.012f + unoise() * 0.06f : 0.008f + unoise() * 0.045f * amt) * SR);
        } else v->chop_n -= BLK;
        v->chop += ((v->chop_open ? 1.0f : 1.0f - amt) - v->chop) * 0.6f;
    }
    /* FLUTTER: the pressure wavers, unevenly */
    if (v->flut_n <= BLK) { v->flut_to = unoise(); v->flut_n = (uint32_t)(SR / (D.flut_rate * (0.6f + unoise() * 0.8f))); }
    else v->flut_n -= BLK;
    v->flut += (v->flut_to - v->flut) * 0.35f;
    /* the pitch drops as the pressure does */
    hz = note_hz(semis) * (0.55f + 0.45f * clampf(v->press * 1.3f, 0.0f, 1.0f));
    v->inc = clampf(hz * ISR, 0.0002f, 0.2f);
    fc = D.tone * (0.75f + clampf(hz * 0.004f, 0.0f, 1.2f));
    if (D.room == RM_CHAIR) fc *= 1.6f;
    v->g = clampf(2.0f * PI * fc * ISR, 0.0f, 0.9f);
    v->q = D.q;
}
static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j;
    float peak = 0.0f, sumpress = 0.0f, amp[NV];
    for (j = 0; j < NV; j++) {
        voice_t *v = &vo[j];
        amp[j] = 0.0f;
        if (!v->stage) continue;
        voice_block(v);
        amp[j] = v->press * v->chop * (1.0f - D.flut * v->flut);
        sumpress += v->press;
    }
    /* bubbles: WET and the TUB */
    if (sumpress > 0.02f && unoise() < (D.wet * D.wet * 0.05f + D.tub * 0.10f) * clampf(sumpress, 0.0f, 1.5f)) {
        uint32_t b = rnd() % 3u;
        bub[b].ph = 0.0f;
        bub[b].f = (D.tub > 0.0f ? 180.0f : 300.0f) + unoise() * 700.0f;
        bub[b].a = 0.5f + unoise() * 0.5f;
    }
    for (i = 0; i < n; i++) {
        float s = 0.0f, l, r, d;
        for (j = 0; j < NV; j++) {
            voice_t *v = &vo[j];
            float x, e, hp, y, nz, an;
            if (!v->stage) continue;
            v->ph += v->inc * v->jit;
            if (v->ph >= 1.0f) {                /* a new flap */
                v->ph -= 1.0f;
                v->odd ^= 1u;
                v->jit = 1.0f + D.rough * noise() + (v->odd ? D.rat_t : 0.0f);
                v->ampj = (1.0f + D.rough * 1.3f * noise()) * (v->odd ? 1.0f - D.rat_a : 1.0f);
                vis_flaps++;
            }
            x = 0.0f;
            if (v->ph < D.duty) {               /* a puff: opens smoothly, slams shut */
                float u = v->ph * D.iduty;
                if (u < 0.75f) { u *= 1.3333333f; x = u * u * (3.0f - 2.0f * u); }
                else { u = (u - 0.75f) * 4.0f; x = 1.0f - u * u; }
            }
            e = (x - D.mean) * v->ampj * amp[j];
            nz = noise();
            v->nlp += 0.22f * (nz - v->nlp);    /* the breath: noise from 300 Hz to 2 kHz */
            v->nlo += 0.04f * (nz - v->nlo);
            an = v->nlp - v->nlo;
            if (D.air > 0.0f) e += an * D.air * 0.5f * amp[j];
            if (D.wet > 0.0f && unoise() < D.wet_p * (0.3f + v->press)) e += nz * 2.5f * D.wet * v->press;
            hp = e - v->lp - v->q * v->bp;
            v->bp += v->g * hp;
            v->lp += v->g * v->bp;
            y = (v->lp * 0.7f + v->bp * 0.8f) * D.qgain * D.voiced;
            if (D.air > 0.0f) y += an * D.air * amp[j] * (0.3f + 1.4f * x);
            s += y;
        }
        s *= 0.55f;
        /* the bubbles */
        for (j = 0; j < 3u; j++)
            if (bub[j].a > 0.001f) {
                bub[j].ph = wrap1(bub[j].ph + bub[j].f * ISR);
                bub[j].f *= 1.00006f;
                s += fsin1(bub[j].ph) * bub[j].a * 0.18f;
                bub[j].a *= 0.9985f;
            }
        /* the fart machine */
        if (k_amp > 0.0005f) {
            float x;
            k_ph = wrap1(k_ph + k_f * ISR);
            k_f += (38.0f - k_f) * 0.0009f;
            x = k_ph < 0.45f ? fsin1(k_ph * (0.5f / 0.45f)) : 0.0f;
            k_lp += 0.05f * (x - 0.3f - k_lp);
            s += k_lp * k_amp * D.level * 2.2f;
            k_amp *= 0.99985f;
        }
        if (s_amp > 0.0005f) {
            float x = noise() * s_amp;
            if ((rnd() & 255u) < 18u) x *= 4.0f;
            s_bp += 0.16f * (x - s_lp - 0.5f * s_bp);
            s_lp += 0.16f * s_bp;
            s += s_bp * D.level * 0.9f;
            s_amp *= 0.99955f;
        }
        if (q_amp > 0.0005f) {
            q_ph = wrap1(q_ph + q_f * ISR);
            q_f *= 1.00004f;
            s += fsin1(q_ph) * q_amp * 0.22f * (run ? D.level : 1.0f);
            q_amp *= 0.9988f;
        }
        /* BRAAP */
        if (P.braap) s = sat(s * D.drive) * D.drive_n;
        /* the room, at half the rate */
        rv_in += s;
        if (rv_half ^= 1u) {
            l = rv_pl; r = rv_pr;
        } else if (D.room != RM_OPEN && D.mix > 0.0f) {
            float in = rv_in * 0.12f, y[4], al, ar, z;
            uint32_t c;
            for (c = 0; c < 4u; c++) {
                y[c] = cb[c][(cw - rv_len[c]) & (RB - 1u)];
                cl[c] += rv_damp * (y[c] - cl[c]);
                cb[c][cw & (RB - 1u)] = in + cl[c] * rv_fb + DNZ;
            }
            cw++;
            al = y[0] + y[2];
            ar = y[1] + y[3];
            z = ab[0][(aw - 347u) & (AB - 1u)];
            ab[0][aw & (AB - 1u)] = al + z * 0.5f;
            al = z - al * 0.5f;
            z = ab[1][(aw - 461u) & (AB - 1u)];
            ab[1][aw & (AB - 1u)] = ar + z * 0.5f;
            ar = z - ar * 0.5f;
            aw++;
            rv_l = al; rv_r = ar;
            l = rv_pl = rv_l; r = rv_pr = rv_r;
            rv_in = 0.0f;
        } else { l = r = rv_pl = rv_pr = 0.0f; rv_in = 0.0f; }
        l = s + l * D.mix;
        r = s + r * D.mix;
        if (D.tub > 0.0f) {                     /* under water */
            tub_lp_l += 0.07f * (l - tub_lp_l);
            tub_lp_r += 0.07f * (r - tub_lp_r);
            l += (tub_lp_l * 1.3f - l) * D.tub;
            r += (tub_lp_r * 1.3f - r) * D.tub;
        }
        d = l - dc_xl + 0.9975f * dc_yl; dc_xl = l; dc_yl = d; l = d;
        d = r - dc_xr + 0.9975f * dc_yr; dc_xr = r; dc_yr = d; r = d;
        l = sat(l * chvol) * 30000.0f;
        r = sat(r * chvol) * 30000.0f;
        if (fabsf_(l) > peak) peak = fabsf_(l);
        out[2 * i] += (int32_t)l;
        out[2 * i + 1u] += (int32_t)r;
    }
    sample_ctr += n;
    vis_peak = peak * (1.0f / 30000.0f);
    for (j = 0; j < NV; j++) {
        vis_amp[j] = vo[j].stage ? amp[j] : 0.0f;
        vis_note[j] = vo[j].key;
        vis_spawn[j] = vo[j].spawn;
    }
    vis_flap = vo[0].stage ? vo[0].ph : 0.0f;
}
#ifdef FARTER_PROFILE
static volatile uint32_t prof_now, prof_max, prof_acc, prof_n;
#endif
/* denormals: a filter or an effect left ringing down to nothing sinks into numbers the FPU takes many cycles
 * over; once a block, what is that small becomes 0 (and DNZ keeps each feedback buffer just above them) */
FI float dnz(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }
static void flush_states(void)
{
    uint32_t i;
    k_amp = dnz(k_amp);
    k_lp = dnz(k_lp);
    s_amp = dnz(s_amp);
    s_lp = dnz(s_lp);
    s_bp = dnz(s_bp);
    q_amp = dnz(q_amp);
    rv_l = dnz(rv_l);
    rv_r = dnz(rv_r);
    rv_pl = dnz(rv_pl);
    rv_pr = dnz(rv_pr);
    rv_damp = dnz(rv_damp);
    tub_lp_l = dnz(tub_lp_l);
    tub_lp_r = dnz(tub_lp_r);
    dc_xl = dnz(dc_xl);
    dc_yl = dnz(dc_yl);
    dc_xr = dnz(dc_xr);
    dc_yr = dnz(dc_yr);
    for (i = 0; i < sizeof cl / sizeof(float); i++) ((float *)cl)[i] = dnz(((float *)cl)[i]);
    vis_beat = dnz(vis_beat);
    for (i = 0; i < NV; i++) { vo[i].lp = dnz(vo[i].lp); vo[i].bp = dnz(vo[i].bp); vo[i].press = dnz(vo[i].press); }
}

static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
#ifdef FARTER_PROFILE
    uint32_t t0 = H->ticks();
#endif
    if (derived_rev != patch_rev) { derived_rev = patch_rev; derive(); }
    events();
    for (o = 0; o < n; o += BLK) {
        uint32_t m = n - o < BLK ? n - o : BLK;
        if (!(sample_ctr - clk_seen < 22050u && clk_seen)) {   /* no MIDI clock: our own */
            step_ph += D.step_inc * (float)m;
            if (step_ph >= 1.0f) { step_ph -= 1.0f; pending_steps++; }
        }
        while (pending_steps) { pending_steps--; on_step(); }
        stutter_tick();
        flush_states();
        block(out + 2u * o, m);
    }
    if (vis_beat > 0.0f) vis_beat *= 0.85f;
#ifdef FARTER_PROFILE
    {   /* the share of the chip: n frames at 44.1 kHz against the 24 MHz counter */
        uint32_t dt = H->ticks() - t0, pc = dt * 100u / (n * 544u);
        prof_acc += pc; prof_n++;
        if (prof_n >= 64u) { prof_now = prof_acc / prof_n; prof_acc = prof_n = 0; }
        if (pc > prof_max) prof_max = pc;
    }
#endif
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x31545246u                   /* "FRT1" */
#define BANK_MAGIC 0x42545246u                  /* "FRTB" */
static struct { uint32_t magic; uint8_t preset, oct, page, next; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save, t_name;
enum { PG_CHEEKS, PG_PRESSURE, PG_SHAPE, PG_JUICE, PG_ROOM, PG_BEAT, N_PAGES };
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[32];
    char *d = s;
    const char *a = "FARTER ";
    while (*a) *d++ = *a++;
    a = P.name;
    while (*a && d < s + 31) *d++ = *a++;
    *d = 0;
    if (HB_HOST_HAS(H, sound_name)) H->sound_name(s);
}
static void load_preset(uint32_t i)
{
    set.preset = (uint8_t)i;
    P = i < N_PRESETS ? PRESETS[i] : bank.p[(i - N_PRESETS) % N_USER];
    P.name[12] = 0;
    set.p = P;
    t_name = H->ms();
    show_name();
    touched();
}

/* ------------------------------------------------------------------------------------------------ the colours */
#define C_BLUE HB_RGB(58, 0, 245)
#define C_PINK HB_RGB(248, 140, 182)
#define C_CORAL HB_RGB(248, 98, 90)
#define C_BLACK HB_RGB(14, 12, 14)
#define C_CREAM HB_RGB(250, 244, 234)
#define C_DEEP HB_RGB(30, 0, 140)
#define C_GREY HB_RGB(150, 140, 190)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))   /* as blit() takes it */
FI uint16_t mixc(uint16_t a, uint16_t b, uint32_t q)   /* a towards b by q/16 */
{
    uint32_t ar = (a >> 11) & 31u, ag = (a >> 5) & 63u, ab_ = a & 31u, br = (b >> 11) & 31u, bg = (b >> 5) & 63u, bb = b & 31u;
    ar = (ar * (16u - q) + br * q) >> 4; ag = (ag * (16u - q) + bg * q) >> 4; ab_ = (ab_ * (16u - q) + bb * q) >> 4;
    return (uint16_t)(ar << 11 | ag << 5 | ab_);
}

/* ------------------------------------------------------------------------------------------------ the shapes */
/* Each layer is a handful of metaballs: its field sum(r^2 / d^2) is worked out on a grid every 4 pixels, then read
 * between the grid points for every pixel; inside where it passes 1. Top to bottom: the cheeks (two fields: where
 * they meet, the crease), pink, dotted pink, coral (pink's shadow, 4 pixels down and right), black, zebra, blue, and
 * the cream under it all. */
enum { LY_BLUE, LY_ZEBRA, LY_BLACK, LY_DOTS, LY_PINK, LY_C1, LY_C2, N_LY };
#define GS 4
#define GW 62
#define GHM 62
#define MAXB 14
typedef struct { float x, y, r, sx, sy; } blob_t;
static blob_t BL[N_LY][MAXB];
static uint32_t NBL[N_LY];
static uint16_t G[N_LY][GHM][GW];
static uint16_t strip[240 * 16];
static int32_t zebra_off;
static int8_t WAVE[64];
static void blob(uint32_t l, float x, float y, float r, float sx, float sy)
{
    blob_t *b;
    if (NBL[l] >= MAXB || r < 0.5f) return;
    b = &BL[l][NBL[l]++];
    b->x = x; b->y = y; b->r = r; b->sx = sx; b->sy = sy;
}
static void fields(int32_t h)
{
    int32_t gy, gx, gh = h / GS + 2;
    uint32_t l, k;
    if (gh > GHM) gh = GHM;
    for (l = 0; l < N_LY; l++) {
        uint32_t nb = NBL[l];
        for (gy = 0; gy < gh; gy++) {
            float py = (float)(gy * GS);
            uint16_t *row = G[l][gy];
            for (gx = 0; gx < GW; gx++) {
                float px = (float)(gx * GS), f = 0.0f;
                for (k = 0; k < nb; k++) {
                    const blob_t *b = &BL[l][k];
                    float dx = (px - b->x) * b->sx, dy = (py - b->y) * b->sy, d2 = dx * dx + dy * dy, r2 = b->r * b->r;
                    if (d2 < r2 * 40.0f) f += r2 / (d2 + 1.0f);
                }
                row[gx] = (uint16_t)(f >= 15.9f ? 4070.0f : f * 256.0f);
            }
        }
    }
}
/* the picture's rows y0 .. y0 + rows (of h) into strip */
static uint16_t rv[N_LY][GW], rs[N_LY][GW];
static void shapes_rows(int32_t y0, int32_t rows, int32_t h)
{
    int32_t yy, x;
    uint32_t l;
    for (yy = 0; yy < rows; yy++) {
        int32_t y = y0 + yy, gy = y >> 2, fy = y & 3, gs = gy > 0 ? gy - 1 : 0;
        uint16_t *o = strip + yy * 240;
        if (y >= h) { for (x = 0; x < 240; x++) o[x] = SW(C_CREAM); continue; }
        for (l = 0; l < N_LY; l++) {
            const uint16_t *a = G[l][gy], *b = G[l][gy + 1], *sa = G[l][gs], *sb = G[l][gs + 1];
            int32_t gx;
            for (gx = 0; gx < GW; gx++) {
                rv[l][gx] = (uint16_t)(a[gx] * (4 - fy) + b[gx] * fy);
                rs[l][gx] = (uint16_t)(sa[gx] * (4 - fy) + sb[gx] * fy);
            }
        }
        for (x = 0; x < 240; x++) {
            int32_t gx = x >> 2, fx = x & 3, sx = gx > 0 ? gx - 1 : 0;
            uint16_t c;
#define V(L) ((uint32_t)rv[L][gx] * (uint32_t)(4 - fx) + (uint32_t)rv[L][gx + 1] * (uint32_t)fx)
#define S(L) ((uint32_t)rs[L][sx] * (uint32_t)(4 - fx) + (uint32_t)rs[L][sx + 1] * (uint32_t)fx)
            uint32_t c1 = V(LY_C1), c2 = V(LY_C2);
            if (c1 > 4096u || c2 > 4096u) {
                uint32_t dd = c1 > c2 ? c1 - c2 : c2 - c1;
                c = (c1 > 2900u && c2 > 2900u && dd < 1100u) ? C_BLACK : C_PINK;
            } else if (V(LY_PINK) > 4096u) c = C_PINK;
            else if (V(LY_DOTS) > 4096u) {
                int32_t dy = (y & 7) - 3, dx = ((x + ((y >> 3) & 1) * 4) & 7) - 3;
                c = dx * dx + dy * dy <= 4 ? C_BLACK : C_PINK;
            } else if (S(LY_PINK) > 4096u || S(LY_DOTS) > 4096u || S(LY_C1) > 4096u || S(LY_C2) > 4096u) c = C_CORAL;
            else if (V(LY_BLACK) > 4096u) c = C_BLACK;
            else if (V(LY_ZEBRA) > 4096u) {
                int32_t u = x * 2 + y + WAVE[(y + (x >> 1)) & 63] + zebra_off;
                c = (u >> 4) & 1 ? C_BLACK : C_CREAM;
            } else if (V(LY_BLUE) > 4096u) c = C_BLUE;
            else c = C_CREAM;
#undef V
#undef S
            o[x] = SW(c);
        }
    }
}

/* the words: _FILL and _INK masks, scaled about (cx, cy), each letter lifted by hop[i] */
typedef struct {
    const uint8_t *fill, *ink, *xs;
    int32_t w, h, n;
} word_t;
static const word_t WORDS[5] = {
    {W_HARDER_FILL, W_HARDER_INK, W_HARDER_X, W_HARDER_W, W_HARDER_H, W_HARDER_N},
    {W_BETTER_FILL, W_BETTER_INK, W_BETTER_X, W_BETTER_W, W_BETTER_H, W_BETTER_N},
    {W_FARTER_FILL, W_FARTER_INK, W_FARTER_X, W_FARTER_W, W_FARTER_H, W_FARTER_N},
    {W_STRONGER_FILL, W_STRONGER_INK, W_STRONGER_X, W_STRONGER_W, W_STRONGER_H, W_STRONGER_N},
    {W_HEAD_FILL, W_HEAD_INK, W_HEAD_X, W_HEAD_W, W_HEAD_H, W_HEAD_N},
};
typedef struct { uint32_t on; int32_t cx, cy; float z, wob; int32_t hop[8]; uint16_t col; } wpos_t;
FI uint32_t nib(const uint8_t *m, int32_t w, int32_t x, int32_t y)
{
    uint8_t b = m[((uint32_t)y * (uint32_t)w + (uint32_t)x) >> 1];
    return (x & 1) ? b & 15u : (uint32_t)b >> 4;
}
static void words_rows(const wpos_t *wp, uint32_t nw, int32_t y0, int32_t rows, uint32_t tms)
{
    uint32_t k;
    for (k = 0; k < nw; k++) {
        const wpos_t *p = &wp[k];
        const word_t *w;
        int32_t tw, th, x0, ty0, yy, maxhop = 0, i;
        float iz;
        if (!p->on || p->z < 0.05f) continue;
        w = &WORDS[k < 5u ? k : 4u];
        tw = (int32_t)((float)w->w * p->z);
        th = (int32_t)((float)w->h * p->z);
        x0 = p->cx - tw / 2;
        ty0 = p->cy - th / 2;
        iz = 1.0f / p->z;
        for (i = 0; i < w->n; i++) if (p->hop[i] > maxhop) maxhop = p->hop[i];
        if (y0 + rows <= ty0 - maxhop - 2 || y0 >= ty0 + th + 2) continue;
        for (yy = 0; yy < rows; yy++) {
            int32_t y = y0 + yy, x;
            uint16_t *o = strip + yy * 240;
            int32_t shift = p->wob > 0.0f ? (int32_t)(p->wob * fsin1(frac1((float)y * 0.045f + (float)tms * 0.006f))) : 0;
            for (x = 0; x < 240; x++) {
                int32_t u = (int32_t)((float)(x - x0 - shift) * iz), v, li = 0;
                uint32_t a, b;
                uint16_t c;
                if (u < 0 || u >= w->w) continue;
                while (li + 1 < w->n && u >= w->xs[li + 1]) li++;
                v = (int32_t)((float)(y - ty0 + p->hop[li]) * iz);
                if (v < 0 || v >= w->h) continue;
                b = nib(w->ink, w->w, u, v);
                if (!b) continue;
                a = nib(w->fill, w->w, u, v);
                c = SW(o[x]);
                c = mixc(c, C_BLACK, b + (b >> 3));
                if (a) c = mixc(c, p->col, a + (a >> 3));
                o[x] = SW(c);
            }
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the stage */
/* the panel's picture: 240 x 136 under the head; the cheeks at its foot, the puffs out of them */
#define ST_Y 24
#define ST_H 136
typedef struct { float x, y, r, rt, vx, vy, wob; uint32_t layer, voice, id, alive; } puff_t;
#define NPUFF 10
static puff_t puffs[NPUFF];
static uint32_t puff_layer, seen_spawn[NV];
static float squish, jig_ph, loud, shake_x, shake_y;
static void puffs_update(float dt, int32_t butt_x, int32_t butt_y)
{
    uint32_t j, i;
    static const uint8_t ORDER[5] = {LY_BLUE, LY_ZEBRA, LY_BLACK, LY_DOTS, LY_BLUE};
    for (j = 0; j < NV; j++) {
        uint32_t s = vis_spawn[j];
        if (s == seen_spawn[j]) continue;
        seen_spawn[j] = s;
        for (i = 0; i < NPUFF && puffs[i].alive; i++) {}
        if (i == NPUFF) {                       /* all out: the smallest goes */
            uint32_t m = 0;
            for (i = 1; i < NPUFF; i++) if (puffs[i].r < puffs[m].r) m = i;
            i = m;
        }
        puffs[i].alive = 1;
        puffs[i].voice = j;
        puffs[i].id = s;
        puffs[i].x = (float)butt_x;
        puffs[i].y = (float)butt_y;
        puffs[i].r = 3.0f;
        puffs[i].rt = 8.0f;
        puffs[i].vx = (float)((int32_t)(H->rand() % 61u) - 30);
        puffs[i].vy = -20.0f;
        puffs[i].wob = (float)(H->rand() & 255u) * (1.0f / 255.0f);
        puffs[i].layer = P.wet >= 60u && (puff_layer & 1u) ? LY_DOTS : ORDER[puff_layer % 5u];
        puff_layer++;
    }
    for (i = 0; i < NPUFF; i++) {
        puff_t *p = &puffs[i];
        uint32_t live;
        float a, hz;
        if (!p->alive) continue;
        live = vis_spawn[p->voice] == p->id && vis_amp[p->voice] > 0.004f;
        a = live ? vis_amp[p->voice] : 0.0f;
        if (live) {                             /* fed: it swells, rises by the pitch, wobbles with the flutter */
            hz = (float)vis_note[p->voice];
            p->rt = 10.0f + a * 34.0f;
            p->vy = -(14.0f + clampf(hz - 40.0f, 0.0f, 50.0f) * 1.2f);
            p->vx += ((float)((int32_t)(H->rand() % 41u) - 20) * (float)P.flutter * 0.02f) * dt * 10.0f;
        } else {
            p->rt *= 1.0f - 0.55f * dt;         /* let go: it drifts off and melts away */
            p->vy *= 1.0f - 0.4f * dt;
            if (p->vy > -10.0f) p->vy = -10.0f;
        }
        p->vx *= 1.0f - 0.9f * dt;
        p->r += (p->rt - p->r) * clampf(6.0f * dt, 0.0f, 1.0f);
        p->wob += dt * (0.8f + (float)P.flutter * 0.05f);
        p->x += (p->vx + 18.0f * fsin1(frac1(p->wob))) * dt;
        p->y += p->vy * dt;
        if (p->r < 2.0f || p->y < -p->r - 10.0f) p->alive = 0;
    }
}
static void put_puffs(float ox, float oy)
{
    uint32_t i;
    for (i = 0; i < NPUFF; i++) {
        const puff_t *p = &puffs[i];
        if (p->alive) blob(p->layer, p->x + ox, p->y + oy, p->r, 1.0f, 1.0f);
    }
}
/* the shapes that sit around the picture, drifting: (x, y, r) and how they wander */
typedef struct { uint8_t layer; int16_t x, y, r; uint8_t ax, ay, sp; } home_t;
static const home_t HOME[] = {
    {LY_BLUE, 10, 18, 40, 10, 6, 7},   {LY_BLUE, 226, 112, 44, 8, 8, 5},  {LY_BLUE, 196, 4, 24, 12, 4, 9},
    {LY_ZEBRA, 162, 4, 22, 6, 5, 6},   {LY_ZEBRA, 194, 28, 24, 6, 6, 8}, {LY_ZEBRA, 228, 52, 22, 6, 6, 7},
    {LY_BLACK, 34, 118, 28, 8, 6, 6},  {LY_BLACK, -6, 70, 24, 4, 10, 5},
    {LY_DOTS, 196, 138, 22, 8, 4, 8},  {LY_PINK, 76, -6, 20, 10, 4, 6},
};
#define N_HOME (sizeof HOME / sizeof HOME[0])
static void put_home(float t, float ox, float oy, float breathe)
{
    uint32_t i;
    for (i = 0; i < N_HOME; i++) {
        const home_t *h = &HOME[i];
        float ph = t * (float)h->sp * 0.03f + (float)i * 0.37f;
        float x = (float)h->x + (float)h->ax * fsin1(frac1(ph)), y = (float)h->y + (float)h->ay * fsin1(frac1(ph * 0.7f + 0.25f));
        float r = (float)h->r * (1.0f + 0.05f * fsin1(frac1(ph * 1.3f)) + breathe);
        blob(h->layer, x + ox, y + oy, r, 1.0f, 1.0f);
    }
}
static void put_cheeks(float cx, float cy, float r, float sq, float jig)
{
    float sx = 1.0f / (1.0f + sq * 0.22f), sy = 1.0f / (1.0f - sq * 0.18f);
    blob(LY_C1, cx - r * 0.80f - sq * 3.0f, cy + jig, r, sx, sy);
    blob(LY_C2, cx + r * 0.80f + sq * 3.0f, cy - jig, r, sx, sy);
}
static uint32_t t_frame, last_frame;
static void draw_stage(void)
{
    uint32_t now = H->ms(), j;
    float dt = (float)(now - last_frame) * 0.001f, t = (float)now * 0.001f, a = 0.0f;
    int32_t y;
    if (dt > 0.1f) dt = 0.1f;
    last_frame = now;
    for (j = 0; j < NV; j++) a += vis_amp[j];
    loud += (clampf(vis_peak * 2.0f, 0.0f, 1.0f) - loud) * 0.4f;
    squish += (clampf(a * 1.2f, 0.0f, 1.2f) + vis_beat * 0.6f - squish) * 0.5f;
    jig_ph = frac1(jig_ph + dt * (6.0f + (float)P.flutter * 0.18f));
    zebra_off += 1 + (int32_t)(loud * 9.0f) + (int32_t)(vis_beat * 6.0f);
    if (P.braap > 30u && loud > 0.4f) {
        float s = (float)P.braap * 0.06f * loud;
        shake_x = s * noise();
        shake_y = s * noise();
    } else shake_x = shake_y = 0.0f;
    puffs_update(dt, 120, ST_H - 22);
    for (j = 0; j < N_LY; j++) NBL[j] = 0;
    put_home(t, shake_x, shake_y, loud * 0.08f);
    put_puffs(shake_x, shake_y);
    put_cheeks(120.0f + shake_x, (float)ST_H - 2.0f + shake_y - vis_beat * 4.0f, 27.0f, squish,
               squish * 3.0f * fsin1(jig_ph));
    fields(ST_H);
    for (y = 0; y < ST_H; y += 16) {
        int32_t rows = ST_H - y < 16 ? ST_H - y : 16;
        shapes_rows(y, rows, ST_H);
        H->blit(0, ST_Y + y, 240, rows, strip);
    }
}

/* ------------------------------------------------------------------------------------------------ the panel */
typedef struct { const char *name; uint8_t off, lo, hi; const char *const *names; } prm_t;
static const char *const SHAPE_N[] = {"FLAT", "RISE", "FALL", "ARCH", "WOBBLE", "DRUNK"};
static const char *const ROOM_N[] = {"OPEN", "TILES", "TUB", "CHAIR", "CHURCH"};
static const char *const SIZE_N[] = {"XS", "S", "M", "L", "XXL"};
static const char *const BEAT_N[] = {"OFF", "ROBOT", "FUNK", "MARCH", "TRAP"};
static const char *const STUT_N[] = {"OFF", "8TH", "16TH", "TRIPLET", "ROBO"};
#define F(f) ((uint8_t)__builtin_offsetof(patch_t, f))
static const prm_t PRM[N_PAGES][4] = {
    {{"TIGHT", F(tight), 0, 100, 0}, {"TONE", F(tone), 0, 100, 0}, {"CHEEKS", F(cheeks), 0, 100, 0}, {"RATTLE", F(rattle), 0, 100, 0}},
    {{"PUSH", F(push), 0, 100, 0}, {"LUNGS", F(lungs), 0, 100, 0}, {"TAIL", F(tail), 0, 100, 0}, {"SPUTTER", F(sputter), 0, 100, 0}},
    {{"SHAPE", F(shape), 0, N_SHAPE - 1, SHAPE_N}, {"BEND", F(bend), 0, 100, 0}, {"SPEED", F(speed), 0, 100, 0}, {"ROUGH", F(rough), 0, 100, 0}},
    {{"FLUTTER", F(flutter), 0, 100, 0}, {"AIR", F(air), 0, 100, 0}, {"WET", F(wet), 0, 100, 0}, {"BRAAP", F(braap), 0, 100, 0}},
    {{"ROOM", F(room), 0, N_ROOM - 1, ROOM_N}, {"MIX", F(mix), 0, 100, 0}, {"SIZE", F(size), 0, N_SIZE - 1, SIZE_N}, {"GLIDE", F(glide), 0, 100, 0}},
    {{"BEAT", F(beat), 0, N_BEAT - 1, BEAT_N}, {"TEMPO", F(tempo), 60, 180, 0}, {"LEVEL", F(level), 0, 100, 0}, {"STUTTER", F(stutter), 0, N_STUT - 1, STUT_N}},
};
#undef F
static const char *const PAGE_N[N_PAGES] = {"CHEEKS", "PRESSURE", "SHAPE", "JUICE", "ROOM", "BEAT"};
static const char *const HINT_N[N_PAGES] = {"ALGO = TONE", "LUNGS 100 = FOREVER", "SELECT = BEND", "AIR UP = SILENT",
                                            "GLIDE 0 = POLY", "PLAY BEAT  ARP STUTTER"};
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
    if (q->off == __builtin_offsetof(patch_t, glide) && !v) { put_s(d, "POLY"); return; }
    if (q->off == __builtin_offsetof(patch_t, lungs) && v >= 100u) { put_s(d, "FOREVER"); return; }
    put_u(d, v);
}
static uint32_t drawn_page = ~0u, drawn_vals[4], drawn_head = ~0u, drawn_foot = ~0u;
static const uint16_t BAR_C[4] = {C_PINK, C_CORAL, C_CREAM, C_PINK};
static void draw_head(void)
{
    char t[24], *p;
    int32_t y;
    wpos_t wp[5] = {{0}};
    wp[4].on = 1; wp[4].cx = 4 + W_HEAD_W / 2; wp[4].cy = 12; wp[4].z = 1.0f; wp[4].col = C_PINK;
    for (y = 0; y < 24; y += 12) {
        int32_t x, yy;
        for (yy = 0; yy < 12; yy++) for (x = 0; x < 240; x++) strip[yy * 240 + x] = SW(C_CREAM);
        words_rows(wp, 5, y, 12, 0);
        H->blit(0, y, 240, 12, strip);
    }
    p = set.preset < N_PRESETS ? put_s(t, "") : put_s(t, "U");
    p = put_u(p, set.preset < N_PRESETS ? set.preset + 1u : set.preset - N_PRESETS + 1u);
    *p++ = ' ';
    put_s(p, P.name);
    H->fill(96, 0, 144, 24, C_BLACK);
    H->text(98, 4, 136, 0, t, C_PINK, 2);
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
        H->fill(x, 160, 56, 60, C_BLACK);
        H->text(x, 163, 56, 0, q->name, C_PINK, 1);
        H->text(x, 183, 56, 0, d, C_CREAM, 1);
        w = (int32_t)((v - q->lo) * 52u / (uint32_t)(q->hi - q->lo));
        H->fill(x + 2, 207, 52, 6, C_DEEP);
        if (k < 3u) H->fill(x + 57, 162, 1, 52, C_DEEP);
        H->fill(x + 2, 207, w, 6, BAR_C[k]);
    }
}
static void draw_foot(void)
{
    char t[24], *p;
    H->fill(0, 220, 240, 20, C_BLACK);
    H->text(4, 222, 100, 0, PAGE_N[set.page], C_PINK, 0);
    if (hold) H->text(96, 222, 140, 0, "HOLD", C_CORAL, 2);
    else if (run) {
        p = put_s(t, BEAT_N[D.beat < N_BEAT ? D.beat : 0]);
        p = put_s(p, " ");
        p = put_u(p, P.tempo);
        put_s(p, " BPM");
        H->text(96, 222, 140, 0, t, C_CREAM, 2);
    } else if (P.stutter) {
        p = put_s(t, "STUTTER ");
        put_s(p, STUT_N[P.stutter < N_STUT ? P.stutter : 0]);
        H->text(96, 222, 140, 0, t, C_CREAM, 2);
    } else H->text(96, 222, 140, 0, HINT_N[set.page], C_GREY, 2);
}
static uint8_t key_held[27];
static void leds(void)
{
    static const uint8_t PAGE_BTN[N_PAGES] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ};
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ, HB_BTN_PLAY,
                                   HB_BTN_REC, HB_BTN_ARP, HB_BTN_SAVE, HB_BTN_SEL, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    uint32_t i, base = 53u + 12u * set.oct - 24u;
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = b == PAGE_BTN[set.page] || (b == HB_BTN_PLAY && run) || (b == HB_BTN_REC && hold) ||
                                   (b == HB_BTN_ARP && P.stutter) || (b == HB_BTN_SEL && vis_peak > 0.3f);
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) {
        uint32_t n = base + i, on = 0, j;
        if (key_held[i] != HB_NO_NOTE) on = 1;
        for (j = 0; j < NV && !on; j++) if (vis_amp[j] > 0.02f && vis_note[j] == n) on = 1;
        H->led(HB_LED_KEY(i), on ? 2u : 0u);
    }
}

/* ------------------------------------------------------------------------------------------------ the opening */
/* Five seconds when the module starts (any key, button or knob skips it), the whole screen:
 *   0.00  the shapes cover it all, swirling: pink on top
 *   0.40  pfft: pink splits and slides off to the edges, then the dots and black, the zebra, the blue, staggered:
 *         the picture opens on a cream middle
 *   1.25  HARDER pops in (a short high one)          1.80  BETTER (another)
 *   2.40  the cheeks rise at the foot; FARTER pops in big over a long FARTIE: its letters hop one by one on the
 *         flaps, the word swells and wobbles, a puff blows out of the cheeks behind it
 *   3.85  STRONGER stamps in on a deep low one with the fart kick: the picture shakes
 *   4.50  it holds; 5.20 the synth's own screen */
#define T_PART 400u
#define T_HARD 1250u
#define T_BETT 1800u
#define T_FART 2400u
#define T_STRO 3850u
#define T_END 5200u
static uint32_t intro_on, t_intro, intro_last;
FI float ease(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
FI float pop(float x)                           /* 0 .. 1.2 .. 1: a pop with an overshoot */
{
    if (x <= 0.0f) return 0.0f;
    if (x < 0.55f) { x /= 0.55f; return 1.22f * x * (2.0f - x); }
    if (x < 1.0f) return 1.22f - 0.22f * ease((x - 0.55f) / 0.45f);
    return 1.0f;
}
/* where the opening's shapes go: from the middle (big) to their places at the edges */
typedef struct { uint8_t layer; int16_t x, y, r; uint16_t go; } part_t;
static const part_t PARTS[] = {
    {LY_PINK, 52, -8, 34, 380},   {LY_PINK, -8, 196, 32, 380},  {LY_PINK, 232, 92, 20, 380},
    {LY_DOTS, 236, 236, 44, 620}, {LY_BLACK, -4, 112, 36, 680}, {LY_BLACK, 132, 262, 30, 680},
    {LY_ZEBRA, 238, 14, 30, 900}, {LY_ZEBRA, 204, -6, 24, 900}, {LY_ZEBRA, 244, 50, 22, 900},
    {LY_BLUE, -6, -6, 58, 1120},  {LY_BLUE, 246, 176, 46, 1120}, {LY_BLUE, 34, 250, 36, 1120},
};
#define N_PARTS (sizeof PARTS / sizeof PARTS[0])
static const patch_t INTRO = {45, 42, 55, 22, 6, 60, 35, 60, SH_ARCH, 30, 40, 30, 35, 18, 15, 25, RM_TILES, 22, SZ_M, 0,
                              BT_OFF, 112, 90, SU_OFF, "FARTIE"};
static void intro_end(void);
static void draw(uint32_t full);
static void intro_sounds(uint32_t from, uint32_t to)
{
#define CUE(ms) (from < (ms) && to >= (ms))
    if (CUE(T_PART)) push(EV_ON, 76, 70);
    if (CUE(T_PART + 140u)) push(EV_OFF, 76, 0);
    if (CUE(T_HARD)) push(EV_ON, 69, 105);
    if (CUE(T_HARD + 230u)) push(EV_OFF, 69, 0);
    if (CUE(T_BETT)) push(EV_ON, 72, 105);
    if (CUE(T_BETT + 230u)) push(EV_OFF, 72, 0);
    if (CUE(T_FART)) push(EV_ON, 62, 127);
    if (CUE(T_FART + 1250u)) push(EV_OFF, 62, 0);
    if (CUE(T_STRO)) { push(EV_ON, 50, 127); push(EV_KICK, 0, 0); }
    if (CUE(T_STRO + 520u)) push(EV_OFF, 50, 0);
#undef CUE
}
static void intro_draw(uint32_t full)
{
    uint32_t t = H->ms() - t_intro, i, j;
    float tf = (float)t * 0.001f, a = 0.0f, fa;
    wpos_t wp[5] = {{0}};
    int32_t y;
    float ox = 0.0f, oy = 0.0f;
    if (t >= T_END) { intro_end(); return; }
    intro_sounds(intro_last, t);
    intro_last = t;
    if (!full && t - t_frame < 40u) return;
    t_frame = t;
    for (j = 0; j < NV; j++) a += vis_amp[j];
    if (t >= T_STRO && t < T_STRO + 500u) {      /* STRONGER shakes it */
        float s = 7.0f * (1.0f - (float)(t - T_STRO) / 500.0f);
        ox = s * noise(); oy = s * noise();
    }
    zebra_off += 2 + (int32_t)(a * 10.0f);
    for (j = 0; j < N_LY; j++) NBL[j] = 0;
    for (i = 0; i < N_PARTS; i++) {             /* the shapes: from covering it all to the edges */
        const part_t *p = &PARTS[i];
        float k = ease((float)((int32_t)t - (int32_t)p->go) / 650.0f), sw = (1.0f - k) * 0.6f;
        float sx = 120.0f + 30.0f * fsin1(frac1(tf * 0.5f + (float)i * 0.083f)) * sw;
        float sy = 120.0f + 30.0f * fsin1(frac1(tf * 0.5f + (float)i * 0.083f + 0.25f)) * sw;
        float x = sx + ((float)p->x - sx) * k, y2 = sy + ((float)p->y - sy) * k, r = 150.0f + ((float)p->r - 150.0f) * k;
        float wig = 1.0f + 0.04f * fsin1(frac1(tf * 0.6f + (float)i * 0.21f));
        blob(p->layer, x + ox, y2 + oy, r * wig, 1.0f, 1.0f);
    }
    if (t >= T_FART - 200u) {                   /* the cheeks rise, and blow */
        float k = ease((float)(t - (T_FART - 200u)) / 400.0f), sq = clampf(a * 1.3f, 0.0f, 1.2f);
        put_cheeks(120.0f + ox, 290.0f - 58.0f * k + oy, 30.0f, sq, sq * 3.0f * fsin1(frac1(tf * 9.0f)));
        puffs_update(0.04f, 120, 220);
        put_puffs(ox, oy);
    }
    fields(240);
    /* the words */
    wp[0].on = t >= T_HARD; wp[0].cx = 120; wp[0].cy = 30; wp[0].z = pop((float)(t - T_HARD) / 260.0f); wp[0].col = C_PINK;
    wp[1].on = t >= T_BETT; wp[1].cx = 120; wp[1].cy = 62; wp[1].z = pop((float)(t - T_BETT) / 260.0f); wp[1].col = C_PINK;
    wp[2].on = t >= T_FART; wp[2].cx = 120; wp[2].cy = 110; wp[2].col = C_PINK;
    fa = clampf(a * 1.4f, 0.0f, 1.0f);
    wp[2].z = pop((float)(t - T_FART) / 300.0f) * (0.94f + 0.05f * fa);
    wp[2].wob = 1.5f * fa;
    for (i = 0; i < W_FARTER_N; i++) {          /* the letters hop on the flaps, one after another */
        float ph = frac1((float)vis_flaps * 0.04f - (float)i * 0.16f);
        wp[2].hop[i] = (int32_t)(fa * 7.0f * (ph < 0.5f ? fsin1(ph) : 0.0f));
    }
    wp[3].on = t >= T_STRO; wp[3].cx = 120; wp[3].cy = 158;
    wp[3].z = t < T_STRO + 160u ? 2.2f - 1.2f * ease((float)(t - T_STRO) / 160.0f) : 1.0f;
    wp[3].col = C_CORAL;
    for (y = 0; y < 240; y += 16) {
        shapes_rows(y, 16, 240);
        words_rows(wp, 4, y, 16, t);
        H->blit(0, y, 240, 16, strip);
    }
    for (i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), a > 0.05f && ((t / 50u) + i) % 3u == 0u ? 1u : 0u);
}
static void intro_end(void)
{
    uint32_t i;
    if (!intro_on) return;
    intro_on = 0;
    push(EV_ALLOFF, 0, 0);
    P = set.p;
    P.name[12] = 0;
    patch_rev++;
    for (i = 0; i < NPUFF; i++) puffs[i].alive = 0;
    for (i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), 0);
    draw(1);
}

static void draw(uint32_t full)
{
    uint32_t now = H->ms(), foot;
    hb_key0(H, (int32_t)(53u + 12u * set.oct) - 24);
    if (intro_on) {
        if (HB_HOST_HAS(H, blit)) { intro_draw(full); return; }
        intro_end();
    }
    if (full) { H->fill(0, 0, 240, 240, C_BLACK); drawn_head = drawn_page = drawn_foot = ~0u; t_frame = 0; }
    if (drawn_head != set.preset + (patch_rev << 8)) { drawn_head = set.preset + (patch_rev << 8); draw_head(); }
    if (drawn_page != set.page) {
        uint32_t k;
        drawn_page = set.page;
        for (k = 0; k < 4u; k++) drawn_vals[k] = ~0u;
        H->fill(0, 160, 240, 60, C_BLACK);
        drawn_foot = ~0u;
    }
    draw_params();
    foot = set.page | run << 4 | hold << 5 | (uint32_t)P.stutter << 6 | (uint32_t)P.tempo << 10 | (uint32_t)P.beat << 20;
    if (foot != drawn_foot) { drawn_foot = foot; draw_foot(); }
    if (now - t_frame >= 40u) {
        t_frame = now;
        if (HB_HOST_HAS(H, blit)) draw_stage();
        leds();
#ifdef FARTER_PROFILE
        {
            char pt[24], *pp = put_s(pt, "CPU ");
            pp = put_u(pp, prof_now);
            pp = put_s(pp, " MAX ");
            put_u(pp, prof_max);
            H->fill(0, 24, 150, 18, C_BLACK);
            H->text(4, 25, 150, 0, pt, C_CREAM, 0);
        }
#endif
    }
    if (dirty && now - t_save > 2000u) {
        set.magic = SET_MAGIC;
        set.p = P;
        H->save(&set, sizeof set);
        dirty = 0;
    }
}

/* ------------------------------------------------------------------------------------------------ the controls */
static void edit(uint32_t k, int32_t arg)
{
    const prm_t *q = &PRM[set.page][k];
    uint8_t *b = (uint8_t *)&P;
    int32_t v;
    if (q->hi - q->lo <= 12) arg = arg > 0 ? 1 : arg < 0 ? -1 : 0;
    v = (int32_t)b[q->off] + arg;
    b[q->off] = (uint8_t)(v < q->lo ? q->lo : v > q->hi ? q->hi : v);
    touched();
}
static void set_cc(uint32_t field, uint32_t val, uint32_t hi)
{
    ((uint8_t *)&P)[field] = (uint8_t)(val * hi / 127u);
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
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev);
    if (intro_on) {
        if (HB_EV_KIND(ev) == HB_EV_BTN_DOWN || HB_EV_KIND(ev) == HB_EV_KEY_DOWN || HB_EV_KIND(ev) == HB_EV_ENC) intro_end();
        return;
    }
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: key_down(id, (uint32_t)arg); return;
    case HB_EV_KEY_UP: key_up(id); return;
    case HB_EV_KEY_PRESSURE:
        if (id < 27u && key_held[id] != HB_NO_NOTE) push(EV_PRESS, key_held[id], (uint32_t)arg);
        return;
    case HB_EV_BTN_DOWN:
        switch (id) {
        case HB_BTN_EDIT: set.page = PG_CHEEKS; break;
        case HB_BTN_GLO: set.page = PG_PRESSURE; break;
        case HB_BTN_ENV: set.page = PG_SHAPE; break;
        case HB_BTN_LFO: set.page = PG_JUICE; break;
        case HB_BTN_FX: set.page = PG_ROOM; break;
        case HB_BTN_SEQ: set.page = PG_BEAT; break;
        case HB_BTN_PLAY:                   /* no beat picked: PLAY picks ROBOT */
            if (!run && P.beat == BT_OFF) P.beat = BT_ROBOT;
            push(EV_RUN, !run, 0);
            break;
        case HB_BTN_REC: push(EV_HOLD, !latch, 0); break;
        case HB_BTN_ARP: P.stutter = (uint8_t)((P.stutter + 1u) % N_STUT); break;
        case HB_BTN_SEL: push(EV_SURPRISE, 46u + H->rand() % 26u, 90u + H->rand() % 38u); return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "farter: saved" : "farter: save failed");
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
        switch (id) {
        case HB_ENC_PRESETS: {
            int32_t v = (int32_t)set.preset + (arg > 0 ? 1 : -1);
            load_preset((uint32_t)(v < 0 ? 0 : v > N_PRESETS + N_USER - 1 ? N_PRESETS + N_USER - 1 : v));
            return;
        }
        case HB_ENC_ALGORITHM: {
            int32_t v = (int32_t)P.tone + arg;
            P.tone = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
            set.page = PG_CHEEKS;
            touched();
            return;
        }
        case HB_ENC_SELECT: {
            int32_t v = (int32_t)P.bend + arg * 2;
            P.bend = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
            set.page = PG_SHAPE;
            touched();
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
    if (intro_on && (st & 0xF0u) == 0x90u && d2) intro_end();
    switch (st & 0xF0u) {
    case 0x90: push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xA0: push(EV_PRESS, d1 & 127u, d2); break;
    case 0xE0: bend_wheel = (float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) load_preset(d1); break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (1.0f / 127.0f); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 71: set_cc(__builtin_offsetof(patch_t, cheeks), d2, 100u); break;
        case 74: set_cc(__builtin_offsetof(patch_t, tone), d2, 100u); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:
        if (st == 0xF8u) { clk_cnt++; clk_seen = sample_ctr ? sample_ctr : 1u; if (clk_cnt % 6u == 0u) pending_steps++; }
        else if (st == 0xFAu) {
            clk_seen = sample_ctr ? sample_ctr : 1u;   /* the clock leads from here: no step of our own before its first tick */
            run = 1; step = 15u; clk_cnt = 23u; pending_steps = 0;   /* step 0 on the first clock after Start */
        }
        else if (st == 0xFBu) { clk_seen = sample_ctr ? sample_ctr : 1u; run = 1; }
        else if (st == 0xFCu) run = 0;
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }

/* a sound read from flash, back inside its ranges: a bank written by another version, or damaged, must not index
 * past a table or wrap a tempo */
static void patch_fix(patch_t *p)
{
    uint8_t *b = (uint8_t *)p;
    uint32_t g, r;
    for (g = 0; g < N_PAGES; g++)
        for (r = 0; r < 4u; r++) {
            const prm_t *q = &PRM[g][r];
            if (!q->name) continue;
            if (b[q->off] < q->lo) b[q->off] = q->lo;
            if (b[q->off] > q->hi) b[q->off] = q->hi;
        }
    p->name[sizeof p->name - 1u] = 0;
}
/* SAVE from a factory sound: the first USER slot still as it came (its factory copy), then each in turn */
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
    for (i = 0; i < 64u; i++) WAVE[i] = (int8_t)(9.0f * fsin1((float)i * (1.0f / 64.0f)));
    for (i = 0; i < NV; i++) { vo[i].jit = 1.0f; vo[i].ampj = 1.0f; }
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) bank.p[i] = PRESETS[i];
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.page = PG_CHEEKS;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.page >= N_PAGES) set.page = PG_CHEEKS;
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    P = set.p;
    P.name[12] = 0;
    D.mono = P.glide > 0u;
    derive();
    derived_rev = patch_rev;
    run = 0; hold = latch = ped = 0; dirty = 0;
    t_name = H->ms();
    show_name();
    intro_on = 1;
    intro_last = 0;
    t_intro = H->ms();
    t_frame = 0;
    last_frame = H->ms();
    P = INTRO;
    patch_rev++;
    H->log("farter: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "FARTER", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
