/* SPDX-License-Identifier: GPL-3.0-only */
/* IBISCUS: a chord instrument for fm1-dock, made for Emuwave, after the way the Orchid (Telepathic Instruments) plays.
 *
 * One hand holds a chord button, the other plays one key: the key is the root, the button the chord. The upper row is
 * the chord's type (DIM MIN MAJ SUS), the lower row what is added to it (6 m7 M7 9, as many as you like). A key alone
 * is a single note, or, in KEY mode, the chord that belongs to the key. The VOICING dial moves a window an octave
 * wide along the keyboard: every note of the chord sits inside it, so turning it carries the lowest note over the top
 * one at a time, and chords follow one another with their notes close. PERFORM strums, arpeggiates or plays patterns
 * with the chord; a BASS synth of its own follows the root; twenty BEATS; a LOOPER of notes with overdubs and undo.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   ENV LFO EDIT GLO / ARP SEQ PLAY REC   DIM MIN MAJ SUS / 6 m7 M7 9 (the two rows of four at the panel's right)
 *   the lowest seven keys                 the same, for the left hand: F G A B  DIM MIN MAJ SUS, F# G# A#  m7 M7 9
 *                                         (PADS, the last knob of the last page, gives them back to the notes)
 *   PRESETS       SOUND          ALGORITHM   VOICING         SELECT   BASS VOICING
 *   KNOB1..4      the page's (FX: the next page): PLAY, TIME, EFFECTS, OPTIONS, VOLUMES
 *   SCL           KEY mode on / off; held, a key sets the key (with MIN held, minor)
 *   OCT-          LOOP: record, close, overdub; held: undo the last layer       HOME  the loop plays / stops
 *   OCT+          BEAT on / off; held: the chord buttons play drums             SAVE  the sound; held: the loop
 * MIDI in: notes play as the keys do, ch 10 the drums; pitch wheel, CC 1, CC 64, PC, start / stop and clock.
 * MIDI out: what is performed on ch 1, the bass on ch 2, the drums on ch 4.
 *
 * All the music's state lives in render(): the main loop only sends it events. Floats, no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "sounds.h"

#define SR 44100.0f
#define BLK 16u
#define FI static inline __attribute__((always_inline))
#define FLUSH(x) do { if ((x) < 1e-15f && (x) > -1e-15f) (x) = 0.0f; } while (0)
#define PPQ 96u
#define BAR (4u * PPQ)

enum { T_DIM = 1, T_MIN = 2, T_MAJ = 4, T_SUS = 8, X_6 = 16, X_M7 = 32, X_MAJ7 = 64, X_9 = 128, X_FLAT = 256 };
enum { ST_SIMPLE, ST_ADV, ST_FREE, ST_LATCH, N_STYLE };
enum { BM_CHORD, BM_UNISON, BM_SINGLE, BM_SOLO, N_BM };

/* ------------------------------------------------------------------------------------------------ the settings */
typedef struct {                                /* a sound as the player set it: what SAVE keeps */
    uint8_t snd, perf, rate, tone, fx, mot, echo, rev;
    char name[13];
    uint8_t pad[3];
} patch_t;
#define N_USER 8
#define N_PRE (N_SND + N_USER)
#define SET_MAGIC 0x31534249u                   /* "IBS1" */
#define BANK_MAGIC 0x31424249u
#define LOOP_MAGIC 0x314C4249u
static struct {
    uint32_t magic;
    uint8_t preset, keymode, key, style;        /* key: 0..11 major, 12..23 minor */
    uint8_t bass, bmode, bpm, beat;
    uint8_t quant, open, looplen, old;          /* old: the view, once */
    uint8_t win, bwin, vch, vba, vbe, nopads, next, pad;   /* next: the USER slot SAVE takes next; nopads: 0, so that older settings get the pads */
    patch_t p;
} set;
static struct { uint32_t magic; uint8_t has[N_USER]; patch_t p[N_USER]; } bank;
#define P set.p

/* ------------------------------------------------------------------------------------------------ small maths */
typedef union { float f; int32_t i; } fu_t;
FI float fexp2(float x)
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
    u.i += (int32_t)((uint32_t)ip << 23);
    return u.f;
}
FI float clampf(float x, float lo, float hi) { return x < lo ? lo : x > hi ? hi : x; }
FI int32_t clampi(int32_t x, int32_t lo, int32_t hi) { return x < lo ? lo : x > hi ? hi : x; }
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
FI float softc(float x)
{
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    return x * (27.0f + x * x) / (27.0f + 9.0f * x * x);
}
FI float wrap1(float t) { return t >= 1.0f ? t - 1.0f : t; }
static float sin1(float t)                      /* sin(2 pi t), t in [0, 1), to about 1e-6 */
{
    float x, x2;
    if (t >= 0.5f) return -sin1(t - 0.5f);
    if (t > 0.25f) t = 0.5f - t;
    x = t * 6.2831853f; x2 = x * x;
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.0083333333f - x2 * (0.00019841270f - x2 * 2.7557319e-6f))));
}
FI float lfo(float t)                           /* a quick sine for the slow things */
{
    float x = t < 0.25f ? t * 4.0f : t < 0.75f ? 2.0f - t * 4.0f : t * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}
FI float em1(float x)                          /* 1 - e^-x. By its series when x is small: fexp2 is 0.08 % off just under 0,
                                                 * which made every time over 30 ms come out as 30 ms */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float kblk(float sec) { return sec < 0.0004f ? 1.0f : em1((float)BLK / (sec * SR)); }
static uint32_t rseed = 20261221u;
FI uint32_t rnd(void) { rseed = rseed * 1664525u + 1013904223u; return rseed >> 8; }
FI float rndf(void) { return (float)rnd() * (1.0f / 16777216.0f); }
FI float vnoise(uint32_t *s) { *s = *s * 1664525u + 1013904223u; return (float)(int32_t)*s * (1.0f / 2147483648.0f); }
FI uint32_t pc12(int32_t n) { return (uint32_t)(((n % 12) + 12) % 12); }
FI uint32_t in_win(uint32_t pc, uint32_t w) { return w + pc12((int32_t)pc - (int32_t)w); }   /* pc's note in [w, w + 12) */

/* ------------------------------------------------------------------------------------------------ the waves */
#define WLV 8
static int16_t wt[N_WAVE][WLV][513];            /* level l: 128 >> l harmonics */
static void waves_init(void)
{
    static const float ORG[9] = {0, 1.0f, 0.7f, 0.55f, 0.35f, 0, 0.25f, 0, 0.2f};
    static float sn[512], acc[512];
    uint32_t w, l, h, i;
    for (i = 0; i < 512u; i++) sn[i] = sin1((float)i * (1.0f / 512.0f));
    for (w = 0; w < N_WAVE; w++) {
        for (i = 0; i < 512u; i++) acc[i] = 0.0f;
        h = 1;
        for (l = WLV; l-- > 0u;) {              /* from the one with the fewest up: each adds to the last */
            uint32_t top = 128u >> l;
            for (; h <= top; h++) {
                float g = 0.0f, ih = 1.0f / (float)h, win = 1.0f - 0.5f * (float)h * (1.0f / 128.0f);
                uint32_t ph = 0;
                switch (w) {
                case W_SAW: g = 0.6f * ih; break;
                case W_SQR: g = (h & 1u) ? 0.8f * ih : 0.0f; break;
                case W_P25: g = 0.9f * ih * sin1((float)((h * 32u) & 255u) * (1.0f / 256.0f)); break;
                case W_TRI: g = (h & 1u) ? ((h & 2u) ? -0.8f : 0.8f) * ih * ih : 0.0f; break;
                case W_SIN: g = h == 1u ? 0.9f : 0.0f; break;
                default: g = h < 9u ? ORG[h] * 0.45f : 0.0f; break;
                }
                g *= win;
                if (g != 0.0f)
                    for (i = 0; i < 512u; i++) { acc[i] += g * sn[ph & 511u]; ph += h; }
            }
            for (i = 0; i < 512u; i++) wt[w][l][i] = (int16_t)(clampf(acc[i], -1.6f, 1.6f) * 20000.0f);
            wt[w][l][512] = wt[w][l][0];
        }
    }
}
#define WK (1.0f / 20000.0f)
FI float rd(const int16_t *t, uint32_t ph)
{
    uint32_t i = ph >> 23;
    float f = (float)(int32_t)(ph & 0x7FFFFFu) * (1.0f / 8388608.0f), a = (float)t[i];
    return a + f * ((float)t[i + 1u] - a);
}
FI uint32_t level_of(uint32_t inc)
{
    uint32_t l = 0, m = 0x80000000u / (inc | 1u);
    while (l < WLV - 1u && (128u >> l) > m) l++;
    return l;
}
FI uint32_t inc_of(float n) { return (uint32_t)(int32_t)(clampf(440.0f * fexp2((n - 69.0f) * (1.0f / 12.0f)), 8.0f, 15000.0f) * (2147483648.0f / SR)) * 2u; }

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
static volatile uint32_t rev_ctr, rev_seen = ~0u;
/* what render() works with: derived from the settings, once a change */
typedef struct {
    const snd_t *s;
    float ka, kd, sus, kr, kfd, kix, g, q, env, ix, m1, m2, nz, cutn, det;
    uint32_t eng;
} dsnd_t;
static dsnd_t DS, DB;                           /* the sound's, the bass' */
static struct {
    float drive, mot, echo, rev, rev_fb, vch, vba, vbe, bdrive;
    uint32_t perf, rate, div, mt, mode, bass, bmode;
} D;

enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_CBTN, EV_VOICE, EV_LOOP, EV_UNDO, EV_LPLAY, EV_BEAT, EV_PED, EV_DRUM, EV_SOUND, EV_BASS };
static struct { uint8_t k, a, b, c; } evq[64];
static volatile uint32_t evw, evr;
static void push(uint32_t k, uint32_t a, uint32_t b, uint32_t c)
{
    uint32_t w = evw;
    if (w - evr >= 64u) return;
    evq[w & 63u].k = (uint8_t)k; evq[w & 63u].a = (uint8_t)a; evq[w & 63u].b = (uint8_t)b; evq[w & 63u].c = (uint8_t)c;
    evw = w + 1u;
}
/* MIDI out, sent from the main loop */
static struct { uint8_t s, a, b, pad; } moq[128];
static volatile uint32_t mow, mor;
static void mout(uint32_t s, uint32_t a, uint32_t b)
{
    uint32_t w = mow;
    if (w - mor >= 128u) return;
    moq[w & 127u].s = (uint8_t)s; moq[w & 127u].a = (uint8_t)a; moq[w & 127u].b = (uint8_t)b;
    mow = w + 1u;
}

