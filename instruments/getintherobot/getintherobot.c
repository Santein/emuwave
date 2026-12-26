/* SPDX-License-Identifier: GPL-3.0-only */
/* GET IN THE ROBOT, SHINJI: a giant-robot synthesizer for fm1-dock, made for Emuwave.
 *
 * It is about getting a scared kid into a giant robot, so one dial runs it all: SYNC, how in tune the pilot is with
 * the machine.
 *   0-30   HESITANT  the robot barely answers. The pilot's own sound (a CELLO, a PIANO or a MUSIC BOX), slow and
 *                    alone; some keys misfire, and the servos stall instead of a note
 *   30-70  SYNCED    it comes alive: two saws through a filter with a brass bite, a servo whine spinning up under
 *                    each note, hydraulics hissing when you let go, the march beat
 *   70-100 BERSERK   it gets away from you: overdrive, a roar of noise in every voice, a screaming hard-synced
 *                    oscillator, notes that overshoot their pitch and keep going after you let go, a pounding beat
 * The keys play the synth; ARP turns them into the SFX board, nine sounds three keys each (low, middle, high):
 * BOARD (the capsule slides in, fluid fills the cockpit, contact), POWER (a sweep up, the restraints let go), SIREN,
 * BEEPS, STEP (a building-shaking footstep), SHIELD (a glassy ring-modulated chord), SERVO, ROAR, LAUNCH.
 * PLAY runs the beat (AUTO follows the sync: a heartbeat, a march, a stomp, berserk) and, with a BATTERY set, a
 * countdown: the clock ticks faster as it runs out, and at zero the machine winds down and dies until PLAY
 * recharges it.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          play (or the SFX board); OCT- / OCT+ the octave
 *   EDIT SYNC     SYNC, TONE, PILOT, RESO                          SELECT turns SYNC, ALGORITHM turns TONE, any page
 *   GLO MACHINE   BRASS, SERVO, HYDRAULIC, DETUNE
 *   ENV MOTION    ATTACK, RELEASE, VIBRATO, GLIDE (0: poly, more: one voice gliding)
 *   LFO BERSERK   DRIVE, ROAR, SCREAM, OVERSHOOT
 *   FX HANGAR     SPACE, MIX, SFX (the board's level), VOLUME
 *   SEQ BEAT      BEAT, TEMPO, LEVEL, BATTERY
 *   PLAY the beat (and recharges a dead battery); REC: HOLD; ARP: KEYS / SFX; SCL: get in (the boarding sequence)
 *   PRESETS       twelve, then USER 1-4; SAVE: the sound into a USER slot
 * MIDI: notes, the pitch wheel, aftertouch (it syncs harder), CC 1 sync, CC 74 tone, CC 71 reso, CC 64 hold, CC 7
 * volume, PC the sound; start / continue / stop and the clock (F8) run the beat.
 *
 * The screen: a cockpit display. The sync ratio in big digits, a ring of segments filling with it, the power bar, a
 * heartbeat trace that races as the sync climbs; hazard stripes on alert, a hexagon shield, red and glitching when
 * berserk. It opens on the boarding sequence: the hatch, the fluid rising, the sync counting up, then GET IN, THE
 * ROBOT, SHINJI decoded letter by letter, as the cockpit computer reads them out.
 *
 * Nothing from any show or song is in it: the sounds, the beats and the pictures are its own.
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "getintherobot_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define NV 5
#define NFX 3
#define BLK 16
#define PI 3.14159265f
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f                               /* in each feedback loop: never down into denormals */

/* ------------------------------------------------------------------------------------------------ the patch */
enum { PL_CELLO, PL_PIANO, PL_MUSICBOX, N_PILOT };
enum { SP_OFF, SP_COCKPIT, SP_HANGAR, SP_CITY, N_SPACE };
enum { BT_AUTO, BT_HEART, BT_MARCH, BT_STOMP, BT_BERSERK, N_BEAT };
enum { BA_OFF, BA_1, BA_3, BA_5, N_BATT };
enum { FX_BOARD, FX_POWER, FX_SIREN, FX_BEEPS, FX_STEP, FX_SHIELD, FX_SERVO, FX_ROAR, FX_LAUNCH, N_FXT };
typedef struct {
    uint8_t sync, tone, pilot, reso;
    uint8_t brass, servo, hydro, detune;
    uint8_t attack, release, vibrato, glide;
    uint8_t drive, roar, scream, overshoot;
    uint8_t space, mix, sfx, volume;
    uint8_t beat, tempo, level, battery;
    char name[13];
} patch_t;
#define N_PRESETS 12
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* syn ton pilot        rso  brs srv hyd det  atk rel vib gli  drv roa scr ovs  space        mix sfx vol  beat        bpm lvl batt */
    {50, 55, PL_CELLO,    30,  60, 45, 40, 35,  50, 50, 40, 0,   30, 30, 30, 30,  SP_HANGAR,  30, 80, 80,  BT_AUTO,    96, 70, BA_OFF, "GET IN"},
    {8,  40, PL_CELLO,    20,  40, 30, 30, 25,  55, 60, 55, 0,   20, 20, 20, 20,  SP_COCKPIT, 35, 80, 80,  BT_HEART,   64, 60, BA_OFF, "I CAN'T"},
    {30, 50, PL_PIANO,    25,  50, 40, 35, 30,  50, 55, 30, 0,   25, 25, 25, 25,  SP_HANGAR,  35, 80, 80,  BT_AUTO,    72, 60, BA_OFF, "CONTACT"},
    {62, 60, PL_CELLO,    35,  85, 40, 50, 40,  45, 45, 30, 0,   35, 25, 25, 25,  SP_HANGAR,  30, 80, 80,  BT_MARCH,  104, 80, BA_OFF, "MARCH ON"},
    {48, 45, PL_CELLO,    45,  55, 95, 90, 30,  50, 50, 30, 0,   30, 25, 20, 20,  SP_HANGAR,  45, 80, 80,  BT_STOMP,   90, 70, BA_OFF, "HANGAR BAY"},
    {15, 70, PL_MUSICBOX, 15,  40, 25, 20, 20,  50, 52, 20, 0,   10, 10, 10, 10,  SP_COCKPIT, 40, 80, 80,  BT_HEART,   58, 45, BA_OFF, "MUSIC BOX"},
    {80, 68, PL_CELLO,    40,  80, 60, 50, 45,  40, 50, 30, 0,   45, 40, 45, 40,  SP_HANGAR,  30, 80, 80,  BT_STOMP,  112, 80, BA_OFF, "FULL SYNC"},
    {97, 72, PL_CELLO,    55,  90, 60, 70, 55,  40, 50, 30, 0,   85, 80, 85, 80,  SP_CITY,    30, 80, 75,  BT_BERSERK, 140, 85, BA_OFF, "BERSERK"},
    {65, 58, PL_CELLO,    35,  75, 50, 50, 40,  45, 50, 30, 0,   40, 35, 35, 35,  SP_HANGAR,  30, 80, 80,  BT_AUTO,   108, 75, BA_1,   "LAST MINUTE"},
    {55, 50, PL_PIANO,    70,  60, 40, 40, 60,  50, 50, 45, 0,   30, 30, 50, 30,  SP_CITY,    40, 80, 80,  BT_AUTO,    96, 70, BA_OFF, "SHIELD WALL"},
    {0,  35, PL_PIANO,    15,  30, 20, 20, 20,  50, 65, 25, 0,   10, 10, 10, 10,  SP_COCKPIT, 40, 80, 80,  BT_HEART,   52, 50, BA_OFF, "ALONE"},
    {72, 62, PL_CELLO,    40,  80, 70, 60, 45,  45, 50, 35, 40,  50, 45, 40, 50,  SP_CITY,    35, 80, 80,  BT_STOMP,  100, 80, BA_3,   "CITY ALERT"},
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
FI float lerp(float a, float b, float k) { return a + (b - a) * k; }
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
FI float wrap1(float t) { return t >= 1.0f ? t - (float)(int32_t)t : t; }
FI float frac1(float t) { return t - (float)(int32_t)t + (t < 0.0f ? 1.0f : 0.0f); }
FI float em1(float x)                          /* 1 - e^-x. By its series when x is small: fexp2 is 0.08 % off just under 0,
                                                 * which made every time over 30 ms come out as 30 ms */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float kb_of_s(float sec)                     /* a one-pole's coefficient, for a step a block long */
{
    if (sec < 0.0001f) return 1.0f;
    return em1((float)BLK / (sec * SR));
}
FI float k_of_s(float sec)
{
    if (sec < 0.0001f) return 1.0f;
    return em1(1.0f / (sec * SR));
}
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
FI float blep(float t, float dt)                /* the polyBLEP at a saw's wrap */
{
    if (t < dt) { t /= dt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) / dt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
static uint32_t seed = 0x5A1C3u;
FI uint32_t rnd(void) { seed = seed * 1664525u + 1013904223u; return seed; }
FI float noise(void) { return (float)(int32_t)rnd() * (1.0f / 2147483648.0f); }   /* -1 .. 1 */
FI float unoise(void) { return (float)(rnd() >> 8) * (1.0f / 16777216.0f); }      /* 0 .. 1 */

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
typedef struct {
    float pa, pb, pc, inc_a, inc_b, inc_c;
    float note, target, t, vel, aft, over, vib_ph;
    float env, amp, damp, fenv, lp, bp, g, q;
    float sv_ph, sv_f, sv_to, sv_a;             /* the servo whine */
    float pw, mb, roar;                         /* pilot weight, music box share, roar */
    uint32_t age, spawn;
    uint8_t stage, key, misfire, decaying;      /* stage: 0 off, 1 held, 2 let go */
} voice_t;
static voice_t vo[NV];
static uint32_t age_ctr;

static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float sync, tone, q, brass, servo, hydro, det, att, rel, vib, kglide;
    float drive, drive_n, roar, scream, over, mix, sfx, vol, level, step_inc;
    uint32_t pilot, space, beat, batt, mono;
} D;
static float es, es_sm;                         /* the sync the sound has: the dial, the wheel, smoothed */
static float sb;                                /* how berserk: 0 below 70 */

enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_PRESS, EV_FX, EV_FXOFF, EV_RECHARGE, EV_TICK };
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
static float step_ph, bend_wheel, wheel, chvol = 1.0f;
static uint32_t clk_cnt, clk_seen, pending_steps, sample_ctr;

/* the battery: 1 full, 0 dead; wind: 0 alive .. 1 wound down */
static volatile float batt = 1.0f, wind;
static volatile uint32_t dead;
static float tick_ph, tick_amp;

/* the beat: a kick (or a footstep), a snare, a tom, a hat */
static float k_ph, k_f, k_f0, k_amp, k_clank, c_ph1, c_ph2, sn_amp, sn_ph, sn_bp, sn_lp, tm_ph, tm_f, tm_amp, ht_amp, ht_hp, ht_x;
/* hydraulics */
static float hy_amp, hy_lp, hy_x;

/* the SFX board */
typedef struct {
    float t, p, ph1, ph2, ph3, ph4, f, a, lp, bp, gate, len;
    uint32_t n;
    uint8_t type, on, held;
} fx_t;
static fx_t fx[NFX];

