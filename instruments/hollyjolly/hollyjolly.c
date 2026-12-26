/* SPDX-License-Identifier: GPL-3.0-only */
/* HOLLY JOLLY XMAS: a Christmas machine for fm1-dock, made for Emuwave.
 *
 * Everything a Christmas song needs, under one hand: an eight-voice orchestra (CELESTA, the sugar-plum bell; CHOIR, a
 * breathing pulse choir; STRINGS; BRASS that swells; ORGAN, church drawbars with a percussion click) with 16' and 4'
 * layers, an ENSEMBLE and a resonant low-pass; THE TOP, a FLUTE, a GLOCKENSPIEL or the CHIMES singing the top note you
 * hold; THE BASS, a line under the lowest key (OOM-PAH, WALKING, POLKA, BOOGIE, OCTAVES, PEDAL; it hears a minor
 * chord); SNOW, a celesta twinkling your notes two octaves up; the beat with sleigh bells, hooves and brushes (SLEIGH,
 * JINGLE, ROCKIN and SWING with the eighths swung, WALTZ in three, MARCH); MAGIC, a whip crack, a shake of the sleigh
 * bells and a bell tree running down; an old record's crackle, a warm valve drive, an echo and a church.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          play; OCT- / OCT+ the octave
 *   EDIT ORCH     WAVE, DETUNE, OCTAVE (8' 16'+8' 8'+4' 16+8+4), ENSEMBLE           ALGORITHM sweeps CUTOFF
 *   GLO SHAPE     CUTOFF, RESO, ATTACK, RELEASE
 *   ENV BASS      BASS (its level, 0 off), LINE, TONE, DECAY                         SELECT turns LINE
 *   LFO THE TOP   TOP (its level, 0 off), VOICE (FLUTE GLOCK CHIMES), GLIDE, VIBRATO
 *   FX            REVERB, ECHO, VINYL, WARMTH
 *   SEQ BEAT      TEMPO, DRUMS, KIT, SNOW
 *   PLAY          the drums run or stop; ARP: the chord (OFF MAJOR MAJ6 MAJ7 DOM7 MINOR); REC: HOLD; SCL: MAGIC
 *   PRESETS       twelve sounds, then USER 1-4; SAVE: the sound into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 vibrato, CC 74 cutoff, CC 71 reso, CC 64 hold, CC 7 volume, PC the sound;
 * start / continue / stop and the clock (F8) run the beat.
 *
 * The screen: at power-on the snow falls in the dark, a bell tree runs down and "Holly Jolly" comes in gold; at the
 * whip's crack a Christmas village fades in under it (a painting made with ChatGPT's image generator,
 * hollyjolly_art.h) and the machine plays Jingle Bells (James Lord Pierpont, 1857) on the sleigh beat (any key skips
 * it). Then the painting over the panel: the snow falls, the windows and the tree's lights glow under the notes, the
 * ribbons pulse and the star flashes on the beat, SNOW sparkles, and on MAGIC a comet crosses the sky.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "hollyjolly_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)                  /* multiply by it: a division in the loop costs dearly */
#define NV 8
#define BLK 16
#define PI 3.14159265f
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f                               /* in each feedback loop: never down into denormals */

/* ------------------------------------------------------------------------------------------------ the patch */
enum { W_CELESTA, W_CHOIR, W_STRINGS, W_BRASS, W_ORGAN, N_WAVE };
enum { OC_8, OC_16, OC_4, OC_ALL, N_OCTL };
enum { L_OOMPAH, L_WALKING, L_POLKA, L_BOOGIE, L_OCTAVES, L_PEDAL, N_LINE };
enum { LV_FLUTE, LV_GLOCK, LV_CHIMES, N_LV };
enum { DR_OFF, DR_SLEIGH, DR_JINGLE, DR_ROCKIN, DR_SWING, DR_WALTZ, DR_MARCH, N_DRUMS };
enum { CH_OFF, CH_MAJOR, CH_MAJ6, CH_MAJ7, CH_DOM7, CH_MINOR, N_CHORD };
typedef struct {
    uint8_t wave, detune, octave, ensemble;
    uint8_t cutoff, reso, attack, release;
    uint8_t bass, line, btone, bdecay;
    uint8_t lead, lvoice, glide, vibrato;
    uint8_t reverb, echo, vinyl, warmth;
    uint8_t tempo, drums, kit, snow;
    uint8_t chord, pad[3];
    char name[13];
} patch_t;
#define N_PRESETS 12
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* wave       det oct     ens  cut res atk rel  bass line        ton dec  top voice      gli vib  rvb ech vin wrm  bpm drums      kit snow chord */
    {W_STRINGS,   30, OC_16,  70,  68, 10, 30, 50,  75, L_OOMPAH,    40, 30,  60, LV_GLOCK,  0,  20,  55, 25, 15, 35,  126, DR_SLEIGH,  80, 25, CH_OFF,   {0}, "SLEIGH RIDE"},
    {W_CELESTA,   20, OC_8,   40,  80, 5,  0,  55,  55, L_PEDAL,     25, 20,  0,  LV_GLOCK,  0,  0,   65, 30, 10, 20,  104, DR_OFF,     0,  55, CH_OFF,   {0}, "SUGAR PLUM"},
    {W_ORGAN,     25, OC_8,   30,  75, 10, 3,  30,  85, L_BOOGIE,    60, 25,  0,  LV_FLUTE,  0,  0,   35, 25, 20, 40,  138, DR_ROCKIN,  85, 0,  CH_MAJ6,  {0}, "ROCKIN TREE"},
    {W_BRASS,     30, OC_8,   50,  60, 20, 8,  40,  80, L_OCTAVES,   55, 20,  45, LV_GLOCK,  0,  10,  45, 30, 0,  25,  116, DR_JINGLE,  80, 30, CH_MAJ7,  {0}, "JINGLE POP"},
    {W_CHOIR,     35, OC_16,  80,  55, 10, 60, 75,  50, L_PEDAL,     30, 60,  45, LV_CHIMES, 0,  0,   85, 20, 20, 30,  84,  DR_WALTZ,   45, 35, CH_OFF,   {0}, "SILENT NIGHT"},
    {W_CHOIR,     45, OC_ALL, 90,  60, 15, 62, 80,  0,  L_PEDAL,     30, 60,  40, LV_CHIMES, 0,  0,   95, 30, 0,  20,  90,  DR_OFF,     0,  50, CH_MAJOR, {0}, "ANGEL CHOIR"},
    {W_BRASS,     25, OC_16,  35,  55, 25, 5,  30,  80, L_POLKA,     50, 15,  55, LV_GLOCK,  0,  0,   40, 20, 0,  30,  112, DR_MARCH,   85, 0,  CH_OFF,   {0}, "TOY SOLDIERS"},
    {W_ORGAN,     20, OC_8,   45,  55, 10, 5,  40,  70, L_WALKING,   35, 40,  45, LV_FLUTE,  40, 50,  50, 20, 55, 60,  96,  DR_SWING,   60, 0,  CH_MAJ6,  {0}, "FIRESIDE"},
    {W_STRINGS,   35, OC_16,  85,  62, 10, 45, 60,  70, L_OOMPAH,    40, 40,  50, LV_FLUTE,  35, 55,  70, 25, 10, 25,  150, DR_WALTZ,   60, 30, CH_OFF,   {0}, "SNOW WALTZ"},
    {W_ORGAN,     30, OC_ALL, 40,  70, 10, 15, 70,  60, L_PEDAL,     20, 70,  60, LV_CHIMES, 0,  0,   95, 15, 0,  20,  80,  DR_OFF,     0,  20, CH_OFF,   {0}, "CHURCH BELLS"},
    {W_CELESTA,   25, OC_8,   55,  75, 10, 0,  45,  75, L_OOMPAH,    45, 25,  50, LV_GLOCK,  0,  0,   50, 35, 0,  20,  124, DR_JINGLE,  80, 45, CH_OFF,   {0}, "NORTH POLE"},
    {W_BRASS,     30, OC_8,   45,  58, 20, 6,  35,  80, L_WALKING,   55, 30,  0,  LV_FLUTE,  0,  0,   45, 25, 25, 45,  140, DR_SWING,   75, 0,  CH_DOM7,  {0}, "SANTA SWING"},
};
/* the chords: semitones over the key, up to four */
static const int8_t CHORDS[N_CHORD][4] = {
    {0, -1, -1, -1}, {0, 4, 7, -1}, {0, 4, 7, 9}, {0, 4, 7, 11}, {0, 4, 7, 10}, {0, 3, 7, -1},
};
/* how each orchestra wave behaves: sustain, decay (s), the filter envelope's depth, its decay (s) */
static const float WSUS[N_WAVE] = {0.0f, 1.0f, 1.0f, 0.75f, 1.0f};
static const float WDEC[N_WAVE] = {1.4f, 0.3f, 0.3f, 0.45f, 0.05f};
static const float WENV[N_WAVE] = {0.0f, 10.0f, 14.0f, 50.0f, 0.0f};
static const float WFDEC[N_WAVE] = {0.3f, 1.2f, 0.9f, 0.45f, 0.3f};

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
FI float wrapm(float x) { return x < 0.0f ? x + 1.0f : x >= 1.0f ? x - 1.0f : x; }   /* x within (-1, 2) */
FI float fracp(float x) { return x - (float)(int32_t)x; }                              /* x >= 0 */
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
FI float time_of(uint32_t p) { return 0.001f * fexp2((float)p * 0.1329f); }   /* 0..100: 1 ms .. 10 s */
static uint32_t seed = 18571225u;
FI float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
static uint32_t useed = 1225u;                  /* the screen's own, apart from the sound's */
FI uint32_t urand(void) { useed = useed * 1664525u + 1013904223u; return useed >> 8; }
FI float blep(float t, float dt, float idt)
{
    if (t < dt) { t *= idt; return t + t - t * t - 1.0f; }
    if (t > 1.0f - dt) { t = (t - 1.0f) * idt; return t * t + t + t + 1.0f; }
    return 0.0f;
}
FI float saw(float t, float dt, float idt) { return t + t - 1.0f - blep(t, dt, idt); }
FI float pulse(float t, float w, float dt, float idt) { return saw(t, dt, idt) - saw(wrap1(t + w), dt, idt); }
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
FI float tri1(float t) { t = fracp(t); return t < 0.5f ? t * 4.0f - 1.0f : 3.0f - t * 4.0f; }
FI uint32_t hash32(uint32_t h) { h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16; return h; }
/* a two-pole resonator's coefficients at f Hz, ringing for about tau s, and the input gain that keeps its peak near 1 */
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

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
typedef struct {
    float ph, ph2, ph3, ph4;
    float inc, idt, vramp;
    float amp, vel, bell;
    uint8_t stage, key;                         /* stage 1 attack, 2 decay, 3 sustain, 4 release */
    uint32_t age;
} voice_t;
static voice_t vo[NV];
static uint32_t age_ctr;

static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float ka, kd, kr, sus, kfd, fenv_amt, det, ens, res, rv, rv_fb, echo, fb, step_inc, kit, snow, bass, btone, bdm,
          lead, kglide, vib, vinyl, wa, drive, swm[2];
    uint32_t wave, octave, line, drums, chord, lvoice, barlen, ec_len;
} D;

