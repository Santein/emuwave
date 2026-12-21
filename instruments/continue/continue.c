/* SPDX-License-Identifier: GPL-3.0-only */
/* CONTINUE?: a chiptune instrument for fm1-dock, made for Emuwave, with a game inside it.
 *
 * The keys play an old console's sound at once: two pulse waves (the KNIGHT and the CAT), a stepped 4-bit triangle
 * (the MOLE, the bass) and the noise with a drum (the ROBOT). Chords sound as chords, or as the fast arpeggios of the
 * old consoles with ARP. PLAY runs a loop of two bars and REC records into it: every note becomes a block of the
 * level, and the heroes run over the blocks and play them. FX undoes a take.
 *
 * A world is a whole sound and a song of its own: eight worlds (FIELDS, CAVE, CASTLE, SPACE, WATER, SKY, ICE, DESERT),
 * each with its four sounds for each hero, its drum kits, its tempo, echo, glide and swing, and a short song to begin
 * from. The game is there when you want it (SEQ): bugs come to eat your blocks; play any key as the heroes reach a bug,
 * or its note, to squash it. When the level is eaten, CONTINUE? counts down: a key brings the whole song back.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   SELECT the hero (the channel)   ALGORITHM its sound    PRESETS the world (its sound, its song)
 *   KNOB1 WIDTH (of the pulse)      KNOB2 ECHO             KNOB3 GLIDE         KNOB4 TEMPO
 *   PLAY  the loop, start and stop  REC   record into it   ARP   chords as arpeggios
 *   SCL   the world upside down: the tune inverted         GLO   the STAR: double time for four bars
 *   SEQ   the game: bugs on or off  EDIT  clear this hero's track (twice: the world)
 *   FX    undo the last take or clear (again: redo)        SAVE  the eight worlds, into the cartridge
 * MIDI: notes (channel 10 plays the ROBOT's drums), the pitch wheel, CC 1 vibrato, CC 7 volume, CC 64 sustain, PC the
 * world; clock, start, continue and stop.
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
#define NW 8
#define MAXLEN 16u
typedef struct { uint8_t n[4], len, hp, lvl, pad; } cell_t;     /* notes as they sound the right way up, 0 none;
                                                                 * lvl the force 1..15 (0: 15) */
typedef struct { cell_t c[NH][COLS]; } world_t;
typedef struct { uint8_t suit[NH], speed, echo, width, glide; } wset_t;
typedef struct { world_t w[NW]; wset_t ws[NW]; } game_t;
static game_t G, S;                             /* the live level, and the song as it was written (the bugs bite G) */
static world_t undo_w;                          /* the world before the last take or clear: FX */
static uint32_t undo_ok, undo_world;
typedef struct { uint8_t hero, oct, arp, game, world, pad[3]; uint32_t hi; } set_t;
static struct { uint32_t magic; set_t s; } set;
#define P set.s
#define SET_MAGIC 0x32544E43u                   /* "CNT2" */
#define BANK_MAGIC 0x33544E43u
#define NREC 1150u
static struct { uint32_t magic; wset_t ws[NW]; uint16_t n, pad; uint8_t r[NREC][7]; } bank;   /* only the blocks */

enum { ST_TITLE, ST_STOP, ST_RUN, ST_CONT, ST_OVER };
static volatile uint32_t state;
static uint32_t world, want_world, rec_on, flip, flip_s[NH], title_t;
static int32_t col;
static float sf;                                /* how far into the step, 0..1 */
static uint32_t step_cnt, steps, idle, star;
static uint32_t score, combo;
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
    u.i += (int32_t)((uint32_t)ip << 23);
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

/* ------------------------------------------------------------------------------------------------ the sounds */
/* a sound: how its pulse moves (mode; for the MOLE, 0 the triangle, 1 a 4-bit saw), its width in sixteenths, the
 * attack in frames, the fall to the sustain (1/256 a frame, the sustain in sixteenths), the release (1/64 a frame),
 * the vibrato (cents) after vdel frames, a fall into the note (drop semitones over dropt frames), a flick an octave
 * up (frames), octaves hopping (every hop frames), the octave, and a second voice detuned (cents, when no echo) */
typedef struct { char nm[8]; uint8_t mode, duty, att, dec, sus, rel, vib, vdel; int8_t drop; uint8_t dropt, flick, hop;
                 int8_t oct; uint8_t det; } patch_t;
static const patch_t PULSE[12] = {
    {"LEAD",   1, 4, 0, 1, 11, 10, 22, 18,   0, 0, 0, 0, 0, 0},
    {"COIN",   0, 8, 0, 6,  0, 10,  0,  0,   0, 0, 2, 0, 0, 0},
    {"GHOST",  2, 4, 4, 0, 15,  8, 10,  0,   0, 0, 0, 0, 0, 0},
    {"LASER",  3, 8, 0, 4,  7, 10,  0,  0,  19, 4, 0, 0, 0, 0},
    {"FLUTE",  0, 8, 6, 0, 15,  6, 25, 10,   0, 0, 0, 0, 0, 0},
    {"PLUCK",  0, 2, 0, 14, 0, 12,  0,  0,   0, 0, 0, 0, 0, 0},
    {"BRASS",  1, 4, 3, 1, 12, 10, 18, 14,  -2, 4, 0, 0, 0, 0},
    {"BELL",   0, 2, 0, 3,  0,  4,  0,  0,   0, 0, 1, 0, 0, 8},
    {"ORGAN",  0, 8, 0, 0, 15, 16,  0,  0,   0, 0, 0, 0, 0, 6},
    {"BUZZ",   0, 1, 0, 0, 15, 12, 12, 24,   0, 0, 0, 0, 0, 0},
    {"WOBBLE", 4, 4, 2, 0, 15,  8, 50,  0,   0, 0, 0, 0, 0, 0},
    {"STAB",   0, 4, 0, 10, 5, 14,  0,  0,   0, 0, 0, 0, 0, 0}};
static const patch_t MOLE[8] = {
    {"DIGGER", 0, 0, 0, 0, 15, 22,  0,  0,   0, 0, 0, 0, 0, 0},
    {"HOPPER", 0, 0, 0, 0, 15, 22,  0,  0,   0, 0, 0, 5, 0, 0},
    {"DRUMMER",0, 0, 0, 5,  3, 22,  0,  0,  24, 4, 0, 0, 0, 0},
    {"POCKET", 1, 0, 0, 3,  9, 22,  0,  0,   0, 0, 0, 0, 0, 0},
    {"BOUNCE", 0, 0, 0, 10, 0, 22,  0,  0,   0, 0, 0, 0, 0, 0},
    {"SUB",    0, 0, 0, 0, 15, 16,  0,  0,   0, 0, 0, 0, -1, 0},
    {"SLIDE",  0, 0, 0, 0, 15, 16,  0,  0, -12, 6, 0, 0, 0, 0},
    {"GROWL",  1, 0, 0, 0, 15, 18,  8, 20,   0, 0, 0, 0, 0, 0}};
/* a drum kit: the noise's pitch and its length, the drum's pitch and its length (x 100: 100 as the table), the short
 * noise (a metallic ring) */
typedef struct { char nm[8]; uint8_t nrate, nlen, kf, klen, shrt; } kit_t;
static const kit_t KIT[8] = {
    {"CLASSIC", 100, 100, 100, 100, 0}, {"METAL", 100, 100, 100, 100, 1}, {"HUGE", 70, 50, 85, 55, 0},
    {"TINY", 150, 125, 160, 118, 0},    {"DUSTY", 45, 90, 90, 100, 0},    {"CRUNCH", 120, 100, 130, 110, 1},
    {"THUNDER", 60, 45, 70, 40, 0},     {"CLOCK", 220, 160, 140, 150, 0}};
/* a world: its four sounds for the pulses, the mole and the robot, which each hero starts on, its tempo, echo,
 * width, glide, swing, the arpeggio's frames a note, attack added (frames) and vibrato added (cents) */