/* the space: four combs and an allpass a side, at half the rate */
#define RB 4096u
#define AB 1024u
static float cb[4][RB], ab[2][AB], cl[4], rv_in, rv_pl, rv_pr;
static uint32_t cw, aw, rv_half, rv_len[4];
static float rv_fb, rv_damp;
static float dc_xl, dc_yl, dc_xr, dc_yr;

/* what the screen shows, from render */
static volatile float vis_amp[NV], vis_peak, vis_beat, vis_es, vis_fx[N_FXT], vis_fxt[N_FXT], vis_clank;
static volatile uint8_t vis_note[NV], vis_misfire;
static volatile uint32_t vis_step, vis_beats;

/* ------------------------------------------------------------------------------------------------ deriving */
static const uint16_t SPACE_LEN[N_SPACE][4] = {
    {300, 340, 380, 420}, {311, 353, 397, 433}, {1291, 1453, 1627, 1789}, {2203, 2557, 2909, 3299},
};
static const float SPACE_FB[N_SPACE] = {0.0f, 0.62f, 0.86f, 0.91f};
static const float SPACE_DAMP[N_SPACE] = {0.5f, 0.75f, 0.45f, 0.30f};
static void derive(void)
{
    const patch_t *p = &P;
    uint32_t mono = p->glide > 0u, i;
    D.sync = (float)p->sync * 0.01f;
    D.tone = (float)p->tone;
    D.q = 1.8f - (float)p->reso * 0.0155f;
    D.brass = (float)p->brass * 0.01f;
    D.servo = (float)p->servo * 0.01f;
    D.hydro = (float)p->hydro * 0.01f;
    D.det = (float)p->detune * 0.00012f;
    D.att = fexp2(((float)p->attack - 50.0f) * 0.06f);       /* x0.125 .. x8 on the sync's own attack */
    D.rel = fexp2(((float)p->release - 50.0f) * 0.06f);
    D.vib = (float)p->vibrato * 0.01f;
    D.kglide = mono ? kb_of_s(0.004f * fexp2((float)p->glide * 0.075f)) : 1.0f;
    D.drive = (float)p->drive * 0.01f;
    D.roar = (float)p->roar * 0.01f;
    D.scream = (float)p->scream * 0.01f;
    D.over = (float)p->overshoot * 0.01f;
    D.mix = (float)p->mix * 0.01f;
    D.sfx = (float)p->sfx * 0.01f;
    D.vol = (float)p->volume * 0.0125f;
    D.level = (float)p->level * 0.01f;
    D.step_inc = (float)(p->tempo < 40u ? 40u : p->tempo) * 4.0f / 60.0f * ISR;
    D.pilot = p->pilot < N_PILOT ? p->pilot : PL_CELLO;
    D.space = p->space < N_SPACE ? p->space : SP_HANGAR;
    D.beat = p->beat < N_BEAT ? p->beat : BT_AUTO;
    D.batt = p->battery < N_BATT ? p->battery : BA_OFF;
    for (i = 0; i < 4u; i++) rv_len[i] = SPACE_LEN[D.space][i];
    rv_fb = SPACE_FB[D.space];
    rv_damp = SPACE_DAMP[D.space];
    if (mono != D.mono) {
        for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 2;
        n_mono = 0;
    }
    D.mono = mono;
}

/* ------------------------------------------------------------------------------------------------ the voices */
static void v_start(voice_t *v, uint32_t note, uint32_t vel, uint32_t legato)
{
    float hesitant;
    v->key = (uint8_t)note;
    v->target = (float)note;
    if (legato) return;
    if (!v->stage || !D.mono) v->note = (float)note;
    v->vel = 0.35f + 0.65f * (float)vel * (1.0f / 127.0f);
    v->aft = 0.0f;
    v->age = ++age_ctr;
    v->stage = 1;
    v->t = 0.0f;
    v->fenv = 1.0f;
    v->decaying = 0;
    v->spawn++;
    /* the berserk overshoot: the note lands past where it should, up or down, and comes back */
    v->over = sb * D.over * (rnd() & 1u ? 7.0f : -5.0f) * (0.5f + unoise());
    /* hesitant: some keys misfire, and the servos stall instead */
    hesitant = clampf((0.3f - es) * (1.0f / 0.3f), 0.0f, 1.0f);
    v->misfire = dead || unoise() < hesitant * 0.5f;
    if (v->misfire) vis_misfire = 8;
    /* the servo: spins up from below, settles a fifth and an octave over the note */
    v->sv_ph = 0.0f;
    v->sv_f = note_hz((float)note) * 0.5f;
    v->sv_to = note_hz((float)note) * 3.0f;
    v->sv_a = v->misfire ? 0.35f : D.servo * (0.15f + 0.6f * clampf(es * 1.5f, 0.0f, 1.0f)) * 0.45f;
    if (v->misfire) { v->sv_f = v->sv_to * 0.7f; v->sv_to = v->sv_f * 0.25f; }
    if (dead) v->sv_a = 0.08f;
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
static void hiss(float a) { if (a > hy_amp) hy_amp = a; }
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
        else if (vo[0].stage == 1u) { vo[0].stage = 2; hiss(D.hydro * vo[0].env * clampf(es * 2.0f, 0.2f, 1.0f)); }
        return;
    }
    for (i = 0; i < NV; i++)
        if (vo[i].key == note && vo[i].stage == 1u) {
            vo[i].stage = 2;
            if (!vo[i].misfire) hiss(D.hydro * vo[i].env * clampf(es * 2.0f, 0.2f, 1.0f));
        }
}
static void all_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 2;
    n_mono = 0;
    latched[0] = latched[1] = latched[2] = latched[3] = 0;
}
FI uint32_t phys_has(uint32_t n) { return phys[n >> 5] >> (n & 31u) & 1u; }