/* the voices: NV for the chords, one more for the bass */
#define NV 14u
#define VSPLIT 7u
#define NOEV 0xFFFFu
typedef struct {
    uint32_t p1, p2, p3, p4;
    float note, vel, amp, fe, ie, s1, s2, pl, pr, ol, or;   /* ol, or: its last sample */
    int32_t gate;                               /* samples to its own end; -1: until its key lets go */
    uint32_t age;
    uint16_t ev;                                /* the loop's event it is being recorded into */
    uint8_t stage, key, owner, loop;            /* stage 1 attack, 2 decay / sustain, 3 release, 0 off */
} voice_t;
static voice_t vo[NV + 1u];
#define BV vo[NV]
static uint32_t age_ctr, vseed[2] = {1u, 77u};
static float bend, wheel, chvol = 1.0f;

/* the keys held, each with the notes it plays */
#define NHK 12u
#define MAXN 14u
typedef struct { uint8_t on, up, note, vel, id, chord, root, n, keyed, pad; uint16_t type; uint8_t nt[MAXN]; uint32_t age; } hk_t;
static hk_t hk[NHK];
static uint32_t cmask, ped, id_ctr;
/* the notes on their way (a strum, a harp) */
#define NSQ 40u
static struct { int32_t t; uint8_t on, note, vel, owner; } sq[NSQ];
/* the arpeggio's pool */
static uint8_t pool[24];
static uint32_t npool, arp_i, arp_t;

/* the clock: ticks of a 96th of a beat */
static float tph, tick_s = 230.0f;
static volatile uint32_t beat_on;
static uint32_t bt = ~0u, sample_ctr, clk_seen, clk_last;
static volatile uint32_t clk_pend, clk_first;
/* the looper: notes, with their lengths */
enum { L_EMPTY, L_COUNT, L_REC, L_PLAY, L_DUB, L_STOP };
typedef struct { uint16_t t, dur; uint8_t kind, note, vel, layer; } lev_t;     /* kind 0 chord, 1 bass, 2 drum; +128 skip once */
#define NLE 1000u
static struct { uint32_t magic; uint16_t n, len; lev_t e[NLE]; } lp;           /* what SAVE (held) keeps: 8008 bytes */
static volatile uint32_t lst, lpos, llayer;
static uint32_t lwait, lfree;

/* what the screen shows */
static volatile uint32_t vis_root = 0, vis_type, vis_nn, vis_single, vis_mask, vis_bass = 255, vis_drum, vis_rev;
static uint8_t vis_n[MAXN];
static volatile float vis_peak;

/* ------------------------------------------------------------------------------------------------ derived */
static void dsnd(dsnd_t *d, const snd_t *s, float tone)
{
    d->s = s;
    d->eng = s->eng;
    d->ka = kblk((float)s->a * 0.004f + 0.0006f);
    d->kd = kblk((float)s->d * 0.01f * 0.45f);
    d->sus = (float)s->s * 0.01f;
    d->kr = kblk((float)s->r * 0.0035f + 0.003f);
    d->kfd = kblk((float)s->fd * 0.0045f + 0.002f);
    d->kix = kblk((float)s->ixd * 0.0045f + 0.002f);
    d->cutn = 24.0f + (float)s->cut * 1.12f + tone;        /* the cutoff as a note */
    d->env = (float)s->env * 0.72f;
    d->q = 1.9f - 1.75f * (float)s->res * 0.01f;
    d->ix = (float)s->ix * 0.01f;
    d->m2 = (float)s->mix * 0.01f;
    d->m1 = 1.0f - d->m2;
    d->nz = (float)s->nz * 300.0f;
    d->det = (float)s->det * 0.01f;
    d->g = (float)s->lev * 0.01f * WK;
}
static const uint8_t DIVS[6] = {96, 48, 32, 24, 16, 12};
static void derive(void)
{
    const snd_t *s = &SND[P.snd];
    float w = (float)P.fx * 0.01f;
    dsnd(&DS, s, ((float)P.tone - 50.0f) * 0.9f);
    D.bass = set.bass;
    dsnd(&DB, &BASS[set.bass ? set.bass - 1u : 0u], 0.0f);
    D.bdrive = 1.0f + (float)DB.s->drive * 0.06f;
    D.bmode = set.bmode;
    D.perf = P.perf;
    D.rate = P.rate;
    D.div = DIVS[clampi(P.rate * 6 / 101, 0, 5)];
    D.drive = 1.0f + (float)s->drive * (float)s->drive * 0.0009f * w;      /* a touch stays a touch: a whole chord goes through it */
    D.mt = s->mt;
    D.mot = (float)P.mot * 0.01f * w;
    D.echo = (float)P.echo * 0.01f * w;
    D.rev = (float)P.rev * 0.01f * w;
    D.rev_fb = 0.72f + 0.22f * D.rev;
    D.vch = (float)set.vch * 0.01f;
    D.vba = (float)set.vba * 0.01f;
    D.vbe = (float)set.vbe * 0.01f;
}

/* ------------------------------------------------------------------------------------------------ the voices */
static uint32_t quant_t(uint32_t t)
{
    static const uint8_t Q[7] = {0, 96, 48, 32, 24, 16, 12};
    uint32_t q = Q[set.quant];
    return q ? (t + q / 2u) / q * q : t;
}
static uint32_t rec_add(uint32_t kind, uint32_t note, uint32_t vel)     /* into the loop, when it is recording */
{
    uint32_t t, q;
    lev_t *e;
    if ((lst != L_REC && lst != L_DUB) || lp.n >= NLE) return NOEV;
    t = lpos;
    if (t > 60000u) t = 0;
    q = quant_t(t);
    e = &lp.e[lp.n];
    e->kind = (uint8_t)(kind | (q > t && lst == L_DUB ? 128u : 0u));     /* pulled later: it has sounded already, once it is skipped */
    if (lp.len && q >= lp.len) { q -= lp.len; e->kind = (uint8_t)(kind | 128u); }
    e->t = (uint16_t)q; e->dur = 0; e->note = (uint8_t)note; e->vel = (uint8_t)vel; e->layer = (uint8_t)llayer;
    return lp.n++;
}
static float gh_l, gh_r, gh_b;                  /* where a taken voice stood: it fades in 3 ms, instead of a jump */
static uint32_t rec_t0[NV + 1u], now_t;         /* when each voice began, in ticks */
static void rec_close(uint32_t j)
{
    voice_t *v = &vo[j];
    if (v->ev != NOEV && v->ev < lp.n) {
        uint32_t d = now_t - rec_t0[j];
        if (d < 2u) d = 2;
        if (lp.len && d > lp.len - 1u) d = lp.len - 1u;
        lp.e[v->ev].dur = (uint16_t)(d > 60000u ? 60000u : d);
    }
    v->ev = NOEV;
}
static void v_release(uint32_t j)
{
    voice_t *v = &vo[j];
    if (!v->stage || v->stage == 3u) return;
    rec_close(j);
    v->stage = 3;
    mout(j == NV ? 0x81u : 0x80u, v->key, 0);
}
static void v_start(uint32_t j, uint32_t note, float vel, uint32_t owner, int32_t gate, uint32_t loop)
{
    voice_t *v = &vo[j];
    float pan = ((float)(age_ctr % 5u) - 2.0f) * 0.13f;
    v_release(j);
    if (v->stage) { if (j == NV) gh_b += v->ol; else { gh_l += v->ol; gh_r += v->or; } }
    v->ol = v->or = 0.0f;
    { v->amp = 0.0f; v->s1 = v->s2 = 0.0f; v->p1 = 0; v->p2 = (loop || j == NV) ? 0u : rnd() << 8; v->p3 = v->p4 = 0; }
    if ((j == NV ? DB.eng : DS.eng) != E_VA) v->p1 = v->p2 = v->p3 = v->p4 = 0;
    v->note = (float)note; v->key = (uint8_t)note; v->vel = 0.35f + 0.65f * vel;
    v->fe = v->ie = 1.0f;
    v->owner = (uint8_t)owner; v->gate = gate; v->loop = (uint8_t)loop;
    v->stage = 1; v->age = ++age_ctr;
    v->pl = j == NV ? 0.7f : 0.7f - pan; v->pr = j == NV ? 0.7f : 0.7f + pan;
    rec_t0[j] = now_t;
    v->ev = loop ? NOEV : (uint16_t)rec_add(j == NV ? 1u : 0u, note, (uint32_t)(vel * 127.0f));
    mout(j == NV ? 0x91u : 0x90u, note, (uint32_t)(vel * 126.0f) + 1u);
}
static void treble(uint32_t note, float vel, uint32_t owner, int32_t gate, uint32_t loop)
{
    uint32_t j, pick = 0;
    float best = 1e9f;
    if (note > 120u) return;
    for (j = 0; j < NV; j++) {                  /* a free one, else the quietest let go, else the oldest */
        float a;
        if (!vo[j].stage) { pick = j; break; }
        a = vo[j].stage == 3u ? vo[j].amp : 2.0f + (float)(vo[j].age - age_ctr + 0x100000u);
        if (a < best) { best = a; pick = j; }
    }
    v_start(pick, note, vel, owner, gate, loop);
}
static void owner_off(uint32_t id)
{
    uint32_t j;
    for (j = 0; j < NSQ; j++) if (sq[j].on && sq[j].owner == id) sq[j].on = 0;
    for (j = 0; j < NV; j++) if (vo[j].stage && vo[j].stage < 3u && !vo[j].loop && vo[j].gate < 0 && vo[j].owner == id) v_release(j);
}