typedef struct { char nm[8]; uint8_t pul[4], mol[4], kit[4], suit0[NH], speed, echo, width, glide, swing, arpt, att, vib; } wdef_t;
static const wdef_t WD[NW] = {
    {"FIELDS", {0, 1, 6, 3},  {0, 1, 3, 2}, {0, 3, 1, 2}, {0, 1, 0, 0}, 138, 0,  50, 0,  0,  2, 0, 0},
    {"CAVE",   {5, 2, 7, 9},  {4, 5, 6, 3}, {4, 7, 1, 2}, {1, 0, 0, 0}, 112, 45, 50, 0,  0,  3, 0, 0},
    {"CASTLE", {6, 9, 8, 3},  {7, 0, 2, 1}, {2, 6, 1, 0}, {0, 2, 0, 0}, 150, 15, 40, 0,  0,  1, 0, 0},
    {"SPACE",  {10, 7, 2, 3}, {5, 6, 7, 1}, {5, 7, 6, 3}, {0, 1, 0, 0}, 100, 70, 50, 35, 0,  4, 2, 0},
    {"WATER",  {4, 2, 7, 5},  {0, 6, 5, 4}, {4, 7, 0, 2}, {0, 1, 0, 0}, 96,  35, 55, 20, 25, 4, 4, 15},
    {"SKY",    {0, 1, 8, 4},  {1, 0, 4, 3}, {3, 0, 7, 5}, {0, 1, 0, 0}, 160, 25, 60, 0,  0,  2, 0, 0},
    {"ICE",    {7, 5, 2, 1},  {4, 0, 5, 6}, {7, 1, 3, 4}, {2, 0, 1, 0}, 120, 55, 25, 0,  0,  3, 0, 5},
    {"DESERT", {9, 6, 0, 10}, {3, 7, 2, 1}, {5, 0, 2, 1}, {0, 1, 0, 0}, 104, 20, 45, 25, 30, 3, 0, 10}};
static const patch_t *patch_of(uint32_t h)
{
    uint32_t s = G.ws[world].suit[h] & 3u;
    return h == H_MOLE ? &MOLE[WD[world].mol[s]] : &PULSE[WD[world].pul[s]];
}
static const char *suit_name(uint32_t h)
{
    uint32_t s = G.ws[world].suit[h] & 3u;
    return h == H_BOT ? KIT[WD[world].kit[s]].nm : patch_of(h)->nm;
}

/* ------------------------------------------------------------------------------------------------ the voices */
typedef struct { float inc[4], vol, duty; uint8_t cnt, pad[3]; } ech_t;
typedef struct {
    uint8_t n[4], cnt, on, live, oc;            /* the notes; oc: how many sound (one when arpeggiated) */
    int32_t gate;                               /* steps left; < 0: until let go */
    uint32_t age;
    float lvl, env, gl, last;                   /* the force, the envelope, the glide (semitones off), the last note */
    float inc[4], duty, vol, ph[4], amp;        /* the main voices */
    uint8_t acnt, pad[3];
    float ainc[4], aduty, avol, aph[4], aamp;   /* the second: its echo, its detune, the sound effects */
} voice_t;
static voice_t V[NH];
static ech_t ech[2][64];
static uint32_t tick_n, tick_blk;
static float tri_tab[33], saw_tab[33];          /* the running sums of 32-step, 4-bit waves */
static const float *mole_tab = tri_tab;
static struct { float ph, inc, f1, k, vol, dec, amp; } kd;             /* the drum on the triangle */
static struct { uint32_t lfsr, shrt; float ph, rate, rmul, vol, dec, amp; } nz = {1u, 0u, 0, 0, 1, 0, 0, 0};
enum { FX_NONE, FX_STOMP, FX_BITE, FX_COUNT, FX_STAR, FX_FLIP, FX_EAT };
static uint32_t fx_type, fx_age, fx_note = 72;
static float bend, modw, chvol = 1.0f;
static uint32_t ped;