/* ------------------------------------------------------------------------------------------------ the SFX board */
static const float FX_LEN[N_FXT] = {3.0f, 2.1f, 0.0f, 0.0f, 1.6f, 0.0f, 0.0f, 0.0f, 2.8f};   /* 0: while held */
static const float FX_VAR[3] = {0.78f, 1.0f, 1.3f};
static void fx_start(uint32_t type, uint32_t var)
{
    uint32_t i, best = 0;
    float bt = -1.0f;
    fx_t *f;
    for (i = 0; i < NFX; i++) if (fx[i].on && fx[i].type == type && fx[i].held) { best = i; bt = 1e9f; break; }
    if (bt < 0.0f) {
        for (i = 0; i < NFX; i++) if (!fx[i].on) { best = i; bt = 1e9f; break; }
        if (bt < 0.0f) for (i = 0; i < NFX; i++) if (fx[i].t > bt) { bt = fx[i].t; best = i; }
    }
    f = &fx[best];
    f->type = (uint8_t)type;
    f->p = FX_VAR[var < 3u ? var : 1u];
    f->t = 0.0f;
    f->ph1 = f->ph2 = f->ph3 = f->ph4 = 0.0f;
    f->f = 0.0f;
    f->a = 0.0f;
    f->lp = f->bp = 0.0f;
    f->gate = 1.0f;
    f->len = FX_LEN[type];
    f->n = 0;
    f->on = 1;
    f->held = FX_LEN[type] == 0.0f;
}
static void fx_stop(uint32_t type)
{
    uint32_t i;
    for (i = 0; i < NFX; i++) if (fx[i].on && fx[i].type == type) fx[i].held = 0;
}
FI float bump(float t, float t0, float k)       /* a hit at t0 that decays at k per second (e^-k t) */
{
    float u = t - t0;
    return u < 0.0f ? 0.0f : fexp2(-1.442695f * k * u);
}
FI float sq1(float ph) { return ph < 0.5f ? 1.0f : -1.0f; }
/* one sample of one SFX voice; sets f->on = 0 when it is done */
static float fx_sample(fx_t *f)
{
    float t = f->t, p = f->p * (1.0f - 0.6f * wind), y = 0.0f, nz = noise(), g;
    f->t = t + ISR;
    switch (f->type) {
    case FX_BOARD: {
        /* 0-0.6 the capsule slides in; 0.62 it locks; 0.7-2.1 the fluid fills it, bubbling; 2.1-3 contact */
        if (t < 0.62f) {
            float c = 0.30f - t * 0.4f;         /* the slide: noise closing down, a low grind */
            f->lp += c * (nz - f->lp);
            f->ph1 = wrap1(f->ph1 + 38.0f * p * ISR);
            y += f->lp * 0.9f * (t * 3.0f < 1.0f ? t * 3.0f : 1.0f) + fsin1(f->ph1) * 0.35f;
        }
        g = bump(t, 0.62f, 18.0f);              /* the lock: a thud and a clank */
        if (g > 0.001f) {
            f->ph2 = wrap1(f->ph2 + (60.0f + 80.0f * g) * p * ISR);
            f->ph3 = wrap1(f->ph3 + 517.0f * p * ISR);
            y += fsin1(f->ph2) * g * 1.1f + fsin1(f->ph3) * bump(t, 0.62f, 30.0f) * 0.4f + nz * bump(t, 0.62f, 60.0f) * 0.5f;
        }
        if (t > 0.7f && t < 2.3f) {             /* the fluid: a pour rising, bubbles */
            float u = (t - 0.7f) * (1.0f / 1.6f), a = u < 0.15f ? u * 6.6f : u > 0.85f ? (1.0f - u) * 6.6f : 1.0f;
            float c = 0.02f + u * 0.10f;
            f->bp += c * (nz - f->bp);
            y += f->bp * a * 1.4f;
            if (f->a < 0.002f && unoise() < 0.0016f) { f->a = 0.6f; f->f = (250.0f + unoise() * 500.0f) * p; }
            if (f->a > 0.002f) {
                f->ph4 = wrap1(f->ph4 + f->f * ISR);
                f->f *= 1.00012f;
                y += fsin1(f->ph4) * f->a * 0.4f;
                f->a *= 0.9988f;
            }
        }
        if (t > 2.1f) {                         /* contact: a tone rising, two beeps */
            float u = t - 2.1f;
            float hz = u < 0.45f ? 220.0f * fexp2(u * 4.4f) : 0.0f;
            if (hz > 0.0f) {
                f->ph1 = wrap1(f->ph1 + hz * p * ISR);
                y += fsin1(f->ph1) * 0.35f * (u * 8.0f < 1.0f ? u * 8.0f : 1.0f);
            } else if ((u > 0.5f && u < 0.6f) || (u > 0.68f && u < 0.78f)) {
                f->ph1 = wrap1(f->ph1 + 1760.0f * p * ISR);
                y += fsin1(f->ph1) * 0.3f;
            }
        }
        break;
    }
    case FX_POWER: {
        /* a saw sweeping up out of a closed filter, then the restraints let go: clunk */
        if (t < 1.6f) {
            float u = t * (1.0f / 1.6f), hz = 30.0f * fexp2(u * 3.6f) * p, s, c;
            f->ph1 = wrap1(f->ph1 + hz * ISR);
            f->ph2 = wrap1(f->ph2 + hz * 1.007f * ISR);
            s = (f->ph1 + f->ph2) - 1.0f;
            c = 0.01f + u * u * 0.3f;
            f->lp += c * (s - f->lp);
            y += f->lp * (0.2f + 0.8f * u) * (u > 0.95f ? (1.0f - u) * 20.0f : 1.0f);
        }
        g = bump(t, 1.6f, 9.0f);
        if (g > 0.001f) {
            f->ph3 = wrap1(f->ph3 + (48.0f + 90.0f * g * g) * ISR);
            f->ph4 = wrap1(f->ph4 + 731.0f * p * ISR);
            y += fsin1(f->ph3) * g * 1.2f + fsin1(f->ph4 + 0.3f * fsin1(f->ph3)) * bump(t, 1.6f, 22.0f) * 0.45f
                 + nz * bump(t, 1.6f, 45.0f) * 0.6f;
        }
        break;
    }
    case FX_SIREN: {
        /* a two-tone klaxon */
        float hz = (frac1(t * 1.1f) < 0.5f ? 784.0f : 587.0f) * p, s;
        f->ph1 = wrap1(f->ph1 + hz * ISR);
        f->ph2 = wrap1(f->ph2 + hz * 2.003f * ISR);
        s = sq1(f->ph1) * 0.6f + (f->ph2 * 2.0f - 1.0f) * 0.4f;
        f->lp += 0.25f * (s - f->lp);
        y = f->lp * 0.55f * (t * 20.0f < 1.0f ? t * 20.0f : 1.0f);
        break;
    }
    case FX_BEEPS: {
        /* the command room: three beeps, again and again */
        float u = frac1(t * 1.6f) * 0.625f;
        uint32_t b = (uint32_t)(u * 10.0f);
        if (b < 5u && !(b & 1u)) {
            float hz = (b == 2u ? 1568.0f : 1319.0f) * p;
            f->ph1 = wrap1(f->ph1 + hz * ISR);
            y = fsin1(f->ph1) * 0.3f;
        }
        break;
    }
    case FX_STEP: {
        /* a footstep that shakes the building: the thud, the clank of the foot, the ground rumbling */
        g = bump(t, 0.0f, 3.2f);
        f->ph1 = wrap1(f->ph1 + (36.0f + 110.0f * bump(t, 0.0f, 14.0f)) * p * ISR);
        y = fsin1(f->ph1) * g * 1.4f;
        f->ph2 = wrap1(f->ph2 + 263.0f * p * ISR);
        f->ph3 = wrap1(f->ph3 + 419.0f * p * ISR);
        y += (fsin1(f->ph2) + fsin1(wrap1(f->ph3 + 0.4f * fsin1(f->ph2)))) * bump(t, 0.0f, 11.0f) * 0.30f;
        f->lp += 0.012f * (nz - f->lp);
        y += f->lp * bump(t, 0.0f, 2.2f) * 3.0f;
        y += nz * bump(t, 0.0f, 80.0f) * 0.5f;
        break;
    }
    case FX_SHIELD: {
        /* a glassy chord, ring-modulated, shimmering */
        float tr = 0.65f + 0.35f * fsin1(frac1(t * 9.0f));
        f->ph1 = wrap1(f->ph1 + 523.25f * p * ISR);
        f->ph2 = wrap1(f->ph2 + 784.0f * p * ISR);
        f->ph3 = wrap1(f->ph3 + 1174.7f * p * ISR);
        f->ph4 = wrap1(f->ph4 + 1371.0f * p * ISR);
        y = (fsin1(f->ph1) + fsin1(f->ph2) * 0.8f + fsin1(f->ph3) * 0.6f) * (0.55f + 0.45f * fsin1(f->ph4)) * tr * 0.25f;
        y *= t * 6.0f < 1.0f ? t * 6.0f : 1.0f;
        break;
    }
    case FX_SERVO: {
        /* a servo winding up, a motor buzzing under it */
        float hz = 300.0f + 1500.0f * (1.0f - fexp2(-t * 6.0f));
        f->ph1 = wrap1(f->ph1 + hz * p * ISR);
        f->ph2 = wrap1(f->ph2 + 62.0f * p * ISR);
        y = fsin1(f->ph1) * 0.22f + sq1(f->ph1) * 0.05f + (f->ph2 * 2.0f - 1.0f) * 0.12f;
        y *= t * 15.0f < 1.0f ? t * 15.0f : 1.0f;
        break;
    }
    case FX_ROAR: {
        /* the machine roars: noise through a moving formant over a growl, overdriven */
        float c = clampf((380.0f + 420.0f * fsin1(frac1(t * 0.7f)) * 0.5f + 300.0f) * p * 2.0f * PI * ISR, 0.0f, 0.8f);
        float s, hz = (82.0f - 20.0f * clampf(t * 0.5f, 0.0f, 1.0f)) * p;
        f->ph1 = wrap1(f->ph1 + hz * ISR);
        f->ph2 = wrap1(f->ph2 + hz * 1.51f * ISR);
        s = nz * 0.9f + (f->ph1 * 2.0f - 1.0f) * 0.7f + (f->ph2 * 2.0f - 1.0f) * 0.4f;
        f->lp += c * f->bp;
        f->bp += c * (s - f->lp - 0.35f * f->bp);
        y = sat(f->bp * 1.6f) * 0.8f * (t * 4.0f < 1.0f ? t * 4.0f : 1.0f);
        break;
    }
    case FX_LAUNCH: {
        /* the catapult: a lock released, a whoosh rising past you, the rumble */
        float u = t * (1.0f / 2.8f), a = u < 0.45f ? u * 2.2f : 1.0f - (u - 0.45f) * 1.82f;
        float c = clampf((150.0f + 4500.0f * u * u) * p * 2.0f * PI * ISR, 0.0f, 0.85f);
        f->lp += c * f->bp;
        f->bp += c * (nz - f->lp - 0.6f * f->bp);
        y = f->bp * a * 0.9f;
        f->ph1 = wrap1(f->ph1 + (42.0f + 30.0f * u) * p * ISR);
        y += fsin1(f->ph1) * a * 0.4f;
        g = bump(t, 0.0f, 25.0f);
        f->ph2 = wrap1(f->ph2 + 643.0f * p * ISR);
        y += fsin1(f->ph2) * g * 0.5f + nz * g * 0.4f;
        break;
    }
    default: break;
    }
    /* the end: a one-shot runs its length, a held one fades once it is let go */
    if (f->len > 0.0f) { if (t > f->len) f->on = 0; }
    else if (!f->held) {
        f->gate *= f->type == FX_SHIELD ? 0.99992f : 0.9996f;
        if (f->gate < 0.002f) f->on = 0;
    }
    return y * f->gate;
}