/* ------------------------------------------------------------------------------------------------ the drums */
enum { DR_HT, DR_MT, DR_LT, DR_OH, DR_CH, DR_RIM, DR_SN, DR_KK, N_DR };        /* the pads' order, the Orchid's */
static const uint8_t GM[N_DR] = {50, 47, 43, 46, 42, 37, 38, 36};
static struct { float kk, kph, kf, sn, snt, sph, hh, hk, tm, tph, tf, tf1, rm, rph, lp, mph[3], clk, cph; } dr;
static uint32_t dseed = 5u;
static void drum(uint32_t d, float v, uint32_t live)
{
    switch (d) {
    case DR_KK: dr.kk = v; dr.kph = 0.0f; dr.kf = 190.0f; break;
    case DR_SN: dr.sn = v; dr.snt = v; dr.sph = 0.0f; break;
    case DR_CH: dr.hh = v * 0.8f; dr.hk = 0.9984f; break;
    case DR_OH: dr.hh = v * 0.8f; dr.hk = 0.99982f; break;
    case DR_RIM: dr.rm = v; dr.rph = 0.0f; break;
    default: dr.tm = v; dr.tph = 0.0f; dr.tf1 = d == DR_HT ? 190.0f : d == DR_MT ? 140.0f : 95.0f; dr.tf = dr.tf1 * 1.6f; break;
    }
    if (live) { rec_add(2u, d, (uint32_t)(v * 127.0f)); vis_drum |= 1u << d; }
    mout(0x93u, GM[d], (uint32_t)(v * 126.0f) + 1u);
    mout(0x83u, GM[d], 0);
}
static void beat_step(uint32_t s)
{
    const beat_t *b = &BEAT[set.beat];
    float ac = (s & 3u) == 0u ? 1.0f : 0.78f;
    if (b->k[s] == 'x') drum(DR_KK, ac, 0);
    if (b->s[s] == 'x') drum(DR_SN, (s & 7u) == 4u ? 0.95f : 0.5f, 0);
    if (b->o[s] == 'x') drum(DR_OH, 0.6f, 0);
    else if (b->c[s] == 'x') drum(DR_CH, (s & 3u) == 0u ? 0.8f : (s & 1u) ? 0.35f : 0.6f, 0);
    if (b->r[s] == 'x') drum(DR_RIM, 0.8f, 0);
}

/* ------------------------------------------------------------------------------------------------ the chords */
static const uint8_t SC[2][7] = {{0, 2, 4, 5, 7, 9, 11}, {0, 2, 3, 5, 7, 8, 10}};
FI uint32_t scale_mask(void)
{
    uint32_t i, m = 0;
    for (i = 0; i < 7u; i++) m |= 1u << ((set.key % 12u + SC[set.key / 12u][i]) % 12u);
    return m;
}
/* the notes of key h: a type (held, or remembered), or the key's own chord, or the note alone */
static void build(hk_t *h, uint32_t type)
{
    uint32_t pcs = 0, root = h->note % 12u, m, i, j, n = 0;
    uint32_t ext = type & 0xF0u, ty = type & 15u;
    h->chord = 1; h->keyed = 0;
    if (ty) {
        uint32_t t3 = 4, t5 = 7;
        switch (ty) {
        case T_DIM: t3 = 3; t5 = 6; break;
        case T_MIN: t3 = 3; break;
        case T_MAJ: break;
        case T_SUS: t3 = 5; break;
        case T_DIM | T_MAJ: t5 = 8; break;                       /* the secret chords, two types at once: aug */
        case T_MIN | T_SUS: t3 = 2; break;                       /* sus2 */
        case T_MAJ | T_SUS: t3 = 7; break;                       /* the bare fifth */
        case T_DIM | T_MIN: t3 = 5; t5 = 10; break;              /* fourths */
        case T_MIN | T_MAJ: pcs |= (1u << 10) | (1u << 3); break;   /* 7#9 */
        default: ty &= (uint32_t)-(int32_t)ty; break;
        }
        pcs |= 1u | (1u << t3) | (1u << t5);
        if (ext & X_6) pcs |= 1u << 9;
        if (ext & X_M7) pcs |= 1u << 10;
        if (ext & X_MAJ7) pcs |= 1u << 11;
        if (ext & X_9) pcs |= 1u << 2;
        h->type = (uint16_t)(ty | ext);
    } else if (set.keymode) {                   /* in the key: thirds stacked on the scale, from the note below */
        const uint8_t *sc = SC[set.key / 12u];
        uint32_t d = 0, k = pc12((int32_t)root - (int32_t)(set.key % 12u)), iv[7];
        while (d < 6u && sc[d + 1u] <= k) d++;
        root = (set.key + sc[d]) % 12u;
        for (i = 0; i < 7u; i++) iv[i] = pc12((int32_t)sc[(d + i) % 7u] - (int32_t)sc[d]);
        pcs = 1u | (1u << iv[2]) | (1u << iv[4]);
        ty = iv[4] == 6u ? T_DIM : iv[2] == 3u ? T_MIN : T_MAJ;
        if (ext & X_6) pcs |= 1u << iv[5];
        if (ext & (X_M7 | X_MAJ7)) { pcs |= 1u << iv[6]; ext = (ext & ~(uint32_t)(X_M7 | X_MAJ7)) | (iv[6] == 11u ? X_MAJ7 : X_M7); }
        if (ext & X_9) pcs |= 1u << iv[1];
        if (((ext & X_9) && iv[1] == 1u) || ((ext & X_6) && iv[5] == 8u)) ext |= X_FLAT;
        h->type = (uint16_t)(ext | ty); h->keyed = 1;
    } else {
        h->chord = 0; h->root = (uint8_t)root; h->type = 0;
        h->n = 1;
        h->nt[0] = (uint8_t)clampi((int32_t)h->note + 12 * (((int32_t)set.win + 6) / 12 - 4), 12, 115);
        return;
    }
    h->root = (uint8_t)root;
    m = 0;
    for (i = 0; i < 12u; i++) if ((pcs >> i) & 1u) m |= 1u << ((root + i) % 12u);
    for (i = 0; i < 12u; i++) if ((m >> ((set.win + i) % 12u)) & 1u) h->nt[n++] = (uint8_t)(set.win + i);
    if (set.open && n >= 3u) {                  /* open: the second from the top an octave down, the lowest too in big ones */
        uint8_t x = (uint8_t)(h->nt[n - 2u] - 12u);
        for (j = n - 2u; j > 0u; j--) h->nt[j] = h->nt[j - 1u];
        h->nt[0] = x;
        if (n >= 5u) h->nt[2] = (uint8_t)(h->nt[2] + 12u);
        for (i = 1; i < n; i++)                 /* back in order */
            for (j = i; j > 0u && h->nt[j] < h->nt[j - 1u]; j--) { x = h->nt[j]; h->nt[j] = h->nt[j - 1u]; h->nt[j - 1u] = x; }
    }
    h->n = (uint8_t)n;
}
FI uint32_t is_arp(void) { return D.perf == PF_ARP || D.perf == PF_ARPUD || D.perf == PF_ARP2 || D.perf >= PF_PAT; }
static void pool_set(void)
{
    uint32_t i, j, k, was = npool, n = 0;
    uint32_t bits[4] = {0, 0, 0, 0};
    for (i = 0; i < NHK; i++) if (hk[i].on && !(D.bmode == BM_SOLO && D.bass) && !(D.bmode == BM_SINGLE && D.bass && !hk[i].chord))
        for (j = 0; j < hk[i].n; j++) bits[hk[i].nt[j] >> 5] |= 1u << (hk[i].nt[j] & 31u);
    for (k = 0; k < 128u && n < 24u; k++) if ((bits[k >> 5] >> (k & 31u)) & 1u) pool[n++] = (uint8_t)k;
    npool = n;
    if (n && !was) { arp_i = 0; arp_t = 0; }
}
static void show(const hk_t *h)
{
    uint32_t i, m = 0;
    for (i = 0; i < h->n; i++) { vis_n[i] = h->nt[i]; m |= 1u << (h->nt[i] % 12u); }
    vis_nn = h->n; vis_root = h->root; vis_type = h->type; vis_single = !h->chord; vis_mask = m;
    vis_rev++;
}
static void sched(uint32_t note, float vel, uint32_t owner, float sec)
{
    uint32_t j;
    if (sec <= 0.0004f) { treble(note, vel, owner, -1, 0); return; }
    for (j = 0; j < NSQ; j++)
        if (!sq[j].on) {
            sq[j].on = 1; sq[j].note = (uint8_t)note; sq[j].vel = (uint8_t)(vel * 127.0f); sq[j].owner = (uint8_t)owner;
            sq[j].t = (int32_t)(sec * SR);
            return;
        }
}
static void bass_for(const hk_t *h)
{
    if (!D.bass || (!h->chord && D.bmode == BM_CHORD)) return;
    vis_bass = in_win(h->root, set.bwin);
    v_start(NV, vis_bass, (float)h->vel * (1.0f / 127.0f), h->id, -1, 0);
}
static void trigger(hk_t *h, uint32_t bass)
{
    uint32_t i, k, n = h->n;
    float vel = (float)h->vel * (1.0f / 127.0f), r = (float)D.rate * 0.01f, st;
    show(h);
    if (bass) bass_for(h);
    pool_set();
    if (is_arp()) return;
    if (D.bass && (D.bmode == BM_SOLO || (D.bmode == BM_SINGLE && !h->chord))) return;
    switch (h->chord ? D.perf : PF_OFF) {
    case PF_STRUM: case PF_STRUM2:
        st = 0.006f + 0.11f * r * r + 0.03f * r;
        for (k = 0; k < (D.perf == PF_STRUM2 ? 2u : 1u); k++)
            for (i = 0; i < n; i++) sched(h->nt[i] + 12u * k, vel * (1.0f - 0.02f * (float)i), h->id, st * (float)(i + k * n));
        break;
    case PF_SLOP:
        for (i = 0; i < n; i++) sched(h->nt[i], vel * (0.75f + 0.25f * rndf()), h->id, rndf() * (0.012f + 0.11f * r));
        break;
    case PF_HARP:                               /* up through four octaves, and back down for the slower ones */
        st = 0.014f + 0.07f * r;
        for (k = 0; k < 4u; k++)
            for (i = 0; i < n; i++) sched(h->nt[i] + 12u * k - 12u, vel * (0.7f + 0.06f * (float)k), h->id, st * (float)(i + k * n));
        break;
    default: for (i = 0; i < n; i++) treble(h->nt[i], vel, h->id, -1, 0); break;
    }
}
static void change(hk_t *h, uint32_t type)      /* the same key, another set of notes: only what differs moves */
{
    uint8_t old[MAXN];
    uint32_t i, j, no = h->n;
    for (i = 0; i < no; i++) old[i] = h->nt[i];
    build(h, type);
    show(h);
    pool_set();
    if (is_arp() || (D.bass && (D.bmode == BM_SOLO || (D.bmode == BM_SINGLE && !h->chord)))) return;
    for (j = 0; j < NSQ; j++) if (sq[j].on && sq[j].owner == h->id) sq[j].on = 0;
    for (j = 0; j < NV; j++) {
        voice_t *v = &vo[j];
        if (!v->stage || v->stage > 2u || v->loop || v->owner != h->id || v->gate >= 0) continue;
        for (i = 0; i < h->n && h->nt[i] != v->key; i++) {}
        if (i == h->n) v_release(j);
    }
    for (i = 0; i < h->n; i++) {
        for (j = 0; j < no && old[j] != h->nt[i]; j++) {}
        if (j == no) treble(h->nt[i], (float)h->vel * (0.9f / 127.0f), h->id, -1, 0);
    }
}
static hk_t *newest(void)
{
    uint32_t i;
    hk_t *b = 0;
    for (i = 0; i < NHK; i++) if (hk[i].on && (!b || hk[i].age > b->age)) b = &hk[i];
    return b;
}
static void hk_drop(hk_t *h)
{
    uint32_t id = h->id;
    hk_t *b;
    h->on = 0;
    owner_off(id);
    if (BV.stage && BV.stage < 3u && !BV.loop && BV.owner == id) {
        b = newest();
        if (b && (b->chord || D.bmode != BM_CHORD)) bass_for(b);
        else { v_release(NV); vis_bass = 255; }
    }
    pool_set();
    if ((b = newest())) show(b);
    else { vis_mask = 0; vis_rev++; }
}
static void key_on(uint32_t note, uint32_t vel)
{
    uint32_t i, pick = 0, best = ~0u;
    hk_t *h;
    for (i = 0; i < NHK; i++) if (hk[i].on && hk[i].note == note) hk_drop(&hk[i]);
    for (i = 0; i < NHK; i++) {
        if (!hk[i].on) { pick = i; break; }
        if (hk[i].age < best) { best = hk[i].age; pick = i; }
    }
    h = &hk[pick];
    if (h->on) hk_drop(h);
    h->on = 1; h->up = 0; h->note = (uint8_t)note; h->vel = (uint8_t)vel; h->age = ++age_ctr;
    id_ctr = id_ctr % 250u + 1u;
    h->id = (uint8_t)id_ctr;
    build(h, cmask);
    trigger(h, 1);
}
static void key_off(uint32_t note)
{
    uint32_t i;
    for (i = 0; i < NHK; i++)
        if (hk[i].on && hk[i].note == note) { if (ped) hk[i].up = 1; else hk_drop(&hk[i]); }
}
static void buttons(uint32_t m)                 /* the chord buttons moved, with a key maybe held */
{
    uint32_t down = m & ~cmask;
    hk_t *h = newest();
    cmask = m;
    if (!h || !down || set.style == ST_SIMPLE) return;
    if (down & 15u) {                           /* a type: the chord, struck again */
        if (set.style == ST_ADV && h->chord && !set.keymode) return;
        owner_off(h->id);
        build(h, m);
        trigger(h, 1);
    } else if (h->chord) {                      /* an extension: added to what sounds */
        uint32_t t = (m & 15u) ? m : h->keyed ? (m & 0xF0u) : ((h->type & 15u) | (m & 0xF0u));
        change(h, t);
    }
}