static void sfx(uint32_t t) { fx_type = t; fx_age = 0; }
static void trig(uint32_t h, const uint8_t *n, int32_t gate, uint32_t live, float lvl)
{
    voice_t *v = &V[h];
    uint32_t i, c = 0;
    for (i = 0; i < 4u; i++) if (n[i]) v->n[c++] = n[i];
    v->cnt = (uint8_t)c;
    for (; c < 4u; c++) v->n[c] = 0;
    if (v->cnt) {                               /* the glide: from where the last note is now */
        float f = (float)v->n[0];
        if (G.ws[world].glide && v->last > 0.0f && (v->on || v->env > 0.0f)) v->gl = clampf(v->last + v->gl - f, -24.0f, 24.0f);
        else v->gl = 0.0f;
        v->last = f;
    }
    v->gate = gate;
    v->live = (uint8_t)live;
    v->on = v->cnt ? 1u : 0u;
    v->age = 0;
    v->lvl = lvl;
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
static void drum(uint32_t pc, float vel)
{
    const drum_t *d = &DRUM[pc % 12u];
    const kit_t *k = &KIT[WD[world].kit[G.ws[world].suit[H_BOT] & 3u]];
    float nd = clampf(1.0f - (1.0f - d->dec) * (float)k->nlen * 0.01f, 0.0f, 0.995f);
    float kdc = clampf(1.0f - (1.0f - d->kdec) * (float)k->klen * 0.01f, 0.0f, 0.995f);
    if (d->vol * vel > 0.1f && d->vol * vel >= nz.vol * 0.5f) {
        nz.rate = d->rate * (float)k->nrate * 0.01f;
        nz.rmul = d->rmul;
        nz.vol = d->vol * vel;
        nz.dec = nd;
        nz.shrt = d->shrt || k->shrt;
        if (nz.shrt) nz.lfsr = 1u;
    }
    if (d->kvol > 0.0f) {
        float m = (float)k->kf * 0.01f;
        kd.inc = d->f0 * m / SR;
        kd.f1 = d->f1 * m / SR;
        kd.vol = d->kvol * vel;
        kd.dec = kdc;
        kd.ph = 0.0f;
    }
}

/* one television frame of a melodic voice, as its sound says, at sixteen levels */
static const float CG[5] = {0.0f, 1.0f, 0.72f, 0.6f, 0.52f};   /* a chord's notes, each a little softer */
static void voice_tick(uint32_t h)
{
    voice_t *v = &V[h];
    const wdef_t *wd = &WD[world];
    const wset_t *ws = &G.ws[world];
    const patch_t *p = patch_of(h);
    uint32_t a = v->age, k, oc, att = (uint32_t)p->att + wd->att;
    float t = (float)a, m = 0.0f, duty = 0.5f, vol, base[4];
    if (!v->cnt) { v->vol = 0.0f; goto echo; }
    if (v->on) {                                /* the envelope */
        if (a < att) v->env = (t + 1.0f) / (float)(att + 1u);
        else if (a == att) v->env = 1.0f;
        else if (p->dec) { float s = (float)p->sus * (1.0f / 15.0f); v->env -= (float)p->dec * (1.0f / 256.0f); if (v->env < s) v->env = s; }
    } else {
        v->env -= (float)p->rel * (1.0f / 64.0f);
        if (v->env <= 0.0f) { v->env = 0.0f; v->cnt = 0; v->vol = 0.0f; goto echo; }
    }
    if (a < p->dropt) m += (float)p->drop * (1.0f - t / (float)p->dropt);
    if (a < p->flick) m += 12.0f;
    if (p->hop && (a / p->hop) & 1u) m += 12.0f;
    m += (float)p->oct * 12.0f + bend + v->gl;
    if (ws->glide) { v->gl *= 0.6f + (float)ws->glide * 0.0038f; if (v->gl < 0.01f && v->gl > -0.01f) v->gl = 0.0f; }
    else v->gl = 0.0f;
    {
        float vb = (float)(p->vib + wd->vib) * 0.01f + modw * 0.6f;
        if (vb > 0.0f && a >= p->vdel) { float q = t * 0.095f; q -= (float)(int32_t)q; m += vb * fsin1(q); }
    }
    if (v->cnt > 1u && (P.arp || h == H_MOLE)) {    /* an arpeggio, or the bass's lowest note */
        if (P.arp) base[0] = (float)v->n[(a / (wd->arpt ? wd->arpt : 1u)) % v->cnt];
        else { uint32_t lo = v->n[0]; for (k = 1; k < v->cnt; k++) if (v->n[k] < lo) lo = v->n[k]; base[0] = (float)lo; }
        oc = 1;
    } else { for (k = 0; k < v->cnt; k++) base[k] = (float)v->n[k]; oc = v->cnt; }
    for (k = 0; k < oc; k++) v->inc[k] = note_hz(clampf(base[k] + m, 12.0f, 118.0f)) / SR;
    if (h != H_MOLE) {
        float d0 = (float)p->duty * (1.0f / 16.0f);
        switch (p->mode) {
        case 1: duty = a < 3u ? d0 * 0.5f : d0; break;                  /* thin, then full */
        case 2: { uint32_t q = (a / 5u) % 6u; duty = q < 4u ? 0.125f + 0.125f * (float)q : 0.625f - 0.125f * (float)(q - 1u); break; }
        case 3: duty = (a & 1u) ? 0.125f : 0.5f; break;                 /* a buzz */
        case 4: { uint32_t q = (a / 2u) % 8u; duty = 0.0625f + 0.0625f * (float)(q < 4u ? q : 8u - q); break; }
        default: duty = d0; break;
        }
        duty = clampf(duty * fexp2(((float)ws->width - 50.0f) * 0.03f), 0.03f, 0.5f);
    } else mole_tab = p->mode ? saw_tab : tri_tab;
    vol = (float)(int32_t)(clampf(v->env * v->lvl, 0.0f, 1.0f) * 15.0f + 0.5f) * (1.0f / 15.0f);   /* sixteen levels */
    v->duty = duty;
    v->vol = vol * CG[oc];
    v->oc = (uint8_t)oc;
    v->age++;
echo:
    if (h >= 2u) return;
    {
        ech_t *e = &ech[h][tick_n & 63u];
        for (k = 0; k < 4u; k++) e->inc[k] = v->inc[k];
        e->cnt = v->oc; e->vol = v->vol; e->duty = duty;
    }
    if (ws->echo) {                             /* the echo: three sixteenths late */
        uint32_t d = 2700u / (ws->speed ? ws->speed : 120u);
        const ech_t *e;
        if (d > 60u) d = 60u;
        e = &ech[h][(tick_n - d) & 63u];
        for (k = 0; k < 4u; k++) v->ainc[k] = e->inc[k];
        if (e->cnt) v->acnt = e->cnt;
        v->avol = e->cnt ? e->vol * (float)ws->echo * 0.0075f : 0.0f;
        v->aduty = e->duty;
    } else if (p->det && v->oc) {               /* a second voice a little out of tune */
        for (k = 0; k < v->oc; k++) v->ainc[k] = v->inc[k] * (1.0f + (float)p->det * 0.000578f);
        v->acnt = v->oc;
        v->avol = v->vol * 0.6f;
        v->aduty = duty;
    } else v->avol = 0.0f;
}
static void fx_tick(void)                       /* a sound effect of the game steals the CAT's second voice */
{
    static const uint8_t STOMP[4] = {0, 7, 12, 19}, STAR[8] = {0, 4, 7, 12, 16, 19, 24, 28};
    voice_t *v = &V[H_B];
    uint32_t a = fx_age++;
    float n = (float)fx_note, vol = 0.0f, d = 0.5f;
    switch (fx_type) {
    case FX_STOMP: if (a < 10u) { n += (float)STOMP[a < 8u ? a / 2u : 3u]; vol = 1.0f - 0.06f * (float)a; } break;
    case FX_BITE: if (a < 5u) { n = 52.0f - 4.0f * (float)a; vol = 0.5f; d = 0.125f; } break;
    case FX_EAT: if (a < 12u) { n = 60.0f - 2.5f * (float)a; vol = (a & 2u) ? 0.25f : 0.7f; d = 0.125f; } break;
    case FX_COUNT: if (a < 5u) { n = 84.0f; vol = 0.5f; } break;
    case FX_STAR: if (a < 24u) { n += (float)STAR[a / 3u] - 12.0f; vol = 0.9f; d = 0.125f; } break;
    case FX_FLIP: if (a < 12u) { n = (flip ? 60.0f : 84.0f) + (flip ? 2.0f : -2.0f) * (float)a; vol = 0.6f; } break;
    default: break;
    }
    if (vol <= 0.0f) { fx_type = FX_NONE; return; }
    while (n > 108.0f) n -= 12.0f;
    v->ainc[0] = note_hz(n) / SR;
    v->acnt = 1;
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

/* ------------------------------------------------------------------------------------------------ the level */
#define NBUG 8
typedef struct { uint8_t on, hero, c, st; int32_t t; float x; } bug_t;      /* st 0 walks, 1 bites, 2 squashed */
static bug_t bug[NBUG];
static uint32_t skip_c[NH];                     /* a block just left ahead of the hero: not again this lap */
static struct { uint8_t note, down; uint32_t t; } held[8];
static uint32_t nheld, blk_n, t_press;
static struct { uint32_t on, h, c, len, t, lvl; uint8_t n[4]; } rc;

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
static void zap_cell(cell_t *c) { c->n[0] = c->n[1] = c->n[2] = c->n[3] = 0; c->len = 0; c->hp = 0; c->lvl = 0; c->pad = 0; }
static void place(uint32_t h, uint32_t c, uint32_t len, const uint8_t *n, uint32_t lvl)    /* a block, into the level and the song */
{
    uint32_t i, k;
    cell_t q;
    for (k = 0; k < 4u; k++) q.n[k] = n[k] ? (uint8_t)turned(h, n[k]) : 0u;
    q.len = (uint8_t)len; q.hp = 2; q.lvl = (uint8_t)lvl; q.pad = 0;
    for (i = 0; i < len; i++) { zap_cell(&G.w[world].c[h][(c + i) & 31u]); zap_cell(&S.w[world].c[h][(c + i) & 31u]); }
    G.w[world].c[h][c & 31u] = q;
    S.w[world].c[h][c & 31u] = q;
}
static void rec_write(void) { place(rc.h, rc.c, rc.len, rc.n, rc.lvl); }
static void keep_undo(void) { undo_w = S.w[world]; undo_world = world; undo_ok = 1; }
static void mend(void)
{
    uint32_t i;
    G.w[world] = S.w[world];
    for (i = 0; i < NBUG; i++) if (bug[i].on) { bug[i].st = 2; bug[i].t = 12; }
}
static void stomp(uint32_t note)                /* the bug the heroes are on, or the bug on this note's block */
{
    uint32_t i, k;
    for (i = 0; i < NBUG; i++) {
        bug_t *b = &bug[i];
        const cell_t *s;
        if (!b->on || b->st == 2u) continue;
        s = &S.w[world].c[b->hero][b->c];
        if (((uint32_t)b->c + 33u - (uint32_t)col) % 32u > 2u) {
            for (k = 0; k < 4u; k++) if (s->n[k] && (turned(b->hero, s->n[k]) + 120u - note) % 12u == 0u) break;
            if (k == 4u) continue;
        }
        b->st = 2; b->t = 12;
        G.w[world].c[b->hero][b->c] = *s;
        combo++;
        score += 100u * (combo > 9u ? 9u : combo);
        fx_note = 60u + note % 12u + 12u;
        sfx(FX_STOMP);
    }
}
static float force(uint32_t vel) { return 0.45f + (float)(vel > 127u ? 127u : vel) * (0.55f / 127.0f); }
static uint32_t lvl15(uint32_t vel) { return (uint32_t)(force(vel) * 15.0f + 0.5f); }
static void live_voice(uint32_t retrig, uint32_t vel)  /* what is held sounds: the newest key first, then the rest going up */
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
    if (retrig) trig(P.hero, n, -1, 1, force(vel));
    else { for (i = 0; i < 4u; i++) v->n[i] = n[i]; v->cnt = (uint8_t)c; v->on = 1; }
}
static uint32_t played(uint32_t h, uint32_t note)      /* a key's note for this hero: the mole two octaves down */
{
    if (h == H_BOT) return 36u + note % 12u;
    if (h == H_MOLE) { note = note > 48u ? note - 24u : 24u + note % 12u; while (note > 67u) note -= 12u; }
    while (note < 24u) note += 12u;
    while (note > 108u) note -= 12u;
    return note;
}
static uint32_t rec_col(void) { return (uint32_t)(sf < 0.5f ? col : col + 1) & 31u; }  /* the nearest step */
static void wake(void) { if (state == ST_TITLE) state = ST_STOP; }
static void bot_add(uint32_t note, uint32_t vel)        /* a drum from MIDI channel 10, into the robot's track */
{
    uint32_t c = rec_col(), i;
    cell_t *q = &S.w[world].c[H_BOT][c];
    for (i = 0; i < 4u; i++) if (!q->n[i] || q->n[i] == note) break;
    q->n[i < 4u ? i : 3u] = (uint8_t)note;
    q->len = 1; q->hp = 2; q->lvl = (uint8_t)lvl15(vel);
    G.w[world].c[H_BOT][c] = *q;
    if (c != (uint32_t)col) skip_c[H_BOT] = c;
}
static void note_on(uint32_t note, uint32_t vel)
{
    uint32_t h = P.hero, i, joined = nheld && blk_n - t_press < 90u, c;
    note = played(h, note);
    wake();
    if (state == ST_CONT) {                     /* all of it back at once, from the top */
        mend();
        col = 31;
        step_cnt = 0x7FFFFFFFu;
        state = ST_RUN;
        fx_note = 60u + note % 12u;
        sfx(FX_STAR);
        drum(11, 0.9f);
        rc.on = 0;
        idle = 0;
        goto sound;
    }
    idle = 0;
    if (state == ST_RUN) {
        if (P.game) { stomp(note); score += 10u; }
        if (rec_on) {
            c = rec_col();
            if (joined && rc.on && rc.h == h) { /* a chord: into the same block */
                for (i = 0; i < 4u; i++) if (!rc.n[i] || rc.n[i] == note) { rc.n[i] = (uint8_t)note; break; }
            } else {
                rc.on = 1; rc.h = h; rc.c = c; rc.len = 1; rc.t = steps; rc.lvl = lvl15(vel);
                rc.n[0] = (uint8_t)note; rc.n[1] = rc.n[2] = rc.n[3] = 0;
                if (c != (uint32_t)col) { skip_c[h] = c; rc.t = steps + 1u; }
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
    if (h == H_BOT) drum(note % 12u, 0.45f + (float)vel * 0.0045f);
    else live_voice(!joined, vel);
    t_press = blk_n;
}
static void note_gone(uint32_t i)
{
    uint32_t k;
    for (k = i + 1u; k < nheld; k++) held[k - 1u] = held[k];
    nheld--;
    if (!nheld) {
        rc.on = 0;
        if (P.hero != H_BOT && V[P.hero].live) V[P.hero].on = 0;
    } else if (P.hero != H_BOT) live_voice(0, 100);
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
    for (h = 0; h < NH; h++) V[h].on = 0;
}
static void clear_bugs(void) { uint32_t i; for (i = 0; i < NBUG; i++) bug[i].on = 0; }
static void go_world(uint32_t w)                /* a world's sound and song, now */
{
    world = w;
    clear_bugs();
    rc.on = 0;
    if (flip) set_flip();
}
static void start_loop(void)                    /* from the top: the first step is step 0 */
{
    uint32_t h;
    if (want_world != world) go_world(want_world);
    col = 31; step_cnt = 0x7FFFFFFFu; sf = 0.0f; idle = 0;
    for (h = 0; h < NH; h++) skip_c[h] = 99;
    state = ST_RUN;
}
static void stop_loop(void)
{
    uint32_t h;
    state = ST_STOP;
    rec_on = 0; rc.on = 0; star = 0;
    col = 0; sf = 0.0f;
    clear_bugs();
    G.w[world] = S.w[world];
    for (h = 0; h < NH; h++) if (!V[h].live) V[h].on = 0;
}

/* the songs each world begins with, our own: world, hero, column, length, notes */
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
    /* CAVE */
    {1, 0, 0, 3, 69, 0, 0}, {1, 0, 3, 3, 72, 0, 0}, {1, 0, 6, 2, 76, 0, 0}, {1, 0, 8, 3, 74, 0, 0}, {1, 0, 11, 5, 71, 0, 0},
    {1, 0, 16, 3, 72, 0, 0}, {1, 0, 19, 3, 69, 0, 0}, {1, 0, 22, 2, 65, 0, 0}, {1, 0, 24, 3, 68, 0, 0}, {1, 0, 27, 4, 71, 0, 0},
    {1, 1, 0, 6, 57, 60, 64}, {1, 1, 8, 6, 55, 59, 64}, {1, 1, 16, 6, 57, 60, 65}, {1, 1, 24, 6, 56, 59, 64},
    {1, 2, 0, 1, 45, 0, 0}, {1, 2, 2, 1, 45, 0, 0}, {1, 2, 3, 1, 33, 0, 0}, {1, 2, 6, 2, 45, 0, 0},
    {1, 2, 8, 1, 40, 0, 0}, {1, 2, 10, 1, 40, 0, 0}, {1, 2, 11, 1, 28, 0, 0}, {1, 2, 14, 2, 40, 0, 0},
    {1, 2, 16, 1, 41, 0, 0}, {1, 2, 18, 1, 41, 0, 0}, {1, 2, 19, 1, 29, 0, 0}, {1, 2, 22, 2, 41, 0, 0},
    {1, 2, 24, 1, 40, 0, 0}, {1, 2, 26, 1, 40, 0, 0}, {1, 2, 27, 1, 28, 0, 0}, {1, 2, 30, 2, 44, 0, 0},
    {1, 3, 0, 1, 37, 0, 0}, {1, 3, 4, 1, 40, 0, 0}, {1, 3, 8, 1, 39, 0, 0}, {1, 3, 12, 1, 40, 0, 0}, {1, 3, 14, 1, 42, 0, 0},
    {1, 3, 16, 1, 37, 0, 0}, {1, 3, 20, 1, 40, 0, 0}, {1, 3, 24, 1, 39, 0, 0}, {1, 3, 29, 1, 43, 0, 0}, {1, 3, 30, 1, 44, 0, 0}, {1, 3, 31, 1, 45, 0, 0},
    {2, 0, 0, 3, 76, 0, 0}, {2, 0, 3, 1, 79, 0, 0}, {2, 0, 4, 2, 78, 0, 0}, {2, 0, 6, 2, 76, 0, 0},
    {2, 0, 8, 2, 74, 0, 0}, {2, 0, 10, 2, 76, 0, 0}, {2, 0, 12, 4, 71, 0, 0}, {2, 0, 16, 3, 72, 0, 0},
    {2, 0, 19, 1, 74, 0, 0}, {2, 0, 20, 2, 76, 0, 0}, {2, 0, 22, 2, 79, 0, 0}, {2, 0, 24, 4, 78, 0, 0},
    {2, 0, 28, 4, 75, 0, 0}, {2, 1, 0, 2, 64, 67, 71}, {2, 1, 6, 2, 64, 67, 71}, {2, 1, 8, 2, 60, 64, 67},
    {2, 1, 14, 1, 60, 64, 67}, {2, 1, 16, 2, 57, 60, 64}, {2, 1, 22, 2, 57, 60, 64}, {2, 1, 24, 2, 59, 63, 66},
    {2, 1, 28, 2, 59, 63, 66}, {2, 2, 0, 1, 40, 0, 0}, {2, 2, 2, 1, 40, 0, 0}, {2, 2, 4, 1, 52, 0, 0},
    {2, 2, 6, 1, 40, 0, 0}, {2, 2, 8, 1, 36, 0, 0}, {2, 2, 10, 1, 36, 0, 0}, {2, 2, 12, 1, 48, 0, 0},
    {2, 2, 14, 1, 36, 0, 0}, {2, 2, 16, 1, 33, 0, 0}, {2, 2, 18, 1, 33, 0, 0}, {2, 2, 20, 1, 45, 0, 0},
    {2, 2, 22, 1, 33, 0, 0}, {2, 2, 24, 1, 35, 0, 0}, {2, 2, 26, 1, 35, 0, 0}, {2, 2, 28, 1, 47, 0, 0},
    {2, 2, 30, 1, 35, 0, 0}, {2, 3, 0, 1, 36, 0, 0}, {2, 3, 2, 1, 40, 0, 0}, {2, 3, 4, 1, 36, 38, 0},
    {2, 3, 6, 1, 40, 0, 0}, {2, 3, 8, 1, 36, 0, 0}, {2, 3, 10, 1, 40, 0, 0}, {2, 3, 12, 1, 36, 38, 0},
    {2, 3, 14, 1, 40, 0, 0}, {2, 3, 16, 1, 36, 0, 0}, {2, 3, 18, 1, 40, 0, 0}, {2, 3, 20, 1, 36, 38, 0},
    {2, 3, 22, 1, 40, 0, 0}, {2, 3, 24, 1, 36, 0, 0}, {2, 3, 26, 1, 40, 0, 0}, {2, 3, 28, 1, 36, 38, 0},
    {2, 3, 30, 1, 38, 43, 0}, {3, 1, 0, 1, 62, 0, 0}, {3, 1, 1, 1, 65, 0, 0}, {3, 1, 2, 1, 69, 0, 0},
    {3, 1, 3, 1, 72, 0, 0}, {3, 1, 4, 1, 74, 0, 0}, {3, 1, 5, 1, 72, 0, 0}, {3, 1, 6, 1, 69, 0, 0},
    {3, 1, 7, 1, 65, 0, 0}, {3, 1, 8, 1, 62, 0, 0}, {3, 1, 9, 1, 65, 0, 0}, {3, 1, 10, 1, 69, 0, 0},
    {3, 1, 11, 1, 72, 0, 0}, {3, 1, 12, 1, 74, 0, 0}, {3, 1, 13, 1, 72, 0, 0}, {3, 1, 14, 1, 69, 0, 0},
    {3, 1, 15, 1, 65, 0, 0}, {3, 1, 16, 1, 58, 0, 0}, {3, 1, 17, 1, 62, 0, 0}, {3, 1, 18, 1, 65, 0, 0},
    {3, 1, 19, 1, 69, 0, 0}, {3, 1, 20, 1, 70, 0, 0}, {3, 1, 21, 1, 69, 0, 0}, {3, 1, 22, 1, 65, 0, 0},
    {3, 1, 23, 1, 62, 0, 0}, {3, 1, 24, 1, 58, 0, 0}, {3, 1, 25, 1, 62, 0, 0}, {3, 1, 26, 1, 65, 0, 0},
    {3, 1, 27, 1, 69, 0, 0}, {3, 1, 28, 1, 70, 0, 0}, {3, 1, 29, 1, 69, 0, 0}, {3, 1, 30, 1, 65, 0, 0},
    {3, 1, 31, 1, 62, 0, 0}, {3, 0, 0, 8, 81, 0, 0}, {3, 0, 8, 4, 79, 0, 0}, {3, 0, 12, 4, 77, 0, 0},
    {3, 0, 16, 12, 74, 0, 0}, {3, 0, 28, 4, 72, 0, 0}, {3, 2, 0, 12, 38, 0, 0}, {3, 2, 12, 4, 33, 0, 0},
    {3, 2, 16, 12, 34, 0, 0}, {3, 2, 28, 4, 41, 0, 0}, {3, 3, 0, 1, 36, 0, 0}, {3, 3, 4, 1, 40, 0, 0},
    {3, 3, 8, 1, 39, 0, 0}, {3, 3, 10, 1, 36, 0, 0}, {3, 3, 12, 1, 40, 0, 0}, {3, 3, 16, 1, 36, 0, 0},
    {3, 3, 20, 1, 40, 0, 0}, {3, 3, 24, 1, 39, 0, 0}, {3, 3, 26, 1, 36, 0, 0}, {3, 3, 28, 1, 40, 0, 0},
    {3, 3, 30, 1, 40, 0, 0}, {4, 0, 0, 2, 72, 0, 0}, {4, 0, 2, 2, 77, 0, 0}, {4, 0, 4, 3, 81, 0, 0},
    {4, 0, 7, 1, 79, 0, 0}, {4, 0, 8, 4, 77, 0, 0}, {4, 0, 12, 2, 74, 0, 0}, {4, 0, 14, 2, 76, 0, 0},
    {4, 0, 16, 2, 77, 0, 0}, {4, 0, 18, 2, 79, 0, 0}, {4, 0, 20, 2, 81, 0, 0}, {4, 0, 22, 2, 84, 0, 0},
    {4, 0, 24, 6, 81, 0, 0}, {4, 0, 30, 2, 79, 0, 0}, {4, 1, 0, 8, 65, 69, 72}, {4, 1, 8, 8, 62, 65, 69},
    {4, 1, 16, 8, 58, 62, 65}, {4, 1, 24, 8, 60, 64, 67}, {4, 2, 0, 3, 41, 0, 0}, {4, 2, 4, 2, 48, 0, 0},
    {4, 2, 6, 2, 41, 0, 0}, {4, 2, 8, 3, 38, 0, 0}, {4, 2, 12, 2, 45, 0, 0}, {4, 2, 14, 2, 38, 0, 0},
    {4, 2, 16, 3, 34, 0, 0}, {4, 2, 20, 2, 41, 0, 0}, {4, 2, 22, 2, 34, 0, 0}, {4, 2, 24, 3, 36, 0, 0},
    {4, 2, 28, 2, 43, 0, 0}, {4, 2, 30, 2, 36, 0, 0}, {4, 3, 0, 1, 36, 0, 0}, {4, 3, 8, 1, 36, 0, 0},
    {4, 3, 16, 1, 36, 0, 0}, {4, 3, 24, 1, 36, 0, 0}, {4, 3, 2, 1, 40, 0, 0}, {4, 3, 6, 1, 40, 0, 0},
    {4, 3, 10, 1, 40, 0, 0}, {4, 3, 14, 1, 40, 0, 0}, {4, 3, 18, 1, 40, 0, 0}, {4, 3, 22, 1, 40, 0, 0},
    {4, 3, 26, 1, 40, 0, 0}, {4, 3, 30, 1, 40, 0, 0}, {4, 3, 12, 1, 39, 0, 0}, {4, 3, 28, 1, 39, 0, 0},
    {5, 0, 0, 2, 79, 0, 0}, {5, 0, 2, 2, 83, 0, 0}, {5, 0, 4, 2, 86, 0, 0}, {5, 0, 6, 1, 83, 0, 0},
    {5, 0, 7, 1, 79, 0, 0}, {5, 0, 8, 4, 81, 0, 0}, {5, 0, 12, 4, 78, 0, 0}, {5, 0, 16, 2, 76, 0, 0},
    {5, 0, 18, 2, 79, 0, 0}, {5, 0, 20, 2, 83, 0, 0}, {5, 0, 22, 2, 81, 0, 0}, {5, 0, 24, 6, 79, 0, 0},
    {5, 0, 30, 2, 74, 0, 0}, {5, 1, 2, 1, 67, 71, 74}, {5, 1, 6, 1, 67, 71, 74}, {5, 1, 10, 1, 66, 69, 74},
    {5, 1, 14, 1, 66, 69, 74}, {5, 1, 18, 1, 64, 67, 71}, {5, 1, 22, 1, 64, 67, 71}, {5, 1, 26, 1, 66, 69, 74},
    {5, 1, 30, 1, 66, 69, 74}, {5, 2, 0, 4, 43, 0, 0}, {5, 2, 4, 4, 43, 0, 0}, {5, 2, 8, 4, 38, 0, 0},
    {5, 2, 12, 4, 38, 0, 0}, {5, 2, 16, 4, 40, 0, 0}, {5, 2, 20, 4, 40, 0, 0}, {5, 2, 24, 4, 38, 0, 0},
    {5, 2, 28, 4, 38, 0, 0}, {5, 3, 0, 1, 36, 47, 0}, {5, 3, 2, 1, 40, 0, 0}, {5, 3, 4, 1, 38, 0, 0},
    {5, 3, 6, 1, 40, 0, 0}, {5, 3, 8, 1, 36, 0, 0}, {5, 3, 10, 1, 40, 0, 0}, {5, 3, 12, 1, 38, 0, 0},
    {5, 3, 14, 1, 40, 0, 0}, {5, 3, 16, 1, 36, 0, 0}, {5, 3, 18, 1, 40, 0, 0}, {5, 3, 20, 1, 38, 0, 0},
    {5, 3, 22, 1, 40, 0, 0}, {5, 3, 24, 1, 36, 0, 0}, {5, 3, 26, 1, 40, 0, 0}, {5, 3, 28, 1, 38, 0, 0},
    {5, 3, 30, 1, 40, 0, 0}, {6, 1, 0, 1, 69, 0, 0}, {6, 1, 3, 1, 76, 0, 0}, {6, 1, 6, 1, 72, 0, 0},
    {6, 1, 8, 1, 81, 0, 0}, {6, 1, 11, 1, 76, 0, 0}, {6, 1, 14, 1, 72, 0, 0}, {6, 1, 16, 1, 65, 0, 0},
    {6, 1, 19, 1, 72, 0, 0}, {6, 1, 22, 1, 69, 0, 0}, {6, 1, 24, 1, 77, 0, 0}, {6, 1, 27, 1, 72, 0, 0},
    {6, 1, 30, 1, 69, 0, 0}, {6, 0, 0, 6, 76, 0, 0}, {6, 0, 6, 2, 74, 0, 0}, {6, 0, 8, 6, 72, 0, 0},
    {6, 0, 14, 2, 71, 0, 0}, {6, 0, 16, 6, 69, 0, 0}, {6, 0, 22, 2, 71, 0, 0}, {6, 0, 24, 4, 72, 0, 0},
    {6, 0, 28, 4, 74, 0, 0}, {6, 2, 0, 4, 45, 0, 0}, {6, 2, 4, 2, 52, 0, 0}, {6, 2, 6, 2, 45, 0, 0},
    {6, 2, 8, 4, 45, 0, 0}, {6, 2, 12, 2, 52, 0, 0}, {6, 2, 14, 2, 43, 0, 0}, {6, 2, 16, 4, 41, 0, 0},
    {6, 2, 20, 2, 48, 0, 0}, {6, 2, 22, 2, 41, 0, 0}, {6, 2, 24, 4, 43, 0, 0}, {6, 2, 28, 2, 50, 0, 0},
    {6, 2, 30, 2, 40, 0, 0}, {6, 3, 0, 1, 36, 0, 0}, {6, 3, 2, 1, 40, 0, 0}, {6, 3, 4, 1, 40, 0, 0},
    {6, 3, 6, 1, 40, 0, 0}, {6, 3, 8, 1, 38, 0, 0}, {6, 3, 10, 1, 36, 0, 0}, {6, 3, 12, 1, 40, 0, 0},
    {6, 3, 14, 1, 40, 0, 0}, {6, 3, 16, 1, 36, 0, 0}, {6, 3, 18, 1, 40, 0, 0}, {6, 3, 20, 1, 40, 0, 0},
    {6, 3, 22, 1, 40, 0, 0}, {6, 3, 24, 1, 38, 0, 0}, {6, 3, 26, 1, 36, 0, 0}, {6, 3, 28, 1, 40, 0, 0},
    {6, 3, 30, 1, 40, 0, 0}, {7, 0, 0, 3, 74, 0, 0}, {7, 0, 3, 1, 75, 0, 0}, {7, 0, 4, 4, 78, 0, 0},
    {7, 0, 8, 2, 79, 0, 0}, {7, 0, 10, 2, 78, 0, 0}, {7, 0, 12, 4, 75, 0, 0}, {7, 0, 16, 2, 74, 0, 0},
    {7, 0, 18, 2, 75, 0, 0}, {7, 0, 20, 2, 78, 0, 0}, {7, 0, 22, 2, 81, 0, 0}, {7, 0, 24, 2, 79, 0, 0},
    {7, 0, 26, 2, 78, 0, 0}, {7, 0, 28, 2, 75, 0, 0}, {7, 0, 30, 2, 74, 0, 0}, {7, 1, 0, 2, 62, 66, 69},
    {7, 1, 6, 2, 62, 66, 69}, {7, 1, 12, 4, 63, 67, 70}, {7, 1, 16, 2, 62, 66, 69}, {7, 1, 22, 2, 62, 66, 69},
    {7, 1, 28, 4, 60, 64, 67}, {7, 2, 0, 2, 38, 0, 0}, {7, 2, 3, 1, 38, 0, 0}, {7, 2, 4, 2, 50, 0, 0},
    {7, 2, 6, 2, 38, 0, 0}, {7, 2, 8, 2, 39, 0, 0}, {7, 2, 10, 2, 38, 0, 0}, {7, 2, 12, 2, 50, 0, 0},
    {7, 2, 14, 2, 38, 0, 0}, {7, 2, 16, 2, 38, 0, 0}, {7, 2, 19, 1, 38, 0, 0}, {7, 2, 20, 2, 50, 0, 0},
    {7, 2, 22, 2, 38, 0, 0}, {7, 2, 24, 2, 39, 0, 0}, {7, 2, 26, 2, 38, 0, 0}, {7, 2, 28, 2, 50, 0, 0},
    {7, 2, 30, 2, 36, 0, 0}, {7, 3, 0, 1, 36, 0, 0}, {7, 3, 2, 1, 40, 0, 0}, {7, 3, 4, 1, 40, 0, 0},
    {7, 3, 6, 1, 36, 0, 0}, {7, 3, 8, 1, 39, 0, 0}, {7, 3, 10, 1, 36, 0, 0}, {7, 3, 12, 1, 40, 0, 0},
    {7, 3, 14, 1, 43, 0, 0}, {7, 3, 15, 1, 44, 0, 0}, {7, 3, 16, 1, 36, 0, 0}, {7, 3, 18, 1, 40, 0, 0},
    {7, 3, 20, 1, 40, 0, 0}, {7, 3, 22, 1, 36, 0, 0}, {7, 3, 24, 1, 39, 0, 0}, {7, 3, 26, 1, 36, 0, 0},
    {7, 3, 28, 1, 40, 0, 0}, {7, 3, 30, 1, 44, 0, 0}, {7, 3, 31, 1, 45, 0, 0},
};
static void load_factory(void)
{
    uint32_t i, w, h, c;
    for (w = 0; w < NW; w++) {
        for (h = 0; h < NH; h++) for (c = 0; c < COLS; c++) { zap_cell(&G.w[w].c[h][c]); zap_cell(&S.w[w].c[h][c]); }
        for (h = 0; h < NH; h++) G.ws[w].suit[h] = WD[w].suit0[h];
        G.ws[w].speed = WD[w].speed; G.ws[w].echo = WD[w].echo; G.ws[w].width = WD[w].width; G.ws[w].glide = WD[w].glide;
        S.ws[w] = G.ws[w];
    }
    for (i = 0; i < sizeof DEMO / sizeof DEMO[0]; i++) {
        const uint8_t *d = DEMO[i];
        cell_t q = {{d[4], d[5], d[6], 0}, d[3], 2, 0, 0};
        if (empty(&q)) continue;
        G.w[d[0]].c[d[1]][d[2]] = q;
        S.w[d[0]].c[d[1]][d[2]] = q;
    }
}

/* ------------------------------------------------------------------------------------------------ the game */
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
        sfx(FX_EAT);
    }
}
static void bugs_step(void)
{
    uint32_t i, j, total = count_cells(&G.w[world]);
    float p = 0.035f;
    if (idle > 128u) p *= 1.0f + (float)(idle - 128u) * 0.04f;
    if (star) p = 0.0f;
    for (i = 0; i < NBUG; i++) {
        bug_t *b = &bug[i];
        cell_t *q;
        if (!b->on || b->st == 2u) continue;
        q = &G.w[world].c[b->hero][b->c];
        if (empty(q)) { b->on = 0; continue; }
        if (star) { b->st = 2; b->t = 12; *q = S.w[world].c[b->hero][b->c]; score += 100u; continue; }
        if (b->st == 0u) {
            float d = (float)b->c - b->x;
            if (d > 0.3f) b->x += 0.3f;
            else if (d < -0.3f) b->x -= 0.3f;
            else { b->x = (float)b->c; b->st = 1; b->t = 12; }
        } else if (--b->t <= 0) {
            b->t = 16;
            bite(b->hero, b->c);
        }
    }
    if (total >= 6u && rndf() < p)
        for (i = 0; i < NBUG; i++) if (!bug[i].on) {
            uint32_t h = rnd() % NH, c = rnd() & 31u;
            for (j = 0; j < NH * COLS && empty(&G.w[world].c[h][c]); j++) { c = (c + 1u) & 31u; if (!c) h = (h + 1u) % NH; }
            for (j = 0; j < NBUG; j++) if (bug[j].on && bug[j].hero == h && bug[j].c == c) break;
            if (j < NBUG) break;
            bug[i].hero = (uint8_t)h; bug[i].c = (uint8_t)c; bug[i].st = 0; bug[i].t = 0;
            bug[i].x = c < 16u ? (float)c + 11.0f : (float)c - 11.0f;
            bug[i].on = 1;
            break;
        }
    if (!total && count_cells(&S.w[world]) >= 4u && idle > 24u) {
        state = ST_CONT;
        st_t = 0; cc_col = -1; star = 0;
        clear_bugs();
        all_off();
    }
}
static void play_col(void)
{
    uint32_t h, c = (uint32_t)col;
    const world_t *w = &G.w[world];
    for (h = 0; h < NH; h++) {
        const cell_t *q = &w->c[h][c];
        uint32_t k;
        voice_t *v = &V[h];
        float lv = q->lvl ? (float)q->lvl * (1.0f / 15.0f) : 1.0f;
        if (v->on && v->gate > 0 && --v->gate == 0) v->on = 0;
        if (empty(q)) continue;
        if (skip_c[h] == (uint32_t)col) { skip_c[h] = 99; continue; }
        if (h == P.hero && nheld && h != H_BOT) continue;       /* you come first */
        if (h == H_BOT) {
            for (k = 0; k < 4u; k++) if (q->n[k]) drum(q->n[k] % 12u, 0.85f * lv);
        } else {
            uint8_t n[4];
            for (k = 0; k < 4u; k++) n[k] = (uint8_t)turned(h, q->n[k]);
            trig(h, n, (int32_t)q->len, 0, lv);
        }
        hit_c[h] = (uint8_t)c; hit_t[h]++;
    }
    if (skip_c[P.hero] == (uint32_t)col) skip_c[P.hero] = 99;
    if (rec_on && !(col & 3) && !count_hero(w, H_BOT)) drum(4, (col & 15) ? 0.30f : 0.55f);   /* the beat, to record to */
}
static void on_step(void)
{
    col++;
    if (col > 31) col = 0;
    steps++;
    idle++;
    if (col == 0 && want_world != world) go_world(want_world);
    if (star) star--;
    if (rc.on && nheld && rc.h != H_BOT && (int32_t)(steps - rc.t) >= (int32_t)rc.len && rc.len < MAXLEN) {
        rc.len = steps - rc.t + 1u;             /* held: the block grows into a platform */
        if (rc.len > MAXLEN) rc.len = MAXLEN;
        rec_write();
    }
    play_col();
    if (P.game) bugs_step();
}
/* CONTINUE?: what the level was, at half speed, sinking, on the triangle alone */
static void cont_tick(void)
{
    uint32_t sec = st_t / 60u, every = 1800u / (G.ws[world].speed ? G.ws[world].speed : 120u), h, best = 0, bn = 0;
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
            trig(H_MOLE, n, -1, 0, 1.0f);
        }
    }
    if (V[H_MOLE].age > every * 2u) V[H_MOLE].on = 0;
    if (++st_t >= 600u) {
        state = ST_OVER;
        st_t = 0;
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
            trig(H_A, a, -1, 0, 1.0f);
            if (b[0]) trig(H_MOLE, b, -1, 0, 1.0f);
        }
        t += OVER_N[i][0];
    }
    if (st_t == t) all_off();
    if (++st_t > 300u) { score = 0; combo = 0; stop_loop(); }      /* the song was never lost */
}