/* the event queue: the main loop writes, render reads */
enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_PON, EV_POFF, EV_MAGIC, EV_INTRO };
enum { DRM_KICK, DRM_CLAP, DRM_SNARE, DRM_HAT, DRM_OHAT, DRM_RIDE, DRM_CRASH, DRM_JINGLE, DRM_BLOCK, DRM_BRUSH };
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
static uint32_t clk_cnt, clk_seen, pending_steps, sample_ctr, intro_seq, intro_mel, lead_trig;
static float f1, f2, f3, f4, fenv;
static uint32_t fenv_up;
static float bend, wheel, chvol = 1.0f, pwm_ph, ens_s, ens_f;
/* the ensemble: three taps on one line, swinging 120 degrees apart */
#define CH_N 2048
static float ch_buf[CH_N];
static uint32_t ch_w;
/* the echo, at half rate in 16 bits */
#define EC_N 16384u
static int16_t ec_l[EC_N], ec_r[EC_N];
static uint32_t ec_w;
static float ec_ol, ec_or, ec_sl, ec_sr;
/* the church: four combs and two all-passes a side, at half rate (so twice as long) */
static float rv_c0[1557], rv_c1[1617], rv_c2[1491], rv_c3[1422], rv_a0[556], rv_a1[441], rv_a2[579], rv_a3[464];
static float *const RV_CB[4] = {rv_c0, rv_c1, rv_c2, rv_c3};
static float *const RV_AB[4] = {rv_a0, rv_a1, rv_a2, rv_a3};
static const uint16_t RV_C[4] = {1557, 1617, 1491, 1422}, RV_A[4] = {556, 441, 579, 464};
static uint32_t rv_ci[4], rv_ai[4], half;
static float rv_lp[4], rv_acc, rv_ol, rv_or, rv_sl, rv_sr, ec_acc;
/* the bass: a saw and a square through their own filter, a tuba when it is dark, a string bass when bright */
static struct { float ph, ph2, inc, amp, env, fe, acc, lp, bp; uint32_t gate, on; } bv;
/* the top: one voice on the top key, a flute, a glockenspiel or the chimes */
static struct { float ph, mph, cur, tgt, amp, penv, vd, vph, inc, br; uint32_t on, seen; } ld;
/* the snow: a celesta, two octaves up */
static struct { float ph, mph, inc, amp, pan; } st;
/* the drums */
static float k_ph, k_pe, k_amp, k_click, k_g;
static float c_lp, c_bp, c_g, c_amp;
static uint32_t c_n;
static float s_p1, s_tone, s_nz, s_lp, s_bp, s_g;
static float h_amp, h_k, h_lp, h_g;
static reso_t jg[4];                            /* the sleigh bells: four small bells, struck at random */
static float jg_env, jg_k, jg_g, jg_lp;
static reso_t wb;                               /* the woodblock: the hooves */
static float wb_x, wb_amp, wb_g;
static float br_env, br_att, br_k, br_g, br_lp, br_lp2;   /* the brush */
/* MAGIC: the whip, then a bell tree running down */
#define WHIP_SW 3500u
#define WHIP_N (WHIP_SW + 2600u)
#define BT_START 4200u
#define BT_GAP 2500u
#define BT_NOTES 14u
static const uint8_t BT_NOTE[BT_NOTES] = {108, 105, 103, 100, 98, 96, 93, 91, 88, 86, 84, 81, 79, 76};
static uint32_t wp_t = WHIP_N, bt_i = BT_NOTES, bt_next;
static float wp_lp, wp_lp2;
static struct { float ph, mph, inc, amp; } bt[4];
static float vn_c, vn_h, wl_l, wl_r;
static float dc_x[2], dc_y[2];

static volatile float vis_amp[NV], vis_peak, vis_beat, vis_magic, vis_snow, vis_lead;
static volatile uint8_t vis_note[NV], vis_snote, vis_lnote;
static volatile uint32_t vis_step, vis_kicks;

/* ------------------------------------------------------------------------------------------------ the voices */
static void derive(void)
{
    const patch_t *p = &P;
    float beat_s, sw;
    uint32_t bpm = p->tempo < 40u ? 40u : p->tempo;
    D.wave = p->wave < N_WAVE ? p->wave : 0;
    D.octave = p->octave < N_OCTL ? p->octave : 0;
    D.line = p->line < N_LINE ? p->line : 0;
    D.drums = p->drums < N_DRUMS ? p->drums : 0;
    D.chord = p->chord < N_CHORD ? p->chord : 0;
    D.lvoice = p->lvoice < N_LV ? p->lvoice : 0;
    D.barlen = D.drums == DR_WALTZ ? 12u : 16u;
    sw = D.drums == DR_ROCKIN || D.drums == DR_SWING ? 0.64f : 0.5f;   /* the eighths swung */
    D.swm[0] = 0.5f / sw;
    D.swm[1] = 0.5f / (1.0f - sw);
    D.ka = k_of_s(time_of(p->attack) * 0.5f);
    D.kd = k_of_s(WDEC[D.wave]);
    D.kr = k_of_s(time_of(p->release) * 0.5f);
    D.sus = WSUS[D.wave];
    D.kfd = k_of_s(WFDEC[D.wave]) * (float)BLK;
    D.fenv_amt = WENV[D.wave];
    D.det = 1.0f + (float)p->detune * 0.00013f;
    D.ens = (float)p->ensemble * 0.01f;
    D.res = (float)p->reso * 0.036f;
    D.rv = (float)p->reverb * 0.011f;
    D.rv_fb = 0.8f + (float)p->reverb * 0.0015f;
    D.echo = (float)p->echo * 0.008f;
    D.fb = 0.25f + (float)p->echo * 0.0042f;
    D.step_inc = (float)bpm * 4.0f / 60.0f / SR;
    D.kit = (float)p->kit * 0.01f;
    D.snow = (float)p->snow * 0.0055f;
    D.bass = (float)p->bass * 0.0052f;
    D.btone = (float)p->btone * 0.01f;
    D.bdm = 1.0f - k_of_s(0.06f * fexp2((float)p->bdecay * 0.05f));
    D.lead = (float)p->lead * 0.0055f;
    D.kglide = p->glide ? clampf(k_of_s(0.004f * fexp2((float)p->glide * 0.072f)) * (float)BLK, 0.0f, 1.0f) : 1.0f;
    D.vib = (float)p->vibrato * 0.006f;
    D.vinyl = (float)p->vinyl * 0.01f;
    D.wa = 1.0f - (float)p->warmth * 0.0062f;   /* a one-pole low-pass on the mix, darker as WARMTH goes up */
    D.drive = 0.72f * (1.0f + (float)p->warmth * 0.012f);
    beat_s = 60.0f / (float)bpm;
    D.ec_len = (uint32_t)(beat_s * 0.75f * SR * 0.5f);              /* a dotted eighth, in half samples */
    if (D.ec_len > EC_N - 4u) D.ec_len = EC_N - 4u;
}
static void v_start(voice_t *v, uint32_t note, uint32_t vel)
{
    v->key = (uint8_t)note;
    v->vel = 0.4f + 0.6f * (float)vel * (1.0f / 127.0f);
    v->age = ++age_ctr;
    v->stage = 1;
    v->vramp = 0.0f;
    v->bell = 1.0f;
    if (!v->amp) v->ph = v->ph2 = v->ph3 = v->ph4 = 0.0f;
    fenv_up = 1;
}
static void trig(uint32_t note, uint32_t vel)
{
    uint32_t i, best = 0, bestage = ~0u;
    if (note > 127u) return;
    for (i = 0; i < NV; i++) if (vo[i].key == note && vo[i].stage) { v_start(&vo[i], note, vel); return; }
    for (i = 0; i < NV; i++) if (!vo[i].stage) { v_start(&vo[i], note, vel); return; }
    for (i = 0; i < NV; i++) if (vo[i].stage >= 4u && vo[i].age < bestage) { best = i; bestage = vo[i].age; }
    if (bestage == ~0u)
        for (i = 0; i < NV; i++) if (vo[i].age < bestage) { best = i; bestage = vo[i].age; }
    v_start(&vo[best], note, vel);
}
static void untrig(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].key == note && vo[i].stage && vo[i].stage != 4u) vo[i].stage = 4;
}
static void key_on(uint32_t note, uint32_t vel)
{
    const int8_t *c = CHORDS[D.chord];
    uint32_t i;
    chord_of[note & 127u] = (uint8_t)D.chord;
    for (i = 0; i < 4u && c[i] >= 0; i++) trig(note + (uint32_t)c[i], i ? vel * 7u / 8u : vel);
}
static void key_off(uint32_t note)
{
    const int8_t *c = CHORDS[chord_of[note & 127u] < N_CHORD ? chord_of[note & 127u] : 0];
    uint32_t i;
    for (i = 0; i < 4u && c[i] >= 0; i++) untrig(note + (uint32_t)c[i]);
}
static void all_voices_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 4;
}