/* ------------------------------------------------------------------------------------------------ the clock */
static void loop_off(void)                      /* the loop's own voices end */
{
    uint32_t j;
    for (j = 0; j <= NV; j++) if (vo[j].stage && vo[j].stage < 3u && vo[j].loop) v_release(j);
}
static void loop_undo(void)
{
    uint32_t i, n = 0, top = 0, j;
    for (j = 0; j <= NV; j++) vo[j].ev = NOEV;
    loop_off();
    for (i = 0; i < lp.n; i++) if (lp.e[i].layer > top) top = lp.e[i].layer;
    for (i = 0; i < lp.n; i++) if (lp.e[i].layer < top) lp.e[n++] = lp.e[i];
    lp.n = (uint16_t)n;
    llayer = top ? top - 1u : 0u;
    if (lst == L_DUB) lst = L_PLAY;
    if (!n) { lst = L_EMPTY; lp.len = 0; llayer = 0; }
}
static void loop_btn(void)
{
    switch (lst) {
    case L_EMPTY:
        lp.n = 0; llayer = 0;
        lfree = set.looplen == 5u;
        lp.len = lfree ? 0u : (uint16_t)(BAR << set.looplen);
        lst = L_COUNT; lwait = 1;
        if (!beat_on) { bt = ~0u; tph = 0.999f; }
        break;
    case L_COUNT: lst = L_EMPTY; lp.len = 0; break;
    case L_REC:                                 /* closed by hand: to the nearest bar */
        if (lfree) {
            uint32_t b = (lpos + BAR / 2u) / BAR;
            if (b < 1u) b = 1;
            if (b > 32u) b = 32;
            lp.len = (uint16_t)(b * BAR);
            lfree = 0;
            if (lpos >= lp.len) { lpos -= lp.len; lst = L_PLAY; }
        }
        break;
    case L_PLAY: if (lp.n) llayer++; lst = L_DUB; break;
    case L_DUB: lst = L_PLAY; break;
    default: lst = L_PLAY; lpos = ~0u; if (!beat_on) { bt = ~0u; tph = 0.999f; } break;
    }
}
static void arp_fire(uint32_t i, float vel, float gate)
{
    uint32_t o = 0;
    while (i >= npool) { i -= npool; o += 12u; }
    treble(pool[i] + o, vel, 0, (int32_t)gate, 0);
}
static void arp_tick(uint32_t sync)
{
    uint32_t t = sync ? bt : arp_t, n = npool, i, s;
    float vel, g = (float)D.div * tick_s;
    hk_t *h;
    arp_t++;
    if (!n || !is_arp() || t % D.div) return;
    h = newest();
    vel = h ? (float)h->vel * (1.0f / 127.0f) : 0.8f;
    if (D.perf >= PF_PAT) {
        char c = PAT[D.perf - PF_PAT][(t / D.div) & 15u];
        if (c == '.') return;
        if (c >= '1' && c <= '7') { arp_fire((uint32_t)(c - '1') % n, vel, g * 1.6f); return; }
        for (i = c == 'U' ? n / 2u : 0u; i < (c == 'L' ? (n + 1u) / 2u : n); i++) arp_fire(i, vel * ((t / D.div) & 3u ? 0.85f : 1.0f), g * 0.9f);
        return;
    }
    s = arp_i++;
    if (D.perf == PF_ARP2) s %= 2u * n;
    else if (D.perf == PF_ARP) s %= n;
    else if (n > 1u) { s %= 2u * n - 2u; if (s >= n) s = 2u * n - 2u - s; }
    else s = 0;
    arp_fire(s, vel, g * 0.85f);
}
static void tick(void)
{
    uint32_t i, act = beat_on || lst == L_COUNT || lst == L_REC || lst == L_PLAY || lst == L_DUB;
    now_t++;
    if (act) {
        bt++;
        if (beat_on) {
            uint32_t s = bt % 48u;
            if (s == 0u) beat_step((bt / 24u) & 15u);
            else if (s == 24u + BEAT[set.beat].swing) beat_step((bt / 24u) & 15u);
        }
        if ((lst == L_COUNT || lst == L_REC) && bt % PPQ == 0u && !(beat_on && lst == L_REC)) {
            dr.clk = lst == L_COUNT ? 1.0f : 0.35f;
            dr.cph = bt % BAR == 0u ? 1.5f : 1.0f;
        }
    }
    if (lst == L_COUNT) {
        if (!lwait && bt % BAR == 0u) { lst = L_REC; lpos = 0; }
        lwait = 0;
    } else if (lst == L_REC) {
        lpos++;
        if (!lfree && lpos >= lp.len) { lpos = 0; lst = L_PLAY; }
        else if (lfree && lpos >= 32u * BAR) loop_btn();
    } else if (lst == L_PLAY || lst == L_DUB) lpos = lpos + 1u >= lp.len ? 0u : lpos + 1u;
    if ((lst == L_PLAY || lst == L_DUB) && lp.len)
        for (i = 0; i < lp.n; i++) {
            lev_t *e = &lp.e[i];
            if (e->t != lpos) continue;
            if (e->kind & 128u) { e->kind &= 127u; continue; }
            if (e->kind == 2u) { drum(e->note & 7u, (float)e->vel * (1.0f / 127.0f), 0); continue; }
            if (!e->dur) continue;              /* still held by the hand that is playing it */
            if (e->kind == 1u) {
                if (!BV.stage || BV.stage == 3u || BV.loop)
                    v_start(NV, e->note, (float)e->vel * (1.0f / 127.0f), 0, (int32_t)((float)e->dur * tick_s), 1);
            } else treble(e->note, (float)e->vel * (1.0f / 127.0f), 0, (int32_t)((float)e->dur * tick_s), 1);
        }
    arp_tick(act);
}
static void clock_run(uint32_t n)
{
    int ext = clk_seen && sample_ctr - clk_seen < 22050u;
    if (clk_pend) {
        uint32_t k = clk_pend;
        clk_pend = 0;
        if (clk_last && sample_ctr - clk_last < 9000u && k == 1u) tick_s += ((float)(sample_ctr - clk_last) * 0.25f - tick_s) * 0.2f;
        clk_last = sample_ctr;
        while (k--) {
            if (clk_first) { clk_first = 0; tick(); }       /* the first clock after a start is step 0 itself */
            else { tick(); tick(); tick(); tick(); }
        }
        clk_seen = sample_ctr ? sample_ctr : 1u;
        tph = 0.0f;
        return;
    }
    if (ext) return;
    tick_s = SR * 60.0f / ((float)set.bpm * (float)PPQ);
    tph += (float)n / tick_s;
    while (tph >= 1.0f) { tph -= 1.0f; tick(); }
}

