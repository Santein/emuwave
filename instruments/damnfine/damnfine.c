/* SPDX-License-Identifier: GPL-3.0-only */
/* A DAMN FINE CUP OF SYNTHS: a dream of a small town in the pines, for fm1-dock, made for Emuwave.
 *
 * Thirteen ROOMS, each a corner of the town with an instrument of its own; eight scenes, each with its own band,
 * its own light and its own event on SCL:
 *   THE FALLS      the opening: a deep baritone twang, and slow synth strings blooming out of it      SCL: the falls
 *   DIANE          a warm electric piano heard off a pocket tape recorder: wow, flutter, hiss, a clock
 *   GREAT NORTHERN the hotel's old organ, its drawbars and its turning speaker
 *                  (both on the tape:                SCL stops it, rewinds it squealing and clunks it back on)
 *   DOUBLE R       the diner: a vibraphone on its motor, an upright bass walking, brushes
 *   CHERRY PIE     a clarinet, low and cool, over finger snaps (both in the diner: SCL pours a cup of coffee)
 *   ONE EYED JACK  across the border: a smoky reed section over a slow bump-and-grind
 *   HIGH STAKES    a trumpet with its mute in, sliding into each note       (both in the casino: SCL, roulette)
 *   RED ROOM       every note plays backwards: it swells out of nothing and stops dead      SCL: the lights fail
 *   ROADHOUSE      a baritone guitar (a plucked string) drowned in tremolo and a big room, a slow 12/8 ballad
 *   SLOW DANCE     a lap steel sliding up into its notes, its bar shaking (both on its stage: SCL kicks the amp)
 *   JUST YOU       a living room, late: voices singing soft and high, a clean guitar under each   SCL: a duet
 *   GHOSTWOOD      the woods at night: dark strings, the wind in the firs, a heartbeat
 *   THE LOG        a hollow log struck, wooden and deep               (both in the woods: SCL, an owl)
 * Under every room, the DREAM: a wide, slow pad on the notes you hold, the way the town's nights sound. PICK makes
 * the room's instrument pick your chord in time instead of holding it.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          play; OCT- / OCT+ the octave
 *   EDIT ROOM     ROOM, TONE, ATTACK, RELEASE                                       ALGORITHM sweeps TONE
 *   GLO DREAM     DREAM (the pad's level, 0 off), DRIFT, SHIMMER, SWELL
 *   ENV BASS      BASS (its level, 0 off), LINE, TONE, DECAY                         SELECT turns LINE
 *   LFO MOTION    TREMOLO, RATE, VIBRATO, FLICKER (the lights failing, the sound with them)
 *   FX            REVERB, ECHO, TAPE, AIR (the room's own sound: hiss, diner, murmur, hum, wind)
 *   SEQ BEAT      TEMPO, DRUMS, KIT, PICK
 *   PLAY          the band runs or stops; ARP: the chord (OFF MIN9 MAJ7 MINMAJ7 SUS2 LYDIAN); REC: HOLD; SCL: the room's event
 *   PRESETS       fourteen sounds, one a room (two for the RED ROOM), then USER 1-4; SAVE: into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 vibrato, CC 74 tone, CC 64 hold, CC 7 volume, PC the sound; start / continue /
 * stop and the clock (F8) run the band.
 *
 * The screen: at power-on the red curtains hang closed in the dark, the name comes up on them, then they part on the
 * room (a painting made with ChatGPT's image generator, damnfine_art.h) while THE FALLS picks a slow minor ballad
 * of its own. Then the room over the panel: the curtains move in a draft and light up where your notes are, the lamp
 * breathes with the sound, the zigzag floor rolls in slow waves on the beat, and each scene leaves its mark: water
 * falling through the gap in the curtains, the tape counter, a cup steaming on the table, smoke, the lights failing,
 * a spotlight, motes of lamplight drifting, fog and two eyes in the dark.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "damnfine_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define NV 8                                    /* the room's voices */
#define NP 8                                    /* the dream's */
#define BLK 16
#define PI 3.14159265f
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f                               /* in each feedback loop: never down into denormals */

/* ------------------------------------------------------------------------------------------------ the patch */
enum { R_FALLS, R_DIANE, R_NORTH, R_DOUBLER, R_PIE, R_JACK, R_STAKES, R_LODGE, R_ROAD, R_STEEL, R_JUST, R_WOODS, R_LOG,
       N_ROOM };
/* the scenes: the band's corner, its light, its mark on the screen and its event */
enum { S_FALLS, S_DIANE, S_DINER, S_JACK, S_LODGE, S_ROAD, S_JUST, S_WOODS, N_SCENE };
static const uint8_t SCENE[N_ROOM] = {S_FALLS, S_DIANE, S_DIANE, S_DINER, S_DINER, S_JACK, S_JACK, S_LODGE, S_ROAD,
                                      S_ROAD, S_JUST, S_WOODS, S_WOODS};
enum { L_WALK, L_SLOW, L_VAMP, L_CREEP, L_ROOTS, L_PEDAL, N_LINE };
enum { DR_OFF, DR_DINER, DR_SNAPS, DR_GRIND, DR_BALLAD, DR_CLOCK, DR_HEART, N_DRUMS };
enum { CH_OFF, CH_MIN9, CH_MAJ7, CH_MMAJ7, CH_SUS2, CH_LYD, N_CHORD };
typedef struct {
    uint8_t room, tone, attack, release;
    uint8_t dream, drift, shimmer, swell;
    uint8_t bass, line, btone, bdecay;
    uint8_t trem, rate, vibrato, flicker;
    uint8_t reverb, echo, tape, air;
    uint8_t tempo, drums, kit, pick;
    uint8_t chord, pad[3];
    char name[16];
} patch_t;
#define N_PRESETS 14
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* room      ton atk rel  drm dft shm swl  bass line     ton dec  trm rat vib flk  rvb ech tap air  bpm drums      kit pick chord */
    {R_FALLS,    52, 20, 70,  45, 45, 20, 80,  55, L_PEDAL,  20, 75,  30, 28, 25, 0,   85, 35, 10, 40,  62, DR_OFF,    0,  0,  CH_OFF,   {0}, "THE FALLS"},
    {R_DIANE,    62, 0,  40,  35, 30, 0,  55,  55, L_SLOW,   30, 50,  15, 45, 10, 0,   40, 25, 70, 55,  72, DR_CLOCK,  45, 0,  CH_MIN9,  {0}, "DIANE"},
    {R_NORTH,    55, 3,  30,  20, 30, 0,  50,  60, L_SLOW,   35, 45,  55, 30, 0,  0,   55, 15, 30, 45,  84, DR_DINER,  40, 0,  CH_OFF,   {0}, "GREAT NORTHERN"},
    {R_DOUBLER,  70, 0,  45,  20, 25, 0,  40,  75, L_WALK,   45, 35,  55, 52, 0,  0,   40, 15, 10, 50,  112, DR_DINER, 65, 0,  CH_OFF,   {0}, "DOUBLE R"},
    {R_PIE,      58, 6,  40,  20, 30, 0,  45,  70, L_WALK,   40, 40,  0,  40, 25, 0,   50, 20, 15, 45,  92, DR_SNAPS,  55, 0,  CH_OFF,   {0}, "CHERRY PIE"},
    {R_JACK,     55, 8,  35,  25, 30, 0,  50,  80, L_VAMP,   55, 30,  0,  40, 35, 0,   45, 20, 15, 45,  76, DR_GRIND,  75, 0,  CH_OFF,   {0}, "ONE EYED JACK"},
    {R_STAKES,   50, 4,  35,  25, 30, 0,  50,  75, L_WALK,   45, 35,  0,  40, 20, 10,  55, 30, 20, 60,  100, DR_DINER, 60, 0,  CH_OFF,   {0}, "HIGH STAKES"},
    {R_LODGE,    58, 35, 45,  30, 35, 0,  60,  70, L_CREEP,  40, 45,  0,  30, 20, 25,  70, 30, 0,  60,  60, DR_SNAPS,  70, 0,  CH_OFF,   {0}, "RED ROOM"},
    {R_LODGE,    66, 55, 50,  55, 45, 40, 70,  0,  L_PEDAL,  20, 50,  20, 25, 30, 45,  85, 45, 20, 50,  64, DR_OFF,    0,  0,  CH_MMAJ7, {0}, "BACKWARDS"},
    {R_ROAD,     60, 0,  50,  55, 40, 25, 70,  60, L_ROOTS,  30, 55,  70, 38, 25, 0,   70, 30, 0,  35,  66, DR_BALLAD, 50, 60, CH_MIN9,  {0}, "ROADHOUSE"},
    {R_STEEL,    55, 0,  60,  55, 45, 25, 75,  50, L_ROOTS,  25, 70,  25, 30, 45, 0,   80, 40, 10, 25,  60, DR_BALLAD, 40, 0,  CH_OFF,   {0}, "SLOW DANCE"},
    {R_JUST,     60, 30, 55,  35, 35, 20, 60,  50, L_ROOTS,  25, 60,  20, 30, 40, 0,   75, 30, 25, 30,  64, DR_BALLAD, 35, 0,  CH_OFF,   {0}, "JUST YOU"},
    {R_WOODS,    40, 60, 70,  75, 50, 30, 85,  50, L_PEDAL,  15, 80,  0,  20, 10, 0,   85, 25, 0,  80,  60, DR_HEART,  45, 0,  CH_MIN9,  {0}, "GHOSTWOOD"},
    {R_LOG,      45, 0,  50,  55, 40, 20, 70,  0,  L_PEDAL,  20, 60,  0,  20, 0,  10,  80, 45, 10, 70,  70, DR_HEART,  30, 50, CH_SUS2,  {0}, "THE LOG"},
};
/* the sound the intro plays: the falls, picking */
static const patch_t INTRO_P =
    {R_FALLS,    55, 0,  60,  60, 40, 25, 75,  55, L_ROOTS,  30, 60,  45, 30, 20, 0,   80, 30, 0,  30,  66, DR_BALLAD, 40, 60, CH_OFF,   {0}, "THE FALLS"};