/* ------------------------------------------------------------------------------------------------ the beat */
/* kick, snare, tom, hat: bit s = step s */
static const uint16_t BEATS[N_BEAT][4] = {
    {0, 0, 0, 0},
    {0x1111, 0x0000, 0x2222, 0x0000},           /* HEART: lub (the kick), dub (soft, a 16th later) */
    {0x0101, 0xF010, 0x0400, 0x4444},           /* MARCH: a roll into the bar */
    {0x0101, 0x1010, 0x5000, 0x4444},           /* STOMP: the footsteps */
    {0x4D49, 0x1010, 0xA000, 0xFFFF},           /* BERSERK */
};
static uint32_t beat_now(void)
{
    if (D.beat != BT_AUTO) return D.beat;
    return es < 0.3f ? BT_HEART : es < 0.62f ? BT_MARCH : es < 0.84f ? BT_STOMP : BT_BERSERK;
}
static void kick(float f0, float amp, float clank)
{
    k_ph = 0.0f; k_f0 = f0; k_f = f0 * 3.0f; k_amp = amp; k_clank = clank;
    vis_beat = amp;
    vis_clank = clank;
    vis_beats++;
}
static void on_step(void)
{
    uint32_t s = (step + 1u) & 15u, b;
    step = s;
    vis_step = s;
    if (!run || dead) return;
    /* the clock of the battery ticks with the beat: every beat, then every 8th, then every 16th */
    if (D.batt != BA_OFF) {
        uint32_t every = batt > 0.2f ? 4u : batt > 0.07f ? 2u : 1u;
        if (s % every == 0u) { tick_ph = 0.0f; tick_amp = batt > 0.2f ? 0.25f : 0.5f; }
    }
    b = beat_now();
    if (BEATS[b][0] >> s & 1u) {
        if (b == BT_HEART) kick(55.0f, 0.75f, 0.0f);
        else if (b == BT_STOMP) kick(42.0f, 1.0f, 1.0f);
        else if (b == BT_BERSERK) kick(48.0f, 1.0f, 0.6f);
        else kick(52.0f, 0.9f, 0.2f);
    }
    if (BEATS[b][2] >> s & 1u) {
        if (b == BT_HEART) kick(62.0f, 0.45f, 0.0f);
        else { tm_ph = 0.0f; tm_f = b == BT_MARCH ? 98.0f : (s & 2u) ? 82.0f : 110.0f; tm_amp = 0.9f; }
    }
    if (BEATS[b][1] >> s & 1u) {
        sn_amp = b == BT_MARCH && s >= 12u && s != 12u ? 0.35f + 0.15f * (float)(s - 12u) : 1.0f;
        sn_ph = 0.0f;
    }
    if (BEATS[b][3] >> s & 1u) ht_amp = (s & 2u) ? 0.5f : 0.8f;
}
static float drums(void)
{
    float s = 0.0f;
    if (k_amp > 0.0005f) {
        float x;
        k_ph = wrap1(k_ph + k_f * ISR);
        k_f += (k_f0 - k_f) * 0.0016f;
        x = fsin1(k_ph);
        s += x * k_amp * 1.3f;
        if (k_clank > 0.0f) {                   /* the foot's metal */
            c_ph1 = wrap1(c_ph1 + 287.0f * ISR);
            c_ph2 = wrap1(c_ph2 + 459.0f * ISR + 0.002f * x);
            s += (fsin1(c_ph1) + fsin1(c_ph2)) * k_amp * k_amp * k_amp * k_clank * 0.25f;
        }
        k_amp *= k_f0 < 50.0f ? 0.99988f : 0.99975f;
    }
    if (sn_amp > 0.0005f) {
        float x = noise();
        sn_ph = wrap1(sn_ph + 185.0f * ISR);
        sn_bp += 0.35f * (x - sn_lp - 0.6f * sn_bp);
        sn_lp += 0.35f * sn_bp;
        s += (sn_bp * 0.8f + fsin1(sn_ph) * 0.35f * sn_amp) * sn_amp;
        sn_amp *= 0.99935f;
    }
    if (tm_amp > 0.0005f) {                     /* a timpani-ish tom */
        tm_ph = wrap1(tm_ph + tm_f * ISR);
        tm_f *= 0.99999f;
        s += fsin1(tm_ph) * tm_amp * 0.8f;
        tm_amp *= 0.99978f;
    }
    if (ht_amp > 0.0005f) {
        float x = noise(), h = x - ht_x;
        ht_x = x;
        ht_hp += 0.6f * (h - ht_hp);
        s += ht_hp * ht_amp * 0.3f;
        ht_amp *= 0.9975f;
    }
    return s * D.level * (1.0f - wind);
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
            if (hold && !ped && !(phys[0] | phys[1] | phys[2] | phys[3])) {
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
        case EV_RUN:
            run = a;
            if (a) { step = 15u; step_ph = 0.999f; }
            break;
        case EV_FX: if (!dead || a == FX_POWER) fx_start(a, b); break;
        case EV_FXOFF: fx_stop(a); break;
        case EV_TICK: tick_ph = 0.0f; tick_amp = 0.2f + (float)a * 0.004f; break;
        case EV_RECHARGE:
            dead = 0; wind = 0.0f; batt = 1.0f;
            fx_start(FX_POWER, 1);
            break;
        case EV_ALLOFF:
            all_off();
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            for (i = 0; i < NFX; i++) fx[i].held = 0;
            break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
static const float PILOT_ATT[N_PILOT] = {0.32f, 0.003f, 0.002f};
static const float PILOT_DEC[N_PILOT] = {9.0f, 2.2f, 1.3f};     /* how long the pilot's note takes to die held */
static const float PILOT_REL[N_PILOT] = {0.45f, 0.35f, 0.9f};
static const float PILOT_SUS[N_PILOT] = {0.85f, 0.02f, 0.02f};
static void voice_block(voice_t *v)
{
    float semis, hz, fc, att, rel, target, k, vib, vd, dec;
    v->t += (float)BLK * ISR;
    v->note += (v->target - v->note) * D.kglide;
    /* the pilot's weight: all of it below 15, none above 45 */
    v->pw = clampf((0.45f - es) * (1.0f / 0.3f), 0.0f, 1.0f);
    v->mb = D.pilot == PL_MUSICBOX ? v->pw : 0.0f;
    v->roar = sb * D.roar;
    /* the vibrato: late and gentle when hesitant, wide and wild when berserk */
    v->vib_ph = frac1(v->vib_ph + (float)BLK * ISR * (5.2f + 2.5f * sb + noise() * 3.0f * sb));
    vd = D.vib * (0.18f * clampf(v->t * 2.0f - 0.4f, 0.0f, 1.0f) * (1.0f - v->mb) + 0.6f * sb);
    vib = vd * fsin1(v->vib_ph);
    v->over *= 1.0f - kb_of_s(0.09f + 0.25f * (1.0f - sb));
    semis = v->note + vib + v->over + bend_wheel + v->aft * 0.6f * sb - 24.0f * wind * wind;
    hz = note_hz(semis);
    v->inc_a = clampf(hz * ISR, 0.0f, 0.45f);
    v->inc_b = v->inc_a * (1.0f + D.det * (0.4f + es * 1.6f) * (1.0f - v->pw * 0.7f));
    if (sb > 0.0f && D.scream > 0.0f)           /* the scream: B hard-synced to A, its ratio riding the filter env */
        v->inc_b = v->inc_a * (1.0f + sb * D.scream * (1.5f + 3.5f * v->fenv + v->aft * 2.0f));
    v->inc_c = v->inc_a * 4.02f;                /* the music box's bell partial */
    /* the envelope: the pilot's attack and decay give way to the machine's */
    att = lerp(PILOT_ATT[D.pilot], lerp(0.014f, 0.002f, sb), 1.0f - v->pw) * D.att;
    dec = lerp(PILOT_DEC[D.pilot], 30.0f, 1.0f - v->pw);
    rel = lerp(PILOT_REL[D.pilot], 0.3f, 1.0f - v->pw) * D.rel + sb * 0.6f;
    if (v->misfire) {
        target = 0.0f;
        if (v->stage == 1u && v->t > 0.35f) v->stage = 2;
    } else if (v->stage == 1u) {
        if (!v->decaying && v->env > 0.97f) v->decaying = 1;
        target = v->decaying ? lerp(PILOT_SUS[D.pilot], 0.82f, 1.0f - v->pw) : 1.0f;
    } else target = 0.0f;
    if (v->stage == 1u && !v->misfire) {
        if (!v->decaying) k = kb_of_s(att);
        else k = kb_of_s(dec * 0.4f);
    } else k = kb_of_s(rel);
    v->env += (target - v->env) * k;
    if (v->stage == 2u && v->env < 0.0008f && v->sv_a < 0.001f) { v->stage = 0; v->env = 0.0f; }
    /* the filter: TONE, the brass bite on the attack, opening with the sync */
    v->fenv *= 1.0f - kb_of_s(lerp(0.12f, 0.35f, sb));
    fc = 70.0f * fexp2(D.tone * 0.065f) * (0.55f + 0.9f * es);
    fc *= 1.0f + D.brass * v->fenv * (0.5f + 5.0f * (1.0f - v->pw)) * (0.6f + 0.4f * v->vel);
    fc *= 0.7f + 0.3f * clampf(hz * (1.0f / 260.0f), 0.3f, 3.0f);
    fc *= 1.0f + v->mb * 8.0f;
    fc *= 1.0f - 0.85f * wind;
    v->g = clampf(2.0f * PI * fc * ISR, 0.0f, 0.88f);
    v->q = D.q;
    /* the servo: slides to its pitch, fades to a whisper while held */
    v->sv_f += (v->sv_to * (1.0f - 0.5f * wind) - v->sv_f) * kb_of_s(v->misfire ? 0.12f : 0.08f);
    v->sv_a *= 1.0f - kb_of_s(v->misfire ? 0.12f : v->stage == 1u ? 0.5f : 0.08f);
    if (v->stage == 1u && !v->misfire && v->sv_a < D.servo * 0.025f * es) v->sv_a = D.servo * 0.025f * es;
    /* the amplitude, ramped across the block */
    target = v->env * v->vel * (1.0f + v->aft * 0.3f);
    v->damp = (target - v->amp) * (1.0f / (float)BLK);
}
static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j;
    float peak = 0.0f;
    float pilot_saw = D.pilot == PL_CELLO ? 1.0f : 0.8f;
    float drive = 1.0f + D.drive * (0.6f + 5.0f * sb) + sb * 2.0f, drive_n = 1.0f / sat(clampf(drive * 0.5f, 0.0f, 1.4f)) * 0.5f;
    for (j = 0; j < NV; j++) if (vo[j].stage) voice_block(&vo[j]);
    for (i = 0; i < n; i++) {
        float s = 0.0f, l, r, d, x, y;
        for (j = 0; j < NV; j++) {
            voice_t *v = &vo[j];
            float a, b, m, hp;
            if (!v->stage) continue;
            v->amp += v->damp;
            /* the servo whine (and the stall of a misfire) */
            if (v->sv_a > 0.001f) {
                v->sv_ph = wrap1(v->sv_ph + v->sv_f * ISR);
                s += fsin1(v->sv_ph) * v->sv_a * 0.25f;
            }
            if (v->misfire) continue;
            /* A: a band-limited saw; B: its detuned twin, or hard-synced to it (the scream) */
            v->pa += v->inc_a;
            if (v->pa >= 1.0f) {
                v->pa -= 1.0f;
                if (sb > 0.0f && D.scream > 0.0f) v->pb = v->pa * (v->inc_b / v->inc_a);
            }
            v->pb += v->inc_b;
            if (v->pb >= 1.0f) v->pb -= (float)(int32_t)v->pb;
            a = 2.0f * v->pa - 1.0f - blep(v->pa, v->inc_a);
            b = 2.0f * v->pb - 1.0f - (sb > 0.0f && D.scream > 0.0f ? 0.0f : blep(v->pb, v->inc_b));
            m = a * (pilot_saw * v->pw + 0.55f * (1.0f - v->pw)) + b * 0.55f * (1.0f - v->pw * 0.85f);
            if (v->mb > 0.0f) {                 /* the music box: a sine and its bell */
                v->pc = wrap1(v->pc + v->inc_c);
                m = m * (1.0f - v->mb) + (fsin1(v->pa) + fsin1(v->pc) * 0.35f * v->amp) * v->mb;
            }
            if (v->roar > 0.0f) m += noise() * v->roar * (0.6f + v->fenv);
            hp = m - v->lp - v->q * v->bp;
            v->bp += v->g * hp;
            v->lp += v->g * v->bp;
            s += (v->lp + v->bp * 0.15f * sb) * v->amp;
        }
        s *= 0.34f;
        /* the hydraulics: a hiss when a held note lets go */
        if (hy_amp > 0.0005f) {
            float z = noise(), h = z - hy_x;
            hy_x = z;
            hy_lp += 0.5f * (h - hy_lp);
            s += hy_lp * hy_amp * 0.35f;
            hy_amp *= 0.99982f;
        }
        /* BERSERK drives it all */
        if (drive > 1.05f) s = sat(s * drive) * drive_n * 1.4f;
        s *= 1.0f - wind;
        /* the beat, the clock, the SFX */
        s += drums();
        if (tick_amp > 0.0005f) {
            tick_ph = wrap1(tick_ph + 2400.0f * ISR);
            s += fsin1(tick_ph) * tick_amp * 0.4f;
            tick_amp *= 0.996f;
        }
        y = 0.0f;
        for (j = 0; j < NFX; j++) if (fx[j].on) y += fx_sample(&fx[j]);
        s += y * D.sfx;
        /* the space, at half the rate */
        rv_in += s;
        if (rv_half ^= 1u) {
            l = rv_pl; r = rv_pr;
        } else if (D.space != SP_OFF && D.mix > 0.0f) {
            float in = rv_in * 0.12f, yy[4], al, ar, z;
            uint32_t c;
            for (c = 0; c < 4u; c++) {
                yy[c] = cb[c][(cw - rv_len[c]) & (RB - 1u)];
                cl[c] += rv_damp * (yy[c] - cl[c]);
                cb[c][cw & (RB - 1u)] = in + cl[c] * rv_fb + DNZ;
            }
            cw++;
            al = yy[0] + yy[2];
            ar = yy[1] + yy[3];
            z = ab[0][(aw - 347u) & (AB - 1u)];
            ab[0][aw & (AB - 1u)] = al + z * 0.5f;
            al = z - al * 0.5f;
            z = ab[1][(aw - 461u) & (AB - 1u)];
            ab[1][aw & (AB - 1u)] = ar + z * 0.5f;
            ar = z - ar * 0.5f;
            aw++;
            l = rv_pl = al; r = rv_pr = ar;
            rv_in = 0.0f;
        } else { l = r = rv_pl = rv_pr = 0.0f; rv_in = 0.0f; }
        l = s + l * D.mix;
        r = s + r * D.mix;
        d = l - dc_xl + 0.9975f * dc_yl; dc_xl = l; dc_yl = d; l = d;
        d = r - dc_xr + 0.9975f * dc_yr; dc_xr = r; dc_yr = d; r = d;
        x = chvol * D.vol;
        l = sat(l * x) * 30000.0f;
        r = sat(r * x) * 30000.0f;
        if (fabsf_(l) > peak) peak = fabsf_(l);
        out[2 * i] += (int32_t)l;
        out[2 * i + 1u] += (int32_t)r;
    }
    sample_ctr += n;
    vis_peak = peak * (1.0f / 30000.0f);
}
#ifdef GITR_PROFILE
static volatile uint32_t prof_now, prof_max, prof_acc, prof_n;
#endif
/* denormals: a filter or an effect left ringing down to nothing sinks into numbers the FPU takes many cycles
 * over; once a block, what is that small becomes 0 (and DNZ keeps each feedback buffer just above them) */
FI float dnz(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }
static void flush_states(void)
{
    uint32_t i;
    tick_amp = dnz(tick_amp);
    k_amp = dnz(k_amp);
    sn_amp = dnz(sn_amp);
    sn_bp = dnz(sn_bp);
    sn_lp = dnz(sn_lp);
    tm_amp = dnz(tm_amp);
    ht_amp = dnz(ht_amp);
    ht_hp = dnz(ht_hp);
    ht_x = dnz(ht_x);
    hy_amp = dnz(hy_amp);
    hy_lp = dnz(hy_lp);
    hy_x = dnz(hy_x);
    rv_pl = dnz(rv_pl);
    rv_pr = dnz(rv_pr);
    rv_damp = dnz(rv_damp);
    dc_xl = dnz(dc_xl);
    dc_yl = dnz(dc_yl);
    dc_xr = dnz(dc_xr);
    dc_yr = dnz(dc_yr);
    for (i = 0; i < sizeof cl / sizeof(float); i++) ((float *)cl)[i] = dnz(((float *)cl)[i]);
    es_sm = dnz(es_sm);
    vis_beat = dnz(vis_beat);
}

static void render(int32_t *out, uint32_t n)
{
    uint32_t o, j;
#ifdef GITR_PROFILE
    uint32_t t0 = H->ticks();
#endif
    if (derived_rev != patch_rev) { derived_rev = patch_rev; derive(); }
    events();
    /* the sync the sound has: the dial, the mod wheel, smoothed so a turn sweeps */
    es = clampf(D.sync + wheel * (1.0f - D.sync), 0.0f, 1.0f);
    es_sm += (es - es_sm) * 0.08f;
    es = es_sm;
    sb = clampf((es - 0.7f) * (1.0f / 0.3f), 0.0f, 1.0f);
    /* the battery: runs down while the beat runs; at zero the machine winds down and dies */
    if (run && D.batt != BA_OFF && !dead) {
        static const float MIN[N_BATT] = {0.0f, 1.0f, 3.0f, 5.0f};
        batt -= (float)n * ISR / (MIN[D.batt] * 60.0f);
        if (batt <= 0.0f) { batt = 0.0f; dead = 1; }
    }
    if (dead) { if (wind < 1.0f) wind += (float)n * ISR * (1.0f / 1.8f); if (wind > 1.0f) wind = 1.0f; }
    for (o = 0; o < n; o += BLK) {
        uint32_t m = n - o < BLK ? n - o : BLK;
        if (!(sample_ctr - clk_seen < 22050u && clk_seen)) {
            float inc = D.step_inc;
            if (beat_now() == BT_HEART) inc *= 0.5f;   /* a heart beats in quarters at half the march's pace */
            step_ph += inc * (float)m;
            if (step_ph >= 1.0f) { step_ph -= 1.0f; pending_steps++; }
        }
        while (pending_steps) { pending_steps--; on_step(); }
        flush_states();
        block(out + 2u * o, m);
    }
    for (j = 0; j < NV; j++) {
        vis_amp[j] = vo[j].stage && !vo[j].misfire ? vo[j].amp : 0.0f;
        vis_note[j] = vo[j].key;
    }
    for (j = 0; j < N_FXT; j++) vis_fx[j] = 0.0f;
    for (j = 0; j < NFX; j++) if (fx[j].on) { vis_fx[fx[j].type] = fx[j].gate; vis_fxt[fx[j].type] = fx[j].t; }
    vis_es = es;
    if (vis_beat > 0.0f) vis_beat *= 0.85f;
#ifdef GITR_PROFILE
    {
        uint32_t dt = H->ticks() - t0, pc = dt * 100u / (n * 544u);
        prof_acc += pc; prof_n++;
        if (prof_n >= 64u) { prof_now = prof_acc / prof_n; prof_acc = prof_n = 0; }
        if (pc > prof_max) prof_max = pc;
    }
#endif
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x31525447u                   /* "GTR1" */
#define BANK_MAGIC 0x42525447u                  /* "GTRB" */
static struct { uint32_t magic; uint8_t preset, oct, page, sfx_keys : 1, next : 7; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save;
enum { PG_SYNC, PG_MACHINE, PG_MOTION, PG_BERSERK, PG_HANGAR, PG_BEAT, N_PAGES };
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[32];
    char *d = s;
    const char *a = "ROBOT ";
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
    show_name();
    touched();
}

/* ------------------------------------------------------------------------------------------------ the colours */
#define C_BG HB_RGB(8, 8, 22)
#define C_HEX HB_RGB(24, 28, 58)
#define C_ORANGE HB_RGB(255, 118, 0)
#define C_AMBER HB_RGB(255, 186, 40)
#define C_GREEN HB_RGB(70, 255, 120)
#define C_DKGREEN HB_RGB(10, 60, 30)
#define C_RED HB_RGB(255, 36, 30)
#define C_WHITE HB_RGB(236, 236, 226)
#define C_BLACK HB_RGB(0, 0, 0)
#define C_DIM HB_RGB(70, 76, 100)
#define C_CYAN HB_RGB(90, 220, 255)
#define C_DEEP HB_RGB(34, 20, 10)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))   /* as blit() takes it */
FI uint16_t mixc(uint16_t a, uint16_t b, uint32_t q)   /* a towards b by q/16 */
{
    uint32_t ar = (a >> 11) & 31u, ag = (a >> 5) & 63u, ab_ = a & 31u, br = (b >> 11) & 31u, bg = (b >> 5) & 63u, bb = b & 31u;
    if (q > 16u) q = 16u;
    ar = (ar * (16u - q) + br * q) >> 4; ag = (ag * (16u - q) + bg * q) >> 4; ab_ = (ab_ * (16u - q) + bb * q) >> 4;
    return (uint16_t)(ar << 11 | ag << 5 | ab_);
}
FI float ease(float x) { x = clampf(x, 0.0f, 1.0f); return x * x * (3.0f - 2.0f * x); }
static uint16_t sync_col(float s) { return s < 0.3f ? C_AMBER : s < 0.7f ? C_GREEN : C_RED; }

/* ------------------------------------------------------------------------------------------------ the lettering */
typedef struct { const uint8_t *fill, *ink; const uint16_t *xs; int32_t w, h, n; } word_t;
enum { WD_GETIN, WD_ROBOT, WD_SHINJI, WD_DIG, WD_SYNC, WD_POWER, WD_NOPOWER, WD_BERSERK, WD_HEAD, N_WD };
static const word_t WORDS[N_WD] = {
    {W_GETIN_FILL, W_GETIN_INK, W_GETIN_X, W_GETIN_W, W_GETIN_H, W_GETIN_N},
    {W_ROBOT_FILL, W_ROBOT_INK, W_ROBOT_X, W_ROBOT_W, W_ROBOT_H, W_ROBOT_N},
    {W_SHINJI_FILL, W_SHINJI_INK, W_SHINJI_X, W_SHINJI_W, W_SHINJI_H, W_SHINJI_N},
    {W_DIG_FILL, W_DIG_INK, W_DIG_X, W_DIG_W, W_DIG_H, W_DIG_N},
    {W_SYNC_FILL, W_SYNC_INK, W_SYNC_X, W_SYNC_W, W_SYNC_H, W_SYNC_N},
    {W_POWER_FILL, W_POWER_INK, W_POWER_X, W_POWER_W, W_POWER_H, W_POWER_N},
    {W_NOPOWER_FILL, W_NOPOWER_INK, W_NOPOWER_X, W_NOPOWER_W, W_NOPOWER_H, W_NOPOWER_N},
    {W_BERSERK_FILL, W_BERSERK_INK, W_BERSERK_X, W_BERSERK_W, W_BERSERK_H, W_BERSERK_N},
    {W_HEAD_FILL, W_HEAD_INK, W_HEAD_X, W_HEAD_W, W_HEAD_H, W_HEAD_N},
};
static uint16_t strip[240 * 16];
FI uint32_t nib(const uint8_t *m, int32_t w, int32_t x, int32_t y)
{
    uint8_t b = m[((uint32_t)y * (uint32_t)w + (uint32_t)x) >> 1];
    return (x & 1) ? b & 15u : (uint32_t)b >> 4;
}
/* columns u0 .. u1 of word wi, scaled by z, its top left at (x0, ty0), into the strip's rows y0 .. y0 + rows */
static uint32_t interlace;                     /* 1: draw the even rows only (a letter still coming in) */
static void glyphs_rows(uint32_t wi, int32_t u0, int32_t u1, int32_t x0, int32_t ty0, float z, uint16_t col,
                        int32_t y0, int32_t rows)
{
    const word_t *w = &WORDS[wi];
    int32_t th = (int32_t)((float)w->h * z), tw = (int32_t)((float)(u1 - u0) * z), yy;
    float iz = 1.0f / z;
    if (y0 + rows <= ty0 || y0 >= ty0 + th) return;
    for (yy = 0; yy < rows; yy++) {
        int32_t y = y0 + yy, x, v = (int32_t)((float)(y - ty0) * iz);
        if (interlace && (y & 1)) continue;
        uint16_t *o = strip + yy * 240;
        if (v < 0 || v >= w->h) continue;
        for (x = x0 < 0 ? 0 : x0; x < x0 + tw && x < 240; x++) {
            int32_t u = u0 + (int32_t)((float)(x - x0) * iz);
            uint32_t a, b;
            uint16_t c;
            if (u >= u1 || u >= w->w) continue;
            b = nib(w->ink, w->w, u, v);
            if (!b) continue;
            a = nib(w->fill, w->w, u, v);
            c = SW(o[x]);
            c = mixc(c, C_BLACK, b + (b >> 3));
            if (a) c = mixc(c, col, a + (a >> 3));
            o[x] = SW(c);
        }
    }
}
FI void word_rows(uint32_t wi, int32_t cx, int32_t cy, float z, uint16_t col, int32_t y0, int32_t rows)
{
    const word_t *w = &WORDS[wi];
    int32_t tw = (int32_t)((float)w->w * z), th = (int32_t)((float)w->h * z);
    if (z < 0.05f) return;
    glyphs_rows(wi, 0, w->w, cx - tw / 2, cy - th / 2, z, col, y0, rows);
}
/* a number in the big digits, right-aligned at x1 (each digit in a cell 34 wide at z 1); pct: a % after it */
static int32_t number_rows(uint32_t v, int32_t x1, int32_t ty0, float z, uint16_t col, uint32_t pct, int32_t y0, int32_t rows)
{
    const uint16_t *xs = W_DIG_X;
    uint32_t dg[4], nd = 0, i;
    int32_t x = x1;
    if (pct) {
        x -= (int32_t)((float)(xs[11] - xs[10]) * z);
        glyphs_rows(WD_DIG, xs[10], xs[11], x, ty0, z, col, y0, rows);
    }
    do { dg[nd++] = v % 10u; v /= 10u; } while (v && nd < 4u);
    for (i = 0; i < nd; i++) {
        uint32_t d = dg[i];
        x -= (int32_t)(34.0f * z);
        glyphs_rows(WD_DIG, xs[d], xs[d + 1u], x, ty0, z, col, y0, rows);
    }
    return x;
}

/* ------------------------------------------------------------------------------------------------ the cockpit */
/* the stage: 240 x 136 under the head. The sync in digits (left), a ring of 40 segments (right), the power bar, the
 * heartbeat trace along the foot; a hexagon grid behind, hazard stripes on alert, the shield's hexagons lit, red and
 * glitching when berserk */
#define ST_Y 24
#define ST_H 136
#define RING_CX 186
#define RING_CY 50
#define RING_R 42
static uint8_t ring_ang[2 * RING_R][2 * RING_R];      /* per pixel: its segment (0..39) + 1, or 0 off the ring */
static uint8_t hexm[16][28];                          /* the hexagon grid's edges, one tile */
static int8_t ecg[240];
static float heart_ph, ecg_acc;
static uint32_t ecg_w;
static float loud, glitch, red;
static int32_t shake;
static void tables(void)
{
    int32_t x, y;
    for (y = 0; y < 2 * RING_R; y++)
        for (x = 0; x < 2 * RING_R; x++) {
            float dx = (float)x - (float)RING_R + 0.5f, dy = (float)y - (float)RING_R + 0.5f, d2 = dx * dx + dy * dy, a;
            float ax = fabsf_(dx), ay = fabsf_(dy), m;
            ring_ang[y][x] = 0;
            if (d2 < 31.0f * 31.0f || d2 > 41.0f * 41.0f) continue;
            /* the angle from the top, clockwise, 0..1: a cheap atan2 */
            m = ax > ay ? ay / ax : ax / ay;
            a = (0.97239f * m - 0.19194f * m * m * m) * (1.0f / (2.0f * PI));   /* atan(m) / 2 pi, m in 0..1 */
            if (ay > ax) a = 0.25f - a;           /* the angle from the x axis, folded */
            /* into the quadrants: 0 at the top, clockwise */
            if (dx >= 0.0f && dy < 0.0f) a = 0.25f - a;
            else if (dx >= 0.0f) a = 0.25f + a;
            else if (dy >= 0.0f) a = 0.75f - a;
            else a = 0.75f + a;
            {
                uint32_t seg = (uint32_t)(a * 40.0f);
                float within = a * 40.0f - (float)seg;
                if (within < 0.14f || within > 0.86f) continue;   /* the gaps between segments */
                ring_ang[y][x] = (uint8_t)((seg > 39u ? 39u : seg) + 1u);
            }
        }
    /* a hexagon tile 28 x 16 (pointy edges left and right): its outline */
    for (y = 0; y < 16; y++)
        for (x = 0; x < 28; x++) {
            int32_t yy = y < 8 ? y : 15 - y, e;
            /* a hexagon row: horizontal edges at y 0, slanted from x 4..8 */
            e = (y == 0 && x >= 8 && x < 18) || (yy >= 0 && (x == 8 - yy / 2 || x == 17 + yy / 2)) ||
                (y == 8 && (x < 4 || x >= 22));
            hexm[y][x] = (uint8_t)e;
        }
}
/* the heartbeat: one beat as a shape over its phase: P, the QRS spike, T */
static float ecg_shape(float ph)
{
    if (ph < 0.10f) return 0.18f * fsin1(ph * 5.0f);
    if (ph < 0.16f) return 0.0f;
    if (ph < 0.19f) return -0.25f * (ph - 0.16f) * 33.0f;
    if (ph < 0.23f) return -0.25f + 1.25f * (ph - 0.19f) * 25.0f;
    if (ph < 0.28f) return 1.0f - 1.5f * (ph - 0.23f) * 20.0f;
    if (ph < 0.31f) return -0.5f + 0.5f * (ph - 0.28f) * 33.0f;
    if (ph < 0.45f) return 0.0f;
    if (ph < 0.62f) return 0.3f * fsin1((ph - 0.45f) * 2.94f);
    return 0.0f;
}
static void ecg_advance(float dt)
{
    float bpm = 50.0f + vis_es * 110.0f + loud * 25.0f, px;
    int32_t k;
    if (dead) bpm = 0.0f;
    ecg_acc += dt * 90.0f;                      /* the trace runs at 90 pixels a second */
    px = ecg_acc;
    for (k = 0; k < (int32_t)px; k++) {
        float y;
        heart_ph += bpm * (1.0f / 60.0f) / 90.0f;
        if (heart_ph >= 1.0f) heart_ph -= 1.0f;
        y = ecg_shape(heart_ph);
        if (sb > 0.3f && !dead) y += noise() * 0.5f * sb;   /* berserk: fibrillating */
        ecg[ecg_w % 240u] = (int8_t)clampf(y * 15.0f, -18.0f, 18.0f);
        ecg_w++;
    }
    ecg_acc -= (float)(int32_t)px;
}
static uint32_t t_frame, last_frame, hazard_off;
static void stage_rows(int32_t y0, int32_t rows, uint32_t now)
{
    int32_t yy, x;
    float es_v = vis_es;
    uint32_t lit = dead ? 0u : (uint32_t)(es_v * 40.0f + 0.5f), alert = vis_fx[FX_SIREN] > 0.01f || (D.batt != BA_OFF && batt < 0.2f && run);
    uint32_t shield = vis_fx[FX_SHIELD] > 0.01f, pulse = (uint32_t)(clampf(vis_beat, 0.0f, 1.0f) * 10.0f), rot = 0;
    int32_t fluid = ST_H + 4;
    uint32_t launch = vis_fx[FX_LAUNCH] > 0.01f;
    uint16_t sc = dead ? C_RED : sync_col(es_v), trace = dead ? C_RED : es_v < 0.3f ? C_AMBER : es_v < 0.7f ? C_GREEN : C_RED;
    float bfrac = D.batt == BA_OFF ? 1.0f : batt;
    uint32_t bsegs = (uint32_t)(bfrac * 12.0f + 0.99f), blink = (now / 250u) & 1u;
    /* the SFX on the screen: BOARD fills it with fluid, POWER sweeps the ring round, SERVO turns it, BEEPS and the
     * SIREN flash the core, LAUNCH streaks past */
    if (vis_fx[FX_BOARD] > 0.0f) {
        float t = vis_fxt[FX_BOARD];
        fluid = ST_H - (int32_t)((float)ST_H * 0.85f * ease((t - 0.7f) * (1.0f / 1.5f)));
    }
    if (vis_fx[FX_POWER] > 0.0f) {
        float t = vis_fxt[FX_POWER];
        if (t < 1.6f) lit = (uint32_t)(t * (40.0f / 1.6f));
        else pulse = 16u;
    }
    if (vis_fx[FX_SERVO] > 0.01f) rot = now / 25u;
    if (vis_fx[FX_BEEPS] > 0.01f) {
        float u = frac1(vis_fxt[FX_BEEPS] * 1.6f) * 6.25f;
        if (u < 5.0f && !((uint32_t)u & 1u)) pulse = 14u;
    }
    if (vis_fx[FX_SIREN] > 0.01f && blink) { pulse = 16u; sc = C_RED; }
    y0 += shake;
    for (yy = 0; yy < rows; yy++) {
        int32_t y = y0 + yy, ry = y - (RING_CY - RING_R), shift = 0;
        uint16_t *o = strip + yy * 240;
        if (glitch > 0.0f && (rnd() & 7u) == 0u) shift = (int32_t)(noise() * glitch * 14.0f);
        for (x = 0; x < 240; x++) {
            uint16_t c = C_BG;
            int32_t xs = x + shift, hx = (xs + (((y >> 4) & 1) ? 14 : 0)) % 28;
            if (hx < 0) hx += 28;
            /* the hexagon grid */
            if (hexm[y & 15][hx]) c = shield ? mixc(C_BG, C_CYAN, 6u + ((now / 60u + (uint32_t)(xs / 28 + y / 16)) & 7u)) : C_HEX;
            /* the ring */
            if (ry >= 0 && ry < 2 * RING_R && xs >= RING_CX - RING_R && xs < RING_CX + RING_R) {
                uint32_t sg = ring_ang[ry][xs - (RING_CX - RING_R)];
                if (sg && rot) sg = (sg - 1u + rot) % 40u + 1u;
                if (sg) c = sg <= lit ? (sg > 28u ? C_RED : sg > 12u ? C_GREEN : C_AMBER) : C_DIM;
                else {
                    int32_t dx = xs - RING_CX, dy = y - RING_CY, d2 = dx * dx + dy * dy;
                    if (d2 < 26 * 26) {          /* the core, beating */
                        uint32_t q = dead ? 0u : 2u + pulse;
                        c = mixc(C_BG, sc, q);
                        if (d2 > 24 * 24) c = sc;
                    }
                }
            }
            /* the power bar: 12 cells */
            if (y >= 66 && y < 78 && xs >= 8 && xs < 128) {
                uint32_t cell = (uint32_t)(xs - 8) / 10u, in = (uint32_t)(xs - 8) % 10u < 8u;
                if (in) c = cell < bsegs ? (bfrac < 0.2f ? (blink ? C_RED : C_DEEP) : bfrac < 0.5f ? C_AMBER : C_GREEN) : C_DIM;
            }
            /* the heartbeat trace: a grid, the line */
            if (y >= 88 && y < 132) {
                int32_t cy = 110, e = ecg[(ecg_w + 240u + (uint32_t)x) % 240u], e2 = ecg[(ecg_w + 239u + (uint32_t)x) % 240u];
                int32_t lo = cy - (e > e2 ? e : e2), hi = cy - (e < e2 ? e : e2);
                if ((x % 20) == 0 || ((y - 88) % 11) == 0) c = C_DKGREEN;
                if (y >= lo - 1 && y <= hi + 1) c = (x > 228) ? C_WHITE : trace;
                else if (y >= lo - 3 && y <= hi + 3) c = mixc(c, trace, 5u);
            }
            /* the fluid, the launch's streaks */
            if (y > fluid) c = mixc(c, C_AMBER, y - fluid < 3 ? 12u : 5u);
            if (launch && ((uint32_t)y * 2654435761u >> 28) < 3u &&
                ((uint32_t)(xs + 2000) + now * (1u + ((uint32_t)y * 40503u >> 13 & 3u))) % 64u < 22u)
                c = mixc(c, C_WHITE, 9u);
            /* hazard stripes on alert, top and bottom */
            if (alert && (y < 6 || y >= ST_H - 4)) c = (((uint32_t)(xs + y) + hazard_off) / 8u) & 1u ? C_BLACK : C_ORANGE;
            o[x] = SW(c);
        }
        if (red > 0.02f && !dead)                /* berserk (and the roar): everything goes red */
            for (x = 0; x < 240; x++) o[x] = SW(mixc(SW(o[x]), C_RED, (uint32_t)(red * 5.0f) + (blink && red > 0.8f ? 2u : 0u)));
        if (dead)
            for (x = 0; x < 240; x++) o[x] = SW(mixc(SW(o[x]), C_BLACK, 9u));
    }
    /* the lettering */
    glyphs_rows(WD_SYNC, 0, W_SYNC_W, 10, 8, 1.0f, C_WHITE, y0, rows);
    glyphs_rows(WD_POWER, 0, W_POWER_W, 10, 50, 1.0f, C_WHITE, y0, rows);
    number_rows(dead ? 0u : (uint32_t)(es_v * 100.0f + 0.5f), 132, 22, 0.62f, sc, 1, y0, rows);
    if (D.batt != BA_OFF && run && !dead) {     /* the time left, small, beside POWER */
        uint32_t secs = (uint32_t)(batt * (D.batt == BA_1 ? 60.0f : D.batt == BA_3 ? 180.0f : 300.0f) + 0.99f);
        number_rows(secs, 128, 47, 0.33f, C_WHITE, 0, y0, rows);
    }
    if (dead && blink) word_rows(WD_NOPOWER, 120, 52, 1.0f, C_RED, y0, rows);
    else if (sb > 0.6f && (now / 180u) % 3u != 0u) word_rows(WD_BERSERK, 120, 52, 0.9f, C_RED, y0, rows);
}
static void draw_stage(void)
{
    uint32_t now = H->ms(), j;
    float dt = (float)(now - last_frame) * 0.001f, a = 0.0f;
    int32_t y;
    if (dt > 0.1f) dt = 0.1f;
    last_frame = now;
    for (j = 0; j < NV; j++) a += vis_amp[j];
    loud += (clampf(vis_peak * 2.0f, 0.0f, 1.0f) - loud) * 0.4f;
    red = sb > vis_fx[FX_ROAR] * 0.8f ? sb : vis_fx[FX_ROAR] * 0.8f;
    glitch = red > 0.2f && !dead ? red * (0.3f + loud) : vis_misfire ? 0.25f : 0.0f;
    {   /* a footstep (the SFX, or the beat's stomp) shakes it */
        float k = vis_beat * vis_clank * 5.0f;
        if (vis_fx[FX_STEP] > 0.0f) k += 7.0f * fexp2(-vis_fxt[FX_STEP] * 6.0f);
        if (vis_fx[FX_LAUNCH] > 0.0f && vis_fxt[FX_LAUNCH] < 0.3f) k += 4.0f;
        shake = (int32_t)(noise() * k);
    }
    if (vis_misfire) vis_misfire--;
    hazard_off += 2u;
    ecg_advance(dt);
    for (y = 0; y < ST_H; y += 16) {
        int32_t rows = ST_H - y < 16 ? ST_H - y : 16;
        stage_rows(y, rows, now);
        H->blit(0, ST_Y + y, 240, rows, strip);
    }
}

/* ------------------------------------------------------------------------------------------------ the panel */
typedef struct { const char *name; uint8_t off, lo, hi; const char *const *names; } prm_t;
static const char *const PILOT_N[] = {"CELLO", "PIANO", "M-BOX"};
static const char *const SPACE_N[] = {"OFF", "COCKPIT", "HANGAR", "CITY"};
static const char *const BEAT_N[] = {"AUTO", "HEART", "MARCH", "STOMP", "BERSERK"};
static const char *const BATT_N[] = {"OFF", "1 MIN", "3 MIN", "5 MIN"};
#define F(f) ((uint8_t)__builtin_offsetof(patch_t, f))
static const prm_t PRM[N_PAGES][4] = {
    {{"SYNC", F(sync), 0, 100, 0}, {"TONE", F(tone), 0, 100, 0}, {"PILOT", F(pilot), 0, N_PILOT - 1, PILOT_N}, {"RESO", F(reso), 0, 100, 0}},
    {{"BRASS", F(brass), 0, 100, 0}, {"SERVO", F(servo), 0, 100, 0}, {"HYDRAULIC", F(hydro), 0, 100, 0}, {"DETUNE", F(detune), 0, 100, 0}},
    {{"ATTACK", F(attack), 0, 100, 0}, {"RELEASE", F(release), 0, 100, 0}, {"VIBRATO", F(vibrato), 0, 100, 0}, {"GLIDE", F(glide), 0, 100, 0}},
    {{"DRIVE", F(drive), 0, 100, 0}, {"ROAR", F(roar), 0, 100, 0}, {"SCREAM", F(scream), 0, 100, 0}, {"OVERSHOOT", F(overshoot), 0, 100, 0}},
    {{"SPACE", F(space), 0, N_SPACE - 1, SPACE_N}, {"MIX", F(mix), 0, 100, 0}, {"SFX", F(sfx), 0, 100, 0}, {"VOLUME", F(volume), 0, 100, 0}},
    {{"BEAT", F(beat), 0, N_BEAT - 1, BEAT_N}, {"TEMPO", F(tempo), 40, 180, 0}, {"LEVEL", F(level), 0, 100, 0}, {"BATTERY", F(battery), 0, N_BATT - 1, BATT_N}},
};
#undef F
static const char *const PAGE_N[N_PAGES] = {"SYNC", "MACHINE", "MOTION", "BERSERK", "HANGAR", "BEAT"};
static const char *const HINT_N[N_PAGES] = {"SELECT = SYNC", "HISS ON RELEASE", "GLIDE 0 = POLY", "PAST 70 SYNC",
                                            "ARP = SFX KEYS", "PLAY = BEAT"};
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
    if (q->off == __builtin_offsetof(patch_t, sync)) {
        put_s(put_u(d, v), "%");
        return;
    }
    put_u(d, v);
}
static uint32_t drawn_page = ~0u, drawn_vals[4], drawn_head = ~0u, drawn_foot = ~0u;
static void draw_head(void)
{
    char t[24], *p;
    int32_t y;
    for (y = 0; y < 24; y += 12) {
        int32_t x, yy;
        for (yy = 0; yy < 12; yy++) for (x = 0; x < 240; x++) strip[yy * 240 + x] = SW(C_BLACK);
        glyphs_rows(WD_HEAD, 0, W_HEAD_W, 4, 6, 1.0f, C_ORANGE, y, 12);
        H->blit(0, y, 240, 12, strip);
    }
    p = set.preset < N_PRESETS ? put_s(t, "") : put_s(t, "U");
    p = put_u(p, set.preset < N_PRESETS ? set.preset + 1u : set.preset - N_PRESETS + 1u);
    *p++ = ' ';
    put_s(p, P.name);
    H->fill(122, 0, 118, 24, C_BLACK);
    H->text(122, 4, 116, 0, t, C_WHITE, 2);
}
static void draw_params(void)
{
    static const uint16_t BAR_C[4] = {C_ORANGE, C_GREEN, C_AMBER, C_ORANGE};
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
        H->text(x, 163, 56, 0, q->name, C_ORANGE, 1);
        H->text(x, 183, 56, 0, d, C_WHITE, 1);
        w = (int32_t)((v - q->lo) * 52u / (uint32_t)(q->hi - q->lo));
        H->fill(x + 2, 207, 52, 6, C_DEEP);
        if (k < 3u) H->fill(x + 57, 162, 1, 52, C_DEEP);
        H->fill(x + 2, 207, w, 6, q->off == __builtin_offsetof(patch_t, sync) ? sync_col((float)v * 0.01f) : BAR_C[k]);
    }
}
static void draw_foot(void)
{
    char t[24], *p;
    H->fill(0, 220, 240, 20, C_BLACK);
    H->text(4, 222, 100, 0, set.sfx_keys ? "SFX KEYS" : PAGE_N[set.page], set.sfx_keys ? C_AMBER : C_ORANGE, 0);
    if (dead) H->text(96, 222, 140, 0, "PLAY: RECHARGE", C_RED, 2);
    else if (hold) H->text(96, 222, 140, 0, "HOLD", C_AMBER, 2);
    else if (run) {
        p = put_s(t, BEAT_N[beat_now()]);
        p = put_s(p, " ");
        p = put_u(p, P.tempo);
        put_s(p, " BPM");
        H->text(96, 222, 140, 0, t, C_WHITE, 2);
    } else H->text(96, 222, 140, 0, set.sfx_keys ? "3 KEYS A SOUND" : HINT_N[set.page], C_DIM, 2);
}
static uint8_t key_held[27];
static void leds(void)
{
    static const uint8_t PAGE_BTN[N_PAGES] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ};
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ, HB_BTN_PLAY,
                                   HB_BTN_REC, HB_BTN_ARP, HB_BTN_SAVE, HB_BTN_SEL, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    uint32_t i, base = 53u + 12u * set.oct - 24u;
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = b == PAGE_BTN[set.page] || (b == HB_BTN_PLAY && (run || (dead && (H->ms() / 300u) & 1u))) ||
                                   (b == HB_BTN_REC && hold) || (b == HB_BTN_ARP && set.sfx_keys) ||
                                   (b == HB_BTN_SEL && vis_fx[FX_BOARD] > 0.0f);
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) {
        uint32_t n = base + i, on = 0, j;
        if (set.sfx_keys) on = vis_fx[i / 3u] > 0.01f ? 2u : (i % 3u == 1u) ? 1u : 0u;
        else {
            if (key_held[i] != HB_NO_NOTE) on = 2;
            for (j = 0; j < NV && !on; j++) if (vis_amp[j] > 0.02f && vis_note[j] == n) on = 2;
        }
        H->led(HB_LED_KEY(i), on);
    }
}