/* ------------------------------------------------------------------------------------------------ events */
static void all_off(void)
{
    uint32_t j;
    for (j = 0; j < NHK; j++) hk[j].on = 0;
    for (j = 0; j < NSQ; j++) sq[j].on = 0;
    for (j = 0; j <= NV; j++) v_release(j);
    npool = 0; vis_mask = 0; vis_bass = 255; ped = 0; vis_rev++;
}
static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, i;
        evr++;
        switch (k) {
        case EV_ON: key_on(a, b ? b : 1u); break;
        case EV_OFF: key_off(a); break;
        case EV_ALLOFF: all_off(); break;
        case EV_CBTN: buttons(a); break;
        case EV_VOICE: for (i = 0; i < NHK; i++) if (hk[i].on) change(&hk[i], hk[i].type & (hk[i].keyed ? 0xF0u : 0xFFu)); break;
        case EV_LOOP: loop_btn(); break;
        case EV_UNDO: if (lst != L_EMPTY) loop_undo(); break;
        case EV_LPLAY:
            if (lst == L_PLAY || lst == L_DUB) { lst = L_STOP; for (i = 0; i <= NV; i++) vo[i].ev = NOEV; loop_off(); }
            else if (lst == L_STOP) loop_btn();
            break;
        case EV_BEAT:
            beat_on = a;
            if (a && lst != L_PLAY && lst != L_DUB && lst != L_REC && lst != L_COUNT) { bt = ~0u; tph = 0.999f; }
            break;
        case EV_PED:
            ped = a;
            if (!a) for (i = 0; i < NHK; i++) if (hk[i].on && hk[i].up) hk_drop(&hk[i]);
            break;
        case EV_DRUM: drum(a & 7u, (float)b * (1.0f / 127.0f), 1); break;
        case EV_SOUND:                          /* another sound: the old one's notes let go */
            for (i = 0; i < NSQ; i++) sq[i].on = 0;
            for (i = 0; i < NV; i++) if (!vo[i].loop) v_release(i);
            pool_set();
            break;
        case EV_BASS: v_release(NV); vis_bass = 255; break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
static float bl0[BLK], br0[BLK], bl1[BLK], br1[BLK], bb[BLK], bb2[BLK];
static float vib_ph;
static void voice_run(voice_t *v, const dsnd_t *d, uint32_t n, float *bl, float *br, uint32_t *rs)
{
    const snd_t *s = d->s;
    float a0 = v->amp, a1, da, g, k, c1, c2, c3, ic1 = v->s1, ic2 = v->s2, w, note, wide = d->det;
    float gl = v->pl * d->g * v->vel, gr = v->pr * d->g * v->vel;
    float lo_ = 0.0f;
    uint32_t i, i1, i2, p1 = v->p1, p2 = v->p2, p3 = v->p3, p4 = v->p4;
    switch (v->stage) {
    case 1: a1 = a0 + (1.15f - a0) * d->ka; if (a1 >= 1.0f) { a1 = 1.0f; v->stage = 2; } break;
    case 2: a1 = a0 + (d->sus - a0) * d->kd; break;
    default: a1 = a0 - a0 * d->kr; break;
    }
    if (v->gate >= 0 && v->stage < 3u) v->gate -= (int32_t)n;       /* (ended by block(), which knows the loop) */
    v->amp = a1;
    da = (a1 - a0) / (float)n;
    v->fe -= v->fe * d->kfd;
    v->ie -= v->ie * d->kix;
    if (v->ie < 1e-15f) v->ie = 0.0f;          /* (before it is a denormal) */
    note = v->note + bend + (0.03f + 0.35f * wheel) * lfo(vib_ph) * (s->s ? 1.0f : 0.3f);
    /* the filter: the cutoff as a note, a zero-delay two-pole */
    w = d->cutn + d->env * v->fe * v->vel + (v->note - 60.0f) * 0.45f + (v->vel - 0.8f) * 14.0f;
    w = clampf(440.0f * fexp2((clampf(w, 10.0f, 134.0f) - 69.0f) * (1.0f / 12.0f)) * (1.0f / SR), 0.0004f, 0.34f);
    g = lfo(w * 0.5f) / lfo(0.25f - w * 0.5f);
    k = d->q;
    c1 = 1.0f / (1.0f + g * (g + k)); c2 = g * c1; c3 = g * c2;
#define OUT(o) do { float x_ = (o), v3_ = x_ - ic2, v1_ = c1 * ic1 + c2 * v3_, v2_ = ic2 + c2 * ic1 + c3 * v3_; \
        ic1 = v1_ + v1_ - ic1; ic2 = v2_ + v2_ - ic2; a0 += da; v2_ *= a0; bl[i] += v2_ * gl; br[i] += v2_ * gr; lo_ = v2_; } while (0)
    switch (d->eng) {
    case E_VA: {
        const int16_t *t1, *t2;
        float m1 = d->m1, m2 = d->m2, nz = d->nz;
        i1 = inc_of(note - wide * 0.5f); i2 = inc_of(note + (float)s->o2 + wide * 0.5f);
        t1 = wt[s->w1][level_of(i1)]; t2 = wt[s->w2][level_of(i2)];
        if (nz > 0.0f) for (i = 0; i < n; i++) { p1 += i1; p2 += i2; OUT(rd(t1, p1) * m1 + rd(t2, p2) * m2 + vnoise(rs) * nz); }
        else for (i = 0; i < n; i++) { p1 += i1; p2 += i2; OUT(rd(t1, p1) * m1 + rd(t2, p2) * m2); }
        break;
    }
    case E_REED: {                              /* a steel reed by its pickup: a sine bent the harder it is struck */
        const int16_t *t = wt[W_SIN][0];
        float bark = d->ix * v->vel * v->vel * (0.35f + 0.65f * v->ie), at = v->ie * v->ie * 0.10f * v->vel, x, y;
        i1 = inc_of(note); i2 = inc_of(note + 27.9f);
        for (i = 0; i < n; i++) {
            p1 += i1; p2 += i2;
            x = rd(t, p1) * WK;
            y = x * (1.0f + bark * 1.6f * x) / (1.0f + bark * 1.1f * x * x) + rd(t, p2) * WK * at;
            OUT((y - bark * 0.45f) * 20000.0f);
        }
        break;
    }
    default: {                                  /* two pairs: a carrier each, bent by its modulator */
        const int16_t *t = wt[W_SIN][0];
        float ix = d->ix * (0.25f + 0.75f * v->ie) * v->vel * clampf(1.6f - v->note * 0.0095f, 0.25f, 1.2f) * (2147483648.0f * 0.9f / 18000.0f);
        float m1 = d->m1, m2 = d->m2;
        uint32_t j1, j2;
        i1 = inc_of(note - wide * 0.5f); i2 = inc_of(note + wide * 0.5f);
        j1 = (i1 >> 1) * s->r1; j2 = (i2 >> 1) * s->r2;
        for (i = 0; i < n; i++) {
            p1 += i1; p2 += i2; p3 += j1; p4 += j2;
            OUT(rd(t, p1 + ((uint32_t)(int32_t)(rd(t, p3) * ix))) * m1 + rd(t, p2 + ((uint32_t)(int32_t)(rd(t, p4) * ix * 0.6f))) * m2);
        }
        break;
    }
    }
    v->p1 = p1; v->p2 = p2; v->p3 = p3; v->p4 = p4;
    FLUSH(ic1); FLUSH(ic2);
    v->s1 = ic1; v->s2 = ic2;
    v->ol = lo_ * gl; v->or = lo_ * gr;
    if ((v->stage == 3u || (v->stage == 2u && d->sus <= 0.0f)) && v->amp < 0.001f) { v->amp = 0.0f; v->stage = v->stage == 3u ? 0u : 2u; if (!v->stage) v->s1 = v->s2 = 0.0f; }
}
static void voices(uint32_t j0, uint32_t j1, uint32_t n, float *bl, float *br, uint32_t *rs)
{
    uint32_t i, j;
    for (i = 0; i < n; i++) bl[i] = br[i] = 0.0f;
    for (j = j0; j < j1; j++) if (vo[j].stage && !(vo[j].stage == 2u && vo[j].amp == 0.0f)) voice_run(&vo[j], &DS, n, bl, br, rs);
}
static uint32_t job_n;
static uint8_t c1_ok = 1;
static void voices_c1(uint32_t arg) { (void)arg; voices(VSPLIT, NV, job_n, bl1, br1, &vseed[1]); }

/* the effects */
#define MD_N 2048u
static float md[MD_N];
static uint32_t mdw;
static float mph1, ap_l[4], ap_r[4], ap_fl, ap_fr, fl_l, fl_r;
#define EC_N 16384u
static int16_t ecl[EC_N], ecr[EC_N];
static uint32_t ecw, half;
static float rv_c0[1557], rv_c1[1617], rv_c2[1491], rv_c3[1422], rv_a0[556], rv_a1[441], rv_a2[579], rv_a3[464];
static float *const RV_CB[4] = {rv_c0, rv_c1, rv_c2, rv_c3};
static float *const RV_AB[4] = {rv_a0, rv_a1, rv_a2, rv_a3};
static const uint16_t RV_C[4] = {1557, 1617, 1491, 1422}, RV_A[4] = {556, 441, 579, 464};
static uint32_t rv_ci[4], rv_ai[4];
static float rv_lp[4], hl, hr, wl, wr, wl1, wr1, elp_l, elp_r, blp;
/* the limiter: it hears 64 samples ahead, holds its gain 25 ms and lets it up slowly, so the gain never follows the wave
 * itself (that is distortion). Under its ceiling the output is straight. */