/* ------------------------------------------------------------------------------------------------ events */
enum { EV_ON, EV_OFF, EV_DRUM, EV_PLAY, EV_REC, EV_STAR, EV_GAME, EV_FLIP, EV_CLEAR, EV_UNDO, EV_HERO, EV_ALLOFF,
       EV_PED, EV_SUIT, EV_WORLD, EV_START, EV_CONT, EV_STOP };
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
        if (t != EV_ALLOFF && t != EV_PED && t != EV_OFF) wake();
        switch (t) {
        case EV_ON: note_on(a, b); break;
        case EV_OFF: note_off(a); break;
        case EV_DRUM:
            drum(a % 12u, 0.45f + (float)b * 0.0045f);
            hit_c[H_BOT] = 255; hit_t[H_BOT]++;
            if (state == ST_RUN && rec_on) bot_add(36u + a % 12u, b);
            break;
        case EV_ALLOFF: all_off(); break;
        case EV_PED:
            ped = a;
            if (!ped) for (c = nheld; c-- > 0u;) if (!held[c].down) note_gone(c);
            break;
        case EV_PLAY:
            if (state == ST_RUN) stop_loop();
            else if (state == ST_CONT || state == ST_OVER) { mend(); score = 0; combo = 0; all_off(); start_loop(); }
            else start_loop();
            break;
        case EV_REC:
            rec_on = !rec_on;
            rc.on = 0;
            if (rec_on) { keep_undo(); if (state != ST_RUN) start_loop(); }
            break;
        case EV_START: start_loop(); col = 31; clk_cnt = 5; clk_steps = 0; break;
        case EV_CONT: if (state == ST_STOP) state = ST_RUN; break;
        case EV_STOP: if (state == ST_RUN) stop_loop(); break;
        case EV_STAR:
            if (state != ST_RUN) break;
            star = star ? 0u : 128u;
            if (star) { fx_note = 72; sfx(FX_STAR); }
            break;
        case EV_GAME:
            P.game = !P.game;
            if (!P.game) { clear_bugs(); G.w[world] = S.w[world]; }
            score = 0; combo = 0;
            break;
        case EV_FLIP:
            if (nheld) rc.on = 0;
            set_flip();
            flip = !flip;
            sfx(FX_FLIP);
            break;
        case EV_CLEAR:                          /* a: 0 this hero's track, 1 the whole world */
            keep_undo();
            for (c = 0; c < COLS; c++) {
                uint32_t h;
                for (h = 0; h < NH; h++) if (a || h == P.hero) { zap_cell(&G.w[world].c[h][c]); zap_cell(&S.w[world].c[h][c]); }
            }
            rc.on = 0;
            clear_bugs();
            break;
        case EV_UNDO:
            if (undo_ok && undo_world == world) {
                world_t x = S.w[world];
                S.w[world] = undo_w; undo_w = x;
                G.w[world] = S.w[world];
                rc.on = 0;
                clear_bugs();
            }
            break;
        case EV_HERO:
            nheld = 0; rc.on = 0;
            if (V[P.hero].live) { V[P.hero].on = 0; V[P.hero].live = 0; }
            P.hero = (uint8_t)a;
            break;
        case EV_SUIT: G.ws[world].suit[P.hero] = S.ws[world].suit[P.hero] = (uint8_t)a; break;
        case EV_WORLD:
            want_world = a;
            if (state != ST_RUN && state != ST_CONT) go_world(a);
            break;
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
    if (state == ST_TITLE && ++title_t > 210u) state = ST_STOP;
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
    uint32_t i, h, k;
    float r = 1.0f / (float)n, ra[2][4], rb[2][4], d1[2], d2[2], rm, dm, rk, dk, dn, vol = chvol * 11500.0f;
    if (state == ST_RUN) {
        float len = SR * 15.0f / (float)(G.ws[world].speed ? G.ws[world].speed : 120u);
        float sw = (float)WD[world].swing * 0.0033f;
        if (star) len *= 0.5f;
        len *= (col & 1) ? 1.0f - sw : 1.0f + sw;      /* the swing: the off sixteenths late */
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
        for (k = 0; k < V[h].oc; k++) ra[h][k] = V[h].inc[k] > 1e-6f ? 1.0f / V[h].inc[k] : 0.0f;
        for (k = 0; k < V[h].acnt; k++) rb[h][k] = V[h].ainc[k] > 1e-6f ? 1.0f / V[h].ainc[k] : 0.0f;
        d1[h] = (V[h].vol - V[h].amp) * r;
        d2[h] = (V[h].avol - V[h].aamp) * r;
    }
    rm = V[H_MOLE].inc[0] > 1e-6f ? 1.0f / V[H_MOLE].inc[0] : 0.0f;
    dm = (V[H_MOLE].vol - V[H_MOLE].amp) * r;
    kd.inc += 0.055f * (kd.f1 - kd.inc);
    rk = kd.inc > 1e-6f ? 1.0f / kd.inc : 0.0f;
    dk = (kd.vol - kd.amp) * r;
    dn = (nz.vol - nz.amp) * r;
    for (i = 0; i < n; i++) {
        float a = 0.0f, b = 0.0f, m = 0.0f, L, R, y, s;
        for (h = 0; h < 2u; h++) {
            voice_t *v = &V[h];
            if (v->amp > 0.0f || d1[h] > 0.0f) {
                v->amp += d1[h];
                for (s = 0.0f, k = 0; k < v->oc; k++) s += pulse(&v->ph[k], v->inc[k], ra[h][k], v->duty);
                if (h) b += 0.30f * v->amp * s; else a += 0.36f * v->amp * s;
            }
            if (v->aamp > 0.0f || d2[h] > 0.0f) {
                v->aamp += d2[h];
                for (s = 0.0f, k = 0; k < v->acnt; k++) s += pulse(&v->aph[k], v->ainc[k], rb[h][k], v->aduty);
                if (h) a += 0.22f * v->aamp * s; else b += 0.24f * v->aamp * s;
            }
        }
        if (V[2].amp > 0.0f || dm > 0.0f) { V[2].amp += dm; m = 0.50f * V[2].amp * stepped(mole_tab, &V[2].ph[0], V[2].inc[0], rm); }
        if (kd.amp > 0.0f || dk > 0.0f) { kd.amp += dk; m += 0.62f * kd.amp * stepped(tri_tab, &kd.ph, kd.inc, rk); }
        if (nz.amp > 0.0f || dn > 0.0f) {       /* the noise: a 15-bit register, its bits averaged over the sample */
            float ph = nz.ph + nz.rate, q = (nz.lfsr & 1u) ? 1.0f : -1.0f, c = 1.0f;
            while (ph >= 1.0f) {
                uint32_t f = (nz.lfsr ^ (nz.lfsr >> (nz.shrt ? 6 : 1))) & 1u;
                nz.lfsr = (nz.lfsr >> 1) | (f << 14);
                ph -= 1.0f;
                q += (nz.lfsr & 1u) ? 1.0f : -1.0f;
                c += 1.0f;
            }
            nz.ph = ph;
            nz.amp += dn;
            if (c > 1.0f) q /= c;
            m += 0.30f * nz.amp * q;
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

/* ------------------------------------------------------------------------------------------------ the cartridge */
static uint32_t pack_bank(void)                 /* the song as blocks, only those there are: its length in bytes */
{
    uint32_t w, h, c, n = 0;
    bank.magic = BANK_MAGIC;
    for (w = 0; w < NW; w++) bank.ws[w] = G.ws[w];
    for (w = 0; w < NW; w++) for (h = 0; h < NH; h++) for (c = 0; c < COLS; c++) {
        const cell_t *q = &S.w[w].c[h][c];
        uint8_t *r;
        if (empty(q) || n >= NREC) continue;
        r = bank.r[n++];
        r[0] = (uint8_t)(w << 2 | h); r[1] = (uint8_t)c;
        r[2] = (uint8_t)(((q->len ? q->len - 1u : 0u) & 15u) << 4 | (q->lvl & 15u));
        r[3] = q->n[0]; r[4] = q->n[1]; r[5] = q->n[2]; r[6] = q->n[3];
    }
    bank.n = (uint16_t)n; bank.pad = 0;
    return (uint32_t)((const uint8_t *)bank.r[n] - (const uint8_t *)&bank);
}
static void unpack_bank(void)                   /* and back, each field inside its ranges */
{
    uint32_t i, w, h, c, k;
    for (w = 0; w < NW; w++) {
        for (h = 0; h < NH; h++) for (c = 0; c < COLS; c++) { zap_cell(&G.w[w].c[h][c]); zap_cell(&S.w[w].c[h][c]); }
        G.ws[w] = bank.ws[w];
        for (h = 0; h < NH; h++) G.ws[w].suit[h] &= 3u;
        if (G.ws[w].speed < 60u || G.ws[w].speed > 220u) G.ws[w].speed = WD[w].speed;
        if (G.ws[w].echo > 100u) G.ws[w].echo = WD[w].echo;
        if (G.ws[w].width > 100u) G.ws[w].width = 50;
        if (G.ws[w].glide > 100u) G.ws[w].glide = 0;
        S.ws[w] = G.ws[w];
    }
    for (i = 0; i < bank.n && i < NREC; i++) {
        const uint8_t *r = bank.r[i];
        cell_t q;
        w = r[0] >> 2; h = r[0] & 3u; c = r[1];
        if (w >= NW || c >= COLS) continue;
        for (k = 0; k < 4u; k++) q.n[k] = r[3 + k] >= 12u && r[3 + k] <= 120u ? r[3 + k] : 0u;
        q.len = (uint8_t)((r[2] >> 4) + 1u); q.hp = 2; q.lvl = r[2] & 15u; q.pad = 0;
        if (h == H_BOT) q.len = 1;
        if (empty(&q)) continue;
        G.w[w].c[h][c] = q;
        S.w[w].c[h][c] = q;
    }
}

/* ------------------------------------------------------------------------------------------------ the controls */
static void knob(uint8_t *v, int32_t arg, int32_t lo, int32_t hi)
{
    int32_t x = (int32_t)*v + arg;
    *v = (uint8_t)(x < lo ? lo : x > hi ? hi : x);
    S.ws[world] = G.ws[world];
}
static uint32_t base(void) { return 29u + 12u * P.oct; }
static void key_up(uint32_t k)
{
    if (k < 27u && key_held[k] != HB_NO_NOTE) { push(EV_OFF, key_held[k], 0); key_held[k] = HB_NO_NOTE; }
}
static void key_play(uint32_t note, uint32_t vel) { push(vel ? EV_ON : EV_OFF, note, vel); }
static uint32_t t_edit;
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
        case HB_BTN_PLAY: push(EV_PLAY, 0, 0); say(state == ST_RUN ? "STOP" : "PLAY"); return;
        case HB_BTN_REC: push(EV_REC, 0, 0); say(rec_on ? "RECORDED. FX UNDOES IT" : "REC: PLAY, IT STAYS"); return;
        case HB_BTN_ARP: P.arp = !P.arp; touched(); say(P.arp ? "ARPEGGIO" : "CHORDS"); return;
        case HB_BTN_SEL: push(EV_FLIP, 0, 0); say(flip ? "RIGHT WAY UP" : "UPSIDE DOWN!"); return;
        case HB_BTN_GLO: push(EV_STAR, 0, 0); say(state == ST_RUN ? "STAR!" : "STAR: PRESS PLAY FIRST"); return;
        case HB_BTN_SEQ: push(EV_GAME, 0, 0); touched(); say(P.game ? "GAME OFF: JUST MUSIC" : "GAME ON: SQUASH THE BUGS"); return;
        case HB_BTN_EDIT: {
            uint32_t now = H->ms(), all = now - t_edit < 1500u;
            push(EV_CLEAR, all, 0);
            t_edit = all ? 0u : now;
            say(all ? "WORLD CLEARED. FX: UNDO" : "TRACK CLEARED. AGAIN: ALL");
            return;
        }
        case HB_BTN_FX: push(EV_UNDO, 0, 0); say(undo_ok && undo_world == world ? "UNDO. AGAIN: REDO" : "NOTHING TO UNDO"); return;
        case HB_BTN_SAVE: {
            uint32_t n = pack_bank();
            if (H->bank_save(&bank, n) == 0) say("SAVED IN THE CARTRIDGE");
            return;
        }
        case HB_BTN_OCT_DOWN: if (P.oct > 0u) P.oct--; touched(); return;
        case HB_BTN_OCT_UP: if (P.oct < 4u) P.oct++; touched(); return;
        default: return;
        }
    case HB_EV_ENC: {
        int32_t d = arg > 0 ? 1 : -1;
        wset_t *ws = &G.ws[world];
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
            int32_t s = (int32_t)ws->suit[P.hero] + d;
            push(EV_SUIT, (uint32_t)(s < 0 ? 0 : s > 3 ? 3 : s), 0);
            say_hero = 1; t_say = H->ms();
            return;
        }
        case HB_ENC_PRESETS: {
            int32_t w = (int32_t)want_world + d;
            w = w < 0 ? 0 : w >= (int32_t)NW ? (int32_t)NW - 1 : w;
            push(EV_WORLD, (uint32_t)w, 0);
            P.world = (uint8_t)w;
            touched();
            say(state == ST_RUN && (uint32_t)w != world ? "WARP AT THE END OF THE LAP" : WD[w].nm);
            return;
        }
        case HB_ENC_KNOB1: knob(&ws->width, arg, 0, 100); return;
        case HB_ENC_KNOB2: knob(&ws->echo, arg, 0, 100); return;
        case HB_ENC_KNOB3: knob(&ws->glide, arg, 0, 100); return;
        case HB_ENC_KNOB4: knob(&ws->speed, arg, 60, 220); return;
        default: return;
        }
    }
    default: return;
    }
}
static void midi(uint32_t st, uint32_t d1, uint32_t d2)
{
    switch (st & 0xF0u) {
    case 0x90:
        if ((st & 15u) == 9u) { if (d2) push(EV_DRUM, d1 & 127u, d2); }
        else push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2);
        break;
    case 0x80: if ((st & 15u) != 9u) push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = (float)((int32_t)(d1 | d2 << 7) - 8192) * (2.0f / 8192.0f); break;
    case 0xC0: if (d1 < NW) { push(EV_WORLD, d1, 0); P.world = (uint8_t)d1; } break;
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
            push(EV_START, 0, 0);
            ext_clk = 1; clk_blk = blk_n;
        } else if (st == 0xFBu) push(EV_CONT, 0, 0);
        else if (st == 0xFCu) push(EV_STOP, 0, 0);
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { midi((vel ? 0x90u : 0x80u) | (ch & 15u), key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }

static int init(const hb_host_t *h)
{
    uint32_t i;
    H = h;
    hb_play_entry(H, key_play);
    build_tab(tri_tab, 0);
    build_tab(saw_tab, 1);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (i = 0; i < NH; i++) skip_c[i] = 99;
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        P.hero = 0; P.oct = 2; P.arp = 0; P.game = 0; P.world = 0; P.hi = 0;
    }
    if (P.hero >= NH) P.hero = 0;
    if (P.oct > 4u) P.oct = 2;
    P.arp &= 1u; P.game &= 1u;
    if (P.world >= NW) P.world = 0;
    if (P.hi > 999999u) P.hi = 0;
    load_factory();
    if (H->bank_load(&bank, sizeof bank) == 0 && bank.magic == BANK_MAGIC) unpack_bank();
    world = want_world = P.world;
    rs ^= H->rand() | 1u;
    if (!rs) rs = 1985u;
    state = ST_TITLE; title_t = 0;
    need_full = 1;
    if (HB_HOST_HAS(H, sound_name)) H->sound_name("CONTINUE?");
    H->log("continue: ready");
    return 0;
}
static void release(void) { state = ST_TITLE; push(EV_ALLOFF, 0, 0); }

HB_DESC = {HB_ABI, "CONTINUE?", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