/* ------------------------------------------------------------------------------------------------ the opening */
/* About five seconds when the module starts (any key, button or knob skips it), the whole screen:
 *   0.00  dark; hazard stripes slide in top and bottom; the capsule slides in (BOARD), and locks at 0.62
 *   0.70  the fluid rises from the foot of the screen, amber, bubbling
 *   2.10  contact: the ring fills and the sync counts up to 100, the heartbeat starts
 *   3.00  the computer reads the name out: each letter spins as green digits, then locks, a tick at a time, coming
 *         in on every other line, a block cursor running ahead. GET IN, then THE ROBOT, then SHINJI, big: its last
 *         letter locks on a footstep and a brass chord, it flashes and the screen shakes
 *   5.90  the synth's own screen */
#define T_LOCK 620u
#define T_FILL 700u
#define T_CONT 2100u
#define T_GET 3000u
#define T_ROB 3450u
#define T_SHI 4050u
#define T_END 5900u
static uint32_t intro_on, t_intro, intro_last;
/* the three lines: their word, the letters (a space reads as nothing), where, when, how long each letter takes */
typedef struct { uint8_t wi; const char *s; int16_t cx, cy; uint16_t t0, dt; uint16_t col; } line_t;
static const line_t LINES[3] = {
    {WD_GETIN, "GET IN", 120, 62, T_GET, 70, C_WHITE},
    {WD_ROBOT, "THE ROBOT,", 120, 110, T_ROB, 55, C_WHITE},
    {WD_SHINJI, "SHINJI", 120, 172, T_SHI, 90, C_ORANGE},
};
#define T_SHI_LOCK (T_SHI + 6u * 90u)
/* one line, decoding: each letter shows as spinning digits from a little before its turn, locks at its turn, comes in
 * on every other row for 60 ms; a block cursor sits on the next letter */