/* ------------------------------------------------------------------------------------------------ the drums */
static void hit(uint32_t which, uint32_t arg, float g)
{
    static const float JG_TAU[3] = {0.05f, 0.09f, 0.4f};   /* a tap, a shake, a roll */
    switch (which) {
    case DRM_KICK: k_ph = 0.0f; k_pe = 1.0f; k_amp = 1.0f; k_click = 1.0f; k_g = g; vis_beat = 1.0f; vis_kicks++; break;
    case DRM_CLAP: c_n = 0; c_amp = 1.0f; c_g = g; break;
    case DRM_SNARE: s_tone = 1.0f; s_nz = 1.0f; s_g = g; break;
    case DRM_HAT: h_amp = 0.6f; h_k = k_of_s(0.025f); h_g = g; break;
    case DRM_OHAT: h_amp = 0.6f; h_k = k_of_s(0.2f); h_g = g; break;
    case DRM_RIDE: h_amp = 0.5f; h_k = k_of_s(0.32f); h_g = g; break;
    case DRM_CRASH: h_amp = 0.7f; h_k = k_of_s(0.9f); h_g = g; break;
    case DRM_JINGLE:
        jg_env = 1.0f; jg_k = 1.0f - k_of_s(JG_TAU[arg < 3u ? arg : 0]); jg_g = g;
        if (arg) vis_beat = vis_beat > 0.6f ? vis_beat : 0.6f;
        break;
    case DRM_BLOCK: reso_set(&wb, arg ? 760.0f : 1030.0f, 0.012f); wb_x = 1.0f; wb_amp = 1.0f; wb_g = g; break;
    case DRM_BRUSH: br_env = 1.0f; br_att = 0.0f; br_k = 1.0f - k_of_s(arg ? 0.28f : 0.11f); br_g = g; break;
    default: break;
    }
}
static void drums_step(uint32_t s)
{
    uint32_t sub = s & 3u, fill = (bar & 3u) == 3u;
    float g = D.kit;
    if (g <= 0.0f) return;
    switch (D.drums) {
    case DR_SLEIGH:                             /* the bells on the eighths, the hooves trotting, a soft kick, brushes */
        if (!(sub & 1u)) hit(DRM_JINGLE, sub ? 0u : 1u, g * (sub ? 0.55f : 0.9f));
        if (!(sub & 1u)) hit(DRM_BLOCK, sub ? 1u : 0u, g * 0.5f);
        if (s == 0u || s == 8u) hit(DRM_KICK, 0, g * 0.7f);
        if (s == 4u || s == 12u) hit(DRM_BRUSH, 0, g * 0.6f);
        if (fill && s == 12u) hit(DRM_JINGLE, 2, g);
        break;
    case DR_JINGLE:                             /* a pop beat with the bells in sixteenths */
        if (s == 0u || s == 6u || s == 8u) hit(DRM_KICK, 0, g);
        if (s == 4u || s == 12u) { hit(DRM_SNARE, 0, g * 0.6f); hit(DRM_CLAP, 0, g * 0.6f); }
        hit(DRM_JINGLE, s == 4u || s == 12u ? 1u : 0u, g * (s == 4u || s == 12u ? 0.85f : sub == 2u ? 0.55f : 0.32f));
        if (fill && s == 14u) hit(DRM_JINGLE, 2, g * 0.9f);
        break;
    case DR_ROCKIN:                             /* rock and roll, the eighths swung, the bells with the backbeat */
        if (s == 0u || s == 8u || s == 10u) hit(DRM_KICK, 0, g * (s == 10u ? 0.6f : 1.0f));
        if (s == 4u || s == 12u) { hit(DRM_SNARE, 0, g * 0.75f); hit(DRM_JINGLE, 1, g * 0.6f); }
        if (!(sub & 1u)) hit(DRM_HAT, 0, g * (sub ? 0.25f : 0.38f));
        if (fill && (s == 14u || s == 15u)) hit(DRM_SNARE, 0, g * 0.5f);
        break;
    case DR_SWING:                              /* brushes: the ride's ding, ding-a, the swish on 2 and 4 */
        if (s == 0u || s == 4u || s == 6u || s == 8u || s == 12u || s == 14u) hit(DRM_RIDE, 0, g * (sub ? 0.3f : 0.42f));
        if (s == 4u || s == 12u) { hit(DRM_BRUSH, 1, g * 0.6f); hit(DRM_JINGLE, 0, g * 0.35f); }
        if (!sub) hit(DRM_KICK, 0, g * 0.32f);
        break;
    case DR_WALTZ:                              /* oom, pah, pah */
        if (s == 0u) hit(DRM_KICK, 0, g * 0.8f);
        if (s == 4u || s == 8u) { hit(DRM_BRUSH, 0, g * 0.5f); hit(DRM_JINGLE, 1, g * 0.45f); }
        if (sub == 2u) hit(DRM_HAT, 0, g * 0.15f);
        if (fill && s == 8u) hit(DRM_JINGLE, 2, g * 0.7f);
        break;
    case DR_MARCH:                              /* the toy soldiers: a snare on the eighths and a roll into the bar */
        if (s == 0u || s == 8u) hit(DRM_KICK, 0, g * 0.8f);
        if (s == 4u || s == 12u) hit(DRM_SNARE, 0, g * 0.8f);
        else if (sub == 2u || s >= 13u) hit(DRM_SNARE, 0, g * 0.28f);
        if (s == 0u && !(bar & 3u)) hit(DRM_CRASH, 0, g * 0.45f);
        break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ bass, snow */
static void bass_note(int32_t note, uint32_t gate, float acc)
{
    bv.inc = note_hz((float)note + bend) * ISR;
    bv.fe = 1.0f;
    bv.env = 1.0f;
    bv.acc = acc;
    bv.on = 1;
    bv.gate = gate;
}
#define NO_NOTE 99
static void bass_step(uint32_t s)
{
    uint32_t i, minor = 0, major = 0, up = !(bar & 1u);
    int32_t off = NO_NOTE, root, third;
    float step_s = 1.0f / D.step_inc, gate = 0.6f, acc = 0.8f;
    if (D.bass <= 0.0f || !n_held) return;
    for (i = 1; i < n_held; i++) {              /* a minor chord held: the lines take its third */
        uint32_t iv = (uint32_t)(held[i] - held[0]) % 12u;
        if (iv == 3u) minor = 1;
        if (iv == 4u) major = 1;
    }
    third = minor && !major ? 3 : 4;
    if (D.drums == DR_WALTZ) {                  /* in three: the root on one (the fifth every other bar) */
        if (s == 0u) { off = up ? 0 : -5; gate = 2.5f; acc = 1.0f; }
        else if (D.line == L_WALKING && (s == 4u || s == 8u)) { off = s == 4u ? third : 7; gate = 2.5f; acc = 0.75f; }
    } else switch (D.line) {
    case L_OOMPAH: if (s == 0u || s == 8u) { off = s ? -5 : 0; gate = 1.8f; acc = s ? 0.8f : 1.0f; } break;
    case L_WALKING:
        if (!(s & 3u)) {
            static const int8_t UP[4] = {0, 4, 7, 9}, DN[4] = {12, 9, 7, 4};
            off = up ? UP[s >> 2] : DN[s >> 2];
            if (off == 4) off = third;
            gate = 3.4f; acc = (s >> 2) & 1u ? 0.75f : 0.95f;
        }
        break;
    case L_POLKA: if (!(s & 3u)) { off = (s >> 2) & 1u ? -5 : 0; gate = 1.4f; acc = (s >> 2) & 1u ? 0.75f : 1.0f; } break;
    case L_BOOGIE:
        if (!(s & 1u)) {
            static const int8_t BG[8] = {0, 4, 7, 9, 10, 9, 7, 4};
            off = BG[s >> 1];
            if (off == 4) off = third;
            gate = 1.6f; acc = (s & 3u) ? 0.7f : 1.0f;
        }
        break;
    case L_OCTAVES: if (!(s & 1u)) { off = (s >> 1) & 1u ? 12 : 0; gate = 1.4f; acc = (s >> 1) & 1u ? 0.75f : 1.0f; } break;
    case L_PEDAL: if (s == 0u || s == 8u) { off = 0; gate = 7.5f; acc = s ? 0.75f : 1.0f; } break;
    default: break;
    }
    if (off == NO_NOTE) return;
    root = held[0];
    while (root >= 40) root -= 12;
    while (root < 28) root += 12;
    bass_note(root + off, (uint32_t)(step_s * gate), acc);
}
static void snow_step(uint32_t s)
{
    uint32_t h = hash32(sample_ctr + s * 7919u), n;
    if (D.snow <= 0.0f || !n_held) return;
    if ((h & 7u) < 3u && (s & 3u)) return;      /* not every sixteenth: it drifts */
    n = held[(h >> 3) % n_held] + 24u;
    while (n > 98u) n -= 12u;
    st.inc = note_hz((float)n + bend) * ISR;
    st.amp = 0.6f + 0.4f * (float)((h >> 9) & 15u) * (1.0f / 15.0f);
    st.pan = (h >> 13) & 1u ? 0.8f : 0.2f;
    st.ph = st.mph = 0.0f;
    vis_snow = 1.0f;
    vis_snote = (uint8_t)n;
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

/* ------------------------------------------------------------------------------------------------ the intro's bars */
/* the refrain of Jingle Bells (Pierpont, 1857, long in the public domain) in C: the chords a half bar at a time,
 * the tune on the glockenspiel a quarter at a time (0: it rings on) */
static const uint8_t INTRO_CH[8][4] = {{48, 60, 64, 67}, {48, 60, 64, 67}, {45, 57, 60, 64}, {45, 57, 60, 64},
                                       {41, 57, 60, 65}, {43, 59, 62, 65}, {48, 60, 64, 67}, {48, 60, 64, 67}};
static const uint8_t INTRO_MEL[4][4] = {{76, 76, 76, 0}, {76, 76, 76, 0}, {76, 79, 72, 74}, {76, 0, 0, 0}};
static void intro_half(uint32_t b, uint32_t h)
{
    uint32_t i, k = b * 2u + h;
    if (b >= 4u) {
        for (i = 0; i < n_held; i++) untrig(held[i]);
        n_held = 0;
        intro_seq = 0;
        intro_mel = 0;
        return;
    }
    if (k && INTRO_CH[k][0] == INTRO_CH[k - 1u][0] && INTRO_CH[k][3] == INTRO_CH[k - 1u][3]) return;
    for (i = 0; i < n_held; i++) untrig(held[i]);
    n_held = 0;
    for (i = 0; i < 4u; i++) { held_add(INTRO_CH[k][i]); trig(INTRO_CH[k][i], i ? 72u : 90u); }
}

/* ------------------------------------------------------------------------------------------------ the clock */
static void on_step(void)
{
    uint32_t s = step + 1u;
    if (s >= D.barlen) { s = 0; bar++; }
    step = s;
    vis_step = s;
    if (intro_seq) {
        if (s == 0u || s == 8u) intro_half(bar, s ? 1u : 0u);
        if (intro_seq && !(s & 3u) && bar < 4u && INTRO_MEL[bar][s >> 2]) { intro_mel = INTRO_MEL[bar][s >> 2]; lead_trig++; }
    }
    if (run) drums_step(s);
    bass_step(s);
    snow_step(s);
}
static void restart_clock(void) { step = D.barlen - 1u; step_ph = 0.999f; }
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
            if ((D.bass > 0.0f || D.snow > 0.0f) && !n_held && !run && !pending_steps) restart_clock();
            held_add(a);
            key_on(a, b);
            lead_trig++;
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
        case EV_PON: trig(a, b); break;         /* the intro's: the orchestra only */
        case EV_POFF: untrig(a); break;
        case EV_MAGIC:
            wp_t = 0;
            bt_i = 0;
            bt_next = BT_START;
            hit(DRM_JINGLE, 2, 0.9f);
            vis_magic = 0.001f;
            break;
        case EV_INTRO: intro_seq = 1; run = 1; restart_clock(); bar = ~0u; break;
        case EV_ALLOFF:
            all_voices_off();
            n_held = 0;
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            n_phys = 0;
            bv.on = 0;
            intro_seq = 0;
            intro_mel = 0;
            break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
/* a voice through n samples with one wave (a constant where it is called) */
FI void voice_run(voice_t *restrict v, uint32_t n, const uint32_t wave, const float w, float *restrict xb)
{
    const uint32_t oc16 = D.octave == OC_16 || D.octave == OC_ALL, oc4 = D.octave == OC_4 || D.octave == OC_ALL;
    uint32_t i;
    for (i = 0; i < n; i++) {
            float o, dt, dt2, a, b;
            if (!v->stage) break;
            switch (v->stage) {
            case 1: v->amp += (1.15f - v->amp) * D.ka; if (v->amp >= 1.0f) { v->amp = 1.0f; v->stage = 2; } break;
            case 2:
                v->amp += (D.sus - v->amp) * D.kd;
                if (D.sus <= 0.0f) { if (v->amp < 0.0004f) { v->amp = 0.0f; v->stage = 0; continue; } }
                else if (v->amp - D.sus < 0.001f) v->stage = 3;
                break;
            case 3: v->amp = D.sus; break;
            default: v->amp -= v->amp * D.kr; if (v->amp < 0.0003f) { v->amp = 0.0f; v->stage = 0; } break;
            }
            dt = v->inc;
            dt2 = dt * D.det;
            v->ph += dt; if (v->ph >= 1.0f) v->ph -= 1.0f;
            v->ph2 += dt2; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
            switch (wave) {
            case W_CELESTA: {                   /* a struck bar: the hammer's bright partial at 4, gone fast */
                float m;
                v->ph3 += dt * 4.0f; v->ph3 -= (float)(int32_t)v->ph3;
                m = fsin1(v->ph3) * (0.03f + 0.32f * v->bell);
                o = (fsin1(wrapm(v->ph + m)) + 0.5f * fsin1(wrapm(v->ph2 + m * 0.5f))) * 0.75f;
                xb[i] += o * v->amp * v->vel;
                continue;
            }
            case W_ORGAN: {                     /* drawbars 8', 4', 2 2/3' and a chorus 8', the percussion on the third */
                v->ph3 += dt * 2.0f; v->ph3 -= (float)(int32_t)v->ph3;
                v->ph4 += dt * 3.0f; v->ph4 -= (float)(int32_t)v->ph4;
                o = fsin1(v->ph) * 0.55f + fsin1(v->ph2) * 0.3f + fsin1(v->ph3) * 0.42f + fsin1(v->ph4) * (0.18f + 0.35f * v->bell);
                xb[i] += o * v->amp * v->vel * 0.9f;
                continue;
            }
            case W_STRINGS: o = (saw(v->ph, dt, v->idt) + saw(v->ph2, dt2, v->idt)) * 0.5f; break;
            case W_BRASS: o = (saw(v->ph, dt, v->idt) + pulse(v->ph2, 0.5f, dt2, v->idt) * 0.8f) * 0.5f; break;
            default: o = (pulse(v->ph, w, dt, v->idt) + pulse(v->ph2, 1.0f - w, dt2, v->idt)) * 0.45f; break;
            }
            if (oc16) {       /* 16': a saw an octave down */
                a = dt * 0.5f;
                v->ph3 += a; if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                o += saw(v->ph3, a, v->idt * 2.0f) * 0.42f;
            }
            if (oc4 && dt < 0.2f) {   /* 4': a saw an octave up */
                b = dt * 2.0f;
                v->ph4 += b; if (v->ph4 >= 1.0f) v->ph4 -= 1.0f;
                o += saw(v->ph4, b, v->idt * 0.5f) * 0.3f;
            }
            xb[i] += o * v->amp * v->vel;
    }
}
/* the same with the voice's state in registers through the block, for the waves it makes quicker (measured) */
FI void voice_run_l(voice_t *home, uint32_t n, const uint32_t wave, const float w, float *restrict xb)
{
    voice_t here = *home;
    voice_run(&here, n, wave, w, xb);
    *home = here;
}
/* voices j0..j1-1 through n samples, each a whole block at once, into xb: on core 0,
 * and half of them on core 1 (H->c1_run) while core 0 does the other half, when the host has one that takes jobs */
static void voices(uint32_t j0, uint32_t j1, uint32_t n, float w, float *restrict xb)
{
    uint32_t i, j;
    for (i = 0; i < n; i++) xb[i] = 0.0f;
    for (j = j0; j < j1; j++) {
        voice_t *v = &vo[j];
        if (!v->stage) continue;
        switch (D.wave) {                       /* the loop made for each wave, so no sample asks which */
        case W_STRINGS: voice_run_l(v, n, W_STRINGS, w, xb); break;
        case W_BRASS: voice_run_l(v, n, W_BRASS, w, xb); break;
        case W_CHOIR: voice_run_l(v, n, W_CHOIR, w, xb); break;
        case W_ORGAN: voice_run_l(v, n, W_ORGAN, w, xb); break;
        case W_CELESTA: voice_run_l(v, n, W_CELESTA, w, xb); break;
        default: break;
        }
    }
}
static struct { uint32_t n, split; float w; } vjob;
static float xb1[BLK];
FI float vnoise(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(int32_t)*s * (1.0f / 2147483648.0f); }
/* the top, the snow, the bass and the drums through n samples into pl / pr / prin / pein: core 1's job after its half of the voices (their own noise) */
static uint32_t pseed = 0x6C8E9CF5u;
static float pl[BLK], pr[BLK], prin[BLK], pein[BLK];
static struct { float lmi, pdec, sidt, bf, bidt; } pj;
static void perc(uint32_t n)
{
    uint32_t i, j, sd = pseed;
    const float lmi = pj.lmi, pdec = pj.pdec, sidt = pj.sidt, bf = pj.bf, bidt = pj.bidt;
    float d;
    /* each instrument through the whole block at once, and only the ones that sound,
     * each stopping on the very sample it falls silent (a phase that ran on would start the next note elsewhere) */
    for (i = 0; i < n; i++) pl[i] = pr[i] = prin[i] = pein[i] = 0.0f;
    /* the top */
    if (D.lvoice == LV_FLUTE) {
        if (ld.on || ld.amp > 0.0003f)
            for (i = 0; i < n && (ld.on || ld.amp > 0.0003f); i++) {
                float o, z = vnoise(&sd);
                ld.amp += ((ld.on ? 1.0f : 0.0f) - ld.amp) * (ld.on ? 0.003f : 0.0005f);
                ld.ph += ld.inc; if (ld.ph >= 1.0f) ld.ph -= 1.0f;
                ld.br += 0.2f * (z - ld.br);
                o = fsin1(wrapm(ld.ph + fsin1(ld.ph) * 0.1f)) + ld.br * 0.12f;
                d = o * ld.amp * D.lead * chvol;
                pl[i] += d; pr[i] += d;
                prin[i] += d * 0.8f;
                pein[i] += d * 1.2f;
            }
    } else if (ld.penv > 0.0003f)        /* a bell: struck, its partial (3.5 the glockenspiel's, 1.4 the chimes') fading first */
        for (i = 0; i < n && ld.penv > 0.0003f; i++) {
            float o;
            ld.ph += ld.inc; if (ld.ph >= 1.0f) ld.ph -= 1.0f;
            ld.mph += ld.inc * lmi; ld.mph -= (float)(int32_t)ld.mph;
            o = fsin1(wrapm(ld.ph + fsin1(ld.mph) * ld.penv * (lmi > 2.0f ? 0.35f : 0.6f)));
            d = o * ld.penv * D.lead * chvol * 1.1f;
            ld.penv *= pdec;
            pl[i] += d * 0.9f; pr[i] += d * 1.1f;
            prin[i] += d;
            pein[i] += d * 1.1f;
        }
    /* the snow: a celesta, ratio 4, panned */
    if (st.amp > 0.0005f)
        for (i = 0; i < n && st.amp > 0.0005f; i++) {
            float o;
            st.ph += st.inc; if (st.ph >= 1.0f) st.ph -= 1.0f;
            st.mph += sidt; st.mph -= (float)(int32_t)st.mph;
            o = fsin1(wrapm(st.ph + fsin1(st.mph) * st.amp * 0.12f)) * st.amp * D.snow * chvol;
            st.amp *= 0.99982f;
            pl[i] += o * (1.0f - st.pan) * 1.6f; pr[i] += o * st.pan * 1.6f;
            prin[i] += o;
            pein[i] += o * 1.4f;
        }
    /* the bass: a saw and a square, a little apart, through a two-pole low-pass */
    if (bv.on || bv.amp > 0.0003f || bv.gate)
        for (i = 0; i < n; i++) {
            if (bv.gate && !--bv.gate) bv.on = 0;
            if (!bv.on && bv.amp <= 0.0003f) continue;
            const float dt = bv.inc;
            float o, hp;
            bv.amp += ((bv.on ? 1.0f : 0.0f) - bv.amp) * (bv.on ? 0.03f : 0.004f);
            bv.env *= D.bdm;
            bv.ph += dt; if (bv.ph >= 1.0f) bv.ph -= 1.0f;
            bv.ph2 += dt * 1.004f; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
            o = saw(bv.ph, dt, bidt) * 0.6f + pulse(bv.ph2, 0.5f, dt * 1.004f, bidt) * 0.4f;
            bv.lp += bf * bv.bp;
            hp = o - bv.lp - 0.5f * bv.bp;
            bv.bp += bf * hp;
            d = sat(bv.lp * 1.1f) * bv.amp * (0.3f + 0.7f * bv.env) * (0.6f + 0.4f * bv.acc) * D.bass * chvol;
            pl[i] += d; pr[i] += d;
            prin[i] += d * 0.08f;
        }
    /* the drums */
    if (k_amp > 0.0005f)                    /* the kick: a sine falling fast, a click on top */
        for (i = 0; i < n && k_amp > 0.0005f; i++) {
            k_ph = wrap1(k_ph + (50.0f + 130.0f * k_pe) * ISR);
            k_pe *= 0.9986f;
            k_amp *= 0.99966f;
            d = (fsin1(k_ph) * k_amp * 1.1f + vnoise(&sd) * k_click * 0.12f) * k_g;
            k_click *= 0.9f;
            pl[i] += d; pr[i] += d;
        }
    if (c_amp > 0.0005f)                    /* the clap: three bursts of band-passed noise, then a tail */
        for (i = 0; i < n && c_amp > 0.0005f; i++) {
            float z = vnoise(&sd), hp, e;
            hp = z - c_lp - 0.5f * c_bp;
            c_bp += 0.18f * hp;
            c_lp += 0.18f * c_bp;
            e = c_n < 1323u ? 1.0f - (float)(c_n % 441u) * (1.0f / 441.0f) : c_amp;
            if (c_n >= 1323u) c_amp *= 0.99955f;
            c_n++;
            d = c_bp * e * c_g * 0.9f;
            pl[i] += d; pr[i] += d * 0.9f;
            prin[i] += d * 1.1f;
        }
    if (s_nz > 0.0005f)                    /* the snare: a tone and a noise tail */
        for (i = 0; i < n && s_nz > 0.0005f; i++) {
            float z = vnoise(&sd), hp;
            s_p1 = wrap1(s_p1 + 190.0f * ISR);
            d = fsin1(s_p1) * s_tone * 0.4f;
            s_tone *= 0.9992f;
            hp = z - s_lp - 0.7f * s_bp;
            s_bp += 0.35f * hp;
            s_lp += 0.35f * s_bp;
            d += (s_bp * 0.5f + z * 0.3f) * s_nz;
            s_nz *= 0.9996f;
            d *= s_g * 0.5f;
            pl[i] += d; pr[i] += d;
            prin[i] += d * 0.7f;
        }
    if (h_amp > 0.0005f)                    /* the hats and the ride: noise, high-passed */
        for (i = 0; i < n && h_amp > 0.0005f; i++) {
            float z = vnoise(&sd), hp;
            h_lp += (z - h_lp) * 0.5f;
            hp = z - h_lp;
            d = hp * h_amp * h_g * 0.3f;
            h_amp -= h_amp * h_k;
            pl[i] += d * 0.75f; pr[i] += d;
            prin[i] += d * 0.3f;
        }
    if (jg_env > 0.0003f)                    /* the sleigh bells: four little bells struck at random, thick at first */
        for (i = 0; i < n && jg_env > 0.0003f; i++) {
            float z = vnoise(&sd), xi = 0.0f, o;
            if (fabsf_(z) < jg_env * 0.025f) xi = (z > 0.0f ? 1.0f : -1.0f) * (0.4f + jg_env * 0.6f);
            o = reso_run(&jg[0], xi) + reso_run(&jg[1], -xi) + reso_run(&jg[2], xi * 0.8f) + reso_run(&jg[3], -xi * 0.7f);
            jg_lp += 0.5f * (z - jg_lp);
            o += (z - jg_lp) * jg_env * 0.35f;
            jg_env *= jg_k;
            d = o * jg_g * 0.14f;
            pl[i] += d * 0.85f; pr[i] += d * 1.15f;
            prin[i] += d * 0.6f;
        }
    if (wb_amp > 0.0005f)                    /* the woodblock: a hoof */
        for (i = 0; i < n && wb_amp > 0.0005f; i++) {
            d = reso_run(&wb, wb_x) * wb_g * 0.55f;
            wb_x = 0.0f;
            wb_amp *= 0.9993f;
            pl[i] += d * 1.1f; pr[i] += d * 0.8f;
            prin[i] += d * 0.4f;
        }
    if (br_env > 0.0005f)                    /* the brush: a swish of soft noise */
        for (i = 0; i < n && br_env > 0.0005f; i++) {
            float z = vnoise(&sd);
            br_lp += 0.45f * (z - br_lp);
            br_lp2 += 0.06f * (br_lp - br_lp2);
            if (br_att < 1.0f) br_att += 1.0f / (0.012f * SR);
            d = (br_lp - br_lp2) * br_env * (br_att < 1.0f ? br_att : 1.0f) * br_g * 0.5f;
            br_env *= br_k;
            pl[i] += d * 0.9f; pr[i] += d;
            prin[i] += d * 0.6f;
        }
    if (wp_t < WHIP_N)                    /* MAGIC: the whip's swish, then its crack */
        for (i = 0; i < n && wp_t < WHIP_N; i++) {
            float z = vnoise(&sd);
            if (wp_t < WHIP_SW) {
                float a = (float)wp_t * (1.0f / (float)WHIP_SW);
                wp_lp += (0.05f + 0.4f * a) * (z - wp_lp);
                d = wp_lp * a * a * 0.3f;
            } else {
                float m = 1.0f - (float)(wp_t - WHIP_SW) * (1.0f / (float)(WHIP_N - WHIP_SW));
                wp_lp2 += 0.35f * (z - wp_lp2);
                d = (z - wp_lp2) * m * m * m * m * 1.3f;
            }
            wp_t++;
            pl[i] += d; pr[i] += d;
            prin[i] += d * 0.8f;
            pein[i] += d * 0.5f;
        }
    if (bt_i < BT_NOTES || bt[0].amp > 0.0005f || bt[1].amp > 0.0005f || bt[2].amp > 0.0005f || bt[3].amp > 0.0005f)
      for (i = 0; i < n; i++) {
        if (bt_i < BT_NOTES && --bt_next == 0u) {   /* the bell tree, a bell at a time */
            uint32_t k = bt_i & 3u;
            bt[k].inc = note_hz((float)BT_NOTE[bt_i]) * ISR;
            bt[k].ph = bt[k].mph = 0.0f;
            bt[k].amp = 1.0f - (float)bt_i * 0.03f;
            bt_i++;
            bt_next = BT_GAP;
        }
        for (j = 0; j < 4u; j++)
            if (bt[j].amp > 0.0005f) {
                float o;
                bt[j].ph += bt[j].inc; if (bt[j].ph >= 1.0f) bt[j].ph -= 1.0f;
                bt[j].mph += bt[j].inc * 2.76f; bt[j].mph -= (float)(int32_t)bt[j].mph;
                o = fsin1(wrapm(bt[j].ph + fsin1(bt[j].mph) * 0.2f * bt[j].amp)) * bt[j].amp * 0.16f;
                bt[j].amp *= 0.99993f;
                if (j & 1u) { pl[i] += o * 0.6f; pr[i] += o * 1.3f; } else { pl[i] += o * 1.3f; pr[i] += o * 0.6f; }
                prin[i] += o;
                pein[i] += o * 1.2f;
            }
      }
    pseed = sd;
}
#ifndef VSPLIT
#define VSPLIT 6u                            /* the voices core 0 makes; core 1 the rest, and the band (measured best); one more while the drums play, but for the choir, the heaviest voice */
#endif
static void voices_c1(uint32_t arg) { (void)arg; voices(vjob.split, NV, vjob.n, vjob.w, xb1); perc(vjob.n); }
static uint8_t c1_ok = 1;                       /* 0: core 1 missed a job's deadline, the host holds it now */

static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j, c, want;
    float cut_note, g, fk, peak = 0.0f, vib, w, kfd = 1.0f - D.kfd, bf, bidt, sidt, lmi = 0.0f, pdec = 1.0f, xb[BLK];
    int midi_clk = sample_ctr - clk_seen < 22050u && clk_seen;

    if (kfd < 0.0f) kfd = 0.0f;
    pwm_ph = wrap1(pwm_ph + 0.4f * (float)BLK * ISR);
    w = 0.5f + 0.36f * fsin1(pwm_ph);
    for (j = 0; j < NV; j++) {
        voice_t *v = &vo[j];
        float hz;
        if (!v->stage) continue;
        if (v->vramp < 1.0f) v->vramp += (float)BLK / (0.8f * SR);
        hz = note_hz((float)v->key + bend + wheel * v->vramp * 0.3f * fsin1(ld.vph));
        v->inc = clampf(hz * ISR, 0.00001f, 0.45f);
        v->idt = 1.0f / v->inc;
        v->bell *= D.wave == W_ORGAN ? 0.996f : 0.9985f;
    }
    /* the filter's envelope: up with the attack, down after it */
    if (fenv_up) { fenv += (1.0f - fenv) * clampf(D.ka * (float)BLK, 0.002f, 0.6f); if (fenv > 0.97f) fenv_up = 0; }
    else fenv *= kfd;
    cut_note = 24.0f + (float)P.cutoff * 1.0f + fenv * D.fenv_amt;
    g = em1(2.0f * PI * note_hz(clampf(cut_note, 10.0f, 130.0f)) / (2.0f * SR));
    if (g > 0.9f) g = 0.9f;
    fk = D.res;
    /* the bass's filter */
    bv.fe -= bv.fe * 0.006f * (float)BLK;
    if (bv.fe < 0.0f) bv.fe = 0.0f;
    bf = 2.0f * PI * note_hz(clampf(30.0f + D.btone * 50.0f + bv.fe * bv.acc * 38.0f, 20.0f, 118.0f)) * ISR;
    if (bf > 0.85f) bf = 0.85f;
    bidt = 1.0f / (bv.inc > 0.00001f ? bv.inc : 0.00001f);
    /* the top: the top key (or the intro's tune), struck again on every new key */
    want = D.lead > 0.0f && (n_held || intro_mel);
    if (want) {
        float t = intro_seq && intro_mel ? (float)intro_mel : (float)held[n_held ? n_held - 1u : 0];
        if (D.lvoice == LV_GLOCK) t += 12.0f;
        if (!ld.on && ld.amp < 0.02f) ld.cur = t;
        if (t != ld.tgt) { ld.vd = 0.0f; ld.tgt = t; }
    }
    if (lead_trig != ld.seen) {
        ld.seen = lead_trig;
        if (want && D.lvoice != LV_FLUTE) { ld.penv = 1.0f; ld.mph = 0.0f; ld.cur = ld.tgt; ld.vd = 0.0f; }
    }
    ld.on = want;
    if (D.lvoice == LV_FLUTE) ld.cur += (ld.tgt - ld.cur) * D.kglide;
    else ld.cur = ld.tgt;
    ld.vph = wrap1(ld.vph + 5.4f * (float)BLK * ISR);
    if (ld.vd < 1.0f) ld.vd += (float)BLK * ISR * 1.4f;
    vib = fsin1(ld.vph) * (D.vib * ld.vd * ld.vd + wheel);
    ld.inc = clampf(note_hz(ld.cur + bend + vib) * ISR, 0.00001f, 0.45f);
    if (D.lvoice == LV_GLOCK) { lmi = 3.5f; pdec = 0.99988f; }
    else if (D.lvoice == LV_CHIMES) { lmi = 1.4f; pdec = 0.99995f; }
    vis_lead = D.lvoice == LV_FLUTE ? ld.amp : ld.penv;
    vis_lnote = (uint8_t)ld.tgt;
    sidt = st.inc * 4.0f;

    /* the step clock first, for the block: what a step starts begins with it (16 samples, 0.36 ms) */
    if (!midi_clk)
        for (i = 0; i < n; i++) {
                step_ph += D.step_inc * D.swm[(step >> 1) & 1u];
                if (step_ph >= 1.0f) { step_ph -= 1.0f; on_step(); }
        }
    /* the voices, half of them on core 1 when it takes the job */
    {
        int c1 = 0;
        pj.lmi = lmi; pj.pdec = pdec; pj.sidt = sidt; pj.bf = bf; pj.bidt = bidt;
        if (c1_ok && HB_HOST_HAS(H, c1_wait)) { vjob.n = n; vjob.w = w; vjob.split = run && D.kit > 0.0f && D.wave != W_CHOIR ? VSPLIT + 1u : VSPLIT; c1 = H->c1_run(voices_c1, 0); }
        voices(0, c1 ? vjob.split : NV, n, w, xb);
        if (!c1) perc(n);
        if (c1) {
            if (H->c1_wait() != 0) { c1_ok = 0; voices(vjob.split, NV, n, w, xb1); perc(n); }   /* (on, from where it left) */
            for (i = 0; i < n; i++) { xb[i] += xb1[i]; }
        }
    }

    for (i = 0; i < n; i++) {
        float x = xb[i], l, r, d, s, rin = 0.0f, ein = 0.0f, ol, or_;
        x *= 0.28f;
        for (j = 0; j < 2; j++) {
            float in = sat(x * (1.0f + 0.4f * fk) - fk * f4);
            f1 += g * (in - f1);
            f2 += g * (f1 - f2);
            f3 += g * (f2 - f3);
            f4 += g * (f3 - f4);
        }
        s = f4;
        d = s - dc_x[0] + 0.9975f * dc_y[0]; dc_x[0] = s; dc_y[0] = d; s = d * chvol;
        ol = or_ = s;
        /* the ensemble: three taps, each on a slow and a fast swing, 120 degrees apart */
        if (D.ens > 0.0f) {
            float tp[3];
            uint32_t k;
            ch_buf[ch_w & (CH_N - 1u)] = s;
            ens_s = wrap1(ens_s + 0.62f * ISR);
            ens_f = wrap1(ens_f + 6.1f * ISR);
            for (k = 0; k < 3u; k++) {
                float o3 = (float)k * 0.33333f, dl = 330.0f + 150.0f * tri1(ens_s + o3) + 14.0f * tri1(ens_f + o3), fr;
                uint32_t il = (uint32_t)dl;
                fr = dl - (float)il;
                tp[k] = ch_buf[(ch_w - il) & (CH_N - 1u)] * (1.0f - fr) + ch_buf[(ch_w - il - 1u) & (CH_N - 1u)] * fr;
            }
            ch_w++;
            ol = s * (1.0f - D.ens * 0.45f) + (tp[0] + tp[1] * 0.5f) * D.ens * 0.62f;
            or_ = s * (1.0f - D.ens * 0.45f) + (tp[2] + tp[1] * 0.5f) * D.ens * 0.62f;
        }
        l = ol; r = or_;
        rin = (ol + or_) * 0.5f;
        ein = rin * 0.3f;
        /* the top, the snow, the bass, the drums (made for the block beforehand, by core 1 when it takes the job) */
        l += pl[i]; r += pr[i]; rin += prin[i]; ein += pein[i];
        /* the echo, dotted eighths, ping-pong, at half rate; and the church, at half rate too */
        ec_acc += ein * 0.5f;
        rv_acc += rin * 0.5f;
        if ((half ^= 1u) == 0u) {
            if (D.echo > 0.0f) {
                float in = ec_acc, rl, rr;
                uint32_t rd = (ec_w - D.ec_len) & (EC_N - 1u);
                rl = (float)ec_l[rd] * (1.0f / 32768.0f);
                rr = (float)ec_r[rd] * (1.0f / 32768.0f);
                ec_l[ec_w & (EC_N - 1u)] = (int16_t)(clampf(in + rr * D.fb, -0.99f, 0.99f) * 32767.0f);
                ec_r[ec_w & (EC_N - 1u)] = (int16_t)(clampf(rl * D.fb, -0.99f, 0.99f) * 32767.0f);
                ec_w++;
                ec_ol = rl; ec_or = rr;
            }
            if (D.rv > 0.0f) {
                float in = rv_acc * 0.03f, acc = 0.0f, t;
                for (c = 0; c < 4u; c++) {
                    float *bb = RV_CB[c], y = bb[rv_ci[c]];
                    rv_lp[c] += 0.55f * (y - rv_lp[c]);
                    bb[rv_ci[c]] = in + rv_lp[c] * D.rv_fb + DNZ;
                    if (++rv_ci[c] >= RV_C[c]) rv_ci[c] = 0;
                    acc += y;
                }
                rv_ol = acc;
                for (c = 0; c < 2u; c++) {
                    float *bb = RV_AB[c], y = bb[rv_ai[c]];
                    t = rv_ol;
                    bb[rv_ai[c]] = t + y * 0.5f;
                    if (++rv_ai[c] >= RV_A[c]) rv_ai[c] = 0;
                    rv_ol = y - t;
                }
                rv_or = acc;
                for (c = 2; c < 4u; c++) {
                    float *bb = RV_AB[c], y = bb[rv_ai[c]];
                    t = rv_or;
                    bb[rv_ai[c]] = t + y * 0.5f;
                    if (++rv_ai[c] >= RV_A[c]) rv_ai[c] = 0;
                    rv_or = y - t;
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
        if (D.rv > 0.0f) {
            rv_sl += (rv_ol - rv_sl) * 0.4f;
            rv_sr += (rv_or - rv_sr) * 0.4f;
            l += rv_sl * D.rv;
            r += rv_sr * D.rv;
        }
        if (D.vinyl > 0.0f) {                   /* an old record: its clicks and its hiss */
            float z = noise();
            if (fabsf_(z) < D.vinyl * 0.0012f) vn_c = z > 0.0f ? 0.5f : -0.4f;
            vn_h += 0.1f * (noise() - vn_h);
            d = vn_c * 0.3f + vn_h * D.vinyl * 0.035f;
            vn_c *= 0.45f;
            l += d; r += d * 0.85f;
        }
        wl_l += D.wa * (l - wl_l);              /* the warmth: darker, and pushed harder into the valve */
        wl_r += D.wa * (r - wl_r);
        l = sat(wl_l * D.drive) * 30000.0f;
        r = sat(wl_r * D.drive) * 30000.0f;
        if (fabsf_(l) > peak) peak = fabsf_(l);
        out[2 * i] += (int32_t)l;
        out[2 * i + 1u] += (int32_t)r;
    }
    sample_ctr += n;
    vis_peak = peak * (1.0f / 30000.0f);
    for (j = 0; j < NV; j++) {
        vis_amp[j] = vo[j].stage ? vo[j].amp * vo[j].vel : 0.0f;
        vis_note[j] = vo[j].key;
    }
    if (vis_beat > 0.0f) vis_beat *= 0.9975f;  /* about 150 ms (a block is 16 samples) */
    if (vis_snow > 0.0f) vis_snow *= 0.996f;
    if (vis_magic > 0.0f) { vis_magic += (float)BLK / (1.8f * SR); if (vis_magic > 1.0f) vis_magic = 0.0f; }
}
#ifdef HOLLY_PROFILE                            /* a build to measure with: render's share of the chip, on the screen */
static volatile uint32_t prof_now, prof_max;
#endif
/* denormals: a filter or an effect left ringing down to nothing sinks into numbers the FPU takes many cycles
 * over; once a block, what is that small becomes 0 (and DNZ keeps each feedback buffer just above them) */
FI float dnz(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }
static void flush_states(void)
{
    uint32_t i;
    f1 = dnz(f1);
    f2 = dnz(f2);
    f3 = dnz(f3);
    f4 = dnz(f4);
    fenv = dnz(fenv);
    ens_s = dnz(ens_s);
    ens_f = dnz(ens_f);
    ec_ol = dnz(ec_ol);
    ec_or = dnz(ec_or);
    ec_sl = dnz(ec_sl);
    ec_sr = dnz(ec_sr);
    rv_acc = dnz(rv_acc);
    rv_ol = dnz(rv_ol);
    rv_or = dnz(rv_or);
    rv_sl = dnz(rv_sl);
    rv_sr = dnz(rv_sr);
    k_amp = dnz(k_amp);
    c_lp = dnz(c_lp);
    c_bp = dnz(c_bp);
    c_amp = dnz(c_amp);
    s_lp = dnz(s_lp);
    s_bp = dnz(s_bp);
    h_amp = dnz(h_amp);
    h_lp = dnz(h_lp);
    jg_env = dnz(jg_env);
    jg_lp = dnz(jg_lp);
    wb_amp = dnz(wb_amp);
    br_env = dnz(br_env);
    br_lp = dnz(br_lp);
    br_lp2 = dnz(br_lp2);
    wp_lp = dnz(wp_lp);
    wp_lp2 = dnz(wp_lp2);
    vn_c = dnz(vn_c);
    vn_h = dnz(vn_h);
    wl_l = dnz(wl_l);
    wl_r = dnz(wl_r);
    for (i = 0; i < sizeof rv_lp / sizeof(float); i++) ((float *)rv_lp)[i] = dnz(((float *)rv_lp)[i]);
    for (i = 0; i < sizeof dc_x / sizeof(float); i++) ((float *)dc_x)[i] = dnz(((float *)dc_x)[i]);
    for (i = 0; i < sizeof dc_y / sizeof(float); i++) ((float *)dc_y)[i] = dnz(((float *)dc_y)[i]);
    bv.fe = dnz(bv.fe);
    bv.env = dnz(bv.env);
    k_pe = dnz(k_pe);
    k_click = dnz(k_click);
    s_tone = dnz(s_tone);
    s_nz = dnz(s_nz);
    vis_beat = dnz(vis_beat);
    vis_snow = dnz(vis_snow);
}

static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
#ifdef HOLLY_PROFILE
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
#ifdef HOLLY_PROFILE
    {   /* ticks are 24 MHz: n frames have n / 44100 s */
        uint32_t pct = (H->ticks() - t0) * 100u / (n * 544u);
        prof_now = pct;
        if (pct > prof_max) prof_max = pct;
    }
#endif
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x31584A48u                   /* "HJX1" */
#define BANK_MAGIC 0x42584A48u                  /* "HJXB" */
static struct { uint32_t magic; uint8_t preset, oct, page, next; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save;
enum { PG_ORCH, PG_SHAPE, PG_BASS, PG_TOP, PG_FX, PG_BEAT, N_PAGES };
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[32];
    char *d = s;
    const char *a = "HOLLY JOLLY ";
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

/* ------------------------------------------------------------------------------------------------ colours, font */
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu
#define C_SNOW HB_RGB(235, 242, 255)
#define C_GREY HB_RGB(150, 155, 165)
#define C_DIM HB_RGB(22, 44, 30)
#define C_RED HB_RGB(235, 45, 45)
#define C_GREEN HB_RGB(60, 190, 90)
#define C_GOLD HB_RGB(255, 196, 70)
#define C_ICE HB_RGB(130, 200, 255)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))   /* as blit() takes it */
static const uint16_t BAR_C[4] = {HB_RGB(235, 45, 45), HB_RGB(60, 190, 90), HB_RGB(255, 196, 70), HB_RGB(130, 200, 255)};
/* the string of lights' colours, and the glow's, one a beat */
static const uint8_t TINT[4][3] = {{255, 70, 60}, {80, 230, 110}, {255, 200, 70}, {110, 170, 255}};
FI uint16_t dimc(uint16_t c, uint32_t q)      /* c at q/8 */
{
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    return (uint16_t)(((r * q >> 3) << 11) | ((g * q >> 3) << 5) | (b * q >> 3));
}
FI uint16_t mixc(uint16_t a, uint16_t b, uint32_t q)   /* a towards b by q/16 */
{
    uint32_t ar = (a >> 11) & 31u, ag = (a >> 5) & 63u, ab = a & 31u, br = (b >> 11) & 31u, bg = (b >> 5) & 63u, bb = b & 31u;
    ar = (ar * (16u - q) + br * q) >> 4; ag = (ag * (16u - q) + bg * q) >> 4; ab = (ab * (16u - q) + bb * q) >> 4;
    return (uint16_t)(ar << 11 | ag << 5 | ab);
}
static uint16_t rgbf(float r, float g, float b)
{
    return HB_RGB((uint32_t)clampf(r, 0.0f, 255.0f), (uint32_t)clampf(g, 0.0f, 255.0f), (uint32_t)clampf(b, 0.0f, 255.0f));
}
/* gold leaf, top to bottom: pale, bright, deep, and a light at the foot */
static uint16_t gold(uint32_t y, uint32_t h)
{
    static const uint8_t GLD[6][3] = {{255, 250, 225}, {255, 228, 140}, {250, 190, 60}, {205, 128, 25}, {240, 175, 55}, {255, 230, 150}};
    uint32_t q = y * 5u * 16u / (h ? h : 1u), i = q >> 4, f = q & 15u;
    if (i >= 5u) return HB_RGB(GLD[5][0], GLD[5][1], GLD[5][2]);
    return mixc(HB_RGB(GLD[i][0], GLD[i][1], GLD[i][2]), HB_RGB(GLD[i + 1u][0], GLD[i + 1u][1], GLD[i + 1u][2]), f);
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
    {0x08, 0x08, 0x08, 0x08, 0x08}, {0x40, 0x30, 0x08, 0x06, 0x01}, {0x08, 0x08, 0x3E, 0x08, 0x08},
    {0x00, 0x60, 0x60, 0x00, 0x00}, {0x7F, 0x3E, 0x1C, 0x08, 0x00},
};
static const uint8_t *glyph(char c)
{
    if (c >= 'A' && c <= 'Z') return FONT[c - 'A' + 1];
    if (c >= '0' && c <= '9') return FONT[c - '0' + 27];
    if (c == '-') return FONT[37];
    if (c == '/') return FONT[38];
    if (c == '+') return FONT[39];
    if (c == '.') return FONT[40];
    if (c == '>') return FONT[41];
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
/* what a frame of the painting looks like, worked out once a frame: lut[colour][glow 0..3] (the warm colours, the
 * windows and the lights, glow under the notes), the reds pulsing, and the star's own */
static uint16_t lut[16][4], star_c[16];
static uint8_t glow_x[240];                    /* the notes' light, a column at a time, 0..3 */
static struct { float bright, hot, star, flash, warm; uint32_t tint; } L;
static void build_lut(void)
{
    uint32_t i, gl, ch;
    const uint8_t *tn = TINT[L.tint & 3u];
    for (i = 0; i < 16u; i++) {
        float c[3], k = (ART_HOT >> i & 1u) ? L.hot : (ART_WARM >> i & 1u) ? L.warm : 1.0f;
        uint32_t wm = ART_WARM >> i & 1u;
        for (ch = 0; ch < 3u; ch++) c[ch] = (float)ART_RGB[i][ch] * k;
        for (gl = 0; gl < 4u; gl++) {
            float o[3];
            for (ch = 0; ch < 3u; ch++) {
                o[ch] = wm ? c[ch] + ((float)tn[ch] * 1.1f - c[ch] * 0.4f) * (float)gl * 0.2f : c[ch];
                o[ch] = (o[ch] + (255.0f - o[ch]) * L.flash) * L.bright;
            }
            lut[i][gl] = rgbf(o[0], o[1], o[2]);
        }
        star_c[i] = rgbf((c[0] + (255.0f - c[0]) * (L.star + L.flash)) * L.bright,
                         (c[1] + (250.0f - c[1]) * (L.star + L.flash)) * L.bright,
                         (c[2] + (220.0f - c[2]) * (L.star + L.flash)) * L.bright);
    }
}
FI uint16_t scene_px(int32_t ax, int32_t ay, uint32_t gl)
{
    uint32_t ix = art_ix(ax, ay);
    if (ix >= 12u && ax >= STAR_X0 && ax < STAR_X1 && ay >= STAR_Y0 && ay < STAR_Y1) return star_c[ix];
    return lut[ix][gl];
}
/* the notes' light: a pool under each note that sounds, where it would sit on a keyboard */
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
static void glow_columns(void)
{
    uint32_t j, x;
    for (j = 0; j < 24u; j++) gw[j] *= 0.75f;
    for (j = 0; j < NV; j++) {
        float a = vis_amp[j];
        if (a <= 0.02f) continue;
        glow_add(((int32_t)vis_note[j] - 36) * 24 / 48, a * 3.0f);
    }
    if (vis_lead > 0.05f) glow_add(((int32_t)vis_lnote - 36) * 24 / 48, vis_lead * 3.4f);
    for (x = 0; x < 240u; x++) {
        float p = (float)x * (24.0f / 240.0f) - 0.5f, a, b, v;
        int32_t i = ifloor(p);
        float t = p - (float)i;
        a = gw[i < 0 ? 0 : i > 23 ? 23 : i];
        b = gw[i + 1 < 0 ? 0 : i + 1 > 23 ? 23 : i + 1];
        v = a + (b - a) * t;
        glow_x[x] = (uint8_t)clampf(v, 0.0f, 3.0f);
    }
}

/* the snow: flakes drifting down, swaying; the big ones nearer and faster. Points into spt[] for the strips */
#define N_FLAKES 72
#define N_SPTS 400
static struct { float x, y, vy, ph; uint8_t big; } fl[N_FLAKES];
static struct { int16_t x, y; uint16_t c; } spt[N_SPTS];
static uint32_t n_spt;
static void flake_new(uint32_t i, uint32_t top, int32_t y_hi)
{
    fl[i].x = (float)(urand() % 240u);
    fl[i].y = top ? -2.0f - (float)(urand() % 20u) : (float)(urand() % (uint32_t)y_hi);
    fl[i].big = (urand() % 5u) == 0u;
    fl[i].vy = (fl[i].big ? 0.9f : 0.35f) + (float)(urand() % 100u) * 0.004f;
    fl[i].ph = (float)(urand() % 1000u) * 0.001f;
}
static void spt_add(int32_t x, int32_t y, uint16_t c)
{
    if (n_spt < N_SPTS) { spt[n_spt].x = (int16_t)x; spt[n_spt].y = (int16_t)y; spt[n_spt].c = c; n_spt++; }
}
static void snow_frame(float speed, float wind, int32_t y_hi)
{
    uint32_t i;
    n_spt = 0;
    for (i = 0; i < N_FLAKES; i++) {
        int32_t px, py;
        fl[i].y += fl[i].vy * speed;
        fl[i].ph = wrap1(fl[i].ph + 0.012f + fl[i].vy * 0.004f);
        fl[i].x += fsin1(fl[i].ph) * 0.45f + wind * fl[i].vy;
        if (fl[i].x < -2.0f) fl[i].x += 243.0f;
        if (fl[i].x >= 241.0f) fl[i].x -= 243.0f;
        if (fl[i].y >= (float)y_hi) { flake_new(i, 1, y_hi); continue; }
        px = (int32_t)fl[i].x; py = (int32_t)fl[i].y;
        if (fl[i].big) {
            spt_add(px, py, C_SNOW); spt_add(px + 1, py, C_SNOW);
            spt_add(px, py + 1, C_SNOW); spt_add(px + 1, py + 1, HB_RGB(200, 210, 235));
        } else spt_add(px, py, HB_RGB(190, 200, 228));
    }
}
/* MAGIC's comet: a gold head crossing the sky, its trail of sparks behind it */
static void comet_frame(float p, int32_t y_hi)
{
    int32_t hx = 250 - (int32_t)(290.0f * p), hy = (int32_t)((float)y_hi * (0.12f + 0.2f * p)), k;
    for (k = 0; k < 34; k++) {
        int32_t x = hx + k * 2, y = hy - k / 3;
        uint32_t q = (uint32_t)(8 - k * 8 / 35);
        spt_add(x, y, dimc(k < 3 ? C_WHITE : C_GOLD, q ? q : 1u));
        if (k < 3) { spt_add(x, y + 1, C_WHITE); spt_add(x, y - 1, C_GOLD); }
        if ((hash32((uint32_t)k * 977u + (uint32_t)(p * 60.0f)) & 3u) == 0u)
            spt_add(x + 1, y + (int32_t)(hash32((uint32_t)k) % 7u) - 3, dimc(C_SNOW, q ? q : 1u));
    }
}
static void spt_put(int32_t y0, int32_t rows)
{
    uint32_t i;
    for (i = 0; i < n_spt; i++) {
        int32_t y = spt[i].y - y0;
        if (y >= 0 && y < rows && spt[i].x >= 0 && spt[i].x < 240) strip[(uint32_t)y * 240u + (uint32_t)spt[i].x] = SW(spt[i].c);
    }
}
/* a sparkle: a cross of light, for SNOW's celesta */
static void sparkle(int32_t sx, int32_t sy, int32_t y0, int32_t rows, float a)
{
    int32_t k, n = 2 + (int32_t)(a * 6.0f);
    uint16_t c = rgbf(255.0f, 245.0f, 220.0f);
    for (k = -n; k <= n; k++) {
        uint16_t cc = dimc(c, (uint32_t)(8 - (k < 0 ? -k : k) * 7 / (n + 1)));
        int32_t y = sy - y0, x = sx + k;
        if (y >= 0 && y < rows && x >= 0 && x < 240) strip[(uint32_t)y * 240u + (uint32_t)x] = SW(cc);
        y = sy + k - y0;
        if (y >= 0 && y < rows && sx >= 0 && sx < 240) strip[(uint32_t)y * 240u + (uint32_t)sx] = SW(cc);
    }
}

/* the intro: a frame at time t (ms) */
#define T_TITLE 300u                            /* the title starts coming, the bell tree runs */
#define T_HIT 2600u                             /* the crack: the painting fades in, four bars start */
#define T_SUB 3500u
#define SPL_LEN (T_HIT + 4u * 1905u + 700u)      /* four bars at 126, and the last note ringing */
static uint32_t splash_on, splash_t0, splash_last;
static patch_t saved_p;
static struct { int32_t ox, tcy; float z, talpha, twhite, salpha; } F;
FI float ease_io(float t) { t = clampf(t, 0.0f, 1.0f); return t * t * (3.0f - 2.0f * t); }
static void splash_params(uint32_t t)
{
    float fade_in = t < T_HIT ? 0.0f : clampf((float)(t - T_HIT) / 900.0f, 0.0f, 1.0f);
    float fade_out = t > SPL_LEN - 600u ? (float)(SPL_LEN - t) / 600.0f : 1.0f;
    F.z = 0.2f + 0.8f * ease_io(((float)t - (float)T_TITLE) / (float)(T_HIT - T_TITLE));
    F.talpha = clampf(((float)t - (float)T_TITLE) / 700.0f, 0.0f, 1.0f) * fade_out;
    F.twhite = t >= T_HIT && t < T_HIT + 300u ? 1.0f - (float)(t - T_HIT) / 300.0f : 0.0f;
    F.tcy = 120 - (int32_t)(84.0f * ease_io(((float)t - (float)T_HIT - 200.0f) / 1200.0f));
    F.salpha = clampf(((float)t - (float)T_SUB) / 800.0f, 0.0f, 1.0f) * fade_out;
    F.ox = (int32_t)(120.0f * ease_io(((float)t - (float)T_HIT) / (float)(SPL_LEN - T_HIT - 200u)));
    L.bright = fade_in * fade_out;
    L.hot = 1.0f + vis_beat * 0.3f;
    L.warm = 1.0f + vis_peak * 0.15f;
    L.star = vis_beat * 0.6f;
    L.flash = F.twhite * 0.7f;
    L.tint = vis_kicks;
    build_lut();
    glow_columns();
    snow_frame(1.0f, -0.15f, 240);
    if (vis_magic > 0.0f && t > T_HIT) comet_frame(vis_magic, 240);
}
/* a title's 16-level mask laid on c, with a soft shadow down and right */
FI uint16_t title_px(uint16_t c, const uint8_t *m, int32_t mw, int32_t mh, int32_t u, int32_t v, uint16_t tc)
{
    uint32_t a;
    if (u >= 2 && v >= 2 && u - 2 < mw && v - 2 < mh && (a = nib(m, (uint32_t)mw, u - 2, v - 2)) != 0u) c = mixc(c, C_BLACK, a * 3u / 4u);
    if (u >= 0 && v >= 0 && u < mw && v < mh && (a = nib(m, (uint32_t)mw, u, v)) != 0u) c = mixc(c, tc, a + (a >> 3));
    return c;
}
static void splash_rows(uint32_t y0, uint32_t rows)
{
    uint32_t yy, x;
    int32_t tw = (int32_t)((float)TBIG_W * F.z), th = (int32_t)((float)TBIG_H * F.z), tx0 = 120 - tw / 2, ty0 = F.tcy - th / 2;
    int32_t sy0 = F.tcy + th / 2 + 6, sx0 = 120 - TSUB_W / 2;
    uint16_t sc = dimc(C_RED, (uint32_t)(F.salpha * 8.0f));
    float iz = 1.0f / F.z;
    for (yy = 0; yy < rows; yy++) {             /* the painting (or the night) first, darker behind the titles */
        int32_t y = (int32_t)(y0 + yy), e = y < ty0 - 4 ? ty0 - 4 - y : y > sy0 + TSUB_H + 4 ? y - sy0 - TSUB_H - 4 : 0;
        uint32_t q = e >= 6 ? 8u : 5u + (uint32_t)e / 2u;
        uint16_t *o = strip + yy * 240u;
        if (L.bright > 0.0f)
            for (x = 0; x < 240u; x++) o[x] = SW(dimc(scene_px((int32_t)x + F.ox, y, glow_x[x]), q));
        else
            for (x = 0; x < 240u; x++) o[x] = SW(HB_RGB(2, 6, 20));
    }
    spt_put((int32_t)y0, (int32_t)rows);        /* the snow on it, the titles over both */
    for (yy = 0; yy < rows; yy++) {
        int32_t y = (int32_t)(y0 + yy), tv = (int32_t)((float)(y - ty0) * iz), sv = y - sy0;
        uint16_t *o = strip + yy * 240u;
        uint32_t in_t = F.talpha > 0.0f && y >= ty0 && tv < TBIG_H + 3, in_s = F.salpha > 0.0f && sv >= 0 && sv < TSUB_H + 3;
        uint16_t tc;
        if (!in_t && !in_s) continue;
        tc = in_t ? mixc(dimc(gold((uint32_t)(tv < TBIG_H ? tv : TBIG_H - 1), TBIG_H), (uint32_t)(F.talpha * 8.0f)), C_WHITE,
                         (uint32_t)(F.twhite * 16.0f)) : 0;
        for (x = 0; x < 240u; x++) {
            int32_t xi = (int32_t)x;
            uint16_t c = SW(o[x]);
            if (in_t && xi >= tx0 && xi < tx0 + tw + 3) c = title_px(c, TBIG, TBIG_W, TBIG_H, (int32_t)((float)(xi - tx0) * iz), tv, tc);
            if (in_s && xi >= sx0 && xi < sx0 + TSUB_W + 3) c = title_px(c, TSUB, TSUB_W, TSUB_H, xi - sx0, sv, sc);
            o[x] = SW(c);
        }
    }
}
static void draw_splash(uint32_t t)
{
    uint32_t y;
    splash_params(t);
    for (y = 0; y < 240u; y += 16u) {
        splash_rows(y, 16u);
        H->blit(0, (int32_t)y, 240, 16, strip);
    }
}
/* what the intro plays: a string chord swelling and the bell tree; at the crack the machine's four bars */
static void splash_sounds(uint32_t from, uint32_t to)
{
#define CUE(ms) (from < (ms) && to >= (ms))
    if (CUE(T_TITLE)) push(EV_MAGIC, 0, 0);
    if (CUE(T_TITLE)) { push(EV_PON, 48, 60); push(EV_PON, 55, 55); push(EV_PON, 64, 55); push(EV_PON, 67, 55); }
    if (CUE(T_HIT - (WHIP_SW * 1000u / 44100u))) push(EV_MAGIC, 0, 0);
    if (CUE(T_HIT - 20u)) { push(EV_POFF, 48, 0); push(EV_POFF, 55, 0); push(EV_POFF, 64, 0); push(EV_POFF, 67, 0); }
    if (CUE(T_HIT)) push(EV_INTRO, 0, 0);
#undef CUE
}

/* the painting over the panel: all of it across, two thirds its size, from the star down to the windows */
#define ST_Y 24
#define ST_H 96
#define ST_ART0 22                              /* the picture's row at the stage's top */
static char osd[24];
static uint32_t osd_len;
static void stage_rows(uint32_t y0, uint32_t rows)
{
    uint32_t yy, x;
    for (yy = 0; yy < rows; yy++) {
        int32_t sy = (int32_t)(y0 + yy), ay = ST_ART0 + sy * 3 / 2, tr = sy - 5;
        uint16_t *o = strip + yy * 240u;
        uint32_t text = tr >= -1 && tr < 16;
        for (x = 0; x < 240u; x++) {
            int32_t xi = (int32_t)x;
            uint16_t c = scene_px(xi * 3 / 2, ay, glow_x[x]);
            if (text) {                         /* the sound, in snow with a shadow */
                int32_t tx = xi - 6;
                if (tr >= 0 && lit(osd, osd_len, tx >> 1, tr >> 1)) c = C_SNOW;
                else if (tr >= 1 && tx >= 1 && lit(osd, osd_len, (tx - 1) >> 1, (tr - 1) >> 1)) c = C_BLACK;
            }
            o[x] = SW(c);
        }
    }
}
static void draw_stage(void)
{
    uint32_t now = H->ms(), y;
    char *d = osd;
    const char *a;
    float mg = vis_magic;
    L.bright = 1.0f;
    L.hot = clampf(0.85f + vis_beat * 0.35f + vis_peak * 0.2f, 0.7f, 1.4f);
    L.warm = clampf(0.92f + vis_peak * 0.25f + (float)(hash32(now / 160u) & 7u) * 0.012f, 0.8f, 1.3f);
    L.star = clampf(vis_beat * 0.65f + vis_snow * 0.2f + mg * 0.4f, 0.0f, 0.9f);
    L.flash = 0.0f;
    L.tint = vis_kicks;
    build_lut();
    glow_columns();
    snow_frame(mg > 0.0f ? 2.2f : 0.8f + vis_peak * 0.3f, mg > 0.0f ? -0.6f : -0.1f, ST_H);
    if (mg > 0.0f) comet_frame(mg, ST_H);
    if (set.preset >= N_PRESETS) *d++ = 'U';
    {
        uint32_t n = set.preset < N_PRESETS ? set.preset + 1u : set.preset - N_PRESETS + 1u;
        if (n >= 10u || set.preset < N_PRESETS) *d++ = (char)('0' + n / 10u);
        *d++ = (char)('0' + n % 10u);
    }
    *d++ = ' ';
    for (a = P.name; *a && d < osd + 16; ) *d++ = *a++;
    if (run && ((now / 500u) & 1u)) { while (d < osd + 18) *d++ = ' '; *d++ = '>'; }
    *d = 0;
    osd_len = (uint32_t)(d - osd);
    for (y = 0; y < ST_H; y += 16u) {
        stage_rows(y, 16u);
        spt_put((int32_t)y, 16);
        if (vis_snow > 0.1f) {
            int32_t sx = ((int32_t)vis_snote - 60) * 240 / 40, sy = 24 + (int32_t)(hash32(vis_snote) % 50u);
            sparkle(sx < 4 ? 4 : sx > 236 ? 236 : sx, sy, (int32_t)y, 16, vis_snow);
        }
        H->blit(0, ST_Y + (int32_t)y, 240, 16, strip);
    }
}

/* ------------------------------------------------------------------------------------------------ the panel's text */
typedef struct { const char *name; uint8_t off, lo, hi; const char *const *names; } prm_t;
static const char *const WAVE_N[N_WAVE] = {"CELESTA", "CHOIR", "STRINGS", "BRASS", "ORGAN"};
static const char *const OCT_N[N_OCTL] = {"8", "16+8", "8+4", "16+8+4"};
static const char *const LINE_N[N_LINE] = {"OOM-PAH", "WALKING", "POLKA", "BOOGIE", "OCTAVES", "PEDAL"};
static const char *const LV_N[N_LV] = {"FLUTE", "GLOCK", "CHIMES"};
static const char *const DRUM_N[N_DRUMS] = {"OFF", "SLEIGH", "JINGLE", "ROCKIN", "SWING", "WALTZ", "MARCH"};
static const char *const CHORD_N[N_CHORD] = {"OFF", "MAJOR", "MAJ6", "MAJ7", "DOM7", "MINOR"};
#define F_(f) ((uint8_t)__builtin_offsetof(patch_t, f))
static const prm_t PRM[N_PAGES][4] = {
    {{"WAVE", F_(wave), 0, N_WAVE - 1, WAVE_N}, {"DETUNE", F_(detune), 0, 100, 0}, {"OCTAVE", F_(octave), 0, N_OCTL - 1, OCT_N}, {"ENSEMBLE", F_(ensemble), 0, 100, 0}},
    {{"CUTOFF", F_(cutoff), 0, 100, 0}, {"RESO", F_(reso), 0, 100, 0}, {"ATTACK", F_(attack), 0, 100, 0}, {"RELEASE", F_(release), 0, 100, 0}},
    {{"BASS", F_(bass), 0, 100, 0}, {"LINE", F_(line), 0, N_LINE - 1, LINE_N}, {"TONE", F_(btone), 0, 100, 0}, {"DECAY", F_(bdecay), 0, 100, 0}},
    {{"TOP", F_(lead), 0, 100, 0}, {"VOICE", F_(lvoice), 0, N_LV - 1, LV_N}, {"GLIDE", F_(glide), 0, 100, 0}, {"VIBRATO", F_(vibrato), 0, 100, 0}},
    {{"REVERB", F_(reverb), 0, 100, 0}, {"ECHO", F_(echo), 0, 100, 0}, {"VINYL", F_(vinyl), 0, 100, 0}, {"WARMTH", F_(warmth), 0, 100, 0}},
    {{"TEMPO", F_(tempo), 60, 180, 0}, {"DRUMS", F_(drums), 0, N_DRUMS - 1, DRUM_N}, {"KIT", F_(kit), 0, 100, 0}, {"SNOW", F_(snow), 0, 100, 0}},
};
#undef F_
static const char *const PAGE_N[N_PAGES] = {"ORCHESTRA", "SHAPE", "THE BASS", "THE TOP", "FX", "BEAT"};
static const char *const HINT_N[N_PAGES] = {"ALGO = CUTOFF", "ALGO SWEEPS IT", "SELECT = LINE", "THE TOP KEY SINGS",
                                            "SCL = MAGIC", "ARP CHORD  REC HOLD"};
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
    static const uint8_t OFFS[] = {__builtin_offsetof(patch_t, bass), __builtin_offsetof(patch_t, lead),
                                   __builtin_offsetof(patch_t, snow), __builtin_offsetof(patch_t, glide),
                                   __builtin_offsetof(patch_t, ensemble), __builtin_offsetof(patch_t, vinyl),
                                   __builtin_offsetof(patch_t, warmth), __builtin_offsetof(patch_t, vibrato)};
    uint32_t i;
    if (q->names) { put_s(d, q->names[v > q->hi ? q->hi : v]); return; }
    for (i = 0; i < sizeof OFFS; i++) if (q->off == OFFS[i] && !v) { put_s(d, "OFF"); return; }
    put_u(d, v);
}
static uint32_t drawn_page = ~0u, drawn_vals[4], drawn_info = ~0u, drawn_step = ~0u, drawn_head = ~0u, t_frame, need_full;
static void draw_head(void)
{
    uint32_t y, x, part;
    for (part = 0; part < 2u; part++) {         /* the title in gold on black, a candy cane under it, in two strips */
        uint32_t rows = part ? 8u : 16u, base = part * 16u;
        for (y = 0; y < rows; y++)
            for (x = 0; x < 240u; x++) {
                int32_t ty = (int32_t)(base + y) - 6, tx = (int32_t)x - 13;
                uint16_t c = C_BLACK;
                if (ty >= 0 && ty < THEAD_H && tx >= 0 && tx < THEAD_W) {
                    uint32_t a = nib(THEAD, THEAD_W, tx, ty);
                    if (a) c = mixc(C_BLACK, gold((uint32_t)ty, THEAD_H), a + (a >> 3));
                }
                if (base + y >= 21u) c = ((x + base + y) >> 2) & 1u ? C_WHITE : C_RED;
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
        char d[16];
        if (v == drawn_vals[k]) continue;
        drawn_vals[k] = v;
        value_text(d, q, v);
        H->fill(x, 162, 56, 58, C_BLACK);
        H->text(x, 162, 56, 0, q->name, C_GREY, 1);
        H->text(x, 182, 56, 0, d, C_SNOW, 1);
        w = (int32_t)((v > q->hi ? q->hi : v < q->lo ? q->lo : v) - q->lo) * 52 / (int32_t)(q->hi - q->lo);
        H->fill(x + 2, 206, 52, 5, C_DIM);
        H->fill(x + 2, 206, w, 5, BAR_C[k]);
    }
}
static void draw_floor(uint32_t s, uint32_t on)
{   /* the bar as a string of Christmas lights, the step that sounds lit white */
    uint32_t i, n = D.barlen ? D.barlen : 16u, sp = 240u / n;
    H->fill(0, 122, 240, 16, C_BLACK);
    H->fill(0, 124, 240, 1, HB_RGB(40, 80, 50));
    for (i = 0; i < n; i++) {
        const uint8_t *tn = TINT[i & 3u];
        int32_t cx = (int32_t)(i * sp + sp / 2u);
        uint16_t c = HB_RGB(tn[0], tn[1], tn[2]);
        c = on && i == s ? C_WHITE : dimc(c, on ? ((i & 3u) ? 4u : 7u) : ((i & 3u) ? 1u : 2u));
        H->fill(cx - 1, 125, 3, 2, HB_RGB(70, 90, 70));
        H->fill(cx - 3, 127, 7, 9, c);
        H->fill(cx - 2, 136, 5, 1, c);
    }
}
static void draw_info(void)
{
    char t[16], *p;
    H->fill(0, 139, 240, 21, C_BLACK);
    p = put_u(t, P.tempo);
    put_s(p, " BPM");
    H->text(4, 141, 76, 0, t, run ? C_RED : C_GREY, 0);
    H->text(80, 141, 90, 0, P.drums ? DRUM_N[P.drums < N_DRUMS ? P.drums : 0] : "NO DRUMS", P.drums ? C_SNOW : C_GREY, 1);
    H->text(170, 141, 66, 0, hold ? "HOLD" : P.chord ? CHORD_N[P.chord < N_CHORD ? P.chord : 0] : "",
            hold ? C_RED : C_GOLD, 2);
}
static void draw_foot(void)
{
    H->fill(0, 220, 240, 20, C_BLACK);
    H->text(4, 222, 110, 0, PAGE_N[set.page], C_GREEN, 0);
    H->text(100, 222, 136, 0, HINT_N[set.page], C_GREY, 2);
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
                                   (b == HB_BTN_ARP && P.chord) || (b == HB_BTN_SEL && (vis_beat > 0.3f || vis_magic > 0.0f));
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
    if (drawn_page != set.page) {
        uint32_t k;
        drawn_page = set.page;
        for (k = 0; k < 4u; k++) drawn_vals[k] = ~0u;
        H->fill(0, 160, 240, 60, C_BLACK);
        draw_foot();
    }
    draw_params();
    info = P.tempo | (uint32_t)P.drums << 8 | run << 12 | hold << 13 | (uint32_t)P.chord << 16;
    if (info != drawn_info) { drawn_info = info; draw_info(); drawn_step = ~0u; }
    if ((vis_step | run << 5 | D.barlen << 6) != drawn_step) { drawn_step = vis_step | run << 5 | D.barlen << 6; draw_floor(vis_step, run); }
    if (now - t_frame >= 45u) {
        t_frame = now;
        if (HB_HOST_HAS(H, blit)) draw_stage();
        leds();
#ifdef HOLLY_PROFILE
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
    P = saved_p;                                /* the intro played on the first sound: back to the one kept */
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
        case HB_BTN_EDIT: set.page = PG_ORCH; break;
        case HB_BTN_GLO: set.page = PG_SHAPE; break;
        case HB_BTN_ENV: set.page = PG_BASS; break;
        case HB_BTN_LFO: set.page = PG_TOP; break;
        case HB_BTN_FX: set.page = PG_FX; break;
        case HB_BTN_SEQ: set.page = PG_BEAT; break;
        case HB_BTN_PLAY: push(EV_RUN, !run, 0); break;
        case HB_BTN_REC: push(EV_HOLD, !latch, 0); break;
        case HB_BTN_ARP: P.chord = (uint8_t)((P.chord + 1u) % N_CHORD); break;
        case HB_BTN_SEL: push(EV_MAGIC, 0, 0); return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "hollyjolly: saved" : "hollyjolly: save failed");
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
        case HB_ENC_ALGORITHM: {               /* the big filter sweep */
            int32_t v = (int32_t)P.cutoff + arg;
            P.cutoff = (uint8_t)(v < 0 ? 0 : v > 100 ? 100 : v);
            set.page = PG_SHAPE;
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
    case 0xC0: if (d1 < N_PRESETS + N_USER) { end_splash(); load_preset(d1); } break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (1.0f / 127.0f) * 0.6f; break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 71: set_cc(__builtin_offsetof(patch_t, reso), d2, 100u); break;
        case 74: set_cc(__builtin_offsetof(patch_t, cutoff), d2, 100u); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:
        if (st_ == 0xF8u) { clk_cnt++; clk_seen = sample_ctr ? sample_ctr : 1u; if (clk_cnt % 6u == 0u) pending_steps++; }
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
    static const float JG_HZ[4] = {5150.0f, 6420.0f, 7730.0f, 9480.0f};
    uint32_t i;
    H = h;
    hb_play_entry(H, key_play);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (i = 0; i < N_FLAKES; i++) flake_new(i, 0, 240);
    for (i = 0; i < 4u; i++) reso_set(&jg[i], JG_HZ[i], 0.022f + 0.004f * (float)i);
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) bank.p[i] = PRESETS[i];
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.page = PG_ORCH;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.page >= N_PAGES) set.page = PG_ORCH;
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    saved_p = set.p;
    saved_p.name[12] = 0;
    if (saved_p.chord >= N_CHORD) saved_p.chord = 0;
    P = PRESETS[0];                             /* the intro plays on the first sound */
    P.snow = 35;
    derive();
    derived_rev = patch_rev;
    step = D.barlen - 1u;
    run = 0; hold = latch = ped = 0; n_held = 0; n_phys = 0; dirty = 0;
    splash_on = HB_HOST_HAS(H, blit) ? 1u : 0u;
    if (!splash_on) { P = saved_p; patch_rev++; }
    splash_t0 = H->ms();
    splash_last = 0;
    show_name();
    H->log("hollyjolly: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "HOLLY JOLLY XMAS", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