#define LIM_LA 64u
#define LIM_PRE 1.2f
#define LIM_TOP 0.86f
static float la_l[LIM_LA], la_r[LIM_LA], lim_env, lim_g = 1.0f, lim_d, lim_t = 1.0f;
static uint32_t la_w, lim_hold;
FI float mdr(float d)                           /* the modulated line, d samples back */
{
    uint32_t i = (uint32_t)(int32_t)d;
    float f = d - (float)i, a = md[(mdw - i) & (MD_N - 1u)];
    return a + f * (md[(mdw - i - 1u) & (MD_N - 1u)] - a);
}
static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j, c;
    int c1 = 0;
    float peak = 0.0f, z, mot = D.mot, s1, s2, dl = 0, dr_ = 0, ddl = 0, ddr = 0, ka = 0, kb = 0, idr = 1.0f / (0.6f + 0.4f * D.drive);
    float drums_on, in = 1.0f / (float)n;
    uint32_t ed;
    sample_ctr += n;
    clock_run(n);
    for (j = 0; j < NSQ; j++)
        if (sq[j].on && (sq[j].t -= (int32_t)n) <= 0) { sq[j].on = 0; treble(sq[j].note, (float)sq[j].vel * (1.0f / 127.0f), sq[j].owner, -1, 0); }
    for (j = 0; j <= NV; j++) if (vo[j].stage && vo[j].stage < 3u && vo[j].gate != -1 && vo[j].gate <= 0) { vo[j].gate = -1; v_release(j); }
    vib_ph = wrap1(vib_ph + 5.3f * (float)n * (1.0f / SR));
    if (c1_ok && HB_HOST_HAS(H, c1_wait)) { job_n = n; c1 = H->c1_run(voices_c1, 0); }
    voices(0, c1 ? VSPLIT : NV, n, bl0, br0, &vseed[0]);
    for (i = 0; i < n; i++) bb[i] = bb2[i] = 0.0f;
    if (BV.stage) voice_run(&BV, &DB, n, bb, bb2, &vseed[0]);
    if (c1) {
        if (H->c1_wait() != 0) { c1_ok = 0; voices(VSPLIT, NV, n, bl1, br1, &vseed[1]); }
        for (i = 0; i < n; i++) { bl0[i] += bl1[i]; br0[i] += br1[i]; }
    }
    /* the motion's sweep, once a block, its delays run straight between */
    {
        static const float HZ[N_MOT] = {0.55f, 0.17f, 0.32f, 5.4f};
        static float pd[2];
        mph1 = wrap1(mph1 + HZ[D.mt] * (float)n * (1.0f / SR));
        s1 = lfo(mph1); s2 = lfo(wrap1(mph1 + (D.mt == M_TREM ? 0.5f : 0.27f)));
        if (D.mt == M_CHORUS) { ddl = 520.0f + 190.0f * s1 * (0.4f + 0.6f * mot); ddr = 640.0f + 190.0f * s2 * (0.4f + 0.6f * mot); }
        else { ddl = 150.0f + 125.0f * s1; ddr = 150.0f + 125.0f * s2; }
        if (pd[0] < 1.0f) { pd[0] = ddl; pd[1] = ddr; }
        dl = pd[0]; dr_ = pd[1];
        pd[0] += clampf(ddl - pd[0], -8.0f, 8.0f); pd[1] += clampf(ddr - pd[1], -8.0f, 8.0f);
        ddl = (pd[0] - dl) * in; ddr = (pd[1] - dr_) * in;
        ka = 1.0f - 2.0f * clampf(0.02f + 0.115f * (1.0f + s1) * (1.0f + s1) * 0.5f, 0.01f, 0.45f);
        kb = 1.0f - 2.0f * clampf(0.02f + 0.115f * (1.0f + s2) * (1.0f + s2) * 0.5f, 0.01f, 0.45f);
    }
    ed = (uint32_t)(tick_s * (float)PPQ * 0.375f);           /* a dotted eighth, at half rate */
    while (ed > EC_N - 4u) ed >>= 1;
    drums_on = dr.kk + dr.sn + dr.snt + dr.hh + dr.tm + dr.rm + dr.clk;
    for (i = 0; i < n; i++) {
        float l = (bl0[i] + gh_l) * D.vch, r = (br0[i] + gh_r) * D.vch, x, y, b, m;
        if (D.drive > 1.01f) { l = softc(l * D.drive) * idr; r = softc(r * D.drive) * idr; }
        md[mdw & (MD_N - 1u)] = (l + r) * 0.5f + (D.mt == M_FLANGER ? fl_l * 0.6f * mot : 0.0f);
        switch (D.mt) {
        case M_CHORUS:
            x = mdr(dl); y = mdr(dr_);
            l += (x - 0.25f * l) * mot * 0.9f; r += (y - 0.25f * r) * mot * 0.9f;
            break;
        case M_FLANGER:
            x = mdr(dl); y = mdr(dr_);
            fl_l = x; fl_r = y;
            l = (l + x * mot) * (1.0f - 0.2f * mot); r = (r + y * mot) * (1.0f - 0.2f * mot);
            break;
        case M_PHASER:
            x = l + ap_fl * 0.45f * mot; y = r + ap_fr * 0.45f * mot;
            for (c = 0; c < 4u; c++) {
                z = ap_l[c] - ka * x; ap_l[c] = x + ka * z; x = z;
                z = ap_r[c] - kb * y; ap_r[c] = y + kb * z; y = z;
            }
            ap_fl = x; ap_fr = y;
            m = 1.0f - 0.35f * mot;
            l = l * m + x * mot * 0.65f; r = r * m + y * mot * 0.65f;
            break;
        default: l *= 1.0f - 0.45f * mot * (1.0f + s1); r *= 1.0f - 0.45f * mot * (1.0f + s2); break;
        }
        mdw++; dl += ddl; dr_ += ddr;
        /* the echo and the room, at half rate */
        hl += l * 0.5f; hr += r * 0.5f;
        if (half ^= 1u) {
            float el, er, acc = 0.0f, t, ri;
            el = (float)ecl[(ecw - ed) & (EC_N - 1u)] * (1.0f / 16000.0f); er = (float)ecr[(ecw - ed) & (EC_N - 1u)] * (1.0f / 16000.0f);
            elp_l += 0.45f * (el - elp_l); elp_r += 0.45f * (er - elp_r);
            t = (hl + hr) * 0.5f + elp_r * 0.5f;
            ecl[ecw & (EC_N - 1u)] = (int16_t)(softc(t * 0.7f) * 1.42f * 16000.0f);
            ecr[ecw & (EC_N - 1u)] = (int16_t)(softc(elp_l * 0.7f) * 1.42f * 16000.0f);
            ecw++;
            wl1 = el * D.echo; wr1 = er * D.echo;
            ri = ((hl + hr) * 0.6f + (wl1 + wr1) * 0.4f) * 0.09f;
            hl = hr = 0.0f;
            for (c = 0; c < 4u; c++) {
                float *q = RV_CB[c], yy = q[rv_ci[c]], wv;
                rv_lp[c] += 0.55f * (yy - rv_lp[c]);
                wv = ri + rv_lp[c] * D.rev_fb;
                FLUSH(wv);
                q[rv_ci[c]] = wv;
                if (++rv_ci[c] >= RV_C[c]) rv_ci[c] = 0;
                acc += yy;
            }
            for (c = 0, t = acc; c < 2u; c++) {
                float *q = RV_AB[c], yy = q[rv_ai[c]];
                float wv = t + yy * 0.5f;
                FLUSH(wv);
                q[rv_ai[c]] = wv; if (++rv_ai[c] >= RV_A[c]) rv_ai[c] = 0;
                t = yy - t;
            }
            wl1 += t * D.rev * 1.5f;
            for (c = 2, t = acc; c < 4u; c++) {
                float *q = RV_AB[c], yy = q[rv_ai[c]];
                float wv = t + yy * 0.5f;
                FLUSH(wv);
                q[rv_ai[c]] = wv; if (++rv_ai[c] >= RV_A[c]) rv_ai[c] = 0;
                t = yy - t;
            }
            wr1 += t * D.rev * 1.5f;
        }
        wl += (wl1 - wl) * 0.45f; wr += (wr1 - wr) * 0.45f;
        l += wl; r += wr;
        /* the bass, dry and in the middle */
        b = bb[i] + gh_b;
        gh_l *= 0.9925f; gh_r *= 0.9925f; gh_b *= 0.9925f;
        if (D.bdrive > 1.05f) b = softc(b * D.bdrive) / (0.55f + 0.45f * D.bdrive);
        blp += 0.6f * (b - blp);
        l += blp * D.vba * 0.95f; r += blp * D.vba * 0.95f;
        /* the drums */
        if (drums_on > 0.0003f) {
            float dd, hp;
            z = vnoise(&dseed);
            dr.lp += 0.38f * (z - dr.lp);
            hp = z - dr.lp;
            dr.kph = wrap1(dr.kph + dr.kf * (1.0f / SR)); dr.kf += (47.0f - dr.kf) * 0.0019f;
            dd = lfo(dr.kph) * dr.kk * 0.62f; dr.kk *= 0.99983f;
            dr.sph = wrap1(dr.sph + 187.0f * (1.0f / SR));
            dd += lfo(dr.sph) * dr.snt * 0.24f + (z * 0.35f + hp * 0.65f) * dr.sn * 0.24f; dr.snt *= 0.9993f; dr.sn *= 0.99965f;
            dr.mph[0] = wrap1(dr.mph[0] + 0.1371f); dr.mph[1] = wrap1(dr.mph[1] + 0.1813f); dr.mph[2] = wrap1(dr.mph[2] + 0.2437f);
            m = (dr.mph[0] < 0.5f ? 1.0f : -1.0f) + (dr.mph[1] < 0.5f ? 1.0f : -1.0f) + (dr.mph[2] < 0.5f ? 1.0f : -1.0f);
            y = (hp * 0.8f + m * 0.10f) * dr.hh * 0.2f; dr.hh *= dr.hk;
            dr.tph = wrap1(dr.tph + dr.tf * (1.0f / SR)); dr.tf += (dr.tf1 - dr.tf) * 0.0008f;
            dd += lfo(dr.tph) * dr.tm * 0.45f; dr.tm *= 0.99979f;
            dr.rph = wrap1(dr.rph + 1720.0f * (1.0f / SR));
            dd += (lfo(dr.rph) * 0.22f + hp * 0.05f) * dr.rm; dr.rm *= 0.9984f;
            x = wrap1((float)(i + (sample_ctr & 63u)) * (1.0f / 64.0f) * dr.cph > 1.0f ? 0.5f : 0.0f);
            dd += (x > 0.0f ? 0.16f : -0.16f) * dr.clk; dr.clk *= 0.9975f;
            l += (dd + y * 0.8f) * D.vbe; r += (dd + y * 1.1f) * D.vbe;
        }
        /* the limiter */
        /*TAP*/
        l *= LIM_PRE; r *= LIM_PRE;
        z = fabsf_(l) > fabsf_(r) ? fabsf_(l) : fabsf_(r);
        if (z > peak) peak = z;
        x = la_l[la_w]; y = la_r[la_w];
        la_l[la_w] = l; la_r[la_w] = r;
        la_w = (la_w + 1u) & (LIM_LA - 1u);
        lim_g += lim_d;
        if (lim_d < 0.0f ? lim_g < lim_t : lim_g > lim_t) { lim_g = lim_t; lim_d = 0.0f; }
        z = lim_g * chvol;
        out[2u * i] += (int32_t)(clampf(x * z, -1.0f, 1.0f) * 30000.0f);
        out[2u * i + 1u] += (int32_t)(clampf(y * z, -1.0f, 1.0f) * 30000.0f);
    }
    if (peak >= lim_env) { lim_env = peak; lim_hold = 69u; }
    else if (lim_hold) lim_hold--;
    else lim_env += (peak - lim_env) * 0.0024f;
    lim_t = lim_env > LIM_TOP ? LIM_TOP / lim_env : 1.0f;
    z = (lim_t - lim_g) * (1.0f / (float)(LIM_LA - BLK));       /* there before the peak comes out */
    lim_d = z < 0.0f && lim_d < z ? lim_d : z;
    peak *= 1.0f / LIM_PRE;
    vis_peak = peak;
    if (dr.kk < 0.0003f) dr.kk = 0.0f;
    if (dr.sn < 0.0003f) dr.sn = 0.0f;
    if (dr.snt < 0.0003f) dr.snt = 0.0f;
    if (dr.hh < 0.0003f) dr.hh = 0.0f;
    if (dr.tm < 0.0003f) dr.tm = 0.0f;
    if (dr.rm < 0.0003f) dr.rm = 0.0f;
    if (dr.clk < 0.0003f) dr.clk = 0.0f;
    for (c = 0; c < 4u; c++) { FLUSH(ap_l[c]); FLUSH(ap_r[c]); FLUSH(rv_lp[c]); }
    FLUSH(ap_fl); FLUSH(ap_fr); FLUSH(fl_l); FLUSH(fl_r); FLUSH(elp_l); FLUSH(elp_r); FLUSH(wl); FLUSH(wr); FLUSH(wl1); FLUSH(wr1);
    FLUSH(gh_l); FLUSH(gh_r); FLUSH(gh_b); FLUSH(blp); FLUSH(lim_env); FLUSH(dr.lp);
}
static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
    if (rev_seen != rev_ctr) { rev_seen = rev_ctr; derive(); }
    events();
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK);
}