static void decode_rows(const line_t *ln, uint32_t t, int32_t ox, int32_t oy, int32_t y0, int32_t rows)
{
    const word_t *w = &WORDS[ln->wi];
    int32_t x0 = ln->cx - w->w / 2 + ox, ty0 = ln->cy - w->h / 2 + oy, i, n = w->n;
    float zd = (float)w->h / (float)W_DIG_H * 0.9f;
    for (i = 0; i < n; i++) {
        uint32_t lock = ln->t0 + (uint32_t)(i + 1) * ln->dt, show = ln->t0 + (uint32_t)i * ln->dt * 2u / 5u;
        int32_t cw = w->xs[i + 1] - w->xs[i];
        if (t < show) break;
        if (t >= lock) {
            interlace = t < lock + 60u;
            glyphs_rows(ln->wi, w->xs[i], w->xs[i + 1], x0 + w->xs[i], ty0, 1.0f, ln->col, y0, rows);
            interlace = 0;
        } else if (ln->s[i] != ' ') {           /* spinning: a digit a frame, centred in the letter's cell */
            uint32_t d = (t / 45u + (uint32_t)i * 7u) % 10u;
            float zc = (float)cw * 0.92f / 34.0f < zd ? (float)cw * 0.92f / 34.0f : zd;   /* no wider than its letter */
            int32_t dw = (int32_t)(34.0f * zc);
            glyphs_rows(WD_DIG, W_DIG_X[d], W_DIG_X[d + 1u], x0 + w->xs[i] + (cw - dw) / 2,
                        ty0 + (int32_t)((float)w->h * 0.95f - (float)W_DIG_H * zc), zc, C_GREEN, y0, rows);
        }
    }
    /* the cursor: a block on the letter being read; when the line is read it blinks after it till the next starts */
    {
        uint32_t end = ln->t0 + (uint32_t)n * ln->dt, next = ln < &LINES[2] ? LINES[(ln - LINES) + 1].t0 : end;
        int32_t k, cx0, yy, x;
        if (t < ln->t0 || t >= next || (t >= end && ((t / 120u) & 1u))) return;
        k = (int32_t)((t - ln->t0) / ln->dt);
        cx0 = k < n ? x0 + w->xs[k] : x0 + w->w + 4;
        for (yy = 0; yy < rows; yy++) {
            int32_t y = y0 + yy;
            if (y < ty0 + w->h - 6 || y >= ty0 + w->h) continue;
            for (x = cx0; x < cx0 + 16 && x < 240; x++) if (x >= 0) strip[yy * 240 + x] = SW(C_GREEN);
        }
    }
}
static const patch_t INTRO = {66, 60, PL_CELLO, 35, 85, 40, 60, 40, 30, 60, 30, 0, 35, 25, 25, 10, SP_HANGAR, 35, 90, 85,
                              BT_AUTO, 96, 80, BA_OFF, "GET IN"};