/* the chords: semitones over the key, up to four */
static const int8_t CHORDS[N_CHORD][4] = {
    {0, -1, -1, -1}, {0, 3, 7, 14}, {0, 4, 7, 11}, {0, 3, 7, 11}, {0, 2, 7, 12}, {0, 4, 11, 18},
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
FI float fsin1(float t)                         /* sin(2 pi t) for t in [0, 1) */
{
    float x = t < 0.25f ? t * 4.0f : t < 0.75f ? 2.0f - t * 4.0f : t * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}
FI float wrap1(float t) { return t >= 1.0f ? t - 1.0f : t; }
FI float wrapm(float x) { return x - (float)(int32_t)(x + 8.0f) + 8.0f; }       /* any x > -8 into [0, 1) */
FI float dbl1(float t) { t += t; return t >= 1.0f ? t - 1.0f : t; }   /* the octave's phase, t in [0, 1) */
FI float tri1(float t) { return t < 0.5f ? t * 4.0f - 1.0f : 3.0f - t * 4.0f; }  /* t in [0, 1) */
FI int32_t ifloor(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
FI float em1(float x)                          /* 1 - e^-x. By its series when x is small: fexp2 is 0.08 % off just under 0,
                                                 * which made every time over 30 ms come out as 30 ms */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float k_of_s(float sec)                      /* a one-pole's step for a time constant of sec */
{
    if (sec < 0.0001f) return 1.0f;
    return em1(1.0f / (sec * SR));
}
FI float time_of(uint32_t p) { return 0.002f * fexp2((float)p * 0.1229f); }   /* 0..100: 2 ms .. 10 s */
static uint32_t seed = 19900408u;
FI float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
static uint32_t useed = 1130u;                  /* the screen's own, apart from the sound's */
FI uint32_t urand(void) { useed = useed * 1664525u + 1013904223u; return useed >> 8; }
FI uint32_t hash32(uint32_t h) { h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16; return h; }
FI float blep(float t, float dt, float idt)
{
    if (t < dt) { t *= idt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) * idt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
FI float saw(float t, float dt, float idt) { return t + t - 1.0f - blep(t, dt, idt); }
/* a struck resonance: a two-pole ringing at f for about tau s */
typedef struct { float c1, c2, g, y1, y2; } ring_t;
static void ring_set(ring_t *q, float f, float tau)
{
    float r = 1.0f - 1.0f / (tau * SR), w = f * ISR;
    q->c1 = 2.0f * r * fsin1(wrap1(w + 0.25f));
    q->c2 = r * r;
    q->g = fsin1(w);
}
FI float ring_run(ring_t *q, float x)
{
    float y = q->c1 * q->y1 - q->c2 * q->y2 + x * q->g;
    q->y2 = q->y1;
    q->y1 = y;
    return y;
}
/* a state-variable filter: f = 2 sin(pi fc / sr), q = 1 / Q */
typedef struct { float lp, bp; } svf_t;
FI float svf_lp(svf_t *s, float x, float f, float q)
{
    float hp = x - s->lp - q * s->bp;
    s->bp += f * hp;
    s->lp += f * s->bp;
    return s->lp;
}
FI float svf_bp(svf_t *s, float x, float f, float q)
{
    float hp = x - s->lp - q * s->bp;
    s->bp += f * hp;
    s->lp += f * s->bp;
    return s->bp;
}
FI float svf_f(float hz) { float w = hz * ISR; return 2.0f * fsin1(clampf(w * 0.5f, 0.0f, 0.2f)); }

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
#define KS_N 1024u                              /* the guitar's strings: 43 Hz at the lowest */
typedef struct {
    float ph, ph2, ph3, inc, amp, vel, env2, lp, lp2, rise, pan;
    float kd, ka, kfb, klp, kpow, idt;               /* the string: its length, its damping, its feedback, its energy */
    float scoop, lp3, fq1, fq2;                 /* how far under its note it starts (semitones); the formants' f */
    svf_t f1, f2;                               /* the voice's mouth: two formants */
    uint32_t kw, gate;
    uint8_t stage, key, alt;                    /* stage 1 attack, 2 decay, 3 sustain, 4 release; alt: the duet's low voice */
    uint32_t age;
} voice_t;
static voice_t vo[NV];
static float ks_buf[NV][KS_N];
typedef struct { float pa, pb, pc, inc, amp; uint8_t on, key; uint32_t age; } pad_t;
static pad_t pd[NP];
static uint32_t age_ctr, pad_age;

static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float ka, kd, kr, sus, tone_f, dream, det, shim, kswell, kprel, bass, btone, bdm, trem, trate, vib, flick,
          rv, rv_t60, echo, fb, tape, air, step_inc, kit, swm[2], rise_s, ks_t60, scoop, kscoop, ks_mix;
    uint32_t room, scene, line, drums, chord, pick, barlen, beat, ec_len;
} D;

/* the event queue: the main loop writes, render reads */
enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_SPECIAL, EV_PADON, EV_PADOFF, EV_INTRO };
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

static uint8_t held[128], n_held, chord_of[128];
static uint32_t phys[4], n_phys, hold, latch, ped;          /* hold: REC's latch or the sustain pedal */
static volatile uint32_t run, step, bar;
static float step_ph;
static uint32_t clk_cnt, clk_seen, pending_steps, sample_ctr, intro_seq, pick_ctr;
static float bend, wheel, chvol = 1.0f;
static svf_t mf_l, mf_r, pf_l, pf_r;            /* the room's filter, the dream's */
static float trem_ph, vib_ph, pad_lfo, dc_x[2], dc_y[2];
/* the tape: one track (mono), long enough to stop and wind */
#define TP_N 16384u
static float tp_buf[TP_N];
static uint32_t tp_w;
static float trem_t[2] = {1.0f, 1.0f};      /* the tremolo's level, each side */
static float tp_wow, tp_flut, tp_drift, tp_dn, tp_hp, tp_lp, tp_lp2, tp_extra, tp_mix, tp_gain = 1.0f, tp_dl;
/* the echo, at half rate in 16 bits */
#define EC_N 16384u
static int16_t ec_l[EC_N], ec_r[EC_N];
static uint32_t ec_w;
static float ec_ol, ec_or, ec_sl, ec_sr, ec_acc, ec_lp;
/* the room's reverb: four lines that feed one another (a Householder matrix), two diffusers before, at half rate */
static const uint16_t FD_LEN[4] = {1123, 1447, 1789, 2113}, AP_LEN[2] = {241, 347};
static float fd0[1123 + 16], fd1[1447], fd2[1789], fd3[2113], ap0[241], ap1[347];
static uint32_t fd_i[4], ap_i[2], half;
static float fd_g[4], fd_lp[4], fd_mph, rv_acc, rv_ol, rv_or, rv_sl, rv_sr;
/* the bass: an upright, plucked */
static struct { float ph, inc, amp, env, thump, tl; uint32_t gate, on; } bv;
/* the drums */
static float k_ph, k_pe, k_amp, k_g;            /* the kick (and the heart) */
static float t_ph, t_pe, t_amp, t_g;            /* the floor tom */
static ring_t sn_r, rm_a, rm_b, tk_r;
static float sn_x, sn_nz, sn_g, rm_x, rm_g, rm_amp, tk_x, tk_g, tk_amp;
static svf_t sn_f;
static float br_env, br_att, br_k, br_g, br_lp, br_lp2;   /* the brush */
static float rd_ph[4], rd_amp, rd_k, rd_g, rd_hp;          /* the ride */
/* the room's air */
static svf_t air_f;
static float whine_ph, hum_ph, air_amt, air_gust, air_sweep, hiss_lp, buzz_lv, buzz_lp, crk;
static ring_t clink[3];
/* the lights failing */
static uint32_t fl_t, fl_gate;
static float fl_gain = 1.0f, fl_depth;
/* the room's event (SCL) */
static uint32_t sp_kind, sp_t = ~0u, sp_next, sp_n;
static float sp_a, sp_b, sp_c, sp_ph, sp_ph2;
static svf_t sp_f;
static ring_t sp_r[3];

static volatile float vis_amp[NV], vis_pad, vis_peak, vis_beat, vis_flick, vis_sp, vis_owl;
static volatile uint8_t vis_note[NV];
static volatile uint32_t vis_step, vis_kicks, vis_spkind;

/* ------------------------------------------------------------------------------------------------ the voices */
static void derive(void)
{
    const patch_t *p = &P;
    float tri;
    uint32_t bpm = p->tempo < 40u ? 40u : p->tempo;
    D.room = p->room < N_ROOM ? p->room : 0;
    D.scene = SCENE[D.room];
    D.line = p->line < N_LINE ? p->line : 0;
    D.drums = p->drums < N_DRUMS ? p->drums : 0;
    D.chord = p->chord < N_CHORD ? p->chord : 0;
    D.pick = p->pick;
    tri = D.drums == DR_GRIND || D.drums == DR_BALLAD;   /* in 12/8: three to the beat */
    D.beat = tri ? 3u : 4u;
    D.barlen = tri ? 12u : 16u;
    D.step_inc = (float)bpm * (float)D.beat / 60.0f / SR;
    {
        float sw = D.drums == DR_DINER || D.drums == DR_SNAPS ? 0.64f : 0.5f;   /* the eighths swung */
        D.swm[0] = 0.5f / sw;
        D.swm[1] = 0.5f / (1.0f - sw);
    }
    D.ka = k_of_s(time_of(p->attack) * 0.6f);
    D.kr = k_of_s(0.03f + time_of(p->release) * 0.4f);
    switch (D.room) {                           /* how each room's instrument dies away */
    case R_DIANE: D.sus = 0.0f; D.kd = k_of_s(2.6f); break;
    case R_DOUBLER: D.sus = 0.0f; D.kd = k_of_s(3.8f); break;
    case R_JACK: D.sus = 0.82f; D.kd = k_of_s(0.5f); break;
    case R_LODGE: D.sus = 0.0f; D.kd = k_of_s(0.02f); break;
    case R_ROAD: D.sus = 0.0f; D.kd = k_of_s(1.0f); break;
    case R_FALLS: D.sus = 0.8f; D.kd = k_of_s(1.5f); break;
    case R_NORTH: D.sus = 1.0f; D.kd = k_of_s(0.05f); break;
    case R_PIE: D.sus = 0.85f; D.kd = k_of_s(0.4f); break;
    case R_STAKES: D.sus = 0.72f; D.kd = k_of_s(0.3f); break;
    case R_STEEL: D.sus = 0.0f; D.kd = k_of_s(4.5f); break;
    case R_JUST: D.sus = 0.9f; D.kd = k_of_s(0.6f); break;
    case R_LOG: D.sus = 0.0f; D.kd = k_of_s(0.14f); break;
    default: D.sus = 1.0f; D.kd = k_of_s(0.3f); break;
    }
    {   /* where a note starts under its pitch, and how fast it slides up: the mute's bend, the steel's bar, a singer */
        float sc = 0.0f, st = 0.1f;
        switch (D.room) {
        case R_STAKES: sc = -0.9f; st = 0.035f; break;
        case R_STEEL: sc = -2.0f; st = 0.07f; break;
        case R_JUST: sc = -0.4f; st = 0.06f; break;
        default: break;
        }
        D.scoop = sc;
        D.kscoop = 1.0f - em1((float)BLK / (st * SR));
    }
    /* a plucked string under the instrument: all of the roadhouse's, the falls' twang, the guitar in JUST YOU */
    D.ks_mix = D.room == R_ROAD ? 1.0f : D.room == R_FALLS ? 0.9f : D.room == R_JUST ? 0.5f : 0.0f;
    D.rise_s = 0.35f + (float)p->attack * 0.025f;
    D.ks_t60 = 2.5f + (float)p->release * 0.08f;
    D.tone_f = svf_f(note_hz(40.0f + (float)p->tone * 0.95f));
    D.dream = (float)p->dream * 0.0045f;
    D.det = (float)p->drift * 0.00009f;
    D.shim = (float)p->shimmer * 0.008f;
    D.kswell = k_of_s(0.05f + time_of(p->swell) * 0.5f);
    D.kprel = k_of_s(0.25f + time_of(p->release) * 0.6f);
    D.bass = (float)p->bass * 0.0056f;
    D.btone = (float)p->btone * 0.01f;
    D.bdm = 1.0f - k_of_s(0.15f * fexp2((float)p->bdecay * 0.045f));
    D.trem = (float)p->trem * 0.0085f;
    D.trate = (1.0f + (float)p->rate * 0.09f) * ISR;
    D.vib = (float)p->vibrato * 0.004f;
    D.flick = (float)p->flicker * 0.01f;
    D.rv = (float)p->reverb * 0.011f;
    D.rv_t60 = 1.2f + (float)p->reverb * 0.075f;
    {
        uint32_t c;
        for (c = 0; c < 4u; c++) fd_g[c] = fexp2(-9.966f * (float)FD_LEN[c] / (D.rv_t60 * (SR * 0.5f)));
    }
    D.echo = (float)p->echo * 0.008f;
    D.fb = 0.2f + (float)p->echo * 0.004f;
    D.tape = (float)p->tape * 0.01f;
    D.air = (float)p->air * 0.01f;
    D.kit = (float)p->kit * 0.01f;
    D.ec_len = (uint32_t)(3.0f / D.step_inc * 0.5f);   /* three steps: a dotted eighth, or a quarter in 12/8 */
    if (D.ec_len > EC_N - 4u) D.ec_len = EC_N - 4u;
}
/* the string: a burst of noise, as bright as the pick is hard, its pick point notched out */
static void ks_pluck(voice_t *v, uint32_t vi, float hz, float vel)
{
    float *restrict b = ks_buf[vi], lp = 0.0f, br = clampf(0.25f + 0.5f * vel + (float)P.tone * 0.004f, 0.1f, 0.95f);
    float len;
    uint32_t i, n, pk;
    while (hz < SR / (float)(KS_N - 8u)) hz *= 2.0f;
    v->ka = 0.35f + 0.6f * br;                  /* the loop's damping: brighter, longer highs */
    len = SR / hz - (1.0f - v->ka) / v->ka;
    v->kd = len;
    n = (uint32_t)len;
    pk = (uint32_t)(len * 0.17f) + 1u;
    {                                           /* the noise into 0..n, silence after it */
        uint32_t sd = seed;
        for (i = 0; i <= n && i < KS_N; i++) {
            sd = sd * 1664525u + 1013904223u;
            lp += br * ((float)(int32_t)sd * (1.0f / 2147483648.0f) - lp);
            b[i] = lp;
        }
        seed = sd;
        for (; i < KS_N; i++) b[i] = 0.0f;
    }
    for (i = n; i >= pk && i < KS_N; i--) b[i] -= b[i - pk] * 0.9f;
    v->kw = n + 1u;
    v->klp = 0.0f;
    v->kpow = 1.0f;
    v->kfb = 1.0f - em1(6.90776f / (hz * D.ks_t60));
}
static uint32_t trig_alt;                       /* set while the duet's low voice is started */
static void v_start(voice_t *v, uint32_t vi, uint32_t note, uint32_t vel)
{
    v->key = (uint8_t)note;
    v->vel = 0.35f + 0.65f * (float)vel * (1.0f / 127.0f);
    v->age = ++age_ctr;
    v->stage = 1;
    v->env2 = 1.0f;
    v->rise = 0.0f;
    v->gate = 0;
    v->pan = (vi & 1u) ? 0.38f : 0.62f;
    if (v->amp < 0.01f) { v->ph = v->ph2 = v->ph3 = 0.0f; v->lp = v->lp2 = 0.0f; }
    v->scoop = D.scoop;
    v->alt = (uint8_t)trig_alt;
    if (D.room == R_LODGE) v->amp = 0.0f;
    if (D.ks_mix > 0.0f && !trig_alt) ks_pluck(v, vi, note_hz((float)note + bend), v->vel);   /* the duet's singer plays none */
    else v->kpow = 0.0f;
    if (v->amp < 0.01f) { v->f1.lp = v->f1.bp = v->f2.lp = v->f2.bp = 0.0f; v->lp3 = 0.0f; }
}
/* the order voices are taken in: one core's, then the other's (core 0 makes 0..VSPLIT-1, core 1 the rest), so a
 * chord shares the chip; JUST YOU, two voices a key, takes six (eight would be more than the chip has), four of them on
 * core 0: core 1 has the dream, the bass and the drums as well */
static const uint8_t VORD[NV] = {0, 5, 1, 6, 2, 3, 7, 4};
static voice_t *trig(uint32_t note, uint32_t vel)
{
    uint32_t i, k, best = VORD[0], bestage = ~0u, nv = D.room == R_JUST ? 6u : NV;
    if (note > 127u) return 0;
    for (k = 0; k < nv; k++) { i = VORD[k]; if (vo[i].key == note && vo[i].stage) { v_start(&vo[i], i, note, vel); return &vo[i]; } }
    for (k = 0; k < nv; k++) { i = VORD[k]; if (!vo[i].stage) { v_start(&vo[i], i, note, vel); return &vo[i]; } }
    for (k = 0; k < nv; k++) { i = VORD[k]; if (vo[i].stage >= 4u && vo[i].age < bestage) { best = i; bestage = vo[i].age; } }
    if (bestage == ~0u)
        for (k = 0; k < nv; k++) { i = VORD[k]; if (vo[i].age < bestage) { best = i; bestage = vo[i].age; } }
    v_start(&vo[best], best, note, vel);
    return &vo[best];
}
static void untrig(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (vo[i].key == note && vo[i].stage && vo[i].stage != 4u) {
            if (D.room == R_LODGE && vo[i].stage == 1u) continue;   /* a note played backwards runs to its end */
            vo[i].stage = 4;
        }
}
static void pad_on(uint32_t note)
{
    uint32_t i, best = 0, bestage = ~0u;
    if (note > 127u) return;
    for (i = 0; i < NP; i++) if (pd[i].key == note && (pd[i].on || pd[i].amp > 0.0f)) { pd[i].on = 1; pd[i].age = ++pad_age; return; }
    for (i = 0; i < NP; i++) if (!pd[i].on && pd[i].amp <= 0.0f) { best = i; bestage = 0; break; }
    if (bestage) {
        for (i = 0; i < NP; i++) if (!pd[i].on && pd[i].age < bestage) { best = i; bestage = pd[i].age; }
        if (bestage == ~0u) for (i = 0; i < NP; i++) if (pd[i].age < bestage) { best = i; bestage = pd[i].age; }
    }
    pd[best].key = (uint8_t)note;
    pd[best].on = 1;
    pd[best].age = ++pad_age;
    if (pd[best].amp <= 0.0f) {
        pd[best].pa = (float)(hash32(note * 31u + pad_age) & 1023u) * (1.0f / 1024.0f);
        pd[best].pb = (float)(hash32(note * 77u + pad_age) & 1023u) * (1.0f / 1024.0f);
        pd[best].pc = 0.0f;
    }
}
static void pad_off(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NP; i++) if (pd[i].key == note) pd[i].on = 0;
}
static void duet_add(uint32_t note);
static void duet_del(uint32_t note);
FI uint32_t duet_now(void);
static void key_on(uint32_t note, uint32_t vel)
{
    const int8_t *c = CHORDS[D.chord];
    uint32_t i;
    chord_of[note & 127u] = (uint8_t)D.chord;
    for (i = 0; i < 4u && c[i] >= 0; i++) {
        pad_on(note + (uint32_t)c[i]);
        if (!D.pick) trig(note + (uint32_t)c[i], i ? vel * 7u / 8u : vel);
    }
    if (duet_now() && !D.pick) duet_add(note);
}
static void key_off(uint32_t note)
{
    const int8_t *c = CHORDS[chord_of[note & 127u] < N_CHORD ? chord_of[note & 127u] : 0];
    uint32_t i;
    for (i = 0; i < 4u && c[i] >= 0; i++) { pad_off(note + (uint32_t)c[i]); untrig(note + (uint32_t)c[i]); }
    duet_del(note);
}
static void all_voices_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 4;
    for (i = 0; i < NP; i++) pd[i].on = 0;
}