#include "screen.h"

/* ------------------------------------------------------------------------------------------------ the controls */
static void patch_from(patch_t *p, uint32_t i)
{
    const snd_t *s = &SND[i];
    uint32_t k;
    p->snd = (uint8_t)i; p->perf = s->perf; p->rate = s->rate; p->tone = 50; p->fx = 100;
    p->mot = s->mot; p->echo = s->echo; p->rev = s->rev;
    for (k = 0; k < 13u; k++) p->name[k] = s->name[k];
}
static void patch_fix(patch_t *p)
{
    if (p->snd >= N_SND) p->snd = 0;
    if (p->perf >= N_PERF) p->perf = 0;
    if (p->rate > 100u) p->rate = 100;
    if (p->tone > 100u) p->tone = 100;
    if (p->fx > 100u) p->fx = 100;
    if (p->mot > 100u) p->mot = 100;
    if (p->echo > 100u) p->echo = 100;
    if (p->rev > 100u) p->rev = 100;
    p->name[12] = 0;
}
static uint32_t dirty, t_save;
static void touched(void) { dirty = 1; t_save = H->ms(); rev_ctr++; }
static void show_name(void)
{
    static char s[28];
    char *p = put_s(s, "IBISCUS ");
    put_s(p, P.name);
    if (HB_HOST_HAS(H, sound_name)) H->sound_name(s);
}
static void load_preset(uint32_t i)
{
    set.preset = (uint8_t)i;
    if (i < N_SND) patch_from(&P, i);
    else P = bank.p[i - N_SND];
    push(EV_SOUND, 0, 0, 0);
    show_name();
    touched();
}
static uint32_t save_slot(void)                 /* SAVE from a factory sound: the first USER slot untouched, then in turn */
{
    uint32_t i;
    for (i = 0; i < N_USER; i++) if (!bank.has[i]) return i;
    i = set.next % N_USER;                      /* kept with the settings: a restart goes on from here */
    set.next = (uint8_t)((i + 1u) % N_USER);
    return i;
}
static void pads_clear(void);
static int32_t kacc[4];
static uint32_t slow(uint32_t k, int32_t arg, int32_t *step)    /* a list on a knob: one step every two clicks */
{
    kacc[k] += arg;
    *step = kacc[k] / 2;
    kacc[k] -= *step * 2;
    return *step != 0;
}
static void put8(uint8_t *v, int32_t x, int32_t lo, int32_t hi) { *v = (uint8_t)clampi(x, lo, hi); }
static void knob(uint32_t k, int32_t arg)
{
    int32_t s = 0;
    switch (page * 4u + k) {
    case 0: if (slow(k, arg, &s)) { put8(&P.perf, P.perf + s, 0, N_PERF - 1); touched(); push(EV_SOUND, 0, 0, 0); } return;
    case 1: put8(&P.fx, P.fx + arg * 2, 0, 100); break;
    case 2:
        if (!slow(k, arg, &s)) return;
        set.key = (uint8_t)((set.key + 48 + s) % 24);
        if (!set.keymode) { set.keymode = 1; say("KEY MODE ON"); }
        break;
    case 3: if (!slow(k, arg, &s)) return; put8(&set.bass, set.bass + s, 0, N_BASS); push(EV_BASS, 0, 0, 0); break;
    case 4: put8(&P.rate, P.rate + arg * 2, 0, 100); break;
    case 5: put8(&set.bpm, set.bpm + arg, 40, 240); break;
    case 6: if (!slow(k, arg, &s)) return; put8(&set.beat, set.beat + s, 0, N_BEAT - 1); set.bpm = BEAT[set.beat].bpm; break;
    case 7: if (!slow(k, arg, &s)) return; put8(&set.looplen, set.looplen + s, 0, 5); break;
    case 8: put8(&P.tone, P.tone + arg * 2, 0, 100); break;
    case 9: put8(&P.mot, P.mot + arg * 2, 0, 100); break;
    case 10: put8(&P.echo, P.echo + arg * 2, 0, 100); break;
    case 11: put8(&P.rev, P.rev + arg * 2, 0, 100); break;
    case 12: if (!slow(k, arg, &s)) return; put8(&set.style, set.style + s, 0, N_STYLE - 1); latch = 0; push(EV_CBTN, 0, 0, 0); break;
    case 13: if (!slow(k, arg, &s)) return; put8(&set.bmode, set.bmode + s, 0, N_BM - 1); push(EV_BASS, 0, 0, 0); break;
    case 14: if (!slow(k, arg, &s)) return; put8(&set.quant, set.quant + s, 0, 6); break;
    case 15: if (!slow(k, arg, &s)) return; put8(&set.open, set.open + s, 0, 1); push(EV_VOICE, 0, 0, 0); break;
    case 16: put8(&set.vch, set.vch + arg * 2, 0, 100); break;
    case 17: put8(&set.vba, set.vba + arg * 2, 0, 100); break;
    case 18: put8(&set.vbe, set.vbe + arg * 2, 0, 100); break;
    default: if (!slow(k, arg, &s)) return; set.nopads = s < 0; pads_clear(); break;
    }
    touched();
}
/* the chord buttons. Two types pressed together (within 90 ms) make a secret chord; one pressed later takes over */
static uint32_t held, order[4], t_type, combo;
static void cbtn(uint32_t b, uint32_t down, uint32_t vel)
{
    uint32_t bit = 1u << b, m, i, last = 0;
    if (drum_mode) { if (down) push(EV_DRUM, b, vel, 0); held = 0; return; }
    if (down) held |= bit; else held &= ~bit;
    if (set.style == ST_LATCH) {                /* a tap keeps it, another lets it go */
        if (!down) return;
        if (bit & 15u) latch = (latch & 0xF0u) | ((latch & 15u) == bit ? 0u : bit);
        else latch ^= bit;
        cbtn_vis = latch;
        push(EV_CBTN, latch, 0, 0);
        return;
    }
    if (b < 4u) {
        if (down) {
            uint32_t now = H->ms();
            combo = (held & 15u & ~bit) && now - t_type < 90u;
            t_type = now;
            order[b] = now | 1u;
        } else combo = 0;
    }
    m = held & 15u;
    if (m && !combo) {
        for (i = 0; i < 4u; i++) if (((m >> i) & 1u) && (!last || (int32_t)(order[i] - order[last - 1u]) >= 0)) last = i + 1u;
        m = 1u << (last - 1u);
    }
    cbtn_vis = held;
    push(EV_CBTN, m | (held & 0xF0u), 0, 0);
}
/* a chord button is held by the panel's button, by its pad (a low key) or by both: it is let go with the last of them */
#define N_PAD 7u
static const uint8_t PADB[N_PAD] = {0, 5, 1, 6, 2, 7, 3};       /* F3 F# G G# A A# B: DIM m7 MIN M7 MAJ 9 SUS */
static uint32_t by_btn, by_pad, pad_down;
static void chord_btn(uint32_t *src, uint32_t b, uint32_t down, uint32_t vel)
{
    uint32_t was = by_btn | by_pad, now;
    if (down) *src |= 1u << b; else *src &= ~(1u << b);
    now = by_btn | by_pad;
    if (now != was) cbtn(b, down, vel);
}
static void pads_clear(void)                    /* nothing held, nothing kept */
{
    held = latch = by_btn = by_pad = cbtn_vis = combo = 0;
    push(EV_CBTN, 0, 0, 0);
}
static const uint8_t CB[8] = {HB_BTN_ENV, HB_BTN_LFO, HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ARP, HB_BTN_SEQ, HB_BTN_PLAY, HB_BTN_REC};
static uint32_t t_oct[2], t_sv, scl_down, scl_used, sv_down;
static uint8_t key_held[27];
static void set_key(uint32_t note)
{
    set.key = (uint8_t)(note % 12u + ((held & (T_MIN | T_DIM)) ? 12u : 0u));
    set.keymode = 1; scl_used = 1;
    say("KEY SET");
    touched();
}
static void loop_save(void)
{
    if (lst == L_EMPTY || lst == L_COUNT || lst == L_REC || lst == L_DUB) { say("NO LOOP TO SAVE"); return; }
    push(EV_LPLAY, 0, 0, 0);                    /* it stops first: a save holds the sound for a moment */
    want_lsave = H->ms() | 1u;
}
static void ui(uint32_t ev, int32_t arg)
{
    uint32_t id = HB_EV_ID(ev), i, note, now = H->ms();
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN:
        if (id >= 27u) return;
        if (id < N_PAD && !set.nopads) {        /* before SCL: MIN's pad with SCL and a key is a minor key too */
            pad_down |= 1u << id;
            chord_btn(&by_pad, PADB[id], 1, arg ? (uint32_t)arg : 100u);
            return;
        }
        if (scl_down) { set_key(53u + id); return; }
        note = hb_key_note(H, 53u + id, id, arg ? (uint32_t)arg : 100u);
        key_held[id] = (uint8_t)note;
        if (note != HB_NO_NOTE) push(EV_ON, note, arg ? (uint32_t)arg : 100u, 0);
        return;
    case HB_EV_KEY_UP:
        if (id < N_PAD && ((pad_down >> id) & 1u)) {
            pad_down &= ~(1u << id);
            chord_btn(&by_pad, PADB[id], 0, 0);
            return;
        }
        if (id < 27u && key_held[id] != HB_NO_NOTE) {
            hb_key_note(H, 53u + id, id, 0);
            push(EV_OFF, key_held[id], 0, 0);
            key_held[id] = HB_NO_NOTE;
        }
        return;
    case HB_EV_BTN_DOWN: case HB_EV_BTN_UP: {
        uint32_t down = HB_EV_KIND(ev) == HB_EV_BTN_DOWN;
        for (i = 0; i < 8u; i++) if (CB[i] == id) { chord_btn(&by_btn, i, down, 110); return; }
        switch (id) {
        case HB_BTN_FX: if (down) { page = (page + 1u) % N_PAGE; } return;
        case HB_BTN_SCL_:
            if (down) { scl_down = 1; scl_used = 0; }
            else {
                scl_down = 0;
                if (!scl_used) { set.keymode ^= 1u; say(set.keymode ? "KEY MODE ON" : "KEY MODE OFF"); touched(); }
            }
            return;
        case HB_BTN_OCT_DOWN: case HB_BTN_OCT_UP:
            if (down) t_oct[id] = now | 1u;
            else if (t_oct[id]) {               /* let go before it counted as held */
                t_oct[id] = 0;
                if (id == HB_BTN_OCT_DOWN) push(EV_LOOP, 0, 0, 0);
                else { push(EV_BEAT, !beat_on, 0, 0); if (!beat_on) say(BEAT[set.beat].name); }
            }
            return;
        case HB_BTN_HOME: if (!down) push(EV_LPLAY, 0, 0, 0); return;
        case HB_BTN_SAVE:
            if (down) { sv_down = 1; t_sv = now | 1u; return; }
            if (!sv_down || !t_sv) { sv_down = 0; return; }
            sv_down = 0; t_sv = 0;
            i = set.preset >= N_SND ? set.preset - N_SND : save_slot();
            bank.p[i] = P; bank.has[i] = 1; bank.magic = BANK_MAGIC;
            if (H->bank_save(&bank, sizeof bank) == 0) {
                static char m[16];
                set.preset = (uint8_t)(N_SND + i);
                put_u(put_s(m, "SAVED IN U"), i + 1u);
                say(m);
                touched();
            }
            return;
        default: return;
        }
    }
    case HB_EV_ENC:
        switch (id) {
        case HB_ENC_PRESETS: load_preset((uint32_t)clampi((int32_t)set.preset + (arg > 0 ? 1 : -1), 0, N_PRE - 1)); return;
        case HB_ENC_ALGORITHM: put8(&set.win, set.win + arg, 36, 84); say_from("CHORDS FROM ", set.win); touched(); push(EV_VOICE, 0, 0, 0); return;
        case HB_ENC_SELECT: put8(&set.bwin, set.bwin + arg, 21, 52); say_from("BASS FROM ", set.bwin); touched(); return;
        default: if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) knob(id - HB_ENC_KNOB1, arg); return;
        }
    default: return;
    }
}
static void midi_note(uint32_t ch, uint32_t key, uint32_t vel)
{
    uint32_t i;
    if (ch == 9u) {
        if (vel) for (i = 0; i < N_DR; i++) if (GM[i] == key || (key == 40u && i == DR_SN) || (key == 35u && i == DR_KK)) { push(EV_DRUM, i, vel, 0); break; }
        return;
    }
    push(vel ? EV_ON : EV_OFF, key & 127u, vel, 0);
}
static void midi(uint32_t st_, uint32_t d1, uint32_t d2)
{
    switch (st_ & 0xF0u) {
    case 0x90: midi_note(st_ & 15u, d1, d2); break;
    case 0x80: midi_note(st_ & 15u, d1, 0); break;
    case 0xE0: bend = (float)((int32_t)(d1 | d2 << 7) - 8192) * (2.0f / 8192.0f); break;
    case 0xC0: if (d1 < N_PRE) load_preset(d1); break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (1.0f / 127.0f); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_PED, d2 >= 64u, 0, 0); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:                                  /* in the audio interrupt (HB_F_MIDI_RT) */
        if (st_ == 0xF8u) { clk_pend++; clk_seen = sample_ctr ? sample_ctr : 1u; }
        else if (st_ == 0xFAu) {
            clk_seen = sample_ctr ? sample_ctr : 1u;   /* the clock leads from here: no step of our own before its first tick */
            bt = ~0u; clk_first = 1; clk_pend = 0; beat_on = 1; if (lst == L_STOP || lst == L_PLAY) { lst = L_PLAY; lpos = ~0u; }
        }
        else if (st_ == 0xFBu) { clk_seen = sample_ctr ? sample_ctr : 1u; beat_on = 1; if (lst == L_STOP) lst = L_PLAY; }
        else if (st_ == 0xFCu) { beat_on = 0; if (lst == L_PLAY || lst == L_DUB) { lst = L_STOP; loop_off(); } }
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { midi_note(ch, key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }
static void key_play(uint32_t n, uint32_t vel) { push(vel ? EV_ON : EV_OFF, n, vel, 0); }

static void leds(void)
{
    static const uint8_t USED[] = {HB_BTN_FX, HB_BTN_SCL_, HB_BTN_HOME, HB_BTN_SAVE, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    uint32_t i, m = vis_mask, blink = (H->ms() / 200u) & 1u, sc = set.keymode ? scale_mask() : 0u;
    for (i = 0; i < 8u; i++) H->led(CB[i], (cbtn_vis >> i) & 1u ? 1u : 2u);
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = (b == HB_BTN_SCL_ && set.keymode) || (b == HB_BTN_OCT_UP && beat_on) ||
            (b == HB_BTN_OCT_DOWN && (lst == L_REC || ((lst == L_DUB || lst == L_COUNT) && blink))) ||
            (b == HB_BTN_HOME && (lst == L_PLAY || lst == L_DUB));
        H->led(b, on ? 1u : 2u);
    }
    /* the keys: held, lit; the chord's other notes glow, so the chord can be learnt; in KEY mode, at rest, the scale */
    for (i = 0; i < 27u; i++)
        if (i < N_PAD && !set.nopads) H->led(HB_LED_KEY(i), (cbtn_vis >> PADB[i]) & 1u ? 1u : 2u);
        else H->led(HB_LED_KEY(i), key_held[i] != HB_NO_NOTE ? 1u : (((m ? m : sc) >> ((53u + i) % 12u)) & 1u) ? 2u : 0u);
}
static void draw(uint32_t full)
{
    static uint32_t t_led;
    uint32_t now = H->ms(), i;
    hb_key0(H, 53);
    while (mor != mow) { i = mor & 127u; H->midi_send(moq[i].s, moq[i].a, moq[i].b); mor++; }
    if (t_oct[0] && (int32_t)(now - t_oct[0]) > 600) { t_oct[0] = 0; push(EV_UNDO, 0, 0, 0); say(lst == L_EMPTY ? "LOOP EMPTY" : "LAYER UNDONE"); }
    if (t_oct[1] && (int32_t)(now - t_oct[1]) > 600) {
        t_oct[1] = 0; drum_mode ^= 1u;
        pads_clear();
        say(drum_mode ? "DRUM PADS" : "CHORD PADS");
    }
    if (sv_down && t_sv && (int32_t)(now - t_sv) > 700) { t_sv = 0; loop_save(); }
    if (want_lsave && (int32_t)(now - want_lsave) > 400) {
        want_lsave = 0;
        lp.magic = LOOP_MAGIC;
        if (HB_HOST_HAS(H, bank_save_n) && lst == L_STOP && H->bank_save_n(1, &lp, 8u + lp.n * sizeof(lev_t)) == 0) say("LOOP SAVED");
        else say("NOT SAVED");
    }
    screen(full, now);
    if (now - t_led >= 40u) { t_led = now; leds(); }
    if (dirty && now - t_save > 2000u) { set.magic = SET_MAGIC; H->save(&set, sizeof set); dirty = 0; }
}

static int init(const hb_host_t *h)
{
    uint32_t i;
    H = h;
    hb_play_entry(H, key_play);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (i = 0; i <= NV; i++) vo[i].ev = NOEV;
    waves_init();
    screen_init();
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) { patch_from(&bank.p[i], i); bank.has[i] = 0; }
        bank.magic = BANK_MAGIC;
    }
    for (i = 0; i < N_USER; i++) { patch_fix(&bank.p[i]); bank.has[i] = bank.has[i] ? 1u : 0u; }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0; set.keymode = 0; set.key = 0; set.style = ST_FREE;
        set.bass = 1; set.bmode = BM_CHORD; set.bpm = 96; set.beat = 0;
        set.quant = 4; set.open = 0; set.looplen = 1; set.nopads = 0;
        set.win = 55; set.bwin = 33; set.vch = 80; set.vba = 75; set.vbe = 70;
        patch_from(&P, 0);
    }
    patch_fix(&P);
    if (set.preset >= N_PRE) set.preset = 0;
    set.keymode = set.keymode ? 1u : 0u; set.key %= 24u;
    if (set.style >= N_STYLE) set.style = ST_FREE;
    if (set.bass > N_BASS) set.bass = 1;
    if (set.bmode >= N_BM) set.bmode = 0;
    put8(&set.bpm, set.bpm, 40, 240);
    if (set.beat >= N_BEAT) set.beat = 0;
    if (set.quant > 6u) set.quant = 0;
    set.open = set.open ? 1u : 0u; set.nopads = set.nopads ? 1u : 0u;
    if (set.looplen > 5u) set.looplen = 1;
    put8(&set.win, set.win, 36, 84); put8(&set.bwin, set.bwin, 21, 52);
    put8(&set.vch, set.vch, 0, 100); put8(&set.vba, set.vba, 0, 100); put8(&set.vbe, set.vbe, 0, 100);
    /* the loop kept in flash waits, stopped, for HOME */
    if (HB_HOST_HAS(H, bank_save_n)) {
        int got = H->bank_load_n(1, &lp, sizeof lp);
        if (got >= 8 && lp.magic == LOOP_MAGIC && lp.n && lp.n <= NLE && (uint32_t)got >= 8u + lp.n * sizeof(lev_t) &&
            lp.len >= BAR && lp.len <= 32u * BAR && lp.len % BAR == 0u) {
            uint32_t top = 0;
            for (i = 0; i < lp.n; i++) {
                lev_t *e = &lp.e[i];
                e->kind = (uint8_t)((e->kind & 127u) % 3u); e->note &= 127u; e->vel &= 127u;
                if (e->t >= lp.len) e->t = 0;
                if (e->layer > top) top = e->layer;
            }
            llayer = top; lst = L_STOP;
        } else { lp.n = 0; lp.len = 0; lst = L_EMPTY; }
    }
    derive();
    rev_seen = rev_ctr;
    show_name();
    H->log("ibiscus: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0, 0); beat_on = 0; }

HB_DESC = {HB_ABI, "IBISCUS", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