static void intro_end(void);
static void draw(uint32_t full);
static void intro_sounds(uint32_t from, uint32_t to)
{
#define CUE(ms) (from < (ms) && to >= (ms))
    if (CUE(1u)) push(EV_FX, FX_BOARD, 1);
    {   /* a tick as each letter locks */
        uint32_t l, i;
        for (l = 0; l < 3u; l++)
            for (i = 0; LINES[l].s[i]; i++) {
                uint32_t at = LINES[l].t0 + (i + 1u) * LINES[l].dt;
                if (LINES[l].s[i] != ' ' && at != T_SHI_LOCK && CUE(at)) push(EV_TICK, l * 30u + i * 4u, 0);
            }
    }
    if (CUE(T_SHI_LOCK)) { push(EV_FX, FX_STEP, 0); push(EV_ON, 36, 120); push(EV_ON, 43, 115); push(EV_ON, 48, 115); push(EV_ON, 51, 110); push(EV_ON, 55, 110); }
    if (CUE(T_SHI_LOCK + 900u)) { push(EV_OFF, 36, 0); push(EV_OFF, 43, 0); push(EV_OFF, 48, 0); push(EV_OFF, 51, 0); push(EV_OFF, 55, 0); }
#undef CUE
}
static void intro_draw(uint32_t full)
{
    uint32_t t = H->ms() - t_intro, lit;
    int32_t y, ox = 0, oy = 0, fluid;
    float cnt;
    if (t >= T_END) { intro_end(); return; }
    intro_sounds(intro_last, t);
    intro_last = t;
    if (!full && t - t_frame < 40u) return;
    t_frame = t;
    if (t >= T_SHI_LOCK && t < T_SHI_LOCK + 450u) {
        ox = (int32_t)(noise() * 6.0f);
        oy = (int32_t)(noise() * 6.0f);
    }
    fluid = t < T_FILL ? 240 : 240 - (int32_t)(150.0f * ease((float)(t - T_FILL) / 1400.0f));   /* the fluid's top */
    cnt = t < T_CONT ? 0.0f : ease((float)(t - T_CONT) / 800.0f);
    lit = (uint32_t)(cnt * 40.0f);
    hazard_off += 3u;
    for (y = 0; y < 240; y += 16) {
        int32_t yy, x;
        for (yy = 0; yy < 16; yy++) {
            int32_t py = y + yy, sy = py + oy;
            uint16_t *o = strip + yy * 240;
            int32_t wave = fluid + (int32_t)(3.0f * fsin1(frac1((float)t * 0.0012f)));
            for (x = 0; x < 240; x++) {
                int32_t sx = x + ox, hx = ((sx + (((sy >> 4) & 1) ? 14 : 0)) % 28 + 28) % 28, band;
                uint16_t c = hexm[sy & 15][hx] ? C_HEX : C_BG;
                /* the fluid: amber, its top line bright, bubbles */
                int32_t wt = wave + (int32_t)(2.0f * fsin1(frac1((float)x * 0.02f + (float)t * 0.002f)));
                if (sy > wt) {
                    c = mixc(c, C_AMBER, sy - wt < 3 ? 12u : 5u);
                    if (((uint32_t)(sx * 7 + sy * 3) + (t >> 3) * 5u) % 97u == 0u) c = C_AMBER;
                }
                /* the ring, counting up, in the middle */
                {
                    int32_t ry = sy - (100 - RING_R), rx = sx - (120 - RING_R);
                    if (ry >= 0 && ry < 2 * RING_R && rx >= 0 && rx < 2 * RING_R && t >= T_CONT && t < T_GET) {
                        uint32_t sg = ring_ang[ry][rx];
                        if (sg) c = sg <= lit ? C_GREEN : C_DIM;
                    }
                }
                /* the hazard stripes slide in */
                band = (int32_t)(240.0f * ease((float)t / 500.0f));
                if ((py < 18 && x < band) || (py >= 222 && 239 - x < band))
                    c = (((uint32_t)(x + py) + hazard_off) / 10u) & 1u ? C_BLACK : C_ORANGE;
                o[x] = SW(c);
            }
        }
        if (t >= T_CONT && t < T_GET) number_rows((uint32_t)(cnt * 100.0f + 0.5f), 154, 84, 0.72f, C_GREEN, 1, y - oy, 16);
        {
            uint32_t l;
            for (l = 0; l < 3u; l++) decode_rows(&LINES[l], t, ox, oy, y, 16);
        }
        if (t >= T_SHI_LOCK && t < T_SHI_LOCK + 90u) {   /* SHINJI locks: a flash */
            int32_t i;
            for (i = 0; i < 240 * 16; i++) strip[i] = SW(mixc(SW(strip[i]), C_WHITE, 9u));
        }
        H->blit(0, y, 240, 16, strip);
    }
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
    for (i = 0; i < 27u; i++) H->led(HB_LED_KEY(i), 0);
    draw(1);
}