/* ------------------------------------------------------------------------------------------------ the drums */
enum { DRM_KICK, DRM_HEART, DRM_TOM, DRM_SNAP, DRM_RIM, DRM_BRUSH, DRM_SWISH, DRM_RIDE, DRM_TICK, DRM_TOCK };
static void hit(uint32_t which, float g)
{
    switch (which) {
    case DRM_KICK: k_ph = 0.0f; k_pe = 1.0f; k_amp = 1.0f; k_g = g; vis_beat = 1.0f; vis_kicks++; break;
    case DRM_HEART: k_ph = 0.0f; k_pe = 0.35f; k_amp = 1.0f; k_g = -g; vis_beat = 1.0f; vis_kicks++; break;
    case DRM_TOM: t_ph = 0.0f; t_pe = 1.0f; t_amp = 1.0f; t_g = g; vis_beat = 0.8f; vis_kicks++; break;
    case DRM_SNAP: sn_x = 1.0f; sn_nz = 1.0f; sn_g = g; vis_beat = vis_beat > 0.5f ? vis_beat : 0.5f; break;
    case DRM_RIM: rm_x = 1.0f; rm_amp = 1.0f; rm_g = g; break;
    case DRM_BRUSH: br_env = 1.0f; br_att = 1.0f; br_k = 1.0f - k_of_s(0.05f); br_g = g * 0.6f; break;
    case DRM_SWISH: br_env = 1.0f; br_att = 0.0f; br_k = 1.0f - k_of_s(0.2f); br_g = g; break;
    case DRM_RIDE: rd_amp = 1.0f; rd_k = 1.0f - k_of_s(0.55f); rd_g = g; break;
    case DRM_TICK: ring_set(&tk_r, 3350.0f, 0.006f); tk_x = 1.0f; tk_amp = 1.0f; tk_g = g; break;
    case DRM_TOCK: ring_set(&tk_r, 2180.0f, 0.008f); tk_x = 1.0f; tk_amp = 1.0f; tk_g = g; break;
    default: break;
    }
}
static void drums_step(uint32_t s)
{
    uint32_t sub = s % D.beat, fill = (bar & 3u) == 3u;
    float g = D.kit;
    if (g <= 0.0f) return;
    switch (D.drums) {
    case DR_DINER:                              /* brushes: the ride's ding, ding-a, the swish on 2 and 4 */
        if (s == 0u || s == 4u || s == 6u || s == 8u || s == 12u || s == 14u) hit(DRM_RIDE, g * (sub ? 0.3f : 0.45f));
        if (s == 4u || s == 12u) hit(DRM_SWISH, g * 0.55f);
        if (!sub) hit(DRM_KICK, g * 0.28f);
        if (sub == 2u && (hash32(bar * 16u + s) & 3u) == 0u) hit(DRM_BRUSH, g * 0.35f);
        if (fill && s == 14u) hit(DRM_SNAP, g * 0.5f);
        break;
    case DR_SNAPS:                              /* the slow room: snaps on 2 and 4, a brushed ride, a soft kick */
        if (s == 4u || s == 12u) hit(DRM_SNAP, g);
        if (!sub) hit(DRM_RIDE, g * (s ? 0.22f : 0.3f));
        if (s == 0u || (s == 10u && (bar & 1u))) hit(DRM_KICK, g * 0.4f);
        if (s == 6u || s == 14u) hit(DRM_BRUSH, g * 0.3f);
        break;
    case DR_GRIND:                              /* the bump and grind in 12/8: the tom, the rim cracking on 2 and 4 */
        if (s == 0u) { hit(DRM_TOM, g); hit(DRM_KICK, g * 0.5f); }
        if (s == 8u) hit(DRM_TOM, g * 0.65f);
        if (s == 3u || s == 9u) { hit(DRM_RIM, g * 0.9f); hit(DRM_SNAP, g * 0.45f); }
        hit(DRM_RIDE, g * (sub ? 0.16f : 0.3f));
        if (fill && s == 11u) hit(DRM_RIM, g * 0.4f);
        break;
    case DR_BALLAD:                             /* a slow dance in 12/8: the kick, the rim on 2 and 4, triplets on the ride */
        if (s == 0u || s == 8u) hit(DRM_KICK, g * (s ? 0.45f : 0.6f));
        if (s == 3u || s == 9u) hit(DRM_RIM, g * 0.6f);
        hit(DRM_RIDE, g * (sub ? 0.13f : 0.24f));
        if (fill && (s == 10u || s == 11u)) hit(DRM_SWISH, g * 0.4f);
        break;
    case DR_CLOCK:                              /* a clock on the wall: tick, tock */
        if (!sub) hit((s >> 2) & 1u ? DRM_TOCK : DRM_TICK, g * 0.55f);
        if (s == 0u && !(bar & 1u)) hit(DRM_HEART, g * 0.5f);
        break;
    case DR_HEART:                              /* a heartbeat, slow: lub, dub */
        if (s == 0u || s == 8u) hit(DRM_HEART, g);
        if (s == 1u || s == 9u) hit(DRM_HEART, g * 0.6f);
        break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ the bass */
static void bass_note(int32_t note, uint32_t gate, float acc)
{
    bv.inc = note_hz((float)note + bend) * ISR;
    bv.env = acc;
    bv.thump = acc;
    bv.on = 1;
    bv.gate = gate;
}
#define NO_NOTE 99
static void bass_step(uint32_t s)
{
    uint32_t i, minor = 0, major = 0, b, odd = bar & 1u, nb = D.barlen / D.beat;
    int32_t off = NO_NOTE, root, third;
    float step_s = 1.0f / D.step_inc, gate = 0.9f * (float)D.beat, acc = 0.85f;
    if (D.bass <= 0.0f || !n_held) return;
    for (i = 1; i < n_held; i++) {              /* a minor chord held: the lines take its third */
        uint32_t iv = (uint32_t)(held[i] - held[0]) % 12u;
        if (iv == 3u) minor = 1;
        if (iv == 4u) major = 1;
    }
    if (D.chord == CH_MIN9 || D.chord == CH_MMAJ7) minor = 1;
    third = minor && !major ? 3 : 4;
    b = s / D.beat;
    switch (D.line) {
    case L_WALK:                                /* four to the bar, the last a half step from the next root */
        if (!(s % D.beat)) {
            static const int8_t UP[4] = {0, 2, 4, -1}, DN[4] = {0, 7, 5, 1};
            off = odd ? DN[b & 3u] : UP[b & 3u];
            if (off == 4) off = third;
            acc = b & 1u ? 0.75f : 0.95f;
        }
        break;
    case L_SLOW: if (s == 0u || s == D.barlen / 2u) { off = s ? 7 : 0; gate = (float)D.barlen * 0.45f; acc = s ? 0.8f : 1.0f; } break;
    case L_VAMP:                                /* the strip's vamp: the root, its octave, the flat seventh, the fifth */
        if (!(s % D.beat)) {
            static const int8_t VP[4] = {0, 12, 10, 7};
            off = VP[b & 3u];
            gate = (float)D.beat * 0.6f;
            acc = b ? 0.8f : 1.0f;
        } else if (D.beat == 3u && s == 11u) { off = -1; gate = 0.8f; acc = 0.6f; }
        break;
    case L_CREEP:                               /* creeping down a half step at a time, then back */
        if (!(s % D.beat)) {
            static const int8_t DNC[4] = {0, -1, -2, -3}, BK[4] = {0, 1, 3, -1};
            off = odd ? BK[b & 3u] : DNC[b & 3u];
            gate = (float)D.beat * 0.8f;
            acc = b ? 0.75f : 1.0f;
        }
        break;
    case L_ROOTS:                               /* the root long on one, the fifth below as a pickup */
        if (s == 0u) { off = 0; gate = (float)D.barlen * 0.7f; acc = 1.0f; }
        else if (s == D.barlen - 1u) { off = -5; gate = 0.9f; acc = 0.7f; }
        else if (nb == 4u && s == D.beat * 2u && odd) { off = 7; gate = (float)D.beat; acc = 0.75f; }
        break;
    case L_PEDAL: if (s == 0u) { off = 0; gate = (float)D.barlen; acc = 1.0f; } break;
    default: break;
    }
    if (off == NO_NOTE) return;
    root = held[0];
    while (root >= 43) root -= 12;
    while (root < 31) root += 12;
    bass_note(root + off, (uint32_t)(step_s * gate), acc);
}

/* ------------------------------------------------------------------------------------------------ the keys held */
static void held_add(uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < n_held; i++) if (held[i] == note) return;
    if (n_held >= 128u) return;
    for (i = 0; i < n_held && held[i] < note; i++) {}
    for (j = n_held; j > i; j--) held[j] = held[j - 1u];
    held[i] = (uint8_t)note;
    n_held++;
}
static void held_del(uint32_t note)
{
    uint32_t i, j;
    for (i = 0; i < n_held; i++)
        if (held[i] == note) {
            for (j = i; j + 1u < n_held; j++) held[j] = held[j + 1u];
            n_held--;
            return;
        }
}
FI uint32_t phys_has(uint32_t n) { return phys[n >> 5] >> (n & 31u) & 1u; }

/* PICK: the room's instrument picks the chord held, up and back down, on the eighths (each step in 12/8) */
static void pick_step(uint32_t s)
{
    uint8_t ls[20];
    uint32_t n = 0, i, j, k, k2, cyc, pos;
    float step_s = 1.0f / D.step_inc, vel;
    voice_t *v;
    if (!D.pick || !n_held) return;
    if (D.beat == 4u && (s & 1u) && D.pick < 67u) return;
    if (s == 0u) pick_ctr = 0;
    for (i = 0; i < n_held; i++) {
        const int8_t *c = CHORDS[chord_of[held[i]] < N_CHORD ? chord_of[held[i]] : 0];
        for (k = 0; k < 4u && c[k] >= 0; k++) {
            uint32_t nt = held[i] + (uint32_t)c[k];
            for (j = 0; j < n && ls[j] < nt; j++) {}
            if (j < n && ls[j] == nt) continue;
            if (n >= 19u) break;
            for (k2 = n; k2 > j; k2--) ls[k2] = ls[k2 - 1u];
            ls[j] = (uint8_t)nt;
            n++;
        }
    }
    if (n < 3u && n) { ls[n] = (uint8_t)(ls[0] + 12u); n++; }   /* a single key: its octave too */
    cyc = n > 1u ? 2u * n - 2u : 1u;
    pos = pick_ctr % cyc;
    if (pos >= n) pos = cyc - pos;
    pick_ctr++;
    vel = (float)D.pick * (s % D.beat ? 0.85f : 1.15f) + 18.0f;
    v = trig(ls[pos], (uint32_t)clampf(vel, 10.0f, 127.0f));
    if (v && D.sus > 0.0f) v->gate = (uint32_t)(step_s * 1.6f);   /* held sounds let go; struck ones ring */
}

/* ------------------------------------------------------------------------------------------------ the intro's bars */
/* a slow minor ballad of the machine's own: four chords, a half bar each, picked, then the first again, ringing */
static const uint8_t INTRO_CH[5][5] = {{50, 57, 62, 64, 65}, {46, 53, 57, 62, 65}, {43, 50, 57, 58, 62},
                                       {45, 52, 55, 57, 62}, {50, 57, 62, 64, 69}};
static void intro_chord(uint32_t k)
{
    uint32_t i;
    for (i = 0; i < n_held; i++) pad_off(held[i]);
    n_held = 0;
    if (k >= 5u) return;
    for (i = 0; i < 5u; i++) { held_add(INTRO_CH[k][i]); pad_on(INTRO_CH[k][i]); chord_of[INTRO_CH[k][i]] = CH_OFF; }
    if (k == 4u) {                              /* the last: struck once, all of it, and left to ring */
        for (i = 0; i < 5u; i++) trig(INTRO_CH[k][i], 70u + i * 6u);
        intro_seq = 2;
        run = 0;
    }
}

/* ------------------------------------------------------------------------------------------------ the clock */
static void on_step(void)
{
    uint32_t s = step + 1u;
    if (s >= D.barlen) { s = 0; bar++; }
    step = s;
    vis_step = s;
    if (intro_seq == 1u && (s == 0u || s == D.barlen / 2u)) intro_chord(bar * 2u + (s ? 1u : 0u));
    if (run) drums_step(s);
    bass_step(s);
    if (intro_seq != 2u) pick_step(s);
}
static void restart_clock(void) { step = D.barlen - 1u; step_ph = 0.999f; }

/* ------------------------------------------------------------------------------------------------ the room's event */
#define SP_LEN_DIANE 112000u
#define SP_LEN_DUET 530000u                     /* twelve seconds */
static const uint32_t SP_LEN[N_SCENE] = {290000u, SP_LEN_DIANE, 128000u, 215000u, 84000u, 70000u, SP_LEN_DUET, 80000u};
/* JUST YOU's duet: while it lasts each note you play is sung an octave down as well, by a darker voice */
static uint8_t duet_on[128];
static void duet_add(uint32_t note)
{
    if (note < 12u || duet_on[note]) return;
    duet_on[note] = 1;
    trig_alt = 1;
    trig(note - 12u, 88u);
    trig_alt = 0;
}
static void duet_del(uint32_t note)
{
    uint32_t i;
    if (note >= 128u || !duet_on[note]) return;
    duet_on[note] = 0;
    for (i = 0; i < NV; i++)
        if (vo[i].alt && vo[i].key == note - 12u && vo[i].stage && vo[i].stage != 4u) vo[i].stage = 4;
}
FI uint32_t duet_now(void) { return sp_t != ~0u && sp_kind == S_JUST && D.room == R_JUST; }
static void special_start(void)
{
    uint32_t i;
    if (sp_t != ~0u && sp_kind == S_JUST) for (i = 0; i < 128u; i++) duet_del(i);
    sp_kind = D.scene;
    sp_t = 0;
    sp_n = 0;
    sp_next = 0;
    sp_a = sp_b = sp_c = 0.0f;
    sp_ph = sp_ph2 = 0.0f;
    sp_f.lp = sp_f.bp = 0.0f;
    vis_spkind = sp_kind;
    vis_sp = 0.001f;
    if (sp_kind == S_JUST && D.room == R_JUST) {   /* the second voice joins the notes already sounding */
        sp_t = 0;
        for (i = 0; i < n_held; i++) duet_add(held[i]);
    } else if (sp_kind == S_FALLS) sp_c = svf_f(2600.0f);   /* the spray's band */
    if (sp_kind == S_DINER) {                   /* the cup and its saucer */
        ring_set(&sp_r[0], 2340.0f, 0.5f);
        ring_set(&sp_r[1], 3915.0f, 0.35f);
        ring_set(&sp_r[2], 5630.0f, 0.22f);
    } else if (sp_kind == S_JACK) {             /* the ball on the wheel's frets */
        ring_set(&sp_r[0], 2900.0f, 0.012f);
        ring_set(&sp_r[1], 4700.0f, 0.008f);
        ring_set(&sp_r[2], 1150.0f, 0.02f);
    } else if (sp_kind == S_ROAD) {             /* the springs */
        ring_set(&sp_r[0], 820.0f, 0.6f);
        ring_set(&sp_r[1], 1370.0f, 0.45f);
        ring_set(&sp_r[2], 2310.0f, 0.3f);
    }
}
/* a sample of the event: what it adds to l / r and the reverb; the tape's stop it drives itself */
static float special_run(float *pl, float *pr, float *rin, float *ein)
{
    uint32_t t = sp_t;
    float d = 0.0f, z = noise();
    switch (sp_kind) {
    case S_FALLS:                               /* the falls: a roar swelling up, its spray, and dying down */
        {
            float a = (float)t * (1.0f / 290000.0f), e = a < 0.35f ? a * 2.857f : a > 0.7f ? (1.0f - a) * 3.333f : 1.0f;
            e *= e;
            sp_a += 0.018f * (z - sp_a);
            sp_b += 0.3f * (sp_a - sp_b);
            d = (sp_b * 2.2f + svf_bp(&sp_f, noise(), sp_c, 0.8f) * 0.3f) * e * 0.4f;
            *rin += d * 1.2f;
            air_gust = e;
        }
        break;
    case S_JUST:                                /* the duet: its voices are the room's own (duet_add), nothing to add */
        break;
    case S_DIANE:                               /* stop: the tape winds down (in the tape), a gap, the rewind, the clunk */
        if (t < 20000u) tp_gain = 1.0f;
        else if (t < 38000u) tp_gain = 0.0f;
        else if (t < 92000u) {                  /* the rewind: the voices gabbling up high, fast and warbling */
            float a = (float)(t - 38000u) * (1.0f / 54000.0f), e = a < 0.08f ? a * 12.5f : a > 0.9f ? (1.0f - a) * 10.0f : 1.0f;
            sp_ph = wrap1(sp_ph + (1700.0f + 900.0f * fsin1(sp_ph2) + 700.0f * a) * ISR);
            sp_ph2 = wrap1(sp_ph2 + (7.0f + 9.0f * (z > 0.9f ? 1.0f : 0.0f)) * ISR);
            sp_a += 0.3f * (z - sp_a);
            d = (fsin1(sp_ph) * (0.5f + 0.5f * fsin1(wrap1(sp_ph2 * 3.0f))) * 0.11f + sp_a * 0.06f) * e;
        } else if (t == 92000u) sp_c = 1.0f;     /* the clunk */
        else if (t > 94000u) tp_gain += (1.0f - tp_gain) * 0.002f;
        if (sp_c > 0.0005f) { sp_b += 0.25f * (z - sp_b); sp_ph2 = wrap1(sp_ph2 + 95.0f * ISR); d += (sp_b * 1.5f + fsin1(sp_ph2)) * sp_c * 0.35f; sp_c *= 0.9985f; }
        if (t < 20000u) tp_extra += (float)t * (1.0f / 20000.0f);   /* each sample the tape slows more */
        else if (t < 25000u) tp_extra += 1.0f;
        else if (t == 92000u) tp_extra = 0.0f;
        break;
    case S_DINER:                               /* the pour, filling the cup (its note rising), the cup set down */
        if (t < 92000u) {
            float a = (float)t * (1.0f / 92000.0f), e = a < 0.04f ? a * 25.0f : a > 0.93f ? (1.0f - a) * 14.0f : 1.0f;
            if ((t & 63u) == 0u) sp_b = 0.55f + 0.45f * (float)(hash32(t) & 255u) * (1.0f / 255.0f);   /* the gurgle */
            sp_a += (sp_b - sp_a) * 0.004f;
            d = svf_bp(&sp_f, z, svf_f(380.0f + 1250.0f * a * a), 0.12f) * e * sp_a * 0.5f;
            d += z * e * 0.025f;
        }
        if (t == 99000u) { sp_c = 1.0f; }
        if (t == 105500u) { sp_c = 0.5f; }
        if (sp_c > 0.0f) {
            float x = sp_c;
            sp_c = 0.0f;
            d += (ring_run(&sp_r[0], x) + ring_run(&sp_r[1], -x * 0.8f) + ring_run(&sp_r[2], x * 0.6f)) * 0.3f;
        } else if (t > 99000u)
            d += (ring_run(&sp_r[0], 0.0f) + ring_run(&sp_r[1], 0.0f) + ring_run(&sp_r[2], 0.0f)) * 0.3f;
        break;
    case S_JACK:                                /* the wheel spins, the ball runs round it ticking slower, bounces, drops */
        if (t < 160000u && t >= sp_next) {
            float a = (float)t * (1.0f / 160000.0f);
            sp_next = t + 1400u + (uint32_t)(a * a * 11000.0f) + (hash32(t) & 511u);
            sp_c = 0.35f + 0.25f * a;
            sp_n++;
        } else if (t == 172000u || t == 181000u || t == 186500u) sp_c = 0.9f;
        else if (t == 192000u) sp_c = 1.2f;
        if (t < 170000u) {                      /* the wheel's whirr */
            float a = 1.0f - (float)t * (1.0f / 170000.0f);
            sp_a += (0.06f + 0.2f * a) * (z - sp_a);
            d = sp_a * a * 0.04f;
        }
        {
            float x = sp_c;
            sp_c = 0.0f;
            d += (ring_run(&sp_r[0], x) + ring_run(&sp_r[1], x * 0.5f) + ring_run(&sp_r[2], t >= 192000u ? x : 0.0f)) * 0.35f;
        }
        break;
    case S_LODGE:                               /* the lights fail: a buzz that stutters, a crackle, a breath backwards */
        if (t < 66000u) {
            float a = (float)t * (1.0f / 66000.0f);
            if (t >= sp_next) { sp_next = t + 900u + (hash32(t) % 3500u); fl_gate = hash32(t + 7u) & 1u; }
            sp_ph = wrap1(sp_ph + 118.0f * ISR);
            sp_a += 0.08f * ((sp_ph + sp_ph - 1.0f) - sp_a);
            d = sp_a * (fl_gate ? 0.11f : 0.015f) * (1.0f - a * 0.5f);
            if (fabsf_(z) < 0.004f) sp_c = z > 0.0f ? 0.3f : -0.3f;
            d += sp_c; sp_c *= 0.6f;
            sp_b += 0.25f * (noise() - sp_b);
            d += sp_b * a * a * a * 0.25f;       /* the breath, swelling to the end, then cut */
            fl_t = 64;
            fl_depth = 1.0f;
        }
        break;
    case S_ROAD:                                /* a kick to the amp: the springs crash and ring, a fall down them */
        if (t < 2000u) sp_c = (1.0f - (float)t * (1.0f / 2000.0f));
        {
            float x = z * sp_c, f;
            sp_c *= 0.999f;
            sp_ph = wrap1(sp_ph + (2600.0f * fexp2(-(float)t * (1.0f / 3000.0f)) + 140.0f) * ISR);
            f = fsin1(sp_ph) * fexp2(-(float)t * (1.0f / 9000.0f)) * 0.3f;
            d = ((ring_run(&sp_r[0], x) + ring_run(&sp_r[1], -x) + ring_run(&sp_r[2], x * 0.7f)) * 0.012f + f + x * 0.25f) * 0.5f;
            *rin += d * 3.0f;
            *ein += d * 1.5f;
        }
        break;
    default:                                    /* an owl: four hoots, the last long; the wind rises */
        {
            static const uint32_t HT[4] = {0, 22000u, 34000u, 46000u}, HL[4] = {15000u, 8000u, 8000u, 27000u};
            uint32_t k;
            for (k = 0; k < 4u; k++)
                if (t >= HT[k] && t < HT[k] + HL[k]) {
                    float a = (float)(t - HT[k]) / (float)HL[k], e = a < 0.15f ? a * 6.67f : (1.0f - a) * 1.18f, o;
                    sp_ph = wrap1(sp_ph + (365.0f - 40.0f * a - (k == 3u ? 20.0f * a : 0.0f)) * ISR);
                    sp_b += 0.04f * (z - sp_b);
                    o = fsin1(sp_ph) + 0.18f * fsin1(dbl1(sp_ph)) + sp_b * 0.8f;
                    d = o * e * e * 0.22f;
                    vis_owl = 1.0f;
                }
            air_gust = 1.0f;
        }
        break;
    }
    sp_t++;
    if (sp_t >= SP_LEN[sp_kind]) {
        uint32_t i;
        if (sp_kind == S_JUST) for (i = 0; i < 128u; i++) duet_del(i);
        sp_t = ~0u; tp_gain = 1.0f; tp_extra = 0.0f;
    }
    *pl += d;
    *pr += d;
    *rin += d * 0.7f;
    return d;
}

/* ------------------------------------------------------------------------------------------------ the events */
static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, i;
        evr++;
        switch (k) {
        case EV_ON:
            if (hold && !ped && !n_phys) {
                for (i = 0; i < n_held; i++) key_off(held[i]);
                n_held = 0;
            }
            if (!phys_has(a)) { phys[a >> 5] |= 1u << (a & 31u); n_phys++; }
            if ((D.bass > 0.0f || D.pick) && !n_held && !run && !pending_steps) restart_clock();
            held_add(a);
            key_on(a, b);
            break;
        case EV_OFF:
            if (phys_has(a)) { phys[a >> 5] &= ~(1u << (a & 31u)); n_phys--; }
            if (hold) break;
            held_del(a);
            key_off(a);
            break;
        case EV_HOLD:                           /* a: on or off; 2: from the pedal (CC 64), else REC */
            if (a & 2u) ped = a & 1u; else latch = a & 1u;
            hold = latch | ped;
            if (!hold)
                for (i = 0; i < n_held;) {
                    if (phys_has(held[i])) { i++; continue; }
                    key_off(held[i]);
                    held_del(held[i]);
                }
            break;
        case EV_RUN:
            run = a;
            if (a) { restart_clock(); bar = ~0u; }
            break;
        case EV_SPECIAL: special_start(); break;
        case EV_PADON: pad_on(a); break;
        case EV_PADOFF: pad_off(a); break;
        case EV_INTRO: intro_seq = 1; run = 1; restart_clock(); bar = ~0u; break;
        case EV_ALLOFF:
            all_voices_off();
            n_held = 0;
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            n_phys = 0;
            bv.on = 0;
            intro_seq = 0;
            break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
/* the rooms' air: a hum (and its buzz), hiss, a murmur or the wind through one band-pass, crackle, a far clink */
typedef struct { float hum_hz, hum, buzz, hiss, band, band_hz, sweep, crackle, clinks, whine; } air_t;
static const air_t AIR[N_SCENE] = {
    /*            hum_hz  hum    buzz   hiss   band  band_hz sweep  crackle clinks whine */
    /* FALLS */  {40.0f,  0.0f,  0.0f,  0.25f, 1.1f, 950.0f, 0.25f, 0.0f,   0.0f,  0.0f},
    /* DIANE */  {50.0f,  0.10f, 0.0f,  0.55f, 0.0f, 500.0f, 0.0f,  0.15f,  0.0f,  0.06f},
    /* DOUBLE R*/{60.0f,  0.12f, 0.0f,  0.05f, 0.9f, 420.0f, 0.0f,  0.0f,   1.0f,  0.0f},
    /* JACK */   {60.0f,  0.10f, 0.05f, 0.05f, 0.7f, 360.0f, 0.0f,  0.8f,   0.3f,  0.0f},
    /* LODGE */  {60.0f,  0.30f, 0.45f, 0.0f,  0.0f, 300.0f, 0.0f,  0.25f,  0.0f,  0.0f},
    /* ROAD */   {60.0f,  0.22f, 0.08f, 0.08f, 0.8f, 620.0f, 0.0f,  0.0f,   0.4f,  0.0f},
    /* JUST YOU*/{60.0f,  0.08f, 0.0f,  0.12f, 0.0f, 400.0f, 0.0f,  0.45f,  0.0f,  0.0f},
    /* WOODS */  {40.0f,  0.0f,  0.0f,  0.0f,  1.4f, 520.0f, 1.0f,  0.0f,   0.0f,  0.0f},
};
static uint32_t vseed[2] = {0x2545F491u, 0x9E3779B9u};   /* the voices' noise: one generator per core */
FI float vnoise(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(int32_t)*s * (1.0f / 2147483648.0f); }
/* a voice through n samples in one room (a constant where it is called) */
FI void voice_run(voice_t *restrict v, uint32_t n, const uint32_t room, const uint32_t strung, const float *restrict kb, const float ksg,
                  const float rgain, const float mute_f, uint32_t *restrict rs, float *restrict xlb, float *restrict xrb)
{
    uint32_t i;
    for (i = 0; i < n; i++) {
            float o, dt, ks;
            if (!v->stage) break;
            dt = v->inc;
            ks = strung ? kb[i] * ksg : 0.0f;
            if (room == R_LODGE) {              /* backwards: a swell out of nothing to a dead stop */
                if (v->stage == 1u) {
                    v->rise += ISR / D.rise_s;
                    if (v->rise >= 1.0f) { v->rise = 1.0f; v->stage = 4; }
                    v->amp = v->rise * v->rise * v->rise;
                } else {
                    v->amp -= v->amp * 0.0025f;          /* the cut: some 9 ms */
                    if (v->amp < 0.0003f) { v->amp = 0.0f; v->stage = 0; continue; }
                }
            } else switch (v->stage) {
            case 1: v->amp += (1.15f - v->amp) * D.ka; if (v->amp >= 1.0f) { v->amp = 1.0f; v->stage = 2; } break;
            case 2:
                v->amp += (D.sus - v->amp) * D.kd;
                if (D.sus <= 0.0f) { if (v->amp < 0.001f) { v->amp = 0.0f; v->stage = 0; continue; } }
                else if (v->amp - D.sus < 0.001f) v->stage = 3;
                break;
            case 3: v->amp = D.sus; break;
            default: v->amp -= v->amp * (v->stage == 5u ? 0.02f : D.kr); if (v->amp < 0.001f) { v->amp = 0.0f; v->stage = 0; } break;
            }
            v->ph += dt; if (v->ph >= 1.0f) v->ph -= 1.0f;
            switch (room) {
            case R_DIANE: {                     /* an electric piano: a tine's bark at the start, a bell under it */
                float m;
                v->ph2 += dt * 1.0006f; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->ph3 += dt * 14.0f; v->ph3 -= (float)(int32_t)v->ph3;
                v->env2 *= 0.99993f;
                m = fsin1(v->ph2) * (0.04f + 0.2f * v->env2 * v->vel);
                o = fsin1(wrapm(v->ph + m)) + fsin1(v->ph3) * v->env2 * v->env2 * v->env2 * 0.12f;
                break;
            }
            case R_DOUBLER: {                   /* a vibraphone's bar: its fourth partial, and the mallet's tenth, quick */
                v->ph2 += dt * 4.0f; v->ph2 -= (float)(int32_t)v->ph2;
                v->ph3 += dt * 10.0f; v->ph3 -= (float)(int32_t)v->ph3;
                v->env2 *= 0.99985f;
                o = fsin1(v->ph) + fsin1(v->ph2) * 0.4f * v->env2 + fsin1(v->ph3) * 0.22f * v->env2 * v->env2 * v->env2 * v->env2;
                break;
            }
            case R_JACK: {                      /* a reed: a saw darkened, opening as the breath comes, and the breath */
                float g, z = vnoise(rs);
                v->env2 *= 0.99996f;
                g = clampf(0.03f + 0.22f * v->amp * v->vel + 0.12f * v->env2 * v->vel, 0.02f, 0.6f);
                o = saw(v->ph, dt, v->idt) + z * 0.25f * (0.3f + v->env2);
                v->lp += g * (o - v->lp);
                v->lp2 += g * (v->lp - v->lp2);
                o = v->lp2 * 1.5f + v->lp * 0.35f;
                break;
            }
            case R_LODGE: {                     /* a bell played backwards: brighter as it nears the end */
                float m;
                v->ph2 += dt * 3.5f; v->ph2 -= (float)(int32_t)v->ph2;
                m = fsin1(v->ph2) * (0.05f + 0.3f * v->rise * v->rise);
                o = fsin1(wrapm(v->ph + m)) + vnoise(rs) * v->rise * v->rise * v->rise * 0.08f;
                break;
            }
            case R_FALLS: {                     /* strings blooming: three saws apart, one an octave down, opening slowly */
                float g, r2 = v->rise * v->rise;
                v->ph2 += dt * (1.0035f + D.det * 2.0f); if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->ph3 += dt * 0.499f; if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                o = (v->ph + v->ph - 1.0f) + (v->ph2 + v->ph2 - 1.0f) + 0.8f * (v->ph3 + v->ph3 - 1.0f);
                g = 0.012f + 0.11f * r2;
                v->lp += g * (o - v->lp);
                v->lp2 += g * (v->lp - v->lp2);
                o = v->lp2 * (0.2f + 0.8f * v->rise) * 0.75f;
                break;
            }
            case R_NORTH: {                     /* drawbars: 16', 8', 4' (its percussion fading), 2 2/3'; the key's click */
                float e2;
                v->ph3 += dt * 0.5f; if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                v->env2 *= 0.99975f;
                e2 = v->env2 * v->env2;
                {
                    float s1 = fsin1(v->ph);         /* 2 2/3' from 8': sin 3x = sin x (3 - 4 sin^2 x) */
                    o = 0.55f * fsin1(v->ph3) + s1 + (0.3f + 0.6f * v->env2) * fsin1(dbl1(v->ph))
                        + 0.28f * s1 * (3.0f - 4.0f * s1 * s1) + vnoise(rs) * e2 * e2 * 0.1f;
                }
                o *= 0.55f;
                break;
            }
            case R_PIE: {                       /* a clarinet: a square (its odd partials), opening with the breath */
                float g, p2 = v->ph + 0.5f;
                if (p2 >= 1.0f) p2 -= 1.0f;
                v->env2 *= 0.99994f;
                g = clampf(0.035f + 0.17f * v->amp * v->vel + 0.07f * v->env2, 0.02f, 0.5f);
                o = saw(v->ph, dt, v->idt) - saw(p2, dt, v->idt) + vnoise(rs) * 0.05f * (0.4f + v->env2);
                v->lp += g * (o - v->lp);
                v->lp2 += g * (v->lp - v->lp2);
                o = v->lp2 * 1.1f;
                break;
            }
            case R_STAKES: {                    /* a muted trumpet: a saw opening with the blow, through the mute's nose */
                float g;
                v->env2 *= 0.9997f;
                g = clampf(0.05f + 0.33f * v->amp * v->vel + 0.25f * v->env2 * v->vel, 0.03f, 0.75f);
                v->lp += g * (saw(v->ph, dt, v->idt) - v->lp);
                o = v->lp * 0.3f + svf_bp(&v->f1, v->lp, mute_f, 0.33f) * 1.0f + vnoise(rs) * 0.02f * v->env2;
                break;
            }
            case R_STEEL: {                     /* a lap steel: round, its overtones going first, through a warm amp */
                float h;
                v->env2 *= 0.99992f;
                h = v->env2 * v->vel;
                o = fsin1(v->ph) + (0.25f + 0.5f * h) * fsin1(dbl1(v->ph)) + 0.35f * h * h * fsin1(wrapm(v->ph * 3.0f));
                o = sat(o * (0.75f + 0.5f * h)) * 0.8f;
                break;
            }
            case R_JUST: {                      /* a voice, soft and high: a breathy saw through a mouth opening oo to ah */
                float src = saw(v->ph, dt, v->idt) + vnoise(rs) * 0.15f;
                v->lp += 0.06f * (src - v->lp);
                o = svf_bp(&v->f1, src, v->fq1, 0.22f) + svf_bp(&v->f2, src, v->fq2, 0.18f) * 0.55f + v->lp * 0.6f;
                break;
            }
            case R_LOG: {                       /* a hollow log struck: its note, a wooden overtone, a knock, all quick */
                float e2;
                v->ph2 += dt * 2.76f; v->ph2 -= (float)(int32_t)v->ph2;
                v->ph3 += dt * 5.4f; v->ph3 -= (float)(int32_t)v->ph3;
                v->env2 *= 0.99972f;
                e2 = v->env2 * v->env2;
                o = fsin1(v->ph) + 0.6f * v->env2 * fsin1(v->ph2) + 0.3f * e2 * fsin1(v->ph3) + vnoise(rs) * e2 * v->env2 * 0.25f * v->vel;
                break;
            }
            default: {                          /* the woods' strings: two saws apart and the octave below, dark */
                float s1, s2;
                v->ph2 += dt * (1.0f + D.det * 3.0f + 0.002f); if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                v->ph3 += dt * 0.5f; if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                s1 = v->ph + v->ph - 1.0f;
                s2 = v->ph2 + v->ph2 - 1.0f;
                o = (s1 + s2) * 0.5f;
                v->lp += 0.12f * (o - v->lp);
                o = v->lp * 1.3f + fsin1(v->ph3) * 0.4f;
                break;
            }
            }
            o = o * v->amp * v->vel * rgain + ks;
            xlb[i] += o * (1.0f - v->pan); xrb[i] += o * v->pan;
    }
}
/* the same with the voice's state in registers through the block, for the rooms it makes quicker (measured) */
FI void voice_run_l(voice_t *home, uint32_t n, const uint32_t room, const uint32_t strung, const float *restrict kb, const float ksg,
                    const float rgain, const float mute_f, uint32_t *restrict rs, float *restrict xlb, float *restrict xrb)
{
    voice_t here = *home;
    voice_run(&here, n, room, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb);
    *home = here;
}
/* voices j0..j1-1 through n samples, each a whole block at once, into xlb, xrb: on core 0,
 * and half of them on core 1 (H->c1_run) while core 0 does the other half, when the host has one that takes jobs */
static void voices(uint32_t j0, uint32_t j1, uint32_t n, uint32_t room, float rgain, float mute_f, float *restrict xlb, float *restrict xrb)
{
    uint32_t i, j;
    uint32_t *rs = &vseed[j0 != 0u];
    for (i = 0; i < n; i++) xlb[i] = 0.0f;
    for (i = 0; i < n; i++) xrb[i] = 0.0f;
    for (j = j0; j < j1; j++) {
        voice_t *v = &vo[j];
        if (!v->stage) continue;
        const uint32_t strung = D.ks_mix > 0.0f && !v->alt && (v->kpow > 0.0f || room == R_ROAD);
        float kb[BLK];
        if (strung) {                           /* the string, its block at once: where it reads moves on with where it writes */
            const float ka = v->ka, kfb = v->kfb;
            const uint32_t kd = (uint32_t)v->kd + 1u;
            const float fr = (float)kd - v->kd, fq = 1.0f - fr;
            float klp = v->klp, kpow = v->kpow, *restrict b = ks_buf[j];
            uint32_t kw = v->kw;
            for (i = 0; i < n; i++) {
                float o = b[(kw - kd) & (KS_N - 1u)] * fq + b[(kw - kd + 1u) & (KS_N - 1u)] * fr;
                klp += ka * (o - klp);
                o = klp * kfb;
                b[kw & (KS_N - 1u)] = o;
                kw++;
                kpow += (fabsf_(o) - kpow) * 0.0005f;
                kb[i] = o;
            }
            v->klp = klp; v->kpow = kpow; v->kw = kw;
            if (room == R_ROAD) {               /* the roadhouse's guitar is that and nothing else */
                const float gl = 1.4f * v->vel * (1.0f - v->pan), gr = 1.4f * v->vel * v->pan;
                v->amp = 1.0f;
                if (kpow < 0.0004f) { v->stage = 0; v->amp = 0.0f; }
                for (i = 0; i < n; i++) { xlb[i] += kb[i] * gl; xrb[i] += kb[i] * gr; }
                continue;
            }
        }
        const float ksg = 1.4f * v->vel * D.ks_mix;
        switch (room) {                         /* the loop made for each room that gains by it, so no sample asks which */
        case R_FALLS: voice_run_l(v, n, R_FALLS, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_DIANE: voice_run_l(v, n, R_DIANE, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_NORTH: voice_run(v, n, R_NORTH, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_JACK: voice_run(v, n, R_JACK, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_STAKES: voice_run(v, n, R_STAKES, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_LODGE: voice_run(v, n, R_LODGE, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_STEEL: voice_run(v, n, R_STEEL, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_JUST: voice_run_l(v, n, R_JUST, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_WOODS: voice_run(v, n, R_WOODS, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        case R_LOG: voice_run(v, n, R_LOG, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        default: voice_run(v, n, room, strung, kb, ksg, rgain, mute_f, rs, xlb, xrb); break;
        }
    }
}
static struct { uint32_t n; uint32_t room; float rgain; float mute_f; } vjob;
static float xlb1[BLK];
static float xrb1[BLK];
/* the dream's voices through n samples, each a whole block at once, into plb / prb (core 1's job with its share of
 * the room's voices, when it takes one) */
static void pads(uint32_t n, float *restrict plb, float *restrict prb)
{
    uint32_t i, j;
    for (i = 0; i < n; i++) { plb[i] = 0.0f; prb[i] = 0.0f; }
    for (j = 0; j < NP; j++) {
        pad_t *q = &pd[j];
        for (i = 0; i < n; i++) {
            float dt;
            if (!q->on && q->amp <= 0.0f) break;
            if (q->on) q->amp += (1.0f - q->amp) * D.kswell;
            else { q->amp -= q->amp * D.kprel; if (q->amp < 0.0008f) { q->amp = 0.0f; break; } }
            dt = q->inc;
            q->pa += dt * (1.0f - D.det); if (q->pa >= 1.0f) q->pa -= 1.0f;
            q->pb += dt * (1.0f + D.det); if (q->pb >= 1.0f) q->pb -= 1.0f;
            plb[i] += (q->pa + q->pa - 1.0f) * q->amp;
            prb[i] += (q->pb + q->pb - 1.0f) * q->amp;
            if (D.shim > 0.0f) {
                float s;
                q->pc += dt * 2.0f; if (q->pc >= 1.0f) q->pc -= 1.0f;
                s = tri1(q->pc) * q->amp * D.shim;
                plb[i] += s; prb[i] += s;
            }
        }
    }
}
static float plb[BLK], prb[BLK];
static uint8_t pads_now;                        /* the dream sounds this block: core 1 makes it too */
/* the bass and the drums through n samples into bl_ / br_ / brin_ / bein_: core 1's job, after its voices (their own
 * noise) */
static uint32_t bseed = 0x6C8E9CF5u;
static float bl_[BLK], br_[BLK], brin_[BLK], bein_[BLK];
static void band(uint32_t n)
{
    uint32_t i, j;
    float d;
    (void)j;
    for (i = 0; i < n; i++) {
        bl_[i] = br_[i] = brin_[i] = bein_[i] = 0.0f;
        if (bv.gate && !--bv.gate) bv.on = 0;
        /* the bass: a plucked upright, its thump and its wood */
        if (bv.on || bv.amp > 0.0003f) {
            float o, z;
            bv.amp += ((bv.on ? 1.0f : 0.0f) - bv.amp) * (bv.on ? 0.08f : 0.003f);
            bv.env *= D.bdm;
            bv.ph += bv.inc; if (bv.ph >= 1.0f) bv.ph -= 1.0f;
            o = fsin1(bv.ph) + fsin1(dbl1(bv.ph)) * (0.15f + 0.3f * D.btone * bv.env);
            o = sat(o * (0.9f + D.btone * 0.8f));
            z = vnoise(&bseed);
            bv.tl += 0.08f * (z - bv.tl);
            o += bv.tl * bv.thump * 1.6f;
            bv.thump *= 0.996f;
            d = o * bv.amp * (0.35f + 0.65f * bv.env) * D.bass * chvol;
            bl_[i] += d; br_[i] += d;
            brin_[i] += d * 0.05f;
        }
        /* the drums */
        if (k_amp > 0.0005f) {                  /* the kick (a heart, when its gain is negative: deeper, muffled) */
            float g = k_g < 0.0f ? -k_g : k_g;
            k_ph = wrap1(k_ph + (k_g < 0.0f ? 38.0f + 50.0f * k_pe : 52.0f + 90.0f * k_pe) * ISR);
            k_pe *= 0.9988f;
            k_amp *= k_g < 0.0f ? 0.99975f : 0.99968f;
            d = fsin1(k_ph) * k_amp * g * 0.9f;
            bl_[i] += d; br_[i] += d;
            brin_[i] += d * 0.1f;
        }
        if (t_amp > 0.0005f) {                  /* the floor tom */
            t_ph = wrap1(t_ph + (84.0f + 26.0f * t_pe) * ISR);
            t_pe *= 0.9993f;
            t_amp *= 0.99987f;
            d = (fsin1(t_ph) + vnoise(&bseed) * t_pe * 0.15f) * t_amp * t_g * 0.65f;
            bl_[i] += d * 1.05f; br_[i] += d * 0.9f;
            brin_[i] += d * 0.3f;
        }
        if (sn_nz > 0.0005f) {                  /* the snap: a click ringing, a burst of noise around 2 kHz */
            float z = vnoise(&bseed), o;
            o = ring_run(&sn_r, sn_x) * 0.6f;
            sn_x = 0.0f;
            o += svf_bp(&sn_f, z, 0.29f, 0.7f) * sn_nz;
            sn_nz *= 0.99905f;
            d = o * sn_g * 0.55f;
            bl_[i] += d * 0.8f; br_[i] += d * 1.2f;
            brin_[i] += d * 1.3f;
            bein_[i] += d * 0.5f;
        }
        if (rm_amp > 0.0005f) {                 /* the rim: two woods ringing */
            d = (ring_run(&rm_a, rm_x) + ring_run(&rm_b, rm_x * 0.7f)) * rm_g * 0.6f;
            rm_x = 0.0f;
            rm_amp *= 0.9993f;
            bl_[i] += d * 0.9f; br_[i] += d * 1.1f;
            brin_[i] += d * 0.8f;
        }
        if (br_env > 0.0005f) {                 /* the brush */
            float z = vnoise(&bseed);
            br_lp += 0.5f * (z - br_lp);
            br_lp2 += 0.07f * (br_lp - br_lp2);
            if (br_att < 1.0f) br_att += 1.0f / (0.03f * SR);
            d = (br_lp - br_lp2) * br_env * (br_att < 1.0f ? br_att : 1.0f) * br_g * 0.55f;
            br_env *= br_k;
            bl_[i] += d * 0.85f; br_[i] += d * 1.1f;
            brin_[i] += d * 0.5f;
        }
        if (rd_amp > 0.0005f) {                 /* the ride: four squares apart, high-passed, and its ping */
            static const float RD_I[4] = {426.07f * ISR, 631.57f * ISR, 823.37f * ISR, 1078.19f * ISR};
            float o = 0.0f, hp;
            uint32_t q;
            for (q = 0; q < 4u; q++) { rd_ph[q] = wrap1(rd_ph[q] + RD_I[q]); o += rd_ph[q] < 0.5f ? 1.0f : -1.0f; }
            o = o * 0.25f + vnoise(&bseed) * 0.3f;
            rd_hp += 0.45f * (o - rd_hp);
            hp = o - rd_hp;
            d = hp * rd_amp * rd_g * 0.18f;
            rd_amp *= rd_k;
            bl_[i] += d * 1.15f; br_[i] += d * 0.8f;
            brin_[i] += d * 0.4f;
        }
        if (tk_amp > 0.0005f) {                 /* the clock */
            d = ring_run(&tk_r, tk_x) * tk_g * 0.5f;
            tk_x = 0.0f;
            tk_amp *= 0.9992f;
            bl_[i] += d * 1.1f; br_[i] += d * 0.9f;
            brin_[i] += d * 0.3f;
        }
    }
}
#ifndef VSPLIT
#define VSPLIT 5u                            /* the voices core 0 makes; core 1 the rest, the dream, the bass and the drums (measured best) */
#endif
static void voices_c1(uint32_t arg) { (void)arg; if (pads_now) pads(vjob.n, plb, prb); voices(VSPLIT, NV, vjob.n, vjob.room, vjob.rgain, vjob.mute_f, xlb1, xrb1); band(vjob.n); }
static uint8_t c1_ok = 1;                       /* 0: core 1 missed a job's deadline, the host holds it now */

static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j;
    float peak = 0.0f, vibv, tf = D.tone_f, pf, trem_d = D.trem, ksel = 0.0f, pad_sum = 0.0f, xlb[BLK], xrb[BLK], lo_[BLK], ro_[BLK], ri_[BLK], ei_[BLK], tl, tr, dtl, dtr;
    const air_t *ar = &AIR[D.scene];
    float air_bf, air_q = 0.55f;
    int midi_clk = sample_ctr - clk_seen < 22050u && clk_seen;
    uint32_t room = D.room;
    static const float RGAIN[N_ROOM] = {   /* the rooms, level with one another */
        0.5f, 1.44f, 0.6f, 0.75f, 0.45f, 0.5f, 0.9f, 1.3f, 1.0f, 0.94f, 0.384f, 0.45f, 2.2f};
    float rgain = RGAIN[room], mute_f = svf_f(1450.0f);

    /* once a block: the pitches, the LFOs, the lights */
    vib_ph = wrap1(vib_ph + 5.3f * (float)BLK * ISR);
    vibv = fsin1(vib_ph) * (D.vib + wheel);
    for (j = 0; j < NV; j++) {
        voice_t *v = &vo[j];
        if (!v->stage) continue;
        if (room == R_JUST && (j == VORD[6] || j == VORD[7])) v->stage = 5;   /* left by another room: out, in some 8 ms */
        if (v->gate) { if (v->gate > BLK) v->gate -= BLK; else { v->gate = 0; if (v->stage < 4u && room != R_LODGE) v->stage = 4; } }
        v->scoop *= D.kscoop;
        v->inc = clampf(note_hz((float)v->key + bend + v->scoop + vibv * clampf(v->rise * 2.0f, 0.0f, 1.0f)) * ISR, 0.00001f, 0.45f);
        v->idt = 1.0f / v->inc;
        if (room != R_LODGE && v->rise < 1.0f) v->rise += (float)BLK / ((room == R_FALLS ? 1.8f : 0.6f) * SR);
        if (room == R_JUST) {                   /* the mouth opens as the note goes on; the duet's low voice a darker one */
            float op = clampf(v->rise * 1.6f, 0.0f, 1.0f), m = v->alt ? 0.78f : 1.0f;
            v->fq1 = svf_f((330.0f + 420.0f * op) * m);
            v->fq2 = svf_f((760.0f + 420.0f * op) * m);
        }
        if (D.ks_mix > 0.0f) {
            float hz = note_hz((float)v->key + bend + vibv * 0.6f);
            while (hz < SR / (float)(KS_N - 8u)) hz *= 2.0f;
            v->kd = SR / hz - (1.0f - v->ka) / v->ka;
            if (v->stage == 4u && v->kfb > 0.9f) v->kfb = 1.0f - em1(6.90776f / (hz * (0.15f + (float)P.release * 0.006f)));
        }
    }
    for (j = 0; j < NP; j++) {
        pad_t *q = &pd[j];
        if (!q->on && q->amp <= 0.0f) continue;
        q->inc = clampf(note_hz((float)q->key + bend + vibv * 0.4f) * ISR, 0.00001f, 0.2f);
        pad_sum += q->amp;
    }
    pad_lfo = wrap1(pad_lfo + 0.11f * (float)BLK * ISR);
    pf = clampf(tf * (0.55f + 0.25f * fsin1(pad_lfo)), 0.01f, 0.9f);
    /* the lights failing: now and then a dip, a stutter, a zap */
    if (fl_t) {
        fl_t--;
        if ((hash32(sample_ctr) & 7u) < 3u) fl_gate ^= 1u;
        fl_gain += ((fl_gate ? 1.0f : 1.0f - fl_depth * 0.85f) - fl_gain) * 0.5f;
    } else {
        fl_gain += (1.0f - fl_gain) * 0.2f;
        if (D.flick > 0.0f && (hash32(sample_ctr * 3u + 1u) & 0xFFFFu) < (uint32_t)(D.flick * D.flick * 90.0f)) {
            fl_t = 30u + (hash32(sample_ctr) & 255u);
            fl_depth = 0.35f + 0.65f * D.flick;
        }
    }
    vis_flick = 1.0f - fl_gain;
    /* the air: the wind's gusts and its sweep, the murmur's swell */
    air_amt += ((0.5f + 0.5f * (float)(hash32(sample_ctr >> 14) & 255u) * (1.0f / 255.0f)) - air_amt) * 0.002f;
    air_gust *= 0.9993f;
    air_sweep = wrap1(air_sweep + 0.05f * (float)BLK * ISR);
    air_bf = svf_f(ar->band_hz * (1.0f + ar->sweep * (0.6f * fsin1(air_sweep) + 0.8f * air_gust)));
    if (ar->sweep > 0.0f) air_q = 0.3f;
    buzz_lv += (((hash32(sample_ctr >> 11) & 3u) ? 1.0f : 0.25f) - buzz_lv) * 0.05f;
    if (D.air > 0.0f && ar->clinks > 0.0f && (hash32(sample_ctr * 7u) & 0x3FFFu) < (uint32_t)(ar->clinks * 3.0f)) {
        ring_set(&clink[0], 2500.0f + (float)(hash32(sample_ctr) & 1023u), 0.25f);
        ring_set(&clink[1], 4100.0f + (float)(hash32(sample_ctr + 1u) & 1023u), 0.18f);
        ksel = 0.25f + 0.2f * (float)(hash32(sample_ctr + 2u) & 255u) * (1.0f / 255.0f);
    }

    /* the step clock first, for the block: what a step starts begins with it (16 samples, 0.36 ms) */
    if (!midi_clk)
        for (i = 0; i < n; i++) {
                step_ph += D.step_inc * D.swm[(step >> 1) & 1u & (D.beat == 4u)];
                if (step_ph >= 1.0f) { step_ph -= 1.0f; on_step(); }
        }
    /* the voices, half of them on core 1 when it takes the job */
    {
        int c1 = 0;
        pads_now = D.dream > 0.0f && pad_sum > 0.0f;
        if (c1_ok && HB_HOST_HAS(H, c1_wait)) { vjob.n = n; vjob.room = room; vjob.rgain = rgain; vjob.mute_f = mute_f; c1 = H->c1_run(voices_c1, 0); }
        voices(0, c1 ? VSPLIT : NV, n, room, rgain, mute_f, xlb, xrb);
        if (!c1) band(n);
        if (!c1 && pads_now) pads(n, plb, prb);
        if (c1) {
            if (H->c1_wait() != 0) { c1_ok = 0; if (pads_now) pads(n, plb, prb); voices(VSPLIT, NV, n, room, rgain, mute_f, xlb1, xrb1); band(n); }   /* (on, from where it left) */
            for (i = 0; i < n; i++) { xlb[i] += xlb1[i]; xrb[i] += xrb1[i]; }
        }
    }

    /* the tremolo, worked out once a block and glided to; the organ's speaker turning: the sound goes round the room */
    trem_ph = wrapm(trem_ph + D.trate * (float)n);
    tl = trem_t[0]; tr = trem_t[1];
    trem_t[0] = trem_t[1] = 1.0f - trem_d * (0.5f + 0.5f * fsin1(trem_ph));
    if (room == R_NORTH) trem_t[1] = 1.0f - trem_d * (0.5f + 0.5f * fsin1(wrap1(trem_ph + 0.5f)));
    dtl = (trem_t[0] - tl) / (float)n; dtr = (trem_t[1] - tr) / (float)n;

    for (i = 0; i < n; i++) {
        float xl = xlb[i], xr = xrb[i], l, r, d, rin = 0.0f, ein = 0.0f, ml, mr;
        /* the room's instrument */
        /* the room's filter, the tremolo */
        ml = svf_lp(&mf_l, xl * 0.5f, tf, 0.9f);
        mr = svf_lp(&mf_r, xr * 0.5f, tf, 0.9f);
        tl += dtl; tr += dtr;
        ml *= tl; mr *= tr;
        /* the dream: two saws a voice, one each side, the shimmer an octave up in both, through their own filter */
        if (D.dream > 0.0f && pad_sum > 0.0f) {
            float pl = plb[i], pr = prb[i];
            pl = svf_lp(&pf_l, pl, pf, 1.1f) * D.dream;
            pr = svf_lp(&pf_r, pr, pf, 1.1f) * D.dream;
            ml += pl; mr += pr;
        }
        ml *= fl_gain * chvol; mr *= fl_gain * chvol;
        l = ml; r = mr;
        rin = (ml + mr) * 0.5f;
        ein = rin * 0.45f;
        /* the bass, the drums (made for the block beforehand, by core 1 when it takes the job) */
        l += bl_[i]; r += br_[i]; rin += brin_[i]; ein += bein_[i];
        /* the room's air */
        if (D.air > 0.0f) {
            float a = 0.0f, z = noise();
            if (ar->hum > 0.0f) {
                float hs;
                hum_ph = wrap1(hum_ph + ar->hum_hz * ISR);
                hs = fsin1(hum_ph) + 0.4f * fsin1(dbl1(hum_ph));
                a += hs * ar->hum * 0.05f;
                if (ar->buzz > 0.0f) { buzz_lp += 0.3f * ((hum_ph + hum_ph - 1.0f) - buzz_lp); a += buzz_lp * ar->buzz * buzz_lv * 0.05f; }
            }
            if (ar->hiss > 0.0f) { hiss_lp += 0.6f * (z - hiss_lp); a += (z - hiss_lp) * ar->hiss * 0.05f; }
            if (ar->band > 0.0f) a += svf_bp(&air_f, noise(), air_bf, air_q) * ar->band * (0.4f + 0.6f * air_amt + air_gust) * 0.09f;
            if (ar->crackle > 0.0f) {
                if (fabsf_(z) < ar->crackle * 0.0009f) crk = z > 0.0f ? 0.5f : -0.4f;
                a += crk * 0.25f; crk *= 0.5f;
            }
            if (ksel > 0.0f || clink[0].y1 != 0.0f) {
                a += (ring_run(&clink[0], ksel) + ring_run(&clink[1], -ksel)) * 0.04f;
                ksel = 0.0f;
            }
            if (ar->whine > 0.0f) {             /* the recorder's motor, singing faintly */
                whine_ph = wrap1(whine_ph + (1180.0f + 30.0f * fsin1(tp_wow)) * ISR);
                a += fsin1(whine_ph) * ar->whine * 0.01f;
            }
            a *= D.air * chvol;
            l += a; r += a * 0.92f;
            rin += a * 0.5f;
        }
        if (sp_t != ~0u) special_run(&l, &r, &rin, &ein);
        if (fl_t && fl_depth > 0.5f && !fl_gate) {   /* the zap of a failing bulb */
            float z = noise();
            d = z * 0.03f * fl_depth;
            l += d; r += d;
        }
        lo_[i] = l; ro_[i] = r; ri_[i] = rin; ei_[i] = ein;
    }
    /* the echo, ping-pong, at half rate */
    if (D.echo > 0.0f) {
        const float fb = D.fb, eg = D.echo;
        float acc = ec_acc, lp = ec_lp, ol = ec_ol, or_ = ec_or, sl = ec_sl, sr = ec_sr;
        uint32_t w = ec_w, h = half, rd;
        for (i = 0; i < n; i++) {
            acc += ei_[i] * 0.5f;
            if ((h ^= 1u) == 0u) {
                rd = (w - D.ec_len) & (EC_N - 1u);
                ol = (float)ec_l[rd] * (1.0f / 32768.0f);
                or_ = (float)ec_r[rd] * (1.0f / 32768.0f);
                lp += 0.4f * (or_ - lp);        /* each repeat a little darker */
                ec_l[w & (EC_N - 1u)] = (int16_t)(clampf(acc + lp * fb, -0.99f, 0.99f) * 32767.0f);
                ec_r[w & (EC_N - 1u)] = (int16_t)(clampf(ol * fb, -0.99f, 0.99f) * 32767.0f);
                w++;
                acc = 0.0f;
            }
            sl += (ol - sl) * 0.3f;
            sr += (or_ - sr) * 0.3f;
            lo_[i] += sl * eg;
            ro_[i] += sr * eg;
        }
        ec_acc = acc; ec_lp = lp; ec_ol = ol; ec_or = or_; ec_sl = sl; ec_sr = sr; ec_w = w;
    }
    /* the room's reverb, at half rate too */
    if (D.rv > 0.0f) {
        const float rg = D.rv;
        float acc = rv_acc, ol = rv_ol, or_ = rv_or, sl = rv_sl, sr = rv_sr, mfr;
        uint32_t h = half, md;
        fd_mph = wrap1(fd_mph + 0.37f * ISR * (float)n);
        mfr = 6.0f + 5.0f * fsin1(fd_mph);      /* the first line's length swims a little */
        md = (uint32_t)mfr;
        for (i = 0; i < n; i++) {
            acc += ri_[i] * 0.5f;
            if ((h ^= 1u) == 0u) {
                float x = acc * 0.35f, y0, y1, y2, y3, s, yy;
                int32_t mi;
                acc = 0.0f;
                yy = ap0[ap_i[0]]; ap0[ap_i[0]] = x + yy * 0.6f; x = yy - x * 0.6f;   /* the diffusers */
                if (++ap_i[0] >= AP_LEN[0]) ap_i[0] = 0;
                yy = ap1[ap_i[1]]; ap1[ap_i[1]] = x + yy * 0.6f; x = yy - x * 0.6f;
                if (++ap_i[1] >= AP_LEN[1]) ap_i[1] = 0;
                mi = (int32_t)fd_i[0] - (int32_t)md;
                if (mi < 0) mi += FD_LEN[0];
                y0 = (fd_lp[0] += 0.45f * (fd0[mi] - fd_lp[0])) * fd_g[0];
                y1 = (fd_lp[1] += 0.45f * (fd1[fd_i[1]] - fd_lp[1])) * fd_g[1];
                y2 = (fd_lp[2] += 0.45f * (fd2[fd_i[2]] - fd_lp[2])) * fd_g[2];
                y3 = (fd_lp[3] += 0.45f * (fd3[fd_i[3]] - fd_lp[3])) * fd_g[3];
                s = x + DNZ - (y0 + y1 + y2 + y3) * 0.5f;
                fd0[fd_i[0]] = y0 + s; if (++fd_i[0] >= FD_LEN[0]) fd_i[0] = 0;
                fd1[fd_i[1]] = y1 + s; if (++fd_i[1] >= FD_LEN[1]) fd_i[1] = 0;
                fd2[fd_i[2]] = y2 + s; if (++fd_i[2] >= FD_LEN[2]) fd_i[2] = 0;
                fd3[fd_i[3]] = y3 + s; if (++fd_i[3] >= FD_LEN[3]) fd_i[3] = 0;
                ol = y0 + y2 * 0.7f - y1 * 0.3f;
                or_ = y1 + y3 * 0.7f - y2 * 0.3f;
            }
            sl += (ol - sl) * 0.4f;
            sr += (or_ - sr) * 0.4f;
            lo_[i] += sl * rg;
            ro_[i] += sr * rg;
        }
        rv_acc = acc; rv_ol = ol; rv_or = or_; rv_sl = sl; rv_sr = sr;
    }
    half ^= n & 1u;
    /* the tape: everything onto one track, off it again wavering (and stopping, and winding back); how far back it
     * reads is worked out once a block and glides there */
    {
        float want = sp_t != ~0u && sp_kind == S_DIANE ? 1.0f : D.tape;
        tp_mix += (want - tp_mix) * 0.0005f * (float)n;
        if (tp_mix > 0.002f) {
            const float mix = tp_mix, kl = 0.55f - 0.3f * mix, dr = 1.0f + mix * 0.6f, nz = 0.006f * mix, gn = tp_gain;
            float dl, di, hp = tp_hp, lp = tp_lp, lp2 = tp_lp2, *restrict tb = tp_buf;
            uint32_t w = tp_w;
            tp_wow = wrap1(tp_wow + 0.55f * ISR * (float)n);
            tp_flut = wrap1(tp_flut + 8.7f * ISR * (float)n);
            if ((w & 255u) < n) tp_dn = noise();
            tp_drift += (tp_dn - tp_drift) * 0.0004f * (float)n;
            dl = 320.0f + mix * (34.0f * fsin1(tp_wow) + 3.5f * fsin1(tp_flut) + 22.0f * tp_drift) + tp_extra;
            if (dl > (float)(TP_N - 4u)) dl = (float)(TP_N - 4u);
            if (tp_dl <= 0.0f) tp_dl = dl;
            di = (dl - tp_dl) * (n == BLK ? 1.0f / (float)BLK : 1.0f / (float)n);
            dl = tp_dl;
            for (i = 0; i < n; i++) {
                float l = lo_[i], r = ro_[i], y, f;
                uint32_t k;
                tb[w & (TP_N - 1u)] = clampf((l + r) * 0.5f, -2.0f, 2.0f);
                dl += di;
                k = (uint32_t)dl;
                f = dl - (float)k;
                y = tb[(w - k) & (TP_N - 1u)];
                y += (tb[(w - k - 1u) & (TP_N - 1u)] - y) * f;
                w++;
                hp += 0.03f * (y - hp);         /* a small speaker: no lows, no highs */
                y -= hp * mix;
                lp += kl * (y - lp);
                lp2 += kl * (lp - lp2);
                y = sat(lp2 * dr) * gn + noise() * nz;
                lo_[i] = l + (y - l) * mix;
                ro_[i] = r + (y - r) * mix;
            }
            tp_hp = hp; tp_lp = lp; tp_lp2 = lp2; tp_w = w; tp_dl = dl;
        } else tp_dl = 0.0f;
    }
    {
        float x0 = dc_x[0], x1 = dc_x[1], y0 = dc_y[0], y1 = dc_y[1];
        for (i = 0; i < n; i++) {
            float l = lo_[i], r = ro_[i];
            y0 = l - x0 + 0.9975f * y0; x0 = l;
            y1 = r - x1 + 0.9975f * y1; x1 = r;
            l = sat(y0 * 0.8f) * 30000.0f;
            r = sat(y1 * 0.8f) * 30000.0f;
            if (fabsf_(l) > peak) peak = fabsf_(l);
            out[2 * i] += (int32_t)l;
            out[2 * i + 1u] += (int32_t)r;
        }
        dc_x[0] = x0; dc_x[1] = x1; dc_y[0] = y0; dc_y[1] = y1;
    }
    sample_ctr += n;
    vis_peak = peak * (1.0f / 30000.0f);
    for (j = 0; j < NV; j++) {
        float ka = D.ks_mix > 0.0f ? clampf(vo[j].kpow * 6.0f, 0.0f, 1.0f) : 0.0f, va = room == R_ROAD ? 0.0f : vo[j].amp * vo[j].vel;
        vis_amp[j] = vo[j].stage ? (ka > va ? ka : va) : 0.0f;
        vis_note[j] = vo[j].key;
    }
    vis_pad = pad_sum * D.dream * 0.5f;
    if (vis_beat > 0.0f) vis_beat *= 0.9975f;
    if (vis_owl > 0.0f) vis_owl *= 0.9994f;
    vis_sp = sp_t != ~0u ? (float)sp_t / (float)SP_LEN[sp_kind] + 0.001f : 0.0f;
}
#ifdef DAMNFINE_PROFILE                         /* a build to measure with: render's share of the chip, on the screen */
static volatile uint32_t prof_now, prof_max;
#endif
/* denormals: a filter or an effect left ringing down to nothing sinks into numbers the FPU takes many cycles
 * over; once a block, what is that small becomes 0 (and DNZ keeps each feedback buffer just above them) */
FI float dnz(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }
static void flush_states(void)
{
    uint32_t i;
    tp_hp = dnz(tp_hp);
    tp_lp = dnz(tp_lp);
    tp_lp2 = dnz(tp_lp2);
    ec_ol = dnz(ec_ol);
    ec_or = dnz(ec_or);
    ec_sl = dnz(ec_sl);
    ec_sr = dnz(ec_sr);
    ec_lp = dnz(ec_lp);
    rv_acc = dnz(rv_acc);
    rv_ol = dnz(rv_ol);
    rv_or = dnz(rv_or);
    rv_sl = dnz(rv_sl);
    rv_sr = dnz(rv_sr);
    k_amp = dnz(k_amp);
    t_amp = dnz(t_amp);
    rm_amp = dnz(rm_amp);
    tk_amp = dnz(tk_amp);
    br_env = dnz(br_env);
    br_lp = dnz(br_lp);
    br_lp2 = dnz(br_lp2);
    rd_amp = dnz(rd_amp);
    rd_hp = dnz(rd_hp);
    hiss_lp = dnz(hiss_lp);
    buzz_lp = dnz(buzz_lp);
    for (i = 0; i < sizeof dc_x / sizeof(float); i++) ((float *)dc_x)[i] = dnz(((float *)dc_x)[i]);
    for (i = 0; i < sizeof dc_y / sizeof(float); i++) ((float *)dc_y)[i] = dnz(((float *)dc_y)[i]);
    for (i = 0; i < sizeof fd_lp / sizeof(float); i++) ((float *)fd_lp)[i] = dnz(((float *)fd_lp)[i]);
    bv.thump = dnz(bv.thump);
    bv.tl = dnz(bv.tl);
    bv.env = dnz(bv.env);
    k_pe = dnz(k_pe);
    t_pe = dnz(t_pe);
    sn_nz = dnz(sn_nz);
    air_gust = dnz(air_gust);
    tp_mix = dnz(tp_mix);
    crk = dnz(crk);
    mf_l.lp = dnz(mf_l.lp);
    mf_l.bp = dnz(mf_l.bp);
    mf_r.lp = dnz(mf_r.lp);
    mf_r.bp = dnz(mf_r.bp);
    pf_l.lp = dnz(pf_l.lp);
    pf_l.bp = dnz(pf_l.bp);
    pf_r.lp = dnz(pf_r.lp);
    pf_r.bp = dnz(pf_r.bp);
    sn_f.lp = dnz(sn_f.lp);
    sn_f.bp = dnz(sn_f.bp);
    sp_f.lp = dnz(sp_f.lp);
    sp_f.bp = dnz(sp_f.bp);
    vis_beat = dnz(vis_beat);
    vis_owl = dnz(vis_owl);
    for (i = 0; i < NV; i++) { vo[i].f1.lp = dnz(vo[i].f1.lp); vo[i].f1.bp = dnz(vo[i].f1.bp); vo[i].f2.lp = dnz(vo[i].f2.lp); vo[i].f2.bp = dnz(vo[i].f2.bp); vo[i].env2 = dnz(vo[i].env2); vo[i].scoop = dnz(vo[i].scoop); }
}

static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
#ifdef DAMNFINE_PROFILE
    uint32_t t0 = H->ticks();
#endif
    if (derived_rev != patch_rev) {
        derived_rev = patch_rev;
        derive();
    }
    events();
    while (pending_steps) { pending_steps--; on_step(); }
    flush_states();
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK);
#ifdef DAMNFINE_PROFILE
    {   /* ticks are 24 MHz: n frames have n / 44100 s */
        uint32_t pct = (H->ticks() - t0) * 100u / (n * 544u);
        prof_now = pct;
        if (pct > prof_max) prof_max = pct;
    }
#endif
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x31434644u                   /* "DFC1" */
#define BANK_MAGIC 0x42434644u                  /* "DFCB" */
static struct { uint32_t magic; uint8_t preset, oct, page, next; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save;
enum { PG_ROOM, PG_DREAM, PG_BASS, PG_MOTION, PG_FX, PG_BEAT, N_PAGES };
static const char *const ROOM_N[N_ROOM] = {"THE FALLS", "DIANE", "GREAT NORTHERN", "DOUBLE R", "CHERRY PIE",
    "ONE EYED JACK", "HIGH STAKES", "RED ROOM", "ROADHOUSE", "SLOW DANCE", "JUST YOU", "GHOSTWOOD", "THE LOG"};
static const char *const ROOM_S[N_ROOM] = {"FALLS", "DIANE", "NORTH", "DBL R", "PIE", "JACK", "STAKES", "RED RM",
    "ROAD", "STEEL", "JUST", "WOODS", "LOG"};
static const char *const SP_N[N_SCENE] = {"FALLS", "REWIND", "COFFEE", "ROULETTE", "LIGHTS", "SPRING", "DUET", "OWL"};
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[40];
    char *d = s;
    const char *a = "DAMN FINE ";
    while (*a) *d++ = *a++;
    a = P.name;
    while (*a && d < s + 39) *d++ = *a++;
    *d = 0;
    if (HB_HOST_HAS(H, sound_name)) H->sound_name(s);
}
static void load_preset(uint32_t i)
{
    set.preset = (uint8_t)i;
    P = i < N_PRESETS ? PRESETS[i] : bank.p[(i - N_PRESETS) % N_USER];
    P.name[15] = 0;
    set.p = P;
    show_name();
    touched();
}

/* ------------------------------------------------------------------------------------------------ colours, font */
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu
#define C_CREAM HB_RGB(244, 230, 200)
#define C_GREY HB_RGB(150, 140, 135)
#define C_DIM HB_RGB(46, 14, 14)
#define C_RED HB_RGB(214, 34, 30)
#define C_GOLD HB_RGB(236, 186, 96)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))   /* as blit() takes it */
static const uint16_t BAR_C[4] = {HB_RGB(214, 34, 30), HB_RGB(236, 186, 96), HB_RGB(244, 230, 200), HB_RGB(120, 160, 140)};
FI uint16_t dimc(uint16_t c, uint32_t q)      /* c at q/8 */
{
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    return (uint16_t)(((r * q >> 3) << 11) | ((g * q >> 3) << 5) | (b * q >> 3));
}
FI uint16_t mixc(uint16_t a, uint16_t b, uint32_t q)   /* a towards b by q/16 */
{
    uint32_t ar = (a >> 11) & 31u, ag = (a >> 5) & 63u, ab = a & 31u, br = (b >> 11) & 31u, bg = (b >> 5) & 63u, bb = b & 31u;
    if (q > 16u) q = 16u;
    ar = (ar * (16u - q) + br * q) >> 4; ag = (ag * (16u - q) + bg * q) >> 4; ab = (ab * (16u - q) + bb * q) >> 4;
    return (uint16_t)(ar << 11 | ag << 5 | ab);
}
static uint16_t rgbf(float r, float g, float b)
{
    return HB_RGB((uint32_t)clampf(r, 0.0f, 255.0f), (uint32_t)clampf(g, 0.0f, 255.0f), (uint32_t)clampf(b, 0.0f, 255.0f));
}
static uint16_t cream_at(uint32_t y, uint32_t h)  /* the titles: ivory at the top, warm at the foot */
{
    uint32_t q = y * 16u / (h ? h : 1u);
    return mixc(HB_RGB(255, 246, 224), HB_RGB(226, 176, 120), q);
}
static const uint8_t FONT[][5] = {             /* 5 x 7, a column a byte, the top row bit 0 */
    {0x00, 0x00, 0x00, 0x00, 0x00}, {0x7E, 0x11, 0x11, 0x11, 0x7E}, {0x7F, 0x49, 0x49, 0x49, 0x36},
    {0x3E, 0x41, 0x41, 0x41, 0x22}, {0x7F, 0x41, 0x41, 0x22, 0x1C}, {0x7F, 0x49, 0x49, 0x49, 0x41},
    {0x7F, 0x09, 0x09, 0x09, 0x01}, {0x3E, 0x41, 0x49, 0x49, 0x7A}, {0x7F, 0x08, 0x08, 0x08, 0x7F},
    {0x00, 0x41, 0x7F, 0x41, 0x00}, {0x20, 0x40, 0x41, 0x3F, 0x01}, {0x7F, 0x08, 0x14, 0x22, 0x41},
    {0x7F, 0x40, 0x40, 0x40, 0x40}, {0x7F, 0x02, 0x0C, 0x02, 0x7F}, {0x7F, 0x04, 0x08, 0x10, 0x7F},
    {0x3E, 0x41, 0x41, 0x41, 0x3E}, {0x7F, 0x09, 0x09, 0x09, 0x06}, {0x3E, 0x41, 0x51, 0x21, 0x5E},
    {0x7F, 0x09, 0x19, 0x29, 0x46}, {0x46, 0x49, 0x49, 0x49, 0x31}, {0x01, 0x01, 0x7F, 0x01, 0x01},
    {0x3F, 0x40, 0x40, 0x40, 0x3F}, {0x1F, 0x20, 0x40, 0x20, 0x1F}, {0x3F, 0x40, 0x38, 0x40, 0x3F},
    {0x63, 0x14, 0x08, 0x14, 0x63}, {0x07, 0x08, 0x70, 0x08, 0x07}, {0x61, 0x51, 0x49, 0x45, 0x43},
    {0x3E, 0x51, 0x49, 0x45, 0x3E}, {0x00, 0x42, 0x7F, 0x40, 0x00}, {0x42, 0x61, 0x51, 0x49, 0x46},
    {0x21, 0x41, 0x45, 0x4B, 0x31}, {0x18, 0x14, 0x12, 0x7F, 0x10}, {0x27, 0x45, 0x45, 0x45, 0x39},
    {0x3C, 0x4A, 0x49, 0x49, 0x30}, {0x01, 0x71, 0x09, 0x05, 0x03}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {0x06, 0x49, 0x49, 0x29, 0x1E},
    {0x08, 0x08, 0x08, 0x08, 0x08}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x7F, 0x3E, 0x1C, 0x08, 0x00},
    {0x1C, 0x3E, 0x3E, 0x3E, 0x1C},
};
static const uint8_t *glyph(char c)
{
    if (c >= 'A' && c <= 'Z') return FONT[c - 'A' + 1];
    if (c >= '0' && c <= '9') return FONT[c - '0' + 27];
    if (c == '-') return FONT[37];
    if (c == '.') return FONT[38];
    if (c == '>') return FONT[39];
    if (c == '*') return FONT[40];             /* a dot: the recording light */
    return FONT[0];
}
static uint32_t lit(const char *s, uint32_t len, int32_t col, int32_t row)
{
    if (col < 0 || row < 0 || row > 6 || (uint32_t)col >= len * 6u || col % 6 == 5) return 0;
    return glyph(s[col / 6])[col % 6] >> row & 1u;
}

/* ------------------------------------------------------------------------------------------------ the picture */
static uint16_t strip[240 * 16];               /* a strip of the screen, drawn here, then blit() */
FI uint32_t art_ix(int32_t x, int32_t y)
{
    uint8_t b;
    if (x < 0) x = 0;
    if (x >= ART_W) x = ART_W - 1;
    if (y < 0) y = 0;
    if (y >= ART_H) y = ART_H - 1;
    b = ART_PX[(uint32_t)(y * ART_W + x) >> 1];
    return (x & 1) ? b & 15u : (uint32_t)b >> 4;
}
FI uint32_t nib(const uint8_t *m, uint32_t w, int32_t x, int32_t y)
{
    uint8_t b = m[((uint32_t)y * w + (uint32_t)x) >> 1];
    return (x & 1) ? b & 15u : (uint32_t)b >> 4;
}
FI uint32_t is_red(uint32_t ix) { return ART_RED >> ix & 1u; }
/* what a frame of the room looks like, worked out once a frame: lut[colour][light 0..3] (the light of the notes,
 * the spotlight), the velvet's own pulse, the lamp's, the room's tint, the lights failing */
static uint16_t lut[16][4];
static uint8_t glow_x[240];                    /* the notes' light on the curtains, a column at a time, 0..3 */
static float cur_s[240];                       /* the draft in the curtains, a column at a time */
static struct { float bright, red, gold, sepia, tr, tg, tb, t; uint32_t room; } L;
static const float TINT[N_SCENE][4] = {        /* the scenes' light: r, g, b, and how much of the colour is left */
    {0.78f, 0.95f, 1.02f, 0.7f},               /* THE FALLS: dusk by the water, the colour washed out */
    {1.05f, 0.92f, 0.72f, 0.45f},              /* DIANE: an old photograph */
    {1.08f, 0.96f, 0.82f, 1.0f},               /* DOUBLE R: warm */
    {0.92f, 0.62f, 1.10f, 1.0f},               /* ONE EYED JACK: violet, smoky */
    {1.0f, 1.0f, 1.0f, 1.0f},                  /* the RED ROOM as it is */
    {0.72f, 0.72f, 1.18f, 1.0f},               /* ROADHOUSE: blue, a stage */
    {1.12f, 0.86f, 0.78f, 0.85f},              /* JUST YOU: a lamp in a living room, late */
    {0.55f, 0.85f, 0.62f, 0.8f},               /* GHOSTWOOD: the woods' green dark */
};
static void build_lut(void)
{
    uint32_t i, gl, ch;
    const float *tn = TINT[L.room < N_SCENE ? L.room : 0];
    for (i = 0; i < 16u; i++) {
        float c[3], k = is_red(i) ? L.red : (ART_GOLD >> i & 1u) ? L.gold : 1.0f, y;
        for (ch = 0; ch < 3u; ch++) c[ch] = (float)ART_RGB[i][ch] * k;
        y = c[0] * 0.3f + c[1] * 0.59f + c[2] * 0.11f;
        c[0] = (y + (c[0] - y) * tn[3]) * tn[0];
        c[1] = (y + (c[1] - y) * tn[3]) * tn[1];
        c[2] = (y + (c[2] - y) * tn[3]) * tn[2];
        for (gl = 0; gl < 4u; gl++) {
            float o[3], tg[3], q = (float)gl * (is_red(i) ? 0.12f : 0.08f);
            tg[0] = 255.0f; tg[1] = is_red(i) ? 90.0f : 240.0f; tg[2] = is_red(i) ? 70.0f : 215.0f;
            for (ch = 0; ch < 3u; ch++) o[ch] = (c[ch] + (tg[ch] * tn[ch] - c[ch]) * q) * L.bright;
            lut[i][gl] = rgbf(o[0], o[1], o[2]);
        }
    }
}
/* the notes' light: a pool on the curtains over each note that sounds, where it would sit on a keyboard */
static float gw[24];
static void glow_add(int32_t c, float v)
{
    static const float SPREAD[5] = {0.35f, 0.75f, 1.0f, 0.75f, 0.35f};
    int32_t k;
    for (k = 0; k < 5; k++) {
        int32_t i = c + k - 2;
        if (i >= 0 && i < 24 && gw[i] < v * SPREAD[k]) gw[i] = v * SPREAD[k];
    }
}
static void columns(float t, float draft)
{
    uint32_t j, x;
    for (j = 0; j < 24u; j++) gw[j] *= 0.78f;
    for (j = 0; j < NV; j++) {
        float a = vis_amp[j];
        if (a <= 0.02f) continue;
        glow_add(((int32_t)vis_note[j] - 36) * 24 / 48, a * 3.2f);
    }
    for (x = 0; x < 240u; x++) {
        float p = (float)x * (24.0f / 240.0f) - 0.5f, a, b, v, u = (float)x;
        int32_t i = ifloor(p);
        float f = p - (float)i;
        a = gw[i < 0 ? 0 : i > 23 ? 23 : i];
        b = gw[i + 1 < 0 ? 0 : i + 1 > 23 ? 23 : i + 1];
        v = a + (b - a) * f;
        glow_x[x] = (uint8_t)clampf(v, 0.0f, 3.0f);
        cur_s[x] = draft * (fsin1(wrapm(t * 0.13f + u * 0.0115f)) + 0.6f * fsin1(wrapm(t * 0.31f - u * 0.027f)));
    }
}
/* the room at art (ax, ay): the curtains moved by the draft (the velvet only, never the chairs), the floor rolled */
static int32_t floor_dx[ART_H];
FI uint32_t room_ix(int32_t ax, int32_t ay, int32_t sx, float rowa)
{
    uint32_t ix;
    if (ay >= FLOOR_Y) return art_ix(ax + floor_dx[ay < 0 ? 0 : ay >= ART_H ? ART_H - 1 : ay], ay);
    ix = art_ix(ax, ay);
    if (rowa > 0.0f && is_red(ix) &&
        !(ay >= CHAIR_Y && ((ax >= CHL_X0 && ax < CHL_X1) || (ax >= CHR_X0 && ax < CHR_X1) || (ax >= 160 && ax < 202)))) {
        uint32_t i2 = art_ix(ax + (int32_t)(rowa * cur_s[sx < 0 ? 0 : sx > 239 ? 239 : sx]), ay);
        if (is_red(i2)) ix = i2;
    }
    return ix;
}
static void floor_rows(float ph, float amp)
{
    int32_t y;
    for (y = 0; y < ART_H; y++) {
        float dp;
        if (y < FLOOR_Y) { floor_dx[y] = 0; continue; }
        dp = (float)(y - FLOOR_Y) * (1.0f / (float)(ART_H - FLOOR_Y));
        floor_dx[y] = (int32_t)(amp * dp * fsin1(wrapm(ph - dp * 1.1f)));
    }
}

/* the particles: the steam off the cup, the smoke; points into spt[] for the strips */
#define N_PUFF 40
#define N_SPTS 360
static struct { float x, y, vx, vy, life, age; } pf[N_PUFF];
static struct { int16_t x, y; uint16_t c; } spt[N_SPTS];
static uint32_t n_spt;
static void spt_add(int32_t x, int32_t y, uint16_t c)
{
    if (n_spt < N_SPTS) { spt[n_spt].x = (int16_t)x; spt[n_spt].y = (int16_t)y; spt[n_spt].c = c; n_spt++; }
}
static void puffs(float x0, float y0, float spread, float rate, uint16_t col, float t)
{
    uint32_t i;
    for (i = 0; i < N_PUFF; i++) {
        float a;
        int32_t px, py;
        if (pf[i].age >= pf[i].life) {
            if ((float)(urand() & 1023u) < rate * 1024.0f) {
                pf[i].x = x0 + (float)((int32_t)(urand() % 5u) - 2);
                pf[i].y = y0;
                pf[i].vx = (float)((int32_t)(urand() % 21u) - 10) * 0.01f * spread;
                pf[i].vy = -0.35f - (float)(urand() % 40u) * 0.008f;
                pf[i].life = 30.0f + (float)(urand() % 40u);
                pf[i].age = 0.0f;
            }
            continue;
        }
        pf[i].age += 1.0f;
        pf[i].x += pf[i].vx + 0.35f * fsin1(wrapm(t * 0.5f + pf[i].y * 0.05f + (float)i * 0.13f)) * spread;
        pf[i].y += pf[i].vy;
        pf[i].vy *= 0.985f;
        a = 1.0f - pf[i].age / pf[i].life;
        px = (int32_t)pf[i].x;
        py = (int32_t)pf[i].y;
        {
            uint32_t q = (uint32_t)(a * 7.0f) + 1u;
            uint16_t cc = dimc(col, q);
            spt_add(px, py, cc);
            if (spread > 1.2f && a < 0.8f) { spt_add(px + 1, py, dimc(col, q / 2u + 1u)); spt_add(px, py - 1, dimc(col, q / 2u + 1u)); }
        }
    }
}
static void spt_put(int32_t y0, int32_t rows, uint32_t blend)
{
    uint32_t i;
    for (i = 0; i < n_spt; i++) {
        int32_t y = spt[i].y - y0;
        if (y >= 0 && y < rows && spt[i].x >= 0 && spt[i].x < 240) {
            uint16_t *o = &strip[(uint32_t)y * 240u + (uint32_t)spt[i].x];
            *o = blend ? SW(mixc(SW(*o), spt[i].c, 10u)) : SW(spt[i].c);
        }
    }
}

/* the closed curtains of the intro: folds a column at a time (the virtual cloth's own columns, bunched as they part) */
static uint8_t fold[512];
static void folds(float t)
{
    uint32_t u;
    for (u = 0; u < 512u; u++) {
        float a = (float)u * (1.0f / 23.0f) + 0.9f * fsin1(wrapm((float)u * (1.0f / 97.0f) + 0.2f)) + 0.03f * fsin1(wrapm(t * 0.2f)), s;
        s = 0.5f + 0.5f * fsin1(wrapm(a));
        s = s * s * (3.0f - 2.0f * s);
        fold[u] = (uint8_t)(20.0f + 235.0f * s);
    }
}
FI uint16_t curtain_px(uint32_t u, int32_t y, float fade)
{
    float s = (float)fold[u & 511u] * (1.0f / 255.0f), ly = 1.0f - (float)y * (1.0f / 300.0f);
    float top = y < 50 ? 1.0f + (float)(50 - y) * 0.012f : 1.0f;
    float k = (0.12f + 0.88f * s) * ly * top * fade;
    return rgbf(200.0f * k + 30.0f * k * s * s, 18.0f * k + 10.0f * s * s * k, 16.0f * k);
}

/* the intro: a frame at time t (ms) */
#define T_PAD 300u                              /* the dream swells under the closed curtains */
#define T_OPEN 4200u                            /* the curtains part, the guitar starts */
#define T_PARTED (T_OPEN + 2600u)
#define SPL_LEN (T_OPEN + 7300u + 3400u)        /* two bars at 66 in 12/8, and the last chord ringing */
static uint32_t splash_on, splash_t0, splash_last;
static patch_t saved_p;
static struct { float fade, open, talpha, salpha, out; int32_t ox, ty; } F;
FI float ease_io(float t) { t = clampf(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
FI uint16_t title_px(uint16_t c, const uint8_t *m, int32_t mw, int32_t mh, int32_t u, int32_t v, uint16_t tc)
{
    uint32_t a;
    if (u >= 2 && v >= 2 && u - 2 < mw && v - 2 < mh && (a = nib(m, (uint32_t)mw, u - 2, v - 2)) != 0u)
        c = mixc(c, HB_RGB(20, 0, 0), a * 3u / 4u);
    if (u >= 0 && v >= 0 && u < mw && v < mh && (a = nib(m, (uint32_t)mw, u, v)) != 0u) c = mixc(c, tc, a + (a >> 3));
    return c;
}
static void splash_frame(uint32_t t)
{
    float ft = (float)t * 0.001f;
    F.fade = clampf((float)t / 1400.0f, 0.0f, 1.0f);
    F.open = ease_io(((float)t - (float)T_OPEN) / (float)(T_PARTED - T_OPEN));
    F.out = t > SPL_LEN - 700u ? (float)(SPL_LEN - t) / 700.0f : 1.0f;
    F.talpha = clampf(((float)t - 700.0f) / 1200.0f, 0.0f, 1.0f) * F.out;
    F.salpha = clampf(((float)t - 2100.0f) / 1000.0f, 0.0f, 1.0f) * F.out;
    F.ty = 70 - (int32_t)(38.0f * ease_io(((float)t - (float)T_PARTED) / 2500.0f));
    F.ox = 60 + (int32_t)(60.0f * ease_io(((float)t - (float)T_OPEN) / (float)(SPL_LEN - T_OPEN)));
    L.room = S_LODGE;
    L.bright = F.out * (0.85f + 0.15f * F.open);
    L.red = 0.95f + vis_beat * 0.12f + vis_pad * 0.1f;
    L.gold = 0.9f + vis_peak * 0.4f;
    L.t = ft;
    build_lut();
    columns(ft, 2.0f);
    floor_rows(ft * 0.35f, 2.0f + 6.0f * vis_beat);
    folds(ft);
}
static void splash_rows(uint32_t y0, uint32_t rows)
{
    uint32_t yy, x;
    int32_t gapw = (int32_t)(124.0f * F.open), lw = 120 - gapw, t1x = 120 - TTL1_W / 2, t2x = 120 - TTL2_W / 2, sx = 120 - TSUB_W / 2;
    int32_t t1y = F.ty - 20, t2y = F.ty + 8, sy = F.ty + 44;
    uint16_t sc = dimc(C_RED, (uint32_t)(F.salpha * 8.0f));
    for (yy = 0; yy < rows; yy++) {
        int32_t y = (int32_t)(y0 + yy), sway = (int32_t)(2.5f * fsin1(wrapm((float)y * 0.006f + L.t * 0.21f)));
        uint16_t *o = strip + yy * 240u;
        for (x = 0; x < 240u; x++) {
            int32_t xi = (int32_t)x + sway;
            uint16_t c;
            if (lw > 0 && xi < lw + 2) {        /* the left curtain, bunching as it goes */
                c = curtain_px((uint32_t)(xi < 0 ? 0 : xi) * 120u / (uint32_t)(lw + 2), y, F.fade);
                if (xi > lw - 4) c = dimc(c, 5u);
            } else if (lw > 0 && xi > 239 - lw - 2) {
                c = curtain_px(256u + (uint32_t)(239 - (xi > 239 ? 239 : xi)) * 120u / (uint32_t)(lw + 2), y, F.fade);
                if (xi < 239 - lw + 4) c = dimc(c, 5u);
            } else {                            /* the room behind them */
                int32_t ax = (int32_t)x + F.ox;
                c = lut[room_ix(ax, y, (int32_t)x, 4.0f)][y < FLOOR_Y ? glow_x[x] : 0];
            }
            o[x] = SW(c);
        }
    }
    for (yy = 0; yy < rows; yy++) {              /* the name over it all */
        int32_t y = (int32_t)(y0 + yy);
        uint16_t *o = strip + yy * 240u;
        uint32_t in1 = F.talpha > 0.0f && y >= t1y && y < t1y + TTL1_H + 3, in2 = F.talpha > 0.0f && y >= t2y && y < t2y + TTL2_H + 3;
        uint32_t ins = F.salpha > 0.0f && y >= sy && y < sy + TSUB_H + 3;
        uint16_t tc;
        if (!in1 && !in2 && !ins) continue;
        tc = dimc(cream_at((uint32_t)(in1 ? y - t1y : in2 ? y - t2y + TTL1_H : 0), TTL1_H + TTL2_H), (uint32_t)(F.talpha * 8.0f));
        for (x = 0; x < 240u; x++) {
            int32_t xi = (int32_t)x;
            uint16_t c = SW(o[x]);
            if (F.open > 0.05f) c = dimc(c, 6u);
            if (in1) c = title_px(c, TTL1, TTL1_W, TTL1_H, xi - t1x, y - t1y, tc);
            if (in2) c = title_px(c, TTL2, TTL2_W, TTL2_H, xi - t2x, y - t2y, tc);
            if (ins) c = title_px(c, TSUB, TSUB_W, TSUB_H, xi - sx, y - sy, mixc(sc, C_CREAM, 4u));
            o[x] = SW(c);
        }
    }
}
static void draw_splash(uint32_t t)
{
    uint32_t y;
    splash_frame(t);
    for (y = 0; y < 240u; y += 16u) {
        splash_rows(y, 16u);
        H->blit(0, (int32_t)y, 240, 16, strip);
    }
}
/* what the intro plays: the dream swelling on the first chord, then the ballad from the parting */
static void splash_sounds(uint32_t from, uint32_t to)
{
#define CUE(ms) (from < (ms) && to >= (ms))
    uint32_t i;
    if (CUE(T_PAD)) for (i = 0; i < 5u; i++) push(EV_PADON, INTRO_CH[0][i], 0);
    if (CUE(T_OPEN)) push(EV_INTRO, 0, 0);
#undef CUE
}

/* the room over the panel: all of it across at two thirds, from the lamp down to the near floor */
#define ST_Y 24
#define ST_H 116
#define ST_ART0 30                              /* the painting's row at the stage's top */
static char osd[24], osd2[12];
static uint32_t osd_len, osd2_len, tape_ctr, tape_ms;
static int32_t spot_x;
static float fog_x[240];
static void stage_rows(uint32_t y0, uint32_t rows)
{
    uint32_t yy, x;
    int32_t lsx = LAMP_X * 2 / 3, lsy = (LAMP_Y - ST_ART0) * 2 / 3;
    float lamp = clampf(0.25f + vis_peak * 0.9f + vis_pad * 0.5f, 0.0f, 1.0f) * L.bright;
    for (yy = 0; yy < rows; yy++) {
        int32_t sy = (int32_t)(y0 + yy), ay = ST_ART0 + sy * 3 / 2, tr = sy - 4, ly = sy - lsy;
        uint16_t *o = strip + yy * 240u;
        uint32_t text = tr >= -1 && tr < 16;
        float rowa = (ay < FLOOR_Y ? 1.0f + 2.0f * (float)ay / (float)FLOOR_Y : 0.0f) * (L.room == S_LODGE ? 2.0f : 1.0f);
        int32_t shw = 4 + sy * 26 / ST_H;       /* the spotlight's half width here */
        for (x = 0; x < 240u; x++) {
            int32_t xi = (int32_t)x, ax = xi * 3 / 2;
            uint32_t gl = ay < FLOOR_Y ? glow_x[x] : 0u;
            uint16_t c;
            if (L.room == S_ROAD && xi > spot_x - shw && xi < spot_x + shw) gl = gl < 2u ? 2u : gl;
            c = lut[room_ix(ax, ay, xi, rowa)][gl];
            if (ly > -22 && ly < 22 && xi > lsx - 24 && xi < lsx + 24) {   /* the lamp's halo */
                int32_t dx = xi - lsx, dd = dx * dx + ly * ly;
                if (dd < 484) c = mixc(c, rgbf(255.0f * L.tr, 214.0f * L.tg, 150.0f * L.tb), (uint32_t)(lamp * (float)(484 - dd) * (9.0f / 484.0f)));
            }
            if (L.room == S_WOODS && sy > 50) {  /* the fog, low on the floor */
                float q = fog_x[x] * (float)(sy - 50) * (1.0f / 66.0f);
                if (q > 0.05f) c = mixc(c, HB_RGB(70, 92, 84), (uint32_t)(q * 11.0f));
            }
            if (text) {                         /* the sound, cream with a shadow; the room's own mark on the right */
                int32_t tx = xi - 6, tx2 = xi - (234 - (int32_t)osd2_len * 6);
                if (tr >= 0 && lit(osd, osd_len, tx >> 1, tr >> 1)) c = C_CREAM;
                else if (tr >= 1 && tx >= 1 && lit(osd, osd_len, (tx - 1) >> 1, (tr - 1) >> 1)) c = C_BLACK;
                if (osd2_len && tr >= 0 && tr < 14 && lit(osd2, osd2_len, tx2, tr >> 1))
                    c = osd2[tx2 / 6 < 0 ? 0 : tx2 / 6] == '*' ? C_RED : C_CREAM;
            }
            o[x] = SW(c);
        }
    }
}
static void put_px(int32_t x, int32_t y, int32_t y0, int32_t rows, uint16_t c)
{
    int32_t yy = y - y0;
    if (yy >= 0 && yy < rows && x >= 0 && x < 240) strip[(uint32_t)yy * 240u + (uint32_t)x] = SW(c);
}
static void cup_rows(int32_t y0, int32_t rows)    /* DOUBLE R: a cup on the little table, and while it pours, the coffee */
{
    int32_t tx = TABLE_X * 2 / 3, ty = (TABLE_Y - ST_ART0) * 2 / 3, k;
    uint16_t w = dimc(HB_RGB(240, 236, 226), (uint32_t)(L.bright * 8.0f)), br = HB_RGB(70, 36, 18);
    for (k = -5; k <= 5; k++) put_px(tx + k, ty - 1, y0, rows, dimc(w, 6u));
    for (k = -3; k <= 3; k++) {
        int32_t j;
        for (j = 2; j <= 6; j++) put_px(tx + k, ty - j, y0, rows, k == -3 ? dimc(w, 6u) : w);
    }
    for (k = -2; k <= 2; k++) put_px(tx + k, ty - 6, y0, rows, br);
    put_px(tx + 4, ty - 5, y0, rows, w); put_px(tx + 5, ty - 4, y0, rows, w); put_px(tx + 4, ty - 3, y0, rows, w);
    if (vis_spkind == S_DINER && vis_sp > 0.0f && vis_sp < 0.72f)
        for (k = ty - 40; k < ty - 6; k++) put_px(tx + ((k & 7) == 0 ? 1 : 0), k, y0, rows, HB_RGB(96, 52, 26));
}
/* THE FALLS: water falling through the gap at the back of the curtains, mist where it lands; w, the event, widens it */
static void falls_rows(int32_t y0, int32_t rows, uint32_t now, float w)
{
    int32_t gx = GAP_X * 2 / 3, top = 21, bot = (CHAIR_Y - ST_ART0) * 2 / 3 + 6, x, y, hw;
    w = w > 0.0f ? (w < 0.3f ? w * 3.33f : w > 0.75f ? (1.0f - w) * 4.0f : 1.0f) : 0.0f;
    hw = 7 + (int32_t)(18.0f * w);
    for (y = y0 > top ? y0 : top; y < y0 + rows && y < bot; y++) {
        uint16_t *o = strip + (uint32_t)(y - y0) * 240u;
        int32_t fy = (y - top) * 16 / (bot - top), wy = hw * (9 + fy) / 25 + (bot - y < 6 ? (6 - (bot - y)) * 2 : 0);
        for (x = gx - wy; x <= gx + wy; x++) {
            uint32_t col = (uint32_t)(x + 64), sp = 4u + (hash32(col * 7u) & 3u), seg, q;
            int32_t ex = x - gx, edge = wy - (ex < 0 ? -ex : ex);
            if (x < 0 || x > 239) continue;
            seg = hash32(col * 131u + (((uint32_t)y + 8192u - (now * sp / 48u & 4095u)) >> 2)) & 15u;
            q = 2u + (seg > 8u ? (seg - 8u) * 2u : 0u);          /* the sheet of water, its bright threads falling */
            q = q * (uint32_t)(6 + fy) / 22u;                     /* thin at the lip, full where it falls */
            if (edge < 3) q = q * (uint32_t)(edge + 1) / 4u;
            if (bot - y < 6 && (hash32((uint32_t)(x * 977 + y * 131) + now / 70u) & 3u) == 0u) q = 13u;   /* the spray */
            if (q) o[x] = SW(mixc(SW(o[x]), HB_RGB(215, 236, 246), q > 14u ? 14u : q));
        }
    }
}
/* JUST YOU: motes of lamplight drifting about the room, more of them, and warmer, while the duet sings */
static void motes(float t, uint32_t duet)
{
    uint32_t i, n = duet ? 44u : 26u;
    for (i = 0; i < n; i++) {
        float u = (float)i * 0.618034f, x, y, b;
        uint16_t c;
        int32_t px, py;
        u -= (float)(int32_t)u;
        x = 14.0f + 212.0f * u + 12.0f * fsin1(wrapm(t * (0.05f + 0.01f * (float)(i & 3u)) + u));
        y = 104.0f - wrapm(t * (0.015f + 0.005f * (float)(i % 5u)) + u * 3.0f) * 84.0f;
        b = 0.55f + 0.45f * fsin1(wrapm(t * 0.35f + (float)i * 0.37f));
        c = rgbf(255.0f * b, (duet ? 205.0f : 180.0f) * b, (duet ? 140.0f : 110.0f) * b);
        px = (int32_t)x; py = (int32_t)y;
        spt_add(px, py, c);
        if (b > 0.6f) { spt_add(px + 1, py, c); spt_add(px, py + 1, c); spt_add(px + 1, py + 1, dimc(c, 6u)); }
    }
}
static void eyes_rows(int32_t y0, int32_t rows, float a)   /* GHOSTWOOD: two eyes in the gap in the curtains */
{
    int32_t gx = GAP_X * 2 / 3, gy = (GAP_Y - ST_ART0) * 2 / 3;
    uint16_t c = rgbf(255.0f * a, 210.0f * a, 60.0f * a);
    put_px(gx - 3, gy, y0, rows, c); put_px(gx - 2, gy, y0, rows, c);
    put_px(gx + 2, gy, y0, rows, c); put_px(gx + 3, gy, y0, rows, c);
    put_px(gx - 3, gy + 1, y0, rows, dimc(c, 4u)); put_px(gx + 3, gy + 1, y0, rows, dimc(c, 4u));
}
static char *put_u(char *p, uint32_t v);
static void draw_stage(void)
{
    uint32_t now = H->ms(), y;
    float ft = (float)now * 0.001f, strobe, eye = 0.0f;
    char *d = osd;
    const char *a;
    L.room = SCENE[P.room < N_ROOM ? P.room : 0];
    {
        const float *tn = TINT[L.room];
        L.tr = tn[0]; L.tg = tn[1]; L.tb = tn[2];
    }
    strobe = vis_flick;
    if (vis_spkind == S_LODGE && vis_sp > 0.0f) strobe = (hash32(now / 50u) & 1u) ? 0.9f : 0.1f;
    L.bright = clampf(1.0f - strobe * 0.8f, 0.12f, 1.0f);
    L.red = clampf(0.88f + vis_beat * 0.18f + vis_peak * 0.15f + vis_pad * 0.12f, 0.7f, 1.35f);
    L.gold = clampf(0.85f + vis_peak * 0.45f + (float)(hash32(now / 120u) & 7u) * 0.01f, 0.7f, 1.45f);
    L.t = ft;
    build_lut();
    columns(ft, 1.2f + vis_peak * 2.0f + (L.room == S_LODGE ? 1.0f : 0.0f));
    floor_rows(ft * 0.45f, 1.5f + 7.0f * vis_beat + 3.0f * vis_peak);
    spot_x = 120 + (int32_t)(78.0f * fsin1(wrapm(ft * 0.07f)));
    if (L.room == S_WOODS) {
        uint32_t x;
        for (x = 0; x < 240u; x++) {
            float u = (float)x;
            fog_x[x] = clampf(0.45f + 0.3f * fsin1(wrapm(u * 0.006f + ft * 0.04f)) + 0.25f * fsin1(wrapm(u * 0.017f - ft * 0.07f)), 0.0f, 1.0f);
        }
        eye = vis_owl > 0.05f ? vis_owl : ((now / 100u) % 90u < 8u && (now / 9000u) % 3u == 1u ? 0.7f : 0.0f);
    }
    n_spt = 0;
    if (L.room == S_DINER)
        puffs((float)(TABLE_X * 2 / 3), (float)((TABLE_Y - ST_ART0) * 2 / 3 - 8), 1.0f, 0.25f, HB_RGB(225, 222, 215), ft);
    else if (L.room == S_JACK)
        puffs((float)(CHR_X0 * 2 / 3 + 4), (float)((CHAIR_Y + 26 - ST_ART0) * 2 / 3), 2.2f, 0.5f + vis_peak, HB_RGB(170, 160, 200), ft);
    else if (L.room == S_JUST)
        motes(ft, vis_spkind == S_JUST && vis_sp > 0.0f);
    /* the sound's name; the room's own mark */
    if (set.preset >= N_PRESETS) *d++ = 'U';
    {
        uint32_t n = set.preset < N_PRESETS ? set.preset + 1u : set.preset - N_PRESETS + 1u;
        if (n >= 10u || set.preset < N_PRESETS) *d++ = (char)('0' + n / 10u);
        *d++ = (char)('0' + n % 10u);
    }
    *d++ = ' ';
    for (a = P.name; *a && d < osd + 17; ) *d++ = *a++;
    if (run && ((now / 500u) & 1u)) { *d++ = ' '; *d++ = '>'; }
    *d = 0;
    osd_len = (uint32_t)(d - osd);
    osd2_len = 0;
    if (L.room == S_DIANE && osd_len <= 14u) {  /* the tape counter, running while it hears something */
        if (vis_peak > 0.01f && now - tape_ms > 250u) { tape_ms = now; tape_ctr = (tape_ctr + 1u) % 10000u; }
        d = osd2;
        *d++ = (now / 600u) & 1u ? '*' : ' ';
        *d++ = ' ';
        *d++ = (char)('0' + tape_ctr / 1000u); *d++ = (char)('0' + tape_ctr / 100u % 10u);
        *d++ = (char)('0' + tape_ctr / 10u % 10u); *d++ = (char)('0' + tape_ctr % 10u);
        *d = 0;
        osd2_len = (uint32_t)(d - osd2);
    }
    for (y = 0; y < ST_H; y += 16u) {
        uint32_t rows = ST_H - y < 16u ? ST_H - y : 16u;
        stage_rows(y, rows);
        if (L.room == S_DINER) cup_rows((int32_t)y, (int32_t)rows);
        if (L.room == S_FALLS) falls_rows((int32_t)y, (int32_t)rows, now, vis_spkind == S_FALLS ? vis_sp : 0.0f);
        if (eye > 0.0f) eyes_rows((int32_t)y, (int32_t)rows, eye);
        spt_put((int32_t)y, (int32_t)rows, 1u);
        H->blit(0, ST_Y + (int32_t)y, 240, (int32_t)rows, strip);
    }
}

/* ------------------------------------------------------------------------------------------------ the panel's text */
typedef struct { const char *name; uint8_t off, lo, hi; const char *const *names; } prm_t;
static const char *const LINE_N[N_LINE] = {"WALK", "SLOW", "VAMP", "CREEP", "ROOTS", "PEDAL"};
static const char *const DRUM_N[N_DRUMS] = {"OFF", "DINER", "SNAPS", "GRIND", "BALLAD", "CLOCK", "HEART"};
static const char *const CHORD_N[N_CHORD] = {"OFF", "MIN9", "MAJ7", "MINMAJ7", "SUS2", "LYDIAN"};
#define F_(f) ((uint8_t)__builtin_offsetof(patch_t, f))
static const prm_t PRM[N_PAGES][4] = {
    {{"ROOM", F_(room), 0, N_ROOM - 1, ROOM_N}, {"TONE", F_(tone), 0, 100, 0}, {"ATTACK", F_(attack), 0, 100, 0}, {"RELEASE", F_(release), 0, 100, 0}},
    {{"DREAM", F_(dream), 0, 100, 0}, {"DRIFT", F_(drift), 0, 100, 0}, {"SHIMMER", F_(shimmer), 0, 100, 0}, {"SWELL", F_(swell), 0, 100, 0}},
    {{"BASS", F_(bass), 0, 100, 0}, {"LINE", F_(line), 0, N_LINE - 1, LINE_N}, {"TONE", F_(btone), 0, 100, 0}, {"DECAY", F_(bdecay), 0, 100, 0}},
    {{"TREMOLO", F_(trem), 0, 100, 0}, {"RATE", F_(rate), 0, 100, 0}, {"VIBRATO", F_(vibrato), 0, 100, 0}, {"FLICKER", F_(flicker), 0, 100, 0}},
    {{"REVERB", F_(reverb), 0, 100, 0}, {"ECHO", F_(echo), 0, 100, 0}, {"TAPE", F_(tape), 0, 100, 0}, {"AIR", F_(air), 0, 100, 0}},
    {{"TEMPO", F_(tempo), 50, 160, 0}, {"DRUMS", F_(drums), 0, N_DRUMS - 1, DRUM_N}, {"KIT", F_(kit), 0, 100, 0}, {"PICK", F_(pick), 0, 100, 0}},
};
#undef F_
static const char *const PAGE_N[N_PAGES] = {"ROOM", "DREAM", "BASS", "MOTION", "FX", "BEAT"};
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
static void hint_text(char *d)
{
    switch (set.page) {
    case PG_ROOM: put_s(d, "ALGO = TONE"); break;
    case PG_DREAM: put_s(d, "THE PAD UNDER IT"); break;
    case PG_BASS: put_s(d, "SELECT = LINE"); break;
    case PG_BEAT: put_s(d, "ARP CHORD REC HOLD"); break;
    default: put_s(put_s(d, "SCL = "), SP_N[SCENE[P.room < N_ROOM ? P.room : 0]]); break;
    }
}
static void value_text(char *d, const prm_t *q, uint32_t v)
{
    static const uint8_t OFFS[] = {__builtin_offsetof(patch_t, dream), __builtin_offsetof(patch_t, bass),
                                   __builtin_offsetof(patch_t, trem), __builtin_offsetof(patch_t, flicker),
                                   __builtin_offsetof(patch_t, echo), __builtin_offsetof(patch_t, tape),
                                   __builtin_offsetof(patch_t, air), __builtin_offsetof(patch_t, pick),
                                   __builtin_offsetof(patch_t, kit), __builtin_offsetof(patch_t, shimmer),
                                   __builtin_offsetof(patch_t, vibrato), __builtin_offsetof(patch_t, reverb)};
    uint32_t i;
    if (q->names) {
        const char *s = q->names[v > q->hi ? q->hi : v];
        if (q->names == ROOM_N && HB_HOST_HAS(H, text_w) && H->text_w(0, s) > 56) s = ROOM_S[v > q->hi ? q->hi : v];
        put_s(d, s);
        return;
    }
    for (i = 0; i < sizeof OFFS; i++) if (q->off == OFFS[i] && !v) { put_s(d, "OFF"); return; }
    put_u(d, v);
}
static uint32_t drawn_page = ~0u, drawn_vals[4], drawn_info = ~0u, drawn_step = ~0u, drawn_head = ~0u, t_frame, need_full;
static void draw_head(void)
{
    uint32_t y, x, part;
    int32_t x0 = (240 - THEAD_W) / 2;
    for (part = 0; part < 2u; part++) {         /* the name in ivory on black, a zigzag under it, in two strips */
        uint32_t rows = part ? 8u : 16u, base = part * 16u;
        for (y = 0; y < rows; y++)
            for (x = 0; x < 240u; x++) {
                int32_t ty = (int32_t)(base + y) - 3, tx = (int32_t)x - x0;
                uint16_t c = C_BLACK;
                if (ty >= 0 && ty < THEAD_H && tx >= 0 && tx < THEAD_W) {
                    uint32_t a = nib(THEAD, THEAD_W, tx, ty);
                    if (a) c = mixc(C_BLACK, cream_at((uint32_t)ty, THEAD_H), a + (a >> 3));
                }
                if (base + y >= 20u) {          /* the floor's zigzag, small */
                    uint32_t h = x & 7u, zz = h < 4u ? h : 7u - h;
                    c = ((base + y - 20u + zz) >> 1) & 1u ? C_CREAM : HB_RGB(20, 6, 6);
                }
                strip[y * 240u + x] = SW(c);
            }
        H->blit(0, (int32_t)base, 240, (int32_t)rows, strip);
    }
}
static void draw_params(void)
{
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        const prm_t *q = &PRM[set.page][k];
        int32_t x = 4 + (int32_t)k * 59, w;
        uint32_t v = ((const uint8_t *)&P)[q->off];
        char d[20];
        if (v == drawn_vals[k]) continue;
        drawn_vals[k] = v;
        value_text(d, q, v);
        H->fill(x, 170, 56, 48, C_BLACK);
        H->text(x, 171, 56, 0, q->name, C_GREY, 1);
        H->text(x, 189, 56, 0, d, C_CREAM, 1);
        w = (int32_t)((v > q->hi ? q->hi : v < q->lo ? q->lo : v) - q->lo) * 52 / (int32_t)(q->hi - q->lo);
        H->fill(x + 2, 210, 52, 4, C_DIM);
        H->fill(x + 2, 210, w, 4, BAR_C[k]);
    }
}
static void draw_floor(uint32_t s, uint32_t on)
{   /* the bar as a row of chevrons, the step that sounds lit ivory, the beats red */
    uint32_t i, n = D.barlen ? D.barlen : 16u, sp = 240u / n, bt = D.beat ? D.beat : 4u;
    H->fill(0, 140, 240, 12, C_BLACK);
    for (i = 0; i < n; i++) {
        int32_t cx = (int32_t)(i * sp + sp / 2u), k;
        uint16_t c = on && i == s ? C_CREAM : i % bt ? (on ? HB_RGB(110, 20, 18) : HB_RGB(50, 12, 12)) : (on ? C_RED : HB_RGB(80, 16, 14));
        for (k = 0; k < 5; k++) {
            H->fill(cx - 4 + k, 142 + k, 1, 3, c);
            H->fill(cx + 4 - k, 142 + k, 1, 3, c);
        }
    }
}
static void draw_info(void)
{
    char t[16], *p;
    uint32_t rm = P.room < N_ROOM ? P.room : 0;
    H->fill(0, 152, 240, 18, C_BLACK);
    p = put_u(t, P.tempo);
    put_s(p, " BPM");
    H->text(4, 153, 64, 0, t, run ? C_RED : C_GREY, 0);
    H->text(62, 153, 116, 0, ROOM_N[rm], C_GOLD, 1);
    H->text(176, 153, 60, 0, hold ? "HOLD" : P.chord ? CHORD_N[P.chord < N_CHORD ? P.chord : 0] : "", hold ? C_RED : C_CREAM, 2);
}
static void draw_foot(void)
{
    char h[24];
    hint_text(h);
    H->fill(0, 220, 240, 20, C_BLACK);
    H->text(4, 222, 90, 0, PAGE_N[set.page], C_RED, 0);
    H->text(80, 222, 156, 0, h, C_GREY, 2);
}
static uint8_t key_held[27];
static void leds(void)
{
    static const uint8_t PAGE_BTN[N_PAGES] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ};
    uint32_t i, base = 53u + 12u * set.oct - 24u;
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ, HB_BTN_PLAY,
                                   HB_BTN_REC, HB_BTN_ARP, HB_BTN_SAVE, HB_BTN_SEL, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = b == PAGE_BTN[set.page] || (b == HB_BTN_PLAY && run) || (b == HB_BTN_REC && hold) ||
                                   (b == HB_BTN_ARP && P.chord) || (b == HB_BTN_SEL && (vis_sp > 0.0f || vis_beat > 0.4f));
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) {
        uint32_t n = base + i, on = 0, j;
        if (key_held[i] != HB_NO_NOTE) on = 1;
        for (j = 0; j < NV && !on; j++) if (vis_amp[j] > 0.02f && vis_note[j] == n) on = 1;
        H->led(HB_LED_KEY(i), on ? 2u : 0u);
    }
}
static void end_splash(void);
static void draw(uint32_t full)
{
    uint32_t now = H->ms(), info;
    hb_key0(H, (int32_t)(53u + 12u * set.oct) - 24);
    if (splash_on) {
        uint32_t t = now - splash_t0;
        if (t < SPL_LEN && HB_HOST_HAS(H, blit)) {
            if (now - t_frame >= 40u || full) {
                t_frame = now;
                splash_sounds(splash_last, t);
                splash_last = t;
                draw_splash(t);
                leds();
            }
            return;
        }
        end_splash();
    }
    if (need_full) { need_full = 0; full = 1; }
    if (full) { H->fill(0, 0, 240, 240, C_BLACK); drawn_head = drawn_page = drawn_info = drawn_step = ~0u; t_frame = 0; }
    if (drawn_head == ~0u) { drawn_head = 0; draw_head(); }
    if (drawn_page != set.page || (drawn_info >> 24 & 15u) != P.room) {
        uint32_t k;
        drawn_page = set.page;
        for (k = 0; k < 4u; k++) drawn_vals[k] = ~0u;
        H->fill(0, 170, 240, 50, C_BLACK);
        draw_foot();
    }
    draw_params();
    info = P.tempo | (uint32_t)P.drums << 8 | run << 12 | hold << 13 | (uint32_t)P.chord << 16 | (uint32_t)P.room << 24;
    if (info != drawn_info) { drawn_info = info; draw_info(); draw_foot(); drawn_step = ~0u; }
    if ((vis_step | run << 5 | D.barlen << 6) != drawn_step) { drawn_step = vis_step | run << 5 | D.barlen << 6; draw_floor(vis_step, run); }
    if (now - t_frame >= 45u) {
        t_frame = now;
        if (HB_HOST_HAS(H, blit)) draw_stage();
        leds();
#ifdef DAMNFINE_PROFILE
        {
            char pt[24], *pp = put_s(pt, "CPU ");
            pp = put_u(pp, prof_now);
            pp = put_s(pp, " MAX ");
            put_u(pp, prof_max);
            H->text(4, 100, 150, 0, pt, C_WHITE, 0);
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

/* ------------------------------------------------------------------------------------------------ the panel */
static void end_splash(void)
{
    if (!splash_on) return;
    splash_on = 0;
    need_full = 1;
    push(EV_ALLOFF, 0, 0);
    push(EV_RUN, 0, 0);
    P = saved_p;                                /* the intro played its own sound: back to the one kept */
    patch_rev++;
    show_name();
}
static void edit(uint32_t k, int32_t arg)
{
    const prm_t *q = &PRM[set.page][k];
    uint8_t *b = (uint8_t *)&P;
    int32_t v;
    if (q->hi - q->lo <= 12) arg = arg > 0 ? 1 : arg < 0 ? -1 : 0;
    v = (int32_t)b[q->off] + arg;
    b[q->off] = (uint8_t)(v < q->lo ? q->lo : v > q->hi ? q->hi : v);
    if (q->off == __builtin_offsetof(patch_t, room)) push(EV_ALLOFF, 0, 0);   /* another room: its voices anew */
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
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: end_splash(); key_down(id, (uint32_t)arg); return;
    case HB_EV_KEY_UP: key_up(id); return;
    case HB_EV_BTN_DOWN:
        if (splash_on) { end_splash(); return; }
        switch (id) {
        case HB_BTN_EDIT: set.page = PG_ROOM; break;
        case HB_BTN_GLO: set.page = PG_DREAM; break;
        case HB_BTN_ENV: set.page = PG_BASS; break;
        case HB_BTN_LFO: set.page = PG_MOTION; break;
        case HB_BTN_FX: set.page = PG_FX; break;
        case HB_BTN_SEQ: set.page = PG_BEAT; break;
        case HB_BTN_PLAY: push(EV_RUN, !run, 0); break;
        case HB_BTN_REC: push(EV_HOLD, !latch, 0); break;
        case HB_BTN_ARP: P.chord = (uint8_t)((P.chord + 1u) % N_CHORD); break;
        case HB_BTN_SEL: push(EV_SPECIAL, 0, 0); return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "damnfine: saved" : "damnfine: save failed");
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
            v = v < 0 ? 0 : v > N_PRESETS + N_USER - 1 ? N_PRESETS + N_USER - 1 : v;
            if ((uint32_t)v != set.preset) { push(EV_ALLOFF, 0, 0); load_preset((uint32_t)v); }
            return;
        }
        case HB_ENC_ALGORITHM: {               /* the tone, swept */
            int32_t v = (int32_t)P.tone + arg;
            P.tone = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
            set.page = PG_ROOM;
            touched();
            return;
        }
        case HB_ENC_SELECT: {
            int32_t v = (int32_t)P.line + (arg > 0 ? 1 : -1);
            P.line = (uint8_t)(v < 0 ? 0 : v > N_LINE - 1 ? N_LINE - 1 : v);
            set.page = PG_BASS;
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
static void midi(uint32_t st_, uint32_t d1, uint32_t d2)
{
    switch (st_ & 0xF0u) {
    case 0x90: if (d2) end_splash(); push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = ((float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f)); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) { end_splash(); push(EV_ALLOFF, 0, 0); load_preset(d1); } break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (1.0f / 127.0f) * 0.5f; break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 74: set_cc(__builtin_offsetof(patch_t, tone), d2, 100u); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:
        if (st_ == 0xF8u) { clk_cnt++; clk_seen = sample_ctr ? sample_ctr : 1u; if (clk_cnt % (D.beat == 3u ? 8u : 6u) == 0u) pending_steps++; }
        else if (st_ == 0xFAu) {
            clk_seen = sample_ctr ? sample_ctr : 1u;   /* the clock leads from here: no step of our own before its first tick */
            run = 1; step = D.barlen - 1u; bar = ~0u; clk_cnt = 23u; pending_steps = 0;   /* step 0 on the first clock after Start */
        }
        else if (st_ == 0xFBu) { clk_seen = sample_ctr ? sample_ctr : 1u; run = 1; }
        else if (st_ == 0xFCu) run = 0;
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { if (vel) end_splash(); push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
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
    if (p->chord >= N_CHORD) p->chord = 0;
    p->name[sizeof p->name - 1u] = 0;
}
/* SAVE from a factory sound: the first USER slot still as it came (its factory copy), then each in turn */
static uint32_t save_slot(void)
{
    uint32_t i, k;
    for (i = 0; i < N_USER; i++) {
        if (set.next >> (2u + i) & 1u) continue;   /* saved into: taken, even with a factory sound as it is */
        const uint8_t *a = (const uint8_t *)&bank.p[i], *b = (const uint8_t *)&PRESETS[i * 3u];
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
    ring_set(&sn_r, 2650.0f, 0.004f);
    ring_set(&rm_a, 1720.0f, 0.018f);
    ring_set(&rm_b, 470.0f, 0.03f);
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) bank.p[i] = PRESETS[i * 3u];
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.page = PG_ROOM;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.page >= N_PAGES) set.page = PG_ROOM;
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    saved_p = set.p;
    saved_p.name[15] = 0;
    if (saved_p.chord >= N_CHORD) saved_p.chord = 0;
    if (saved_p.room >= N_ROOM) saved_p.room = 0;
    P = INTRO_P;                                /* the intro plays a sound of its own */
    derive();
    derived_rev = patch_rev;
    step = D.barlen - 1u;
    run = 0; hold = latch = ped = 0; n_held = 0; n_phys = 0; dirty = 0;
    splash_on = HB_HOST_HAS(H, blit) ? 1u : 0u;
    if (!splash_on) { P = saved_p; patch_rev++; }
    splash_t0 = H->ms();
    splash_last = 0;
    show_name();
    H->log("damnfine: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "DAMN FINE CUP OF SYNTHS", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