static void draw(uint32_t full)
{
    uint32_t now = H->ms(), foot;
    hb_key0(H, set.sfx_keys ? 0 : (int32_t)(53u + 12u * set.oct) - 24);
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
    foot = set.page | run << 4 | hold << 5 | set.sfx_keys << 6 | dead << 7 | (uint32_t)P.tempo << 10 |
           (run ? beat_now() : 0u) << 20;
    if (foot != drawn_foot) { drawn_foot = foot; draw_foot(); }
    if (now - t_frame >= 40u) {
        t_frame = now;
        if (HB_HOST_HAS(H, blit)) draw_stage();
        leds();
#ifdef GITR_PROFILE
        {
            char pt[24], *pp = put_s(pt, "CPU ");
            pp = put_u(pp, prof_now);
            pp = put_s(pp, " MAX ");
            put_u(pp, prof_max);
            H->fill(0, 24, 150, 18, C_BLACK);
            H->text(4, 25, 150, 0, pt, C_WHITE, 0);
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
    uint32_t note;
    if (set.sfx_keys) {
        if (k < 27u) { key_held[k] = (uint8_t)k; push(EV_FX, k / 3u, k % 3u); }
        return;
    }
    note = hb_key_note(H, 53u + 12u * set.oct - 24u + k, k, vel ? vel : 100u);
    if (k < 27u) key_held[k] = (uint8_t)note;
    if (note != HB_NO_NOTE) push(EV_ON, note, vel ? vel : 100u);
}
static void key_up(uint32_t k)
{
    if (k >= 27u || key_held[k] == HB_NO_NOTE) return;
    if (set.sfx_keys) push(EV_FXOFF, k / 3u, 0);
    else push(EV_OFF, key_held[k], 0);
    key_held[k] = HB_NO_NOTE;
}
static void key_play(uint32_t note, uint32_t vel) { push(vel ? EV_ON : EV_OFF, note, vel); }
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev), i;
    if (intro_on) {
        if (HB_EV_KIND(ev) == HB_EV_BTN_DOWN || HB_EV_KIND(ev) == HB_EV_KEY_DOWN || HB_EV_KIND(ev) == HB_EV_ENC) intro_end();
        return;
    }
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: key_down(id, (uint32_t)arg); return;
    case HB_EV_KEY_UP: key_up(id); return;
    case HB_EV_KEY_PRESSURE:
        if (!set.sfx_keys && id < 27u && key_held[id] != HB_NO_NOTE) push(EV_PRESS, key_held[id], (uint32_t)arg);
        return;
    case HB_EV_BTN_DOWN:
        switch (id) {
        case HB_BTN_EDIT: set.page = PG_SYNC; break;
        case HB_BTN_GLO: set.page = PG_MACHINE; break;
        case HB_BTN_ENV: set.page = PG_MOTION; break;
        case HB_BTN_LFO: set.page = PG_BERSERK; break;
        case HB_BTN_FX: set.page = PG_HANGAR; break;
        case HB_BTN_SEQ: set.page = PG_BEAT; break;
        case HB_BTN_PLAY:
            if (dead) { push(EV_RECHARGE, 0, 0); if (!run) push(EV_RUN, 1, 0); }
            else { if (!run) batt = 1.0f; push(EV_RUN, !run, 0); }
            break;
        case HB_BTN_REC: push(EV_HOLD, !latch, 0); break;
        case HB_BTN_ARP:                    /* the keys: the synth, or the SFX board */
            for (i = 0; i < 27u; i++) if (key_held[i] != HB_NO_NOTE) key_up(i);
            set.sfx_keys ^= 1u;
            break;
        case HB_BTN_SEL: push(EV_FX, FX_BOARD, 1); return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "getintherobot: saved" : "getintherobot: save failed");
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
            set.page = PG_SYNC;
            touched();
            return;
        }
        case HB_ENC_SELECT: {
            int32_t v = (int32_t)P.sync + arg;
            P.sync = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
            set.page = PG_SYNC;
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
    case 0xD0: { uint32_t i; for (i = 0; i < NV; i++) if (vo[i].stage == 1u) push(EV_PRESS, vo[i].key, d1); break; }
    case 0xE0: bend_wheel = (float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) load_preset(d1); break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (1.0f / 127.0f); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 71: set_cc(__builtin_offsetof(patch_t, reso), d2, 100u); break;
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
    tables();
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) bank.p[i] = PRESETS[i];
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.page = PG_SYNC;
        set.sfx_keys = 0;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.page >= N_PAGES) set.page = PG_SYNC;
    if (set.oct > 4u) set.oct = 2;
    if (set.sfx_keys > 1u) set.sfx_keys = 0;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    P = set.p;
    P.name[12] = 0;
    D.mono = P.glide > 0u;
    derive();
    derived_rev = patch_rev;
    es_sm = D.sync;
    run = 0; hold = latch = ped = 0; dirty = 0; dead = 0; wind = 0.0f; batt = 1.0f;
    show_name();
    intro_on = 1;
    intro_last = 0;
    t_intro = H->ms();
    t_frame = 0;
    last_frame = H->ms();
    P = INTRO;
    patch_rev++;
    H->log("getintherobot: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "GET IN THE ROBOT", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
