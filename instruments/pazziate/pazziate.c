/* SPDX-License-Identifier: GPL-3.0-only */
/* PAZZIATE PAZZIA, PAZZIATATA: a posteggia for fm1-dock, made for Emuwave.
 *
 * Neapolitan street musicians on the FM-1. Your right hand (from middle C up) plays the tune on the voice you pick:
 * the MANDOLINO (two strings a course, plucked; it goes into tremolo by itself on a long note, as a mandolinist
 * does), the CANTO (a voice: a glottal pulse through three vowel formants, from "o" to "a", sliding between notes),
 * the FISARMONICA (three reeds, the musette), the CLARINETTO (the feast's band, legato), the PIANINO (the barrel
 * piano: in octaves, hammering) or the VIOLINO. The band around you is four musicians, one a knob, each from out
 * (0) to wild (100): the CHITARRA (with the double bass; the brass in the MARCIA), the SECONDA (a second mandolin
 * that sings a third or a sixth under you and fills your rests), the TAMMORRA (with the castanets, the
 * triccheballacche, the putipu, the scetavajasse; the bass drum and cymbals in the MARCIA) and PAZZIA (the
 * acciaccature on your tune, the rolls, the madness). They follow the GIRO, the style's own chords (the canzone
 * has the major chord on the flat second, as the old songs do); your left hand under middle C only says the key. Or
 * play the chords yourself (ARP: A MANO).
 * FINALE ends the piece, ta-ta-ta-TA; PAZZIATA makes the band run away faster and faster into the finale.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          under C4: the key (GIRO) or the chord (A MANO); from C4 up: the tune
 *   KNOB1..4      CHITARRA, SECONDA, TAMMORRA, PAZZIA          ALGORITHM: TEMPO   SELECT: the STILE
 *   EDIT          the voice (MANDOLINO CANTO FISARMONICA CLARINETTO PIANINO VIOLINO)
 *   LFO           MINORE / MAGGIORE        FX  the place: STRADA, CORTILE, MARE, GRAMMOFONO
 *   ARP           GIRO / A MANO            ENV HOLD (A MANO: the chord stays)
 *   PLAY          the band plays or stops; REC: FINALE; SCL: PAZZIATA; SEQ: the next STILE
 *   PRESETS       fourteen scenes (two are songs: their own chords), then USER 1-4; SAVE: the scene into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 vibrato, CC 64 hold, CC 7 volume, PC the scene; start / stop and the clock.
 *
 * The screen: the syllables of the name fall onto majolica tiles on the tarantella's eighths, Paz-zia-te Paz-zia,
 * Paz-zia-ta-TA, the band strikes and the confetti fly; then the band plays four bars on the panel. The panel: the
 * gulf (a painting made with ChatGPT's image generator, pazziate_art.h), its windows glowing under the notes,
 * Vesuvius smoking on the tammorra; the chord that sounds, big; the giro's next bars; the four musicians.
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "pazziate_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define NV 8
#define BLK 16
#define PI 3.14159265f
#define SPLIT 60u                               /* middle C: under it the key or the chord, from it the tune */
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f                               /* in each feedback loop: never down into denormals */

/* ------------------------------------------------------------------------------------------------ the scene */
enum { V_MANDOLINO, V_CANTO, V_FISARMONICA, V_CLARINETTO, V_PIANINO, V_VIOLINO, N_VOCE };
#define PLUCKED(v) ((v) == V_MANDOLINO || (v) == V_PIANINO)
#define MONO(v) ((v) == V_CANTO || (v) == V_CLARINETTO)
enum { ST_TARANTELLA, ST_TAMMURRIATA, ST_CANZONE, ST_SERENATA, ST_VALZER, ST_MARCIA, ST_NEOMELODICO, N_STILE };
enum { AM_STRADA, AM_CORTILE, AM_MARE, AM_GRAMMOFONO, N_AMB };
enum { Q_MAJ, Q_MIN, Q_DOM7, Q_MIN6, Q_NAP, Q_DIM, N_Q };
typedef struct {
    uint8_t lead, chit, sec, tamm;
    uint8_t pazzia, tempo, stile, amb;
    uint8_t mano, minor, key, song;              /* song: 0 the style's giro, else a song's chords */
    char name[13];
} patch_t;
#define N_PRESETS 14
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* voice          chit sec tamm paz  bpm  stile           place          mano min key */
    {V_MANDOLINO,     70, 40, 75,  35,  132, ST_TARANTELLA,  AM_STRADA,     0, 1, 9,  0, "TARANTELLA"},
    {V_CANTO,         60, 55, 0,   15,  66,  ST_SERENATA,    AM_CORTILE,    0, 0, 5,  0, "SERENATA"},
    {V_CANTO,         0,  0,  100, 70,  112, ST_TAMMURRIATA, AM_STRADA,     0, 1, 2,  0, "TAMMURRIATA"},
    {V_VIOLINO,       55, 45, 30,  15,  76,  ST_CANZONE,     AM_GRAMMOFONO, 0, 1, 4,  0, "GRAMMOFONO"},
    {V_CLARINETTO,    75, 0,  85,  25,  116, ST_MARCIA,      AM_CORTILE,    0, 0, 10, 0, "BANDA"},
    {V_PIANINO,       35, 0,  25,  30,  150, ST_VALZER,      AM_STRADA,     0, 0, 0,  0, "PIANINO"},
    {V_CANTO,         70, 30, 80,  20,  92,  ST_NEOMELODICO, AM_MARE,       0, 1, 11, 0, "NEOMELODICO"},
    {V_MANDOLINO,     65, 75, 0,   25,  84,  ST_CANZONE,     AM_CORTILE,    0, 1, 9,  0, "POSTEGGIA"},
    {V_CLARINETTO,    85, 60, 100, 100, 144, ST_TARANTELLA,  AM_STRADA,     0, 1, 7,  0, "PULCINELLA"},
    {V_FISARMONICA,   55, 50, 30,  20,  132, ST_VALZER,      AM_MARE,       0, 0, 2,  0, "MARECHIARO"},
    {V_FISARMONICA,   70, 40, 90,  60,  138, ST_TARANTELLA,  AM_CORTILE,    0, 1, 4,  0, "SAN GENNARO"},
    {V_PIANINO,       60, 50, 90,  80,  126, ST_TAMMURRIATA, AM_CORTILE,    0, 0, 7,  0, "PIEDIGROTTA"},
    {V_CANTO,         65, 60, 0,   10,  72,  ST_CANZONE,     AM_MARE,       0, 0, 7,  1, "O' SOLE"},
    {V_CANTO,         80, 35, 15,  20,  100, ST_CANZONE,     AM_GRAMMOFONO, 0, 1, 2,  2, "'E CAFE'"},
};
/* the styles: the bar's steps, the steps a beat, the eighths' swing */
static const uint8_t ST_BAR[N_STILE] = {12, 16, 16, 12, 12, 16, 16};
static const uint8_t ST_SPB[N_STILE] = {3, 4, 4, 3, 4, 4, 4};
static const float ST_SWING[N_STILE] = {0.5f, 0.56f, 0.5f, 0.5f, 0.5f, 0.5f, 0.5f};
/* the giro: eight bars, a chord a bar (semitones over the key, the chord), in minor and in major */
typedef struct { int8_t d; uint8_t q; } gch_t;
static const gch_t GIRO[N_STILE][2][8] = {
    {{{0, Q_MAJ}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MAJ}, {5, Q_MAJ}, {0, Q_MAJ}, {7, Q_DOM7}, {0, Q_MAJ}},
     {{0, Q_MIN}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MIN}, {5, Q_MIN}, {0, Q_MIN}, {7, Q_DOM7}, {0, Q_MIN}}},
    {{{0, Q_MAJ}, {0, Q_MAJ}, {10, Q_MAJ}, {10, Q_MAJ}, {0, Q_MAJ}, {0, Q_MAJ}, {10, Q_MAJ}, {0, Q_MAJ}},
     {{0, Q_MIN}, {0, Q_MIN}, {10, Q_MAJ}, {10, Q_MAJ}, {0, Q_MIN}, {0, Q_MIN}, {10, Q_MAJ}, {0, Q_MIN}}},
    {{{0, Q_MAJ}, {0, Q_MAJ}, {5, Q_MAJ}, {5, Q_MIN}, {0, Q_MAJ}, {7, Q_DOM7}, {0, Q_MAJ}, {0, Q_MAJ}},
     {{0, Q_MIN}, {0, Q_MIN}, {5, Q_MIN}, {5, Q_MIN}, {1, Q_NAP}, {7, Q_DOM7}, {0, Q_MIN}, {0, Q_MIN}}},
    {{{0, Q_MAJ}, {9, Q_MIN}, {2, Q_MIN}, {7, Q_DOM7}, {0, Q_MAJ}, {5, Q_MAJ}, {7, Q_DOM7}, {0, Q_MAJ}},
     {{0, Q_MIN}, {5, Q_MIN}, {7, Q_DOM7}, {0, Q_MIN}, {8, Q_MAJ}, {5, Q_MIN}, {7, Q_DOM7}, {0, Q_MIN}}},
    {{{0, Q_MAJ}, {0, Q_MAJ}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MAJ}, {0, Q_MAJ}},
     {{0, Q_MIN}, {0, Q_MIN}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MIN}, {0, Q_MIN}}},
    {{{0, Q_MAJ}, {0, Q_MAJ}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MAJ}, {5, Q_MAJ}, {7, Q_DOM7}, {0, Q_MAJ}},
     {{0, Q_MIN}, {0, Q_MIN}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MIN}, {5, Q_MIN}, {7, Q_DOM7}, {0, Q_MIN}}},
    {{{0, Q_MAJ}, {7, Q_MAJ}, {9, Q_MIN}, {5, Q_MAJ}, {0, Q_MAJ}, {7, Q_MAJ}, {9, Q_MIN}, {5, Q_MAJ}},
     {{0, Q_MIN}, {8, Q_MAJ}, {3, Q_MAJ}, {10, Q_MAJ}, {0, Q_MIN}, {8, Q_MAJ}, {3, Q_MAJ}, {10, Q_MAJ}}},
};
/* the songs' giri: sixteen bars a chord a bar, over the key. O' SOLE: "O sole mio" (Di Capua, 1898), the verse
 * and the refrain; 'E CAFE': "'A tazza 'e cafe'", as Roberto Murolo sang it, in minor */
#define N_SONG 2
static const gch_t SONG[N_SONG][16] = {
    {{0, Q_MAJ}, {0, Q_MAJ}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MAJ}, {0, Q_DOM7},
     {5, Q_MAJ}, {5, Q_MAJ}, {0, Q_MAJ}, {0, Q_MAJ}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MAJ}, {0, Q_MAJ}},
    {{0, Q_MIN}, {0, Q_MIN}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {7, Q_DOM7}, {0, Q_MIN}, {0, Q_DOM7},
     {5, Q_MIN}, {5, Q_MIN}, {0, Q_MIN}, {0, Q_MIN}, {1, Q_NAP}, {7, Q_DOM7}, {0, Q_MIN}, {0, Q_MIN}},
};
/* each chord's notes over its root, as a bit mask */
static const uint16_t Q_TONES[N_Q] = {0x091u, 0x089u, 0x491u, 0x289u, 0x091u, 0x249u};
/* the bass of each style: a step's offset over the root (NO: none; T3: the third; RF: the root, or the fifth below
 * every other bar) and how long it rings, in tenths of a step */
#define NO 99
#define T3 40
#define RF 41
static const int8_t BL[N_STILE][16] = {
    {0, NO, NO, -5, NO, NO, 0, NO, NO, -5, NO, NO, NO, NO, NO, NO},
    {0, NO, NO, NO, NO, NO, 0, NO, -5, NO, NO, NO, NO, NO, 12, NO},
    {0, NO, NO, -5, 0, NO, T3, NO, 0, NO, NO, -5, 0, NO, -5, NO},
    {0, NO, NO, NO, NO, NO, -5, NO, NO, NO, NO, NO, NO, NO, NO, NO},
    {RF, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO, NO},
    {0, NO, NO, NO, NO, NO, NO, NO, -5, NO, NO, NO, NO, NO, NO, NO},
    {0, NO, NO, 0, NO, NO, 0, NO, NO, NO, 12, NO, 0, NO, 7, NO},
};
static const uint8_t BLG[N_STILE][16] = {
    {25, 0, 0, 25, 0, 0, 25, 0, 0, 25},
    {30, 0, 0, 0, 0, 0, 15, 0, 30, 0, 0, 0, 0, 0, 12},
    {25, 0, 0, 8, 18, 0, 18, 0, 25, 0, 0, 8, 18, 0, 18},
    {55, 0, 0, 0, 0, 0, 55},
    {35},
    {30, 0, 0, 0, 0, 0, 0, 0, 30},
    {26, 0, 0, 15, 0, 0, 18, 0, 0, 0, 15, 0, 18, 0, 15},
};
/* the accompaniment: what it plays on a step. 1 a strum down, 2 a soft one, 3 up (the top four strings), 4 the thumb
 * on the root, 5 on the fifth below, 12 the root or the fifth every other bar, 6 + k the string k alone */
enum { G_D = 1, G_DS, G_U, G_B, G_BA, G_S0, G_S1, G_S2, G_S3, G_S4, G_S5, G_BR };
static const uint8_t GP[N_STILE][16] = {
    {G_D, G_U, G_DS, G_D, G_U, G_DS, G_D, G_U, G_DS, G_D, G_U, G_DS},
    {G_D, 0, 0, G_U, G_DS, 0, G_U, 0, G_D, 0, 0, G_U, G_DS, 0, G_U, 0},
    {G_B, 0, 0, G_U, G_D, 0, G_DS, 0, G_BA, 0, 0, G_U, G_D, 0, G_DS, 0},
    {G_B, G_S3, G_S4, G_S5, G_S4, G_S3, G_BA, G_S3, G_S4, G_S5, G_S4, G_S3},
    {G_BR, 0, 0, 0, G_DS, 0, 0, 0, G_DS, 0, 0, 0},
    {0, 0, 0, 0, G_D, 0, 0, 0, 0, 0, 0, 0, G_D, 0, 0, 0},
    {G_D, 0, 0, 0, G_D, 0, G_U, 0, 0, 0, G_U, 0, G_D, 0, G_U, 0},
};
/* the accompaniment played little: the thumb on the beat, a soft chord after it (12/8, 3/4, 4/4) */
static const uint8_t GSIMPLE[3][16] = {
    {G_B, 0, 0, G_DS, 0, 0, G_BA, 0, 0, G_DS, 0, 0},
    {G_BR, 0, 0, 0, G_DS, 0, 0, 0, G_DS, 0, 0, 0},
    {G_B, 0, 0, 0, G_DS, 0, 0, 0, G_BA, 0, 0, 0, G_DS, 0, 0, 0},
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
static uint32_t seed = 18800610u;
FI float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
static uint32_t useed = 1880u;                  /* the screen's own, apart from the sound's */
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
FI uint32_t hash32(uint32_t h) { h ^= h >> 16; h *= 0x7FEB352Du; h ^= h >> 15; h *= 0x846CA68Bu; h ^= h >> 16; return h; }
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
#define KS_GTR (NV * 2)                         /* the lines: the voices' two each, the guitar's six, the seconda's */
#define KS_SEC (KS_GTR + 6)                     /* two, the double bass's one */
#define KS_BASS (KS_SEC + 2)
#define N_KS (KS_BASS + 1)
static float ksb[N_KS][KS_N];
typedef struct { float d, g, s, y1, exa, exk, exl, exl2; uint32_t w, exn, exwait; } ks_t;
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
static void ks_tune(ks_t *k, float hz, float s, float t60) { k->s = s; k->d = ks_d(hz, s); ks_decay(k, hz, t60); }
static void ks_pluck(ks_t *k, float *b, float amp, float bright, uint32_t wait, float damp, uint32_t fresh)
{
    uint32_t i, n = (uint32_t)k->d + 3u;
    if (fresh || damp < 1.0f) {                 /* the period behind the pen, in its one or two straight runs */
        uint32_t at = (k->w - n) & KS_M, len = n + 1u, run_ = KS_N - at < len ? KS_N - at : len;
        const float m = fresh ? 0.0f : damp;
        for (;;) {
            float *restrict q = b + at;
            if (fresh) for (i = 0; i < run_; i++) q[i] = 0.0f;
            else for (i = 0; i < run_; i++) q[i] *= m;
            len -= run_;
            if (!len) break;
            at = 0; run_ = len;
        }
    }
    k->exn = (uint32_t)k->d;
    if (k->exn < 8u) k->exn = 8u;
    k->exwait = wait;
    k->exk = clampf(bright, 0.05f, 1.0f);
    k->exa = amp * 1.6f / (0.2f + 0.8f * k->exk);
}
/* a string through n samples into o, its state in registers: what it read last is the next sample's older neighbour */
static void ks_block(ks_t *restrict k, float *restrict b, float *restrict o, uint32_t n, uint32_t *restrict sd)
{
    const uint32_t di = (uint32_t)k->d;
    const float f = k->d - (float)di, g = k->g, s = k->s;
    uint32_t w = k->w, i = 0;
    float last = k->y1, y1 = b[(w - di - 1u) & KS_M];
    if (k->exn) {                               /* the pluck's noise, going in */
        const float exk = k->exk, exa = k->exa;
        uint32_t exn = k->exn, wait = k->exwait, r = *sd;
        float l1 = k->exl, l2 = k->exl2;
        for (; i < n && exn; i++) {
            float y0 = b[(w - di) & KS_M], y = y0 + f * (y1 - y0), z = g * (y + s * (last - y)), e = 0.0f;
            y1 = y0;
            last = y;
            if (wait) wait--;
            else {
                r = r * 1664525u + 1013904223u;
                l1 += exk * ((float)(int32_t)r * (1.0f / 2147483648.0f) - l1);
                l2 += 0.03f * (l1 - l2);
                e = (l1 - l2) * exa;
                exn--;
            }
            z += e;
            b[w & KS_M] = z;
            w++;
            o[i] = z;
        }
        k->exn = exn; k->exwait = wait; k->exl = l1; k->exl2 = l2; *sd = r;
    }
    for (; i < n; i++) {
        float y0 = b[(w - di) & KS_M], y = y0 + f * (y1 - y0), z = g * (y + s * (last - y));
        y1 = y0;
        last = y;
        b[w & KS_M] = z;
        w++;
        o[i] = z;
    }
    k->w = w; k->y1 = last;
}

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
typedef struct {
    float ph, ph2, ph3, inc, idt, vramp, amp, vel, tph, lev, hz, held;
    uint8_t stage, key, stroke, pad;            /* stage 1 attack, 3 held, 4 released */
    uint32_t age;
    ks_t a, b;
} voice_t;
static voice_t vo[NV];
static uint32_t age_ctr;

static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    float ka, kr, s_ks, t_ks, t_rel, bright, det, cut, trem, vib, rv, rv_fb, echo, fb, step_inc, chit, sec, tamm, pz,
          bass_g, giri, gk, slap, swm[2];
    uint32_t lead, stile, barlen, spb, meter, ec_len, mano, minor, key, song, glen;
} D;

/* the event queue: the main loop writes, render reads */
enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_PAZZ, EV_FINALE, EV_SYL, EV_INTRO };
enum { DRM_KICK, DRM_CLAP, DRM_SNARE, DRM_HAT, DRM_OHAT, DRM_DUM, DRM_SLAP, DRM_JINGLE, DRM_NACCH, DRM_TRICC,
       DRM_PUTIPU, DRM_SCETA, DRM_CASSA, DRM_PIATTI };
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

static uint8_t held[128], n_held, route_of[128];
static uint32_t phys[4], n_phys, hold, latch, ped;          /* hold: REC's latch or the sustain pedal */
static volatile uint32_t run, step, bar, giro_i;
static float step_ph, tmul = 1.0f;
static uint32_t clk_cnt, clk_seen, pending_steps, sample_ctr, intro_seq, intro_prev, intro_done;
/* the chord that sounds: its root (0..11), its kind; the giro's next */
static volatile uint32_t cur_root = 9, cur_q = Q_MIN, chord_on;
/* FINALE: 1 armed (the dominant next bar), 2 the dominant, 3 the strokes; PAZZIATA: the bars it has run */
static volatile uint32_t fin, acc_on;
static uint32_t acc_steps;
/* the tune: an acciaccatura waiting for its note; the mono voices' keys */
static struct { uint32_t note, vel, wait, grace; } pend;
static uint8_t mono_st[8], n_mono;
static float m_cur = 69.0f, m_tgt = 69.0f;
static uint32_t last_lead;                      /* when the tune last played (samples) */
static float f1, f2, f3, f4;
static float fm1[3], fm2[3];                    /* the voice's formants */
static float bend, wheel, chvol = 1.0f, vib_ph, dc_x[4], dc_y[4], m_vow;
/* the echo, at half rate in 16 bits */
#define EC_N 16384u
static int16_t ec_l[EC_N], ec_r[EC_N];
static uint32_t ec_w;
static float ec_ol, ec_or, ec_sl, ec_sr;
static float rv_c0[1557], rv_c1[1617], rv_c2[1491], rv_c3[1422], rv_a0[556], rv_a1[441], rv_a2[579], rv_a3[464];
static float *const RV_CB[4] = {rv_c0, rv_c1, rv_c2, rv_c3};
static float *const RV_AB[4] = {rv_a0, rv_a1, rv_a2, rv_a3};
static const uint16_t RV_C[4] = {1557, 1617, 1491, 1422}, RV_A[4] = {556, 441, 579, 464};
static uint32_t rv_ci[4], rv_ai[4], half;
static float rv_lp[4], rv_acc, rv_ol, rv_or, rv_sl, rv_sr, ec_acc;
/* the bass: the double bass plucked (a string), or the tuba and the synth's (a saw and a square, filtered) */
static struct { float ph, ph2, inc, amp, env, fe, acc, lp, bp; uint32_t gate, on; } bv;
static ks_t bks;
static float b_hz;
/* the guitar's six strings, the seconda's two, the brass section's three */
static ks_t gs[6];
static int32_t gnote[6], g_root = 45, g_alt = 40;
static float g_hz[6];
static struct { ks_t a, b; float hz, tph, held; uint32_t note, src, on, stroke; } sc;
static struct { float ph, inc, env; } ot[3];
static float ot_lp, ot_g;
/* the percussion */
static float k_ph, k_pe, k_amp, k_click, k_g, k_lo;
static float c_lp, c_bp, c_g, c_amp;
static uint32_t c_n;
static float s_p1, s_tone, s_nz, s_lp, s_bp, s_g;
static float h_amp, h_k, h_lp, h_g;
static float tm_ph, tm_pe, tm_amp, tm_n, tm_nl, tm_g;
static float ts_p, ts_tone, ts_nz, ts_lp, ts_bp, ts_g;
static reso_t jg[4];
static float jg_env, jg_k, jg_g, jg_lp;
static reso_t cn[2];
static float cn_g;
static uint32_t cn_left, cn_next;
static reso_t tb[2];
static float tb_x, tb_amp, tb_g;
static float pp_ph, pp_hz, pp_tgt, pp_env, pp_att, pp_g, pp_lp, pp_bp, pp_lp2;
static float sc_env, sc_ph, sc_lp, sc_bp, sc_g;
static reso_t pt[3];                            /* the cymbals' clash: three bright modes and noise */
static float pt_env, pt_g, pt_lp;
static float vn_c, vn_h, gr_l, gr_r, gr_hl, gr_hr;

static volatile float vis_amp[NV], vis_peak, vis_beat, vis_magic, vis_gl, vis_mus[4], vis_ta;
static volatile uint8_t vis_note[NV];
static volatile uint32_t vis_step, vis_kicks, vis_tick;

/* ------------------------------------------------------------------------------------------------ derived */
static void derive(void)
{
    const patch_t *p = &P;
    float sw;
    uint32_t bpm = p->tempo < 40u ? 40u : p->tempo;
    D.lead = p->lead < N_VOCE ? p->lead : 0;
    D.stile = p->stile < N_STILE ? p->stile : 0;
    D.mano = p->mano ? 1u : 0u;
    D.minor = p->minor ? 1u : 0u;
    D.key = p->key % 12u;
    D.song = p->song <= N_SONG ? p->song : 0u;
    D.glen = D.song ? 16u : 8u;
    D.barlen = ST_BAR[D.stile];
    D.spb = ST_SPB[D.stile];
    D.meter = D.spb == 3u ? 0u : D.barlen == 12u ? 1u : 2u;
    sw = ST_SWING[D.stile];
    D.swm[0] = 0.5f / sw;
    D.swm[1] = 0.5f / (1.0f - sw);
    D.ka = k_of_s(D.lead == V_VIOLINO ? 0.06f : D.lead == V_FISARMONICA ? 0.015f : 0.01f);
    D.kr = k_of_s(D.lead == V_VIOLINO ? 0.25f : 0.09f);
    switch (D.lead) {                            /* the strings: the loss, how long they ring, the courses apart */
    case V_MANDOLINO: D.s_ks = 0.16f; D.t_ks = 1.3f; D.det = 0.004f; D.bright = 0.75f; break;
    default: D.s_ks = 0.06f; D.t_ks = 2.0f; D.det = 0.011f; D.bright = 0.9f; break;     /* the pianino, out of tune */
    }
    if (D.lead == V_FISARMONICA) D.det = 0.012f;
    if (D.lead == V_VIOLINO) D.det = 0.003f;
    D.cut = D.lead == V_CLARINETTO ? 84.0f : D.lead == V_FISARMONICA ? 100.0f : 96.0f;
    D.t_rel = 0.12f;
    D.trem = (float)bpm * (D.spb == 3u ? 6.0f : 6.0f) / 60.0f;   /* the mandolin's tremolo: six strokes a beat */
    D.trem = clampf(D.trem, 6.0f, 15.0f);
    D.vib = D.lead == V_CANTO ? 0.45f : D.lead == V_VIOLINO ? 0.35f : D.lead == V_CLARINETTO ? 0.08f : 0.12f;
    switch (p->amb < N_AMB ? p->amb : 0) {
    case AM_STRADA: D.rv = 0.12f; D.rv_fb = 0.78f; D.echo = 0.22f; D.fb = 0.15f; D.giri = 0.0f; D.slap = 1.0f; break;
    case AM_CORTILE: D.rv = 0.5f; D.rv_fb = 0.86f; D.echo = 0.1f; D.fb = 0.3f; D.giri = 0.0f; D.slap = 0.0f; break;
    case AM_MARE: D.rv = 0.85f; D.rv_fb = 0.93f; D.echo = 0.35f; D.fb = 0.5f; D.giri = 0.0f; D.slap = 0.0f; break;
    default: D.rv = 0.3f; D.rv_fb = 0.82f; D.echo = 0.0f; D.fb = 0.2f; D.giri = 0.8f; D.slap = 0.0f; break;
    }
    D.gk = 1.0f - D.giri * 0.82f;
    D.step_inc = (float)bpm * (float)D.spb / 60.0f / SR;
    D.chit = (float)p->chit * 0.01f;
    D.sec = (float)p->sec * 0.01f;
    D.tamm = (float)p->tamm * 0.01f;
    D.pz = (float)p->pazzia * 0.01f;
    D.bass_g = D.chit > 0.0f ? 0.35f + 0.4f * clampf(D.chit * 1.6f, 0.0f, 1.0f) : 0.0f;
    if (D.slap > 0.0f) D.ec_len = (uint32_t)(0.085f * SR * 0.5f);              /* the street's walls: a slap */
    else D.ec_len = (uint32_t)(60.0f / (float)bpm * (D.spb == 3u ? 0.6667f : 0.75f) * SR * 0.5f);
    if (D.ec_len > EC_N - 4u) D.ec_len = EC_N - 4u;
}
FI uint32_t tier(float v) { return v <= 0.0f ? 0u : v < 0.35f ? 1u : v < 0.78f ? 2u : 3u; }
FI uint32_t chance(uint32_t s, uint32_t salt, float p) { return (float)(hash32(bar * 977u + s * 131u + salt + sample_ctr) & 1023u) < p * 1024.0f; }
FI float pz_now(void) { return acc_on ? 1.0f : D.pz; }

/* ------------------------------------------------------------------------------------------------ the chord */
static uint16_t cur_tones(void) { return Q_TONES[cur_q < N_Q ? cur_q : 0]; }
FI uint32_t is_minor(void) { return cur_q == Q_MIN || cur_q == Q_MIN6 || cur_q == Q_DIM; }
static const gch_t *giro_at(uint32_t i)        /* bar i of the giro: the song's, or the style's */
{
    return D.song ? &SONG[D.song - 1u][i & 15u] : &GIRO[D.stile][D.minor][i & 7u];
}
static void giro_chord(uint32_t i)
{
    const gch_t *g = giro_at(i);
    cur_root = pc12((int32_t)D.key + g->d);
    cur_q = g->q;
    chord_on = 1;
}
/* A MANO: the chord the left hand holds. One key: major or minor as the scene; more: what the keys say */
static void hand_chord(void)
{
    uint32_t i, m = 0;
    if (!n_held) { chord_on = 0; return; }
    for (i = 0; i < n_held; i++) m |= 1u << pc12(held[i] - held[0]);
    cur_root = pc12(held[0]);
    if (n_held == 1u) cur_q = D.minor ? Q_MIN : Q_MAJ;
    else if (m & 0x40u && m & 0x08u) cur_q = Q_DIM;
    else if (m & 0x08u && !(m & 0x10u)) cur_q = m & 0x200u ? Q_MIN6 : Q_MIN;
    else if (m & 0x400u) cur_q = Q_DOM7;
    else cur_q = Q_MAJ;
    chord_on = 1;
}
/* the voice under the tune: the highest note of the chord at least a minor third below it */
static int32_t harmony(int32_t m)
{
    int32_t n;
    uint16_t t = cur_tones();
    for (n = m - 3; n > m - 10; n--) if (t >> pc12(n - (int32_t)cur_root) & 1u) return n;
    return m - 12;
}

/* ------------------------------------------------------------------------------------------------ the voices */
FI float t60_of(uint32_t note) { return D.t_ks * clampf(fexp2((69.0f - (float)note) * (1.0f / 24.0f)), 0.35f, 2.2f); }
static void v_start(voice_t *v, uint32_t note, uint32_t vel)
{
    uint32_t fresh = v->key != note || !v->stage;
    v->key = (uint8_t)note;
    v->vel = 0.35f + 0.65f * (float)vel * (1.0f / 127.0f);
    v->age = ++age_ctr;
    v->vramp = 0.0f;
    v->tph = 0.0f;
    v->held = 0.0f;
    v->stroke = 0;
    v->hz = note_hz((float)note + bend);
    if (PLUCKED(D.lead)) {
        float t = t60_of(note), b = D.bright * (0.6f + 0.4f * v->vel);
        ks_tune(&v->a, v->hz, D.s_ks, t);
        ks_tune(&v->b, v->hz * (1.0f + D.det), D.s_ks, t * 0.9f);
        ks_pluck(&v->a, ksb[(v - vo) * 2], v->vel, b, 0, 0.3f, fresh);
        ks_pluck(&v->b, ksb[(v - vo) * 2 + 1], v->vel * 0.9f, b, D.lead == V_MANDOLINO ? 40u : 8u, 0.3f, fresh);
        v->stage = 3;
        v->lev = 1.0f;
        v->amp = 1.0f;
    } else {
        v->stage = 1;
        if (!v->amp) v->ph = v->ph2 = v->ph3 = 0.0f;
    }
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
    for (i = 0; i < NV; i++)
        if (vo[i].key == note && vo[i].stage && vo[i].stage != 4u) {
            vo[i].stage = 4;
            if (PLUCKED(D.lead)) { ks_decay(&vo[i].a, vo[i].hz, D.t_rel); ks_decay(&vo[i].b, vo[i].hz, D.t_rel); }
        }
}
/* the voices that sing one note at a time: the canto and the clarinet slide from one to the next */
static void mono_on(uint32_t n, uint32_t vel)
{
    voice_t *v = &vo[0];
    uint32_t i;
    for (i = 0; i < n_mono; i++) if (mono_st[i] == n) break;
    if (i == n_mono && n_mono < 8u) mono_st[n_mono++] = (uint8_t)n;
    m_tgt = (float)n;
    v->key = (uint8_t)n;
    if (!v->stage || v->stage == 4u) {
        if (!v->stage || v->amp < 0.05f) { m_cur = (float)n - (D.lead == V_CANTO ? 0.7f : 0.0f); m_vow = 0.0f; }
        v->stage = 1;
        v->vel = 0.35f + 0.65f * (float)vel * (1.0f / 127.0f);
        v->vramp = 0.0f;
        v->held = 0.0f;
    }
}
static void mono_off(uint32_t n)
{
    uint32_t i, j;
    for (i = 0; i < n_mono; i++)
        if (mono_st[i] == n) {
            for (j = i; j + 1u < n_mono; j++) mono_st[j] = mono_st[j + 1u];
            n_mono--;
            break;
        }
    if (n_mono) { m_tgt = (float)mono_st[n_mono - 1u]; vo[0].key = mono_st[n_mono - 1u]; }
    else if (vo[0].stage) vo[0].stage = 4;
}
static void note_on(uint32_t n, uint32_t vel)
{
    if (MONO(D.lead)) mono_on(n, vel);
    else {
        trig(n, vel);
        if (D.lead == V_PIANINO && n + 12u < 108u) trig(n + 12u, vel * 3u / 4u);   /* the barrel piano: in octaves */
    }
}
static void note_off(uint32_t n)
{
    if (MONO(D.lead)) mono_off(n);
    else {
        untrig(n);
        if (D.lead == V_PIANINO) untrig(n + 12u);
    }
}
/* the seconda: a second mandolin, one note at a time */
static void sec_play(int32_t n, float vel, uint32_t src)
{
    uint32_t fresh;
    float t;
    if (n < 40 || n > 100) return;
    sc.hz = note_hz((float)n + bend);
    fresh = sc.note != (uint32_t)n || !sc.on;
    t = 1.3f * clampf(fexp2((69.0f - (float)n) * (1.0f / 24.0f)), 0.35f, 2.2f);
    ks_tune(&sc.a, sc.hz, 0.18f, t);
    ks_tune(&sc.b, sc.hz * 1.004f, 0.18f, t * 0.9f);
    ks_pluck(&sc.a, ksb[KS_SEC], vel, 0.7f, 0, 0.3f, fresh);
    ks_pluck(&sc.b, ksb[KS_SEC + 1], vel * 0.9f, 0.7f, 35u, 0.3f, fresh);
    sc.note = (uint32_t)n;
    sc.src = src;
    sc.on = 1;
    sc.tph = 0.0f;
    sc.held = 0.0f;
    vis_mus[1] = 1.0f;
}
static void sec_release(void)
{
    if (!sc.on) return;
    sc.on = 0;
    ks_decay(&sc.a, sc.hz, 0.15f);
    ks_decay(&sc.b, sc.hz, 0.15f);
}
/* the tune: the note, its acciaccatura first now and then (PAZZIA), the seconda under it */
static void lead_on(uint32_t n, uint32_t vel)
{
    float pz = pz_now();
    last_lead = sample_ctr;
    if (pend.wait) { note_off(pend.grace); note_on(pend.note, pend.vel); pend.wait = 0; }
    if (pz > 0.05f && (float)(hash32(sample_ctr + n) & 1023u) < pz * 600.0f) {
        uint32_t up = hash32(n * 7u + sample_ctr) & 1u, g = up ? n + ((cur_tones() >> pc12((int32_t)n + 2 - (int32_t)cur_root) & 1u) ? 2u : 1u) : n - 1u;
        if (D.lead == V_PIANINO || D.lead == V_MANDOLINO) g = up ? n + 2u : n - 1u;
        note_on(g, vel * 3u / 4u);
        pend.note = n; pend.vel = vel; pend.grace = g; pend.wait = 1600u + (hash32(n) & 511u);
        vis_mus[3] = 1.0f;
    } else note_on(n, vel);
    if (D.sec > 0.0f) sec_play(harmony((int32_t)n), (0.45f + 0.35f * D.sec) * (float)vel * (1.0f / 127.0f), n);
}
static void lead_off(uint32_t n)
{
    if (pend.wait && pend.note == n) { note_off(pend.grace); pend.wait = 0; }
    else note_off(n);
    if (sc.on && sc.src == n) sec_release();
}
static void all_voices_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) untrig(vo[i].key);
    n_mono = 0;
    if (vo[0].stage) vo[0].stage = 4;
    pend.wait = 0;
    sec_release();
}

/* ------------------------------------------------------------------------------------------------ the percussion */
static void hit(uint32_t which, uint32_t arg, float g)
{
    static const float JG_TAU[3] = {0.05f, 0.1f, 0.45f};
    vis_mus[2] = vis_mus[2] > g ? vis_mus[2] : g;
    switch (which) {
    case DRM_KICK: k_ph = 0.0f; k_pe = 1.0f; k_amp = 1.0f; k_click = 1.0f; k_g = g; k_lo = 0.0f; vis_beat = 1.0f; vis_kicks++; break;
    case DRM_CASSA: k_ph = 0.0f; k_pe = 0.6f; k_amp = 1.0f; k_click = 0.4f; k_g = g; k_lo = 1.0f; vis_beat = 1.0f; vis_kicks++; break;
    case DRM_CLAP: c_n = 0; c_amp = 1.0f; c_g = g; break;
    case DRM_SNARE: s_tone = 1.0f; s_nz = 1.0f; s_g = g; break;
    case DRM_HAT: h_amp = 0.6f; h_k = k_of_s(0.025f); h_g = g; break;
    case DRM_OHAT: h_amp = 0.6f; h_k = k_of_s(0.2f); h_g = g; break;
    case DRM_DUM: tm_ph = 0.0f; tm_pe = 1.0f; tm_amp = 1.0f; tm_n = 1.0f; tm_g = g; vis_beat = 1.0f; vis_kicks++; break;
    case DRM_SLAP: ts_tone = 1.0f; ts_nz = 1.0f; ts_g = g; if (vis_beat < 0.5f) vis_beat = 0.5f; break;
    case DRM_JINGLE: jg_env = 1.0f; jg_k = 1.0f - k_of_s(JG_TAU[arg < 3u ? arg : 0]); jg_g = g; break;
    case DRM_NACCH: cn_left = arg ? arg : 1u; cn_next = 0; cn_g = g; break;
    case DRM_TRICC: tb_x = 1.0f; tb_amp = 1.0f; tb_g = g; jg_env = jg_env > 0.6f ? jg_env : 0.6f; jg_k = 1.0f - k_of_s(0.06f);
                    if (jg_g < g * 0.5f) jg_g = g * 0.5f; break;
    case DRM_PUTIPU: pp_hz = arg ? 96.0f : 56.0f; pp_tgt = arg ? 58.0f : 92.0f; pp_env = 1.0f; pp_att = 0.0f; pp_g = g; break;
    case DRM_SCETA: sc_env = 1.0f; sc_ph = 0.0f; sc_g = g; break;
    case DRM_PIATTI: pt_env = 1.0f; pt_g = g; pt[0].y1 += 1.0f; pt[1].y1 -= 0.8f; pt[2].y1 += 0.6f; break;
    default: break;
    }
}
static void drums_step(uint32_t s)
{
    uint32_t fill = (bar & 3u) == 3u, sub, lv = tier(D.tamm);
    float g = 0.45f + 0.55f * clampf(D.tamm * 1.5f, 0.0f, 1.0f), pz = pz_now(), x = lv >= 3u ? 1.0f : 0.4f;
    if (!lv) return;
    if (lv == 1u) {                             /* played little: the beat, and its jingles */
        uint32_t half_ = D.barlen / 2u;
        if (s == 0u || s == half_) hit(D.stile == ST_MARCIA ? DRM_CASSA : D.stile == ST_NEOMELODICO ? DRM_KICK : DRM_DUM, 0, g * 0.8f);
        if (s % D.spb == 0u) hit(DRM_JINGLE, 0, g * 0.3f);
        return;
    }
    switch (D.stile) {
    case ST_TARANTELLA:
        sub = s % 3u;
        if (s == 0u || s == 6u) hit(DRM_DUM, 0, g);
        if (s == 3u || s == 9u) hit(DRM_SLAP, 0, g * 0.8f);
        hit(DRM_JINGLE, sub ? 0u : 1u, g * (sub ? 0.32f : 0.7f));
        if (sub) hit(DRM_NACCH, 1, g * (sub == 2u ? 0.55f : 0.38f));
        if ((s == 3u || s == 9u) && chance(s, 3, x * 0.8f)) hit(DRM_TRICC, 0, g * 0.5f);
        if ((s == 2u || s == 8u) && chance(s, 1, x * pz * 0.8f)) hit(DRM_PUTIPU, s == 8u, g * 0.9f);
        if (fill && s == 9u) { hit(DRM_JINGLE, 2, g * 0.9f); if (chance(s, 4, x)) hit(DRM_NACCH, 4, g * 0.6f); }
        if (s == 5u && chance(s, 2, x * pz * 0.6f)) hit(DRM_SCETA, 0, g * 0.6f);
        break;
    case ST_TAMMURRIATA:
        if (s == 0u || s == 8u) hit(DRM_DUM, 0, g);
        if (s == 3u || s == 6u || s == 11u || s == 14u) hit(DRM_SLAP, 0, g * 0.72f);
        if (s == 4u || s == 12u) hit(DRM_JINGLE, 2, g * 0.75f);
        else if (!(s & 1u)) hit(DRM_JINGLE, 0, g * 0.32f);
        if (!(s & 1u) && (s & 3u)) hit(DRM_NACCH, s == 14u ? 3u : 1u, g * 0.5f);
        if ((s == 4u || s == 12u) && chance(s, 1, 0.15f + x * pz)) hit(DRM_PUTIPU, s == 12u, g * 0.9f);
        if ((s == 6u || s == 14u) && chance(s, 5, x * pz)) hit(DRM_SCETA, 0, g * 0.55f);
        if ((s == 2u || s == 10u) && lv >= 3u) hit(DRM_TRICC, 0, g * 0.5f);
        break;
    case ST_CANZONE:
        if (s == 0u || s == 8u) hit(DRM_DUM, 0, g * 0.5f);
        sub = s & 7u;
        if (sub == 0u || sub == 3u || sub == 4u || sub == 6u) hit(DRM_NACCH, 1, g * (sub ? 0.38f : 0.55f));
        if (s == 4u || s == 12u) { hit(DRM_SLAP, 0, g * 0.4f); hit(DRM_JINGLE, 0, g * 0.35f); }
        if ((s == 6u || s == 14u) && chance(s, 3, x * 0.7f)) hit(DRM_TRICC, 0, g * 0.4f);
        if (fill && s == 12u) hit(DRM_JINGLE, 2, g * 0.6f);
        break;
    case ST_SERENATA:
        if (s == 0u) { hit(DRM_DUM, 0, g * 0.35f); hit(DRM_JINGLE, 2, g * 0.35f); }
        if (s == 6u) hit(DRM_NACCH, 1, g * 0.28f);
        if (fill && s == 9u && chance(s, 1, x)) hit(DRM_NACCH, 3, g * 0.3f);
        break;
    case ST_VALZER:
        if (s == 0u) hit(DRM_DUM, 0, g * 0.7f);
        if (s == 4u || s == 8u) { hit(DRM_JINGLE, 1, g * 0.5f); hit(DRM_NACCH, 1, g * 0.4f); }
        if (fill && s == 8u && chance(s, 1, x)) hit(DRM_NACCH, 3, g * 0.45f);
        if (s == 0u && (bar & 1u) && chance(s, 2, x * pz)) hit(DRM_PUTIPU, 0, g * 0.8f);
        break;
    case ST_MARCIA:                             /* the band in the square: the bass drum, the cymbals, the side drum */
        if (s == 0u || s == 8u) hit(DRM_CASSA, 0, g);
        if (s == 4u || s == 12u) hit(DRM_PIATTI, 0, g * 0.75f);
        if (!(s & 1u) && s != 0u && s != 8u) hit(DRM_SNARE, 0, g * (s & 2u ? 0.22f : 0.32f));
        if (fill && s >= 12u) hit(DRM_SNARE, 0, g * 0.4f);
        if (s == 15u && chance(s, 1, x * pz)) hit(DRM_PIATTI, 0, g * 0.5f);
        break;
    case ST_NEOMELODICO:
        if (s == 0u || s == 6u || s == 8u) hit(DRM_KICK, 0, g * (s == 6u ? 0.7f : 1.0f));
        if (s == 4u || s == 12u) { hit(DRM_SNARE, 0, g * 0.6f); hit(DRM_CLAP, 0, g * 0.55f); }
        if (!(s & 1u)) hit(s == 14u ? DRM_OHAT : DRM_HAT, 0, g * 0.28f);
        hit(DRM_JINGLE, 0, g * (s == 4u || s == 12u ? 0.4f : 0.16f));
        if (fill && s >= 12u) hit(DRM_SNARE, 0, g * 0.35f);
        if (s == 14u && chance(s, 1, x * pz)) hit(DRM_NACCH, 3, g * 0.45f);
        break;
    default: break;
    }
}

/* ------------------------------------------------------------------------------------------------ the guitar */
static void voice_guitar(void)
{
    uint32_t k;
    int32_t root = (int32_t)cur_root + 36, n, last;
    uint16_t t = cur_tones();
    while (root < 40) root += 12;
    while (root >= 52) root -= 12;
    gnote[0] = root;
    last = root;
    for (k = 1, n = root + 5; k < 6u && n < 84; n++)
        if (t >> pc12(n - root) & 1u && n - last >= 3) { gnote[k++] = n; last = n; }
    while (k < 6u) { gnote[k] = gnote[k - 1u] + 12; k++; }
    g_root = root;
    g_alt = root - 5 >= 40 ? root - 5 : root + 7;
}
static void gstring(uint32_t k, int32_t note, float amp, uint32_t wait, float stop)
{
    float hz = note_hz((float)note + bend);
    uint32_t fresh = gnote[k] != note || g_hz[k] != hz;
    if (fresh) { gnote[k] = note; g_hz[k] = hz; }
    ks_tune(&gs[k], hz, 0.32f, stop * clampf(fexp2((52.0f - (float)note) * (1.0f / 30.0f)), 0.5f, 1.6f));
    ks_pluck(&gs[k], ksb[KS_GTR + k], amp, 0.45f + 0.25f * amp, wait, 0.25f, fresh);
}
/* the brass section (the MARCIA's "pa"): three saws, short */
static void brass(float a)
{
    uint16_t t = cur_tones();
    int32_t n = (int32_t)cur_root + 55, k = 0;
    while (n >= 67) n -= 12;
    for (; k < 3 && n < 80; n++) if (t >> pc12(n - (int32_t)cur_root) & 1u) { ot[k].inc = note_hz((float)n + bend) * ISR; ot[k].env = a; k++; }
    ot_g = 1.0f;
    vis_mus[0] = 1.0f;
}
static void strum(uint32_t code, float stop)
{
    uint32_t k;
    int32_t keep[6];
    if (!code || !chord_on) return;
    if (D.stile == ST_MARCIA) { if (code == G_D || code == G_DS) brass(code == G_D ? 1.0f : 0.75f); return; }
    for (k = 0; k < 6u; k++) keep[k] = gnote[k];
    voice_guitar();
    for (k = 0; k < 6u; k++) { int32_t t = gnote[k]; gnote[k] = keep[k]; keep[k] = t; }
    switch (code) {
    case G_D: case G_DS: {
        float a = code == G_D ? 1.0f : 0.7f;
        for (k = 0; k < 6u; k++) gstring(k, keep[k], a * (k ? 0.8f : 1.0f), k * 220u + (hash32(sample_ctr + k) & 63u), stop);
        vis_gl = vis_gl > a ? vis_gl : a;
        vis_mus[0] = a;
        break;
    }
    case G_U:
        for (k = 0; k < 4u; k++) gstring(5u - k, keep[5u - k], 0.6f, k * 160u + (hash32(sample_ctr + k) & 31u), stop);
        vis_gl = vis_gl > 0.6f ? vis_gl : 0.6f;
        vis_mus[0] = 0.6f;
        break;
    case G_B: gstring(0, g_root, 0.95f, 0, stop); vis_mus[0] = 0.5f; break;
    case G_BA: gstring(0, g_alt, 0.9f, 0, stop); vis_mus[0] = 0.5f; break;
    case G_BR: gstring(0, (bar & 1u) ? g_alt : g_root, 0.95f, 0, stop); vis_mus[0] = 0.5f; break;
    default:
        if (code >= G_S0 && code <= G_S5) { k = code - G_S0; gstring(k, keep[k], 0.8f, 0, stop); vis_mus[0] = 0.4f; }
        break;
    }
}
/* the style's stop: how soon the hand chokes the strings */
static const float GSTOP[N_STILE] = {0.45f, 0.6f, 1.2f, 2.5f, 0.9f, 0.5f, 1.0f};
static void guitar_step(uint32_t s)
{
    uint32_t lv = tier(D.chit), code;
    if (!lv) return;
    code = lv == 1u ? GSIMPLE[D.meter][s & 15u] : GP[D.stile][s & 15u];
    if (lv == 1u && D.stile == ST_MARCIA) code = GP[ST_MARCIA][s & 15u];
    if (lv >= 3u && s + D.spb >= D.barlen && D.stile != ST_SERENATA) code = (s & 1u) ? G_U : G_D;   /* the rasgueado into the bar */
    strum(code, GSTOP[D.stile]);
}

/* ------------------------------------------------------------------------------------------------ the bass */
static void bass_play(int32_t note, uint32_t gate, float acc)
{
    if (D.stile == ST_VALZER || D.stile == ST_MARCIA || D.stile == ST_NEOMELODICO) {   /* the tuba, the synth */
        bv.inc = note_hz((float)note + bend) * ISR;
        bv.fe = 1.0f; bv.env = 1.0f; bv.acc = acc; bv.on = 1; bv.gate = gate;
    } else {                                    /* the double bass, plucked */
        uint32_t fresh;
        float hz = note_hz((float)note + 12.0f + bend) * 0.5f;
        fresh = hz != b_hz;
        b_hz = hz;
        ks_tune(&bks, hz, 0.45f, 1.1f);
        ks_pluck(&bks, ksb[KS_BASS], acc, 0.35f, 0, 0.2f, fresh);
    }
}
static void bass_step(uint32_t s)
{
    int32_t off, root;
    float step_s = 1.0f / D.step_inc, gate, acc;
    if (D.bass_g <= 0.0f || !chord_on) return;
    off = BL[D.stile][s & 15u];
    gate = (float)BLG[D.stile][s & 15u] * 0.1f;
    acc = s == 0u ? 1.0f : 0.8f;
    if (off == RF) off = (bar & 1u) ? -5 : 0;
    if (tier(D.chit) == 1u && s != 0u && s != D.barlen / 2u) return;
    if (off == NO) return;
    if (off == T3) off = is_minor() ? 3 : 4;
    root = (int32_t)cur_root + 36;
    while (root >= 45) root -= 12;
    while (root < 33) root += 12;
    bass_play(root + off, (uint32_t)(step_s * gate), acc);
}

/* ------------------------------------------------------------------------------------------------ the seconda's fills */
static void sec_step(uint32_t s)
{
    uint16_t t;
    int32_t n, base;
    uint32_t k, idx;
    if (D.sec < 0.7f || !chord_on || sample_ctr - last_lead < (uint32_t)(SR * 1.2f)) return;
    if (D.spb == 4u && (s & 1u)) return;        /* eighths */
    idx = D.spb == 4u ? s / 2u : s;
    if (idx >= 8u) return;
    t = cur_tones();
    base = (int32_t)cur_root + 72;
    while (base >= 79) base -= 12;
    /* up the chord in the first half, down in the second, the top note last in tremolo */
    for (k = 0, n = base; n < base + 20; n++) if (t >> pc12(n - (int32_t)cur_root) & 1u) { if (k == (idx < 4u ? idx : 7u - idx)) break; k++; }
    sec_play(n, 0.35f + 0.2f * D.sec, 0);
}

/* ------------------------------------------------------------------------------------------------ FINALE, PAZZIATA */
/* the strokes: Paz-zia-ta-TA on the key's chord, all of them, the last one held */
static void stroke(uint32_t last)
{
    float g = last ? 1.0f : 0.7f;
    uint32_t keep = D.stile;
    D.stile = D.stile == ST_MARCIA ? ST_MARCIA : ST_TARANTELLA;
    strum(G_D, last ? 2.5f : 0.12f);
    D.stile = keep;
    if (D.bass_g > 0.0f) {
        int32_t r = (int32_t)cur_root + 36;
        while (r >= 45) r -= 12;
        bass_play(r, (uint32_t)(SR * (last ? 1.5f : 0.1f)), g);
    }
    if (D.stile == ST_MARCIA || D.stile == ST_NEOMELODICO) hit(DRM_CASSA, 0, g); else hit(DRM_DUM, 0, g);
    if (last) {
        int32_t n = (int32_t)cur_root + 72;
        while (n >= 84) n -= 12;
        hit(D.stile == ST_MARCIA ? DRM_PIATTI : DRM_JINGLE, 2, 0.9f);
        hit(DRM_NACCH, 3, 0.6f);
        sec_play(n, 0.8f, 0);
        vis_ta = 1.0f;
    } else hit(DRM_NACCH, 1, 0.6f);
}
static const uint8_t FIN_AT[2][4] = {{0, 1, 2, 3}, {0, 2, 4, 6}};   /* where the strokes fall: 12/8, the others */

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

/* ------------------------------------------------------------------------------------------------ the intro's tune */
/* four bars of its own tarantella in A minor over the giro's first four (A minor, E7, E7, A minor), an eighth a step;
 * the last bar is the name's ta-ta-ta-TA */
static const uint8_t INTRO_MEL[4][12] = {
    {76, 81, 81, 81, 80, 81, 83, 81, 80, 81, 76, 72},
    {74, 76, 80, 83, 80, 76, 74, 76, 80, 83, 86, 83},
    {81, 80, 77, 76, 74, 71, 74, 76, 80, 76, 74, 71},
    {76, 76, 76, 81, 0, 0, 0, 0, 0, 0, 0, 0},
};
static void intro_step(uint32_t b, uint32_t s)
{
    if (b >= 4u) {
        if (intro_prev) note_off(intro_prev);
        intro_seq = 0;
        intro_prev = 0;
        run = 0;
        intro_done = 1;
        return;
    }
    if (b == 3u && s < 4u) {                    /* the last bar: Paz-zia-ta-TA, all of them, then quiet */
        stroke(s == 3u);
        if (s == 3u) run = 0;
    }
    if (INTRO_MEL[b][s]) {
        if (intro_prev) note_off(intro_prev);
        intro_prev = INTRO_MEL[b][s];
        note_on(intro_prev, s % 3u ? 88u : 108u);
        if (D.sec > 0.0f && !(s % 3u)) sec_play(harmony((int32_t)intro_prev), 0.5f, intro_prev);
    }
}

/* ------------------------------------------------------------------------------------------------ the clock */
static void on_step(void)
{
    uint32_t s = step + 1u, fs = D.spb == 3u ? 0u : 1u, k;
    if (s >= D.barlen) {
        s = 0;
        bar++;
        if (fin == 1u) fin = 2;                 /* the dominant's bar */
        else if (fin == 2u) fin = 3;            /* the strokes' */
        if (acc_on && ++acc_on > 5u) { acc_on = 0; fin = 2; }
        if (!D.mano && run) {                   /* the giro moves only while the band plays */
            giro_i = bar % D.glen;
            giro_chord(giro_i);
        }
        if (fin == 2u) { cur_root = pc12((int32_t)(D.mano ? cur_root : D.key) + 7); cur_q = Q_DOM7; chord_on = 1; }
        if (fin == 3u) {
            if (D.mano) cur_root = pc12((int32_t)cur_root - 7); else cur_root = D.key;
            cur_q = D.minor ? Q_MIN : Q_MAJ;
        }
    }
    step = s;
    vis_step = s;
    vis_tick++;
    if (acc_on) { acc_steps++; tmul = 1.0f + clampf((float)acc_steps / (float)(D.barlen * 4u), 0.0f, 1.0f) * 0.55f; }
    if (fin == 3u) {                            /* Paz-zia-ta-TA, then quiet */
        for (k = 0; k < 4u; k++) if (s == FIN_AT[fs][k]) stroke(k == 3u);
        if (s == FIN_AT[fs][3]) { fin = 0; run = 0; tmul = 1.0f; acc_steps = 0; }
        return;
    }
    if (intro_seq) intro_step(bar, s);
    if (run) drums_step(s);
    if (run || D.mano) { bass_step(s); guitar_step(s); sec_step(s); }
}
static void restart_clock(void) { step = D.barlen - 1u; step_ph = 0.999f; }
static void start_band(void)
{
    run = 1;
    restart_clock();
    bar = ~0u;
    fin = 0;
}
static void pazziata(uint32_t quiet)
{
    hit(DRM_NACCH, 9, 0.8f);
    hit(DRM_JINGLE, 2, 0.9f);
    hit(DRM_PUTIPU, 0, 0.8f);
    vis_magic = 0.001f;
    vis_mus[3] = 1.0f;
    if (quiet) return;
    if (!run) start_band();
    acc_on = 1;
    acc_steps = 0;
}
static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, i;
        evr++;
        switch (k) {
        case EV_ON:
            if (a < SPLIT) {
                route_of[a & 127u] = 1;
                if (!D.mano) {                  /* the giro: the key changes, the band comes in */
                    D.key = a % 12u;
                    P.key = (uint8_t)D.key;
                    if (!run) start_band();
                    else giro_chord(giro_i);
                } else {
                    if (hold && !ped && !n_phys) n_held = 0;
                    if (!phys_has(a)) { phys[a >> 5] |= 1u << (a & 31u); n_phys++; }
                    if (!n_held && !run && !pending_steps) restart_clock();
                    held_add(a);
                    hand_chord();
                }
            } else {
                route_of[a & 127u] = 2;
                lead_on(a, b);
            }
            break;
        case EV_OFF:
            if (route_of[a & 127u] == 2u) lead_off(a);
            else if (route_of[a & 127u] == 1u && D.mano) {
                if (phys_has(a)) { phys[a >> 5] &= ~(1u << (a & 31u)); n_phys--; }
                if (!hold) { held_del(a); hand_chord(); }
            }
            route_of[a & 127u] = 0;
            break;
        case EV_HOLD:                           /* a: on or off; 2: from the pedal (CC 64), else REC */
            if (a & 2u) ped = a & 1u; else latch = a & 1u;
            hold = latch | ped;
            if (!hold) {
                for (i = 0; i < n_held;) { if (phys_has(held[i])) { i++; continue; } held_del(held[i]); }
                if (D.mano) hand_chord();
            }
            break;
        case EV_RUN:
            if (a) { start_band(); if (!D.mano) giro_chord(0); }
            else { run = 0; fin = 0; acc_on = 0; tmul = 1.0f; }
            break;
        case EV_PAZZ: pazziata(a); break;
        case EV_FINALE: if (!run) { start_band(); if (!D.mano) giro_chord(0); } fin = 1; acc_on = 0; break;
        case EV_SYL:                            /* the intro's name: a syllable, a note, a drum */
            if (b == 9u) { cur_root = 9; cur_q = Q_MIN; chord_on = 1; stroke(1); if (intro_prev) note_off(intro_prev); intro_prev = 0; break; }
            if (intro_prev) note_off(intro_prev);
            intro_prev = a;
            note_on(a, 100);
            hit(b == 0u ? DRM_DUM : b == 1u ? DRM_SLAP : DRM_NACCH, 1, 0.7f);
            hit(DRM_JINGLE, 0, 0.5f);
            break;
        case EV_INTRO: intro_seq = 1; intro_done = 0; start_band(); D.key = 9; D.minor = 1; giro_chord(0); break;
        case EV_ALLOFF:
            all_voices_off();
            n_held = 0;
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            n_phys = 0;
            bv.on = 0;
            intro_seq = 0;
            intro_prev = 0;
            fin = 0; acc_on = 0; tmul = 1.0f;
            if (D.mano) chord_on = 0;
            break;
        default: break;
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
/* the band's strings through n samples into secb / gtrb / bassb: core 1's job while core 0 makes the lead (each
 * core its own noise for the strings' excitation) */
static uint32_t sseed[2] = {0x2545F491u, 0x9E3779B9u};
static float pll[BLK], plr[BLK];
static float secb[BLK], gtrb[BLK], bassb[BLK], lb[BLK], rb[BLK], rinb[BLK], einb[BLK];
static void strings(uint32_t n, float gl, uint32_t *sd)
{
    uint32_t i, j;
    float d, sa[BLK], sb[BLK];
    for (i = 0; i < n; i++) secb[i] = gtrb[i] = bassb[i] = 0.0f;
    if (sc.on || sc.a.exn || fabsf_(sc.a.y1) > 0.0002f) {
        ks_block(&sc.a, ksb[KS_SEC], sa, n, sd);
        ks_block(&sc.b, ksb[KS_SEC + 1], sb, n, sd);
        for (i = 0; i < n; i++) {
            float in_ = (sa[i] + sb[i]) * 0.3f * chvol;
            d = in_ - dc_x[3] + 0.995f * dc_y[3]; dc_x[3] = in_; dc_y[3] = d;
            secb[i] = d;
        }
    }
    if (D.chit > 0.0f && D.stile != ST_MARCIA) {
        for (i = 0; i < n; i++) sb[i] = 0.0f;
        for (j = 0; j < 6u; j++) {
            ks_block(&gs[j], ksb[KS_GTR + j], sa, n, sd);
            for (i = 0; i < n; i++) sb[i] += sa[i];
        }
        for (i = 0; i < n; i++) {
            d = sb[i] - dc_x[2] + 0.995f * dc_y[2]; dc_x[2] = sb[i]; dc_y[2] = d;
            gtrb[i] = d * gl * chvol;
        }
    }
    if (D.bass_g > 0.0f) {
        ks_block(&bks, ksb[KS_BASS], sa, n, sd);
        for (i = 0; i < n; i++) bassb[i] = sa[i] * D.bass_g * 0.9f * chvol;
    }
}
static struct { uint32_t n; float gl; } sjob;
static void strings_c1(uint32_t arg) { (void)arg; strings(sjob.n, sjob.gl, &sseed[1]); }
static uint8_t c1_ok = 1;                       /* 0: core 1 missed a job's deadline, the host holds it now */

static void block(int32_t *out, uint32_t n)
{
    uint32_t i, j, c, plucked = PLUCKED(D.lead), mono = MONO(D.lead);
    float g = 0.5f, peak = 0.0f, vib, bf, bidt, gl = 0.08f + 0.3f * clampf(D.chit * 1.4f, 0.0f, 1.0f), fc[3] = {0}, fq = 0.0f;
    int midi_clk = sample_ctr - clk_seen < 22050u && clk_seen;

    if (pend.wait) {                            /* the acciaccatura has had its moment: the note */
        if (pend.wait > BLK) pend.wait -= BLK;
        else { pend.wait = 0; note_off(pend.grace); note_on(pend.note, pend.vel); }
    }
    vib_ph = wrap1(vib_ph + 5.6f * (float)BLK * ISR);
    vib = fsin1(vib_ph);
    if (mono) {                                 /* the slide between notes */
        m_cur += (m_tgt - m_cur) * (D.lead == V_CANTO ? 0.045f : 0.12f);
        vo[0].key = (uint8_t)(m_tgt + 0.5f);
    }
    for (j = 0; j < NV; j++) {
        voice_t *v = &vo[j];
        float hz, m;
        if (!v->stage) continue;
        if (v->vramp < 1.0f) v->vramp += (float)BLK / ((D.lead == V_CANTO ? 0.35f : 0.6f) * SR);
        v->held += (float)BLK * ISR;
        m = vib * (D.vib * v->vramp * v->vramp + wheel);
        hz = note_hz((mono && !j ? m_cur : (float)v->key) + bend + m);
        if (plucked) {
            v->a.d = ks_d(hz, v->a.s);
            v->b.d = ks_d(hz * (1.0f + D.det), v->b.s);
            /* the tremolo: the mandolin's on a long note, by itself; the barrel piano's always */
            if (v->stage == 3u && v->held > (D.lead == V_PIANINO ? 0.1f : 0.24f)) {
                v->tph += (D.lead == V_PIANINO ? 14.0f : D.trem) * (float)BLK * ISR;
                if (v->tph >= 1.0f) {
                    float a = v->vel * (v->stroke ? 0.62f : 0.8f), b = D.bright * (v->stroke ? 0.75f : 1.0f);
                    v->tph -= 1.0f;
                    v->stroke ^= 1u;
                    ks_pluck(&v->a, ksb[j * 2], a, b, 0, 0.5f, 0);
                    ks_pluck(&v->b, ksb[j * 2 + 1], a * 0.9f, b, 30u, 0.5f, 0);
                }
            }
            if (v->lev < 0.0004f && !v->a.exn) { v->stage = 0; v->amp = 0.0f; continue; }
            v->lev *= 0.9f;
        } else {
            v->inc = clampf(hz * ISR, 0.00001f, 0.45f);
            v->idt = 1.0f / v->inc;
            v->hz = hz;
        }
    }
    /* the seconda: its own tremolo on a long note */
    sc.a.d = ks_d(sc.hz > 1.0f ? sc.hz : 440.0f, sc.a.s);
    sc.b.d = ks_d((sc.hz > 1.0f ? sc.hz : 440.0f) * 1.004f, sc.b.s);
    if (sc.on) {
        sc.held += (float)BLK * ISR;
        if (D.sec >= 0.4f && sc.held > 0.26f) {
            sc.tph += D.trem * (float)BLK * ISR;
            if (sc.tph >= 1.0f) {
                sc.tph -= 1.0f;
                sc.stroke ^= 1u;
                ks_pluck(&sc.a, ksb[KS_SEC], sc.stroke ? 0.4f : 0.5f, 0.7f, 0, 0.5f, 0);
                ks_pluck(&sc.b, ksb[KS_SEC + 1], sc.stroke ? 0.36f : 0.45f, 0.7f, 30u, 0.5f, 0);
            }
        }
    }
    if (!plucked && !mono) {
        g = em1(2.0f * PI * note_hz(D.cut) / (2.0f * SR));
        if (g > 0.9f) g = 0.9f;
    }
    if (D.lead == V_CLARINETTO) {
        g = em1(2.0f * PI * note_hz(D.cut + vo[0].vel * 18.0f) / (2.0f * SR));
    }
    if (D.lead == V_CANTO) {                    /* the vowel: from "o" to "a" as the note opens, brighter loud */
        float ow;
        m_vow += (1.0f - m_vow) * 0.02f;
        ow = clampf(m_vow * (0.6f + 0.5f * vo[0].vel), 0.0f, 1.0f);
        fc[0] = 2.0f * fsin1(clampf((430.0f + 380.0f * ow) * ISR * 0.5f, 0.0f, 0.24f));
        fc[1] = 2.0f * fsin1(clampf((820.0f + 400.0f * ow) * ISR * 0.5f, 0.0f, 0.24f));
        fc[2] = 2.0f * fsin1(clampf((2800.0f + 100.0f * ow) * ISR * 0.5f, 0.0f, 0.24f));
        fq = 0.12f;
    }
    bv.fe -= bv.fe * 0.006f * (float)BLK;
    if (bv.fe < 0.0f) bv.fe = 0.0f;
    bf = 2.0f * PI * note_hz(clampf((D.stile == ST_NEOMELODICO ? 62.0f : 44.0f) + bv.fe * bv.acc * 26.0f, 20.0f, 118.0f)) * ISR;
    if (bf > 0.85f) bf = 0.85f;
    bidt = 1.0f / (bv.inc > 0.00001f ? bv.inc : 0.00001f);

    /* the step clock first, for the block: what a step starts (and plucks) begins with it (16 samples, 0.36 ms) */
    if (!midi_clk)
        for (i = 0; i < n; i++) {
            step_ph += D.step_inc * tmul * D.swm[(step >> 1) & 1u];
            if (step_ph >= 1.0f) { step_ph -= 1.0f; on_step(); }
        }
    /* the strings of the band (the seconda, the guitar, the double bass) on core 1, when it takes the job, while
     * core 0 makes the lead */
    {
        int c1 = 0;
        sjob.n = n; sjob.gl = gl;
        if (c1_ok && HB_HOST_HAS(H, c1_wait)) c1 = H->c1_run(strings_c1, 0);
        if (!c1) strings(n, gl, &sseed[0]);
        if (plucked) {                          /* the lead's strings, a voice's block at a time */
            for (i = 0; i < n; i++) pll[i] = plr[i] = 0.0f;
            for (j = 0; j < NV; j++) {
                voice_t *v = &vo[j];
                float lev = v->lev, sa[BLK], sb[BLK];
                if (!v->stage) continue;
                ks_block(&v->a, ksb[j * 2], sa, n, &seed);
                ks_block(&v->b, ksb[j * 2 + 1], sb, n, &seed);
                for (i = 0; i < n; i++) {
                    float oa = sa[i], ob = sb[i], m = fabsf_(oa + ob);
                    if (m > lev) lev = m;
                    pll[i] += oa * 0.62f + ob * 0.38f;
                    plr[i] += oa * 0.38f + ob * 0.62f;
                }
                v->lev = lev;
            }
        }
        for (i = 0; i < n; i++) {
            float x = 0.0f, l = 0.0f, r = 0.0f, d, s, rin = 0.0f, ein = 0.0f;
            if (plucked) {
                float sl = pll[i], sr = plr[i];
                if (D.lead == V_PIANINO) { sl *= 0.62f; sr *= 0.62f; }
                d = sl - dc_x[0] + 0.995f * dc_y[0]; dc_x[0] = sl; dc_y[0] = d; sl = d;
                d = sr - dc_x[1] + 0.995f * dc_y[1]; dc_x[1] = sr; dc_y[1] = d; sr = d;
                l = sl * 0.5f * chvol;
                r = sr * 0.5f * chvol;
                rin = (l + r) * 0.5f;
                ein = rin * 0.45f;
            } else {
                for (j = 0; j < (mono ? 1u : NV); j++) {
                    voice_t *v = &vo[j];
                    float o, dt, a;
                    if (!v->stage) continue;
                    switch (v->stage) {
                    case 1: v->amp += (1.15f - v->amp) * D.ka; if (v->amp >= 1.0f) { v->amp = 1.0f; v->stage = 3; } break;
                    case 3: break;
                    default: v->amp -= v->amp * D.kr; if (v->amp < 0.0003f) { v->amp = 0.0f; v->stage = 0; } break;
                    }
                    dt = v->inc;
                    v->ph += dt; if (v->ph >= 1.0f) v->ph -= 1.0f;
                    a = v->amp * v->vel;
                    switch (D.lead) {
                    case V_FISARMONICA: {           /* three reeds: in tune, sharp, flat */
                        float p2, p3;
                        v->ph2 += dt * (1.0f + D.det); if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                        v->ph3 += dt * (1.0f - D.det * 0.8f); if (v->ph3 >= 1.0f) v->ph3 -= 1.0f;
                        p2 = v->ph2 < 0.4f ? 0.6f : -0.4f;
                        p3 = v->ph3 < 0.4f ? 0.6f : -0.4f;
                        o = pulse(v->ph, 0.4f, dt, v->idt) * 0.5f + (p2 + p3) * 0.55f;
                        break;
                    }
                    case V_CANTO: {                 /* a glottal pulse, a breath, through three formants */
                        float src = saw(v->ph, dt, v->idt) * -1.0f + noise() * 0.05f, y = 0.0f, hp;
                        for (c = 0; c < 3u; c++) {
                            fm1[c] += fc[c] * fm2[c];
                            hp = src - fm1[c] - fq * fm2[c];
                            fm2[c] += fc[c] * hp;
                        }
                        y = fm2[0] * 0.9f + fm2[1] * 0.55f + fm2[2] * 0.22f;
                        o = y * 0.5f;
                        break;
                    }
                    case V_CLARINETTO: {            /* the odd harmonics (a square), a breath */
                        o = pulse(v->ph, 0.5f, dt, v->idt) * 0.7f + noise() * 0.04f;
                        break;
                    }
                    default: {                      /* the violin: two saws */
                        float dt2 = dt * (1.0f + D.det);
                        v->ph2 += dt2; if (v->ph2 >= 1.0f) v->ph2 -= 1.0f;
                        o = (saw(v->ph, dt, v->idt) + saw(v->ph2, dt2, v->idt)) * 0.5f;
                        break;
                    }
                    }
                    x += o * a;
                }
                if (D.lead == V_CANTO) s = x * 0.55f;
                else {
                    x *= D.lead == V_CLARINETTO ? 0.5f : 0.26f;
                    for (j = 0; j < 2; j++) {
                        float in = sat(x * 1.16f - 0.4f * f4);
                        f1 += g * (in - f1);
                        f2 += g * (f1 - f2);
                        f3 += g * (f2 - f3);
                        f4 += g * (f3 - f4);
                    }
                    s = f4;
                }
                d = s - dc_x[0] + 0.9975f * dc_y[0]; dc_x[0] = s; dc_y[0] = d; s = d * chvol;
                l = s * 1.05f; r = s * 0.95f;
                rin = s;
                ein = s * 0.35f;
            }
            lb[i] = l; rb[i] = r; rinb[i] = rin; einb[i] = ein;
        }
        if (c1 && H->c1_wait() != 0) { c1_ok = 0; strings(n, gl, &sseed[0]); }   /* (on, from where it left) */
    }

    for (i = 0; i < n; i++) {
        float l = lb[i], r = rb[i], d, rin = rinb[i], ein = einb[i];
        if (bv.gate && !--bv.gate) bv.on = 0;
        /* the seconda, to the right; the guitar, to the left (core 1's) */
        d = secb[i];
        l += d * 0.6f; r += d * 1.25f;
        rin += d * 0.6f;
        ein += d * 0.4f;
        d = gtrb[i];
        l += d * 1.25f; r += d * 0.75f;
        rin += d * 0.7f;
        /* the brass: three saws, short and round */
        if (ot_g > 0.0f) {
            float o = 0.0f, e = 0.0f;
            for (j = 0; j < 3u; j++)
                if (ot[j].env > 0.0005f) {
                    ot[j].ph += ot[j].inc; if (ot[j].ph >= 1.0f) ot[j].ph -= 1.0f;
                    o += (ot[j].ph + ot[j].ph - 1.0f) * ot[j].env;
                    ot[j].env *= 0.99965f;
                    e += ot[j].env;
                }
            ot_lp += 0.12f * (o - ot_lp);
            d = ot_lp * 0.32f * gl * 2.0f * chvol;
            l += d * 0.9f; r += d * 1.1f;
            rin += d * 0.8f;
            if (e < 0.001f) ot_g = 0.0f;
        }
        /* the bass: the double bass plucked (core 1's), or the tuba's and the synth's saw and square */
        d = bassb[i];
        l += d; r += d;
        rin += d * 0.1f;
        if (bv.on || bv.amp > 0.0003f) {
            float dt = bv.inc, o, hp;
            bv.amp += ((bv.on ? 1.0f : 0.0f) - bv.amp) * (bv.on ? 0.02f : 0.004f);
            bv.ph += dt; if (bv.ph >= 1.0f) bv.ph -= 1.0f;
            bv.ph2 += dt * 1.004f; if (bv.ph2 >= 1.0f) bv.ph2 -= 1.0f;
            o = saw(bv.ph, dt, bidt) * 0.6f + pulse(bv.ph2, 0.5f, dt * 1.004f, bidt) * 0.4f;
            bv.lp += bf * bv.bp;
            hp = o - bv.lp - 0.5f * bv.bp;
            bv.bp += bf * hp;
            d = sat(bv.lp * 1.1f) * bv.amp * (0.6f + 0.4f * bv.acc) * D.bass_g * 0.9f * chvol;
            l += d; r += d;
            rin += d * 0.08f;
        }
        /* the percussion */
        if (k_amp > 0.0005f) {                  /* the kick; the bass drum, lower and longer */
            k_ph = wrap1(k_ph + ((k_lo > 0.0f ? 42.0f : 50.0f) + 130.0f * k_pe) * ISR);
            k_pe *= 0.9986f;
            k_amp *= k_lo > 0.0f ? 0.99985f : 0.99966f;
            d = (fsin1(k_ph) * k_amp * 1.0f + noise() * k_click * 0.12f) * k_g;
            k_click *= 0.9f;
            l += d; r += d;
            rin += d * k_lo * 0.3f;
        }
        if (c_amp > 0.0005f) {
            float z = noise(), hp, e;
            hp = z - c_lp - 0.5f * c_bp;
            c_bp += 0.18f * hp;
            c_lp += 0.18f * c_bp;
            e = c_n < 1323u ? 1.0f - (float)(c_n % 441u) * (1.0f / 441.0f) : c_amp;
            if (c_n >= 1323u) c_amp *= 0.99955f;
            c_n++;
            d = c_bp * e * c_g * 0.9f;
            l += d; r += d * 0.9f;
            rin += d * 1.1f;
        }
        if (s_nz > 0.0005f) {
            float z = noise(), hp;
            s_p1 = wrap1(s_p1 + 190.0f * ISR);
            d = fsin1(s_p1) * s_tone * 0.4f;
            s_tone *= 0.9992f;
            hp = z - s_lp - 0.7f * s_bp;
            s_bp += 0.35f * hp;
            s_lp += 0.35f * s_bp;
            d += (s_bp * 0.5f + z * 0.3f) * s_nz;
            s_nz *= 0.9996f;
            d *= s_g * 0.5f;
            l += d; r += d;
            rin += d * 0.7f;
        }
        if (h_amp > 0.0005f) {
            float z = noise(), hp;
            h_lp += (z - h_lp) * 0.5f;
            hp = z - h_lp;
            d = hp * h_amp * h_g * 0.3f;
            h_amp -= h_amp * h_k;
            l += d * 0.75f; r += d;
            rin += d * 0.3f;
        }
        if (pt_env > 0.0005f) {                 /* the cymbals: a clash of noise and three bright modes */
            float z = noise(), o;
            pt_lp += 0.6f * (z - pt_lp);
            o = (z - pt_lp) * pt_env + (reso_run(&pt[0], 0.0f) + reso_run(&pt[1], 0.0f) + reso_run(&pt[2], 0.0f)) * 0.3f;
            pt_env *= 0.99988f;
            d = o * pt_g * 0.35f;
            l += d * 0.9f; r += d * 1.1f;
            rin += d * 0.6f;
        }
        if (tm_amp > 0.0005f) {
            float z = noise();
            tm_ph = wrap1(tm_ph + (78.0f + 55.0f * tm_pe) * ISR);
            tm_pe *= 0.9991f;
            tm_amp *= 0.99978f;
            tm_nl += 0.25f * (z - tm_nl);
            d = (fsin1(tm_ph) * tm_amp + tm_nl * tm_n * 0.5f) * tm_g * 0.62f;
            tm_n *= 0.996f;
            l += d * 0.95f; r += d * 1.05f;
            rin += d * 0.3f;
        }
        if (ts_nz > 0.0005f) {
            float z = noise(), hp;
            ts_p = wrap1(ts_p + 310.0f * ISR);
            d = fsin1(ts_p) * ts_tone * 0.35f;
            ts_tone *= 0.9988f;
            hp = z - ts_lp - 0.6f * ts_bp;
            ts_bp += 0.22f * hp;
            ts_lp += 0.22f * ts_bp;
            d += ts_bp * ts_nz * 0.6f;
            ts_nz *= 0.9984f;
            d *= ts_g * 0.6f;
            l += d * 1.05f; r += d * 0.95f;
            rin += d * 0.5f;
        }
        if (jg_env > 0.0003f) {
            float z = noise(), xi = 0.0f, o;
            if (fabsf_(z) < jg_env * 0.03f) xi = (z > 0.0f ? 1.0f : -1.0f) * (0.4f + jg_env * 0.6f);
            o = reso_run(&jg[0], xi) + reso_run(&jg[1], -xi) + reso_run(&jg[2], xi * 0.8f) + reso_run(&jg[3], -xi * 0.7f);
            jg_lp += 0.5f * (z - jg_lp);
            o += (z - jg_lp) * jg_env * 0.3f;
            jg_env *= jg_k;
            d = o * jg_g * 0.13f;
            l += d * 0.85f; r += d * 1.15f;
            rin += d * 0.5f;
        }
        {
            float xi = 0.0f;
            if (cn_left) {
                if (cn_next) cn_next--;
                else { xi = 1.0f; cn_left--; cn_next = 700u + (hash32(sample_ctr) & 255u); }
            }
            if (xi != 0.0f || fabsf_(cn[0].y1) + fabsf_(cn[1].y1) > 0.0004f) {
                d = (reso_run(&cn[0], xi) + reso_run(&cn[1], -xi * 0.8f)) * cn_g * 0.9f;
                l += d * 1.2f; r += d * 0.8f;
                rin += d * 0.4f;
            }
        }
        if (tb_amp > 0.0005f) {
            d = (reso_run(&tb[0], tb_x) + reso_run(&tb[1], -tb_x)) * tb_g * 0.6f;
            tb_x = 0.0f;
            tb_amp *= 0.9993f;
            l += d * 0.8f; r += d * 1.2f;
            rin += d * 0.4f;
        }
        if (pp_env > 0.0005f) {
            float o, hp;
            pp_hz += (pp_tgt - pp_hz) * 0.00025f;
            pp_ph += pp_hz * ISR; if (pp_ph >= 1.0f) pp_ph -= 1.0f;
            if (pp_att < 1.0f) pp_att += 1.0f / (0.03f * SR);
            pp_env *= 0.99988f;
            o = (pp_ph + pp_ph - 1.0f) + noise() * 0.25f;
            hp = o - pp_lp - 0.35f * pp_bp;
            pp_bp += 0.045f * hp;
            pp_lp += 0.045f * pp_bp;
            pp_lp2 += 0.2f * (pp_bp - pp_lp2);
            d = pp_lp2 * pp_env * (pp_att < 1.0f ? pp_att : 1.0f) * pp_g * 0.9f;
            l += d; r += d;
            rin += d * 0.3f;
        }
        if (sc_env > 0.0005f) {
            float z = noise(), hp, rt;
            sc_ph += 34.0f * ISR; if (sc_ph >= 1.0f) sc_ph -= 1.0f;
            rt = 1.0f - sc_ph;
            rt *= rt * rt;
            hp = z - sc_lp - 0.5f * sc_bp;
            sc_bp += 0.28f * hp;
            sc_lp += 0.28f * sc_bp;
            d = sc_bp * rt * sc_env * sc_g * 0.8f;
            sc_env *= 0.99985f;
            l += d * 0.8f; r += d * 1.2f;
            rin += d * 0.4f;
        }
        /* the place: its echo (the street's slap off the walls, the sea's long one) and its reverb */
        ec_acc += (D.slap > 0.0f ? rin : ein) * 0.5f;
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
        rv_sl += (rv_ol - rv_sl) * 0.4f;
        rv_sr += (rv_or - rv_sr) * 0.4f;
        l += rv_sl * D.rv;
        r += rv_sr * D.rv;
        if (D.giri > 0.0f) {                    /* the gramophone: mono, its narrow band, its crackle */
            float z = noise(), m = (l + r) * 0.5f;
            l += (m - l) * D.giri;
            r += (m - r) * D.giri;
            gr_l += D.gk * (l - gr_l); gr_r += D.gk * (r - gr_r);
            gr_hl += 0.03f * (gr_l - gr_hl); gr_hr += 0.03f * (gr_r - gr_hr);
            l = (gr_l - gr_hl * D.giri * 0.9f) * (1.0f + D.giri * 0.5f);
            r = (gr_r - gr_hr * D.giri * 0.9f) * (1.0f + D.giri * 0.5f);
            if (fabsf_(z) < D.giri * 0.0015f) vn_c = z > 0.0f ? 0.5f : -0.4f;
            vn_h += 0.1f * (noise() - vn_h);
            d = vn_c * 0.3f + vn_h * D.giri * 0.04f;
            vn_c *= 0.45f;
            l += d; r += d * 0.9f;
        }
        l = sat(l * 0.66f) * 30000.0f;
        r = sat(r * 0.66f) * 30000.0f;
        if (fabsf_(l) > peak) peak = fabsf_(l);
        out[2 * i] += (int32_t)l;
        out[2 * i + 1u] += (int32_t)r;
    }
    sample_ctr += n;
    vis_peak = peak * (1.0f / 30000.0f);
    for (j = 0; j < NV; j++) {
        vis_amp[j] = vo[j].stage ? (plucked ? clampf(vo[j].lev * 1.5f, 0.0f, 1.0f) : vo[j].amp * vo[j].vel) : 0.0f;
        vis_note[j] = vo[j].key;
    }
    if (vis_beat > 0.0f) vis_beat *= 0.9975f;
    if (vis_gl > 0.0f) vis_gl *= 0.996f;
    for (j = 0; j < 4u; j++) if (vis_mus[j] > 0.0f) vis_mus[j] *= 0.995f;
    if (vis_ta > 0.0f) { vis_ta -= (float)BLK / (2.2f * SR); if (vis_ta < 0.0f) vis_ta = 0.0f; }
    if (vis_magic > 0.0f) { vis_magic += (float)BLK / (2.4f * SR); if (vis_magic > 1.0f) vis_magic = 0.0f; }
}
#ifdef PAZZ_PROFILE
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
    ec_ol = dnz(ec_ol);
    ec_or = dnz(ec_or);
    ec_sl = dnz(ec_sl);
    ec_sr = dnz(ec_sr);
    rv_acc = dnz(rv_acc);
    rv_ol = dnz(rv_ol);
    rv_or = dnz(rv_or);
    rv_sl = dnz(rv_sl);
    rv_sr = dnz(rv_sr);
    ot_lp = dnz(ot_lp);
    k_amp = dnz(k_amp);
    c_lp = dnz(c_lp);
    c_bp = dnz(c_bp);
    c_amp = dnz(c_amp);
    s_lp = dnz(s_lp);
    s_bp = dnz(s_bp);
    h_amp = dnz(h_amp);
    h_lp = dnz(h_lp);
    tm_amp = dnz(tm_amp);
    ts_lp = dnz(ts_lp);
    ts_bp = dnz(ts_bp);
    jg_env = dnz(jg_env);
    jg_lp = dnz(jg_lp);
    tb_amp = dnz(tb_amp);
    pp_env = dnz(pp_env);
    pp_lp = dnz(pp_lp);
    pp_bp = dnz(pp_bp);
    pp_lp2 = dnz(pp_lp2);
    sc_env = dnz(sc_env);
    sc_lp = dnz(sc_lp);
    sc_bp = dnz(sc_bp);
    pt_env = dnz(pt_env);
    pt_lp = dnz(pt_lp);
    vn_c = dnz(vn_c);
    vn_h = dnz(vn_h);
    gr_l = dnz(gr_l);
    gr_r = dnz(gr_r);
    gr_hl = dnz(gr_hl);
    gr_hr = dnz(gr_hr);
    for (i = 0; i < sizeof dc_x / sizeof(float); i++) ((float *)dc_x)[i] = dnz(((float *)dc_x)[i]);
    for (i = 0; i < sizeof dc_y / sizeof(float); i++) ((float *)dc_y)[i] = dnz(((float *)dc_y)[i]);
    for (i = 0; i < sizeof rv_lp / sizeof(float); i++) ((float *)rv_lp)[i] = dnz(((float *)rv_lp)[i]);
    bv.fe = dnz(bv.fe);
    bv.env = dnz(bv.env);
    k_pe = dnz(k_pe);
    k_click = dnz(k_click);
    s_tone = dnz(s_tone);
    s_nz = dnz(s_nz);
    tm_pe = dnz(tm_pe);
    tm_n = dnz(tm_n);
    tm_nl = dnz(tm_nl);
    ts_tone = dnz(ts_tone);
    ts_nz = dnz(ts_nz);
    vis_beat = dnz(vis_beat);
    vis_gl = dnz(vis_gl);
    for (i = 0; i < 4u; i++) vis_mus[i] = dnz(vis_mus[i]);
}

static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
#ifdef PAZZ_PROFILE
    uint32_t t0 = H->ticks();
#endif
    if (derived_rev != patch_rev) {
        uint32_t k = D.key;
        derived_rev = patch_rev;
        derive();
        if (intro_seq) { D.key = k; D.minor = 1; }
        if (!D.mano) { if (!run) giro_i = 0; giro_chord(giro_i); }   /* stopped: the giro's first chord */
        if (D.mano) hand_chord();
    }
    events();
    while (pending_steps) { pending_steps--; on_step(); }
    flush_states();
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK);
#ifdef PAZZ_PROFILE
    {
        uint32_t pct = (H->ticks() - t0) * 100u / (n * 544u);
        prof_now = pct;
        if (pct > prof_max) prof_max = pct;
    }
#endif
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x325A5A50u                   /* "PZZ2" */
#define BANK_MAGIC 0x32425A50u                  /* "PZB2" */
static struct { uint32_t magic; uint8_t preset, oct, next, pad; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save;
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
static void show_name(void)
{
    static char s[32];
    char *d = s;
    const char *a = "PAZZIATE ";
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

/* ------------------------------------------------------------------------------------------------ colours, letters */
#define C_BLACK 0x0000u
#define C_WHITE 0xFFFFu
#define C_CREAM HB_RGB(255, 246, 228)
#define C_GREY HB_RGB(170, 175, 190)
#define C_NAVY HB_RGB(12, 22, 60)
#define C_AZZ HB_RGB(90, 175, 240)
#define C_YELLOW HB_RGB(250, 200, 40)
#define C_RED HB_RGB(215, 30, 40)
#define C_ORANGE HB_RGB(250, 140, 40)
#define C_COBALT HB_RGB(25, 60, 160)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
static const uint16_t MUS_C[4] = {HB_RGB(250, 140, 40), HB_RGB(90, 175, 240), HB_RGB(250, 200, 40), HB_RGB(235, 70, 130)};
static const uint8_t TINT[4][3] = {{255, 190, 90}, {255, 120, 160}, {130, 200, 255}, {255, 230, 140}};
FI uint16_t dimc(uint16_t c, uint32_t q)
{
    uint32_t r = (c >> 11) & 31u, g = (c >> 5) & 63u, b = c & 31u;
    return (uint16_t)(((r * q >> 3) << 11) | ((g * q >> 3) << 5) | (b * q >> 3));
}
FI uint16_t mixc(uint16_t a, uint16_t b, uint32_t q)
{
    uint32_t ar = (a >> 11) & 31u, ag = (a >> 5) & 63u, ab = a & 31u, br = (b >> 11) & 31u, bg = (b >> 5) & 63u, bb = b & 31u;
    ar = (ar * (16u - q) + br * q) >> 4; ag = (ag * (16u - q) + bg * q) >> 4; ab = (ab * (16u - q) + bb * q) >> 4;
    return (uint16_t)(ar << 11 | ag << 5 | ab);
}
static uint16_t rgbf(float r, float g, float b)
{
    return HB_RGB((uint32_t)clampf(r, 0.0f, 255.0f), (uint32_t)clampf(g, 0.0f, 255.0f), (uint32_t)clampf(b, 0.0f, 255.0f));
}
/* a 5 x 7 font of our own, drawn big for the chords: a column a byte, the top row bit 0 */
static const uint8_t FONT[][5] = {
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
    {0x08, 0x08, 0x08, 0x08, 0x08}, {0x14, 0x7F, 0x14, 0x7F, 0x14}, {0x7F, 0x48, 0x44, 0x44, 0x38},
    {0x00, 0x00, 0x5F, 0x00, 0x00}, {0x00, 0x60, 0x60, 0x00, 0x00}, {0x00, 0x36, 0x36, 0x00, 0x00},
};
static const uint8_t *glyph(char c)
{
    if (c >= 'A' && c <= 'Z') return FONT[c - 'A' + 1];
    if (c >= '0' && c <= '9') return FONT[c - '0' + 27];
    if (c == '-') return FONT[37];
    if (c == '#') return FONT[38];
    if (c == 'b') return FONT[39];
    if (c == '!') return FONT[40];
    if (c == '.') return FONT[41];
    if (c == ':') return FONT[42];
    return FONT[0];
}
FI uint32_t lit(const char *s, uint32_t len, int32_t col, int32_t row)
{
    if (col < 0 || row < 0 || row > 6 || (uint32_t)col >= len * 6u || col % 6 == 5) return 0;
    return glyph(s[col / 6])[col % 6] >> row & 1u;
}
static uint32_t slen(const char *s) { uint32_t n = 0; while (s[n]) n++; return n; }

/* ------------------------------------------------------------------------------------------------ the picture */
static uint16_t strip[240 * 16];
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
static uint16_t lut[16][4];
static uint8_t glow_x[240];
static struct { float hot, warm; uint32_t tint; } L;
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
            for (ch = 0; ch < 3u; ch++) o[ch] = wm ? c[ch] + ((float)tn[ch] * 1.1f - c[ch] * 0.4f) * (float)gl * 0.2f : c[ch];
            lut[i][gl] = rgbf(o[0], o[1], o[2]);
        }
    }
}
static float gw[24];
static void glow_columns(void)
{
    static const float SPREAD[5] = {0.35f, 0.75f, 1.0f, 0.75f, 0.35f};
    uint32_t j, x;
    int32_t k;
    for (j = 0; j < 24u; j++) gw[j] *= 0.75f;
    for (j = 0; j < NV; j++) {
        float a = vis_amp[j] * 3.0f;
        int32_t c = ((int32_t)vis_note[j] - 48) * 24 / 48;
        if (a <= 0.06f) continue;
        for (k = 0; k < 5; k++) { int32_t i = c + k - 2; if (i >= 0 && i < 24 && gw[i] < a * SPREAD[k]) gw[i] = a * SPREAD[k]; }
    }
    for (x = 0; x < 240u; x++) {
        float p = (float)x * (24.0f / 240.0f) - 0.5f, a, b;
        int32_t i = ifloor(p);
        float t = p - (float)i;
        a = gw[i < 0 ? 0 : i > 23 ? 23 : i];
        b = gw[i + 1 < 0 ? 0 : i + 1 > 23 ? 23 : i + 1];
        glow_x[x] = (uint8_t)clampf(a + (b - a) * t, 0.0f, 3.0f);
    }
}
#define N_SPTS 900
static struct { int16_t x, y; uint16_t c; } spt[N_SPTS];
static uint32_t n_spt;
static void spt_add(int32_t x, int32_t y, uint16_t c)
{
    if (n_spt < N_SPTS) { spt[n_spt].x = (int16_t)x; spt[n_spt].y = (int16_t)y; spt[n_spt].c = c; n_spt++; }
}
static void spt_put(int32_t y0, int32_t rows)
{
    uint32_t i;
    for (i = 0; i < n_spt; i++) {
        int32_t y = spt[i].y - y0;
        if (y >= 0 && y < rows && spt[i].x >= 0 && spt[i].x < 240) strip[(uint32_t)y * 240u + (uint32_t)spt[i].x] = SW(spt[i].c);
    }
}
static void glints(int32_t ay0, float amount)
{
    uint32_t k, nk = 6u + (uint32_t)(amount * 30.0f);
    for (k = 0; k < nk; k++) {
        int32_t ax = SEA_X0 + (int32_t)(urand() % (uint32_t)(SEA_X1 - SEA_X0)), ay = SEA_Y0 + (int32_t)(urand() % (uint32_t)(SEA_Y1 - SEA_Y0));
        int32_t sx = ax * 2 / 3, sy = (ay - ay0) * 2 / 3, w = 2 + (int32_t)(urand() % 3u), q;
        uint16_t c = (urand() & 1u) ? HB_RGB(255, 236, 190) : HB_RGB(255, 205, 120);
        for (q = 0; q < w; q++) spt_add(sx + q, sy, dimc(c, (uint32_t)(5 + (urand() % 4u))));
    }
}
#define N_PUFF 10
static struct { float x, y, age; } pf[N_PUFF];
static uint32_t pf_seen, pf_next;
static void smoke_frame(int32_t ay0)
{
    uint32_t i;
    if (vis_kicks != pf_seen) {
        pf_seen = vis_kicks;
        pf[pf_next].x = 0.0f; pf[pf_next].y = 0.0f; pf[pf_next].age = 0.001f;
        pf_next = (pf_next + 1u) % N_PUFF;
    }
    for (i = 0; i < N_PUFF; i++) {
        int32_t cx, cy, r, dx, dy;
        uint32_t q;
        if (pf[i].age <= 0.0f) continue;
        pf[i].age += 0.03f;
        if (pf[i].age >= 1.0f) { pf[i].age = 0.0f; continue; }
        pf[i].y -= 0.7f;
        pf[i].x += 0.45f;
        cx = VES_X * 2 / 3 + (int32_t)pf[i].x;
        cy = (VES_Y - ay0) * 2 / 3 + (int32_t)pf[i].y;
        r = 1 + (int32_t)(pf[i].age * 4.0f);
        q = (uint32_t)(6.0f * (1.0f - pf[i].age)) + 1u;
        for (dy = -r; dy <= r; dy++)
            for (dx = -r; dx <= r; dx++)
                if (dx * dx + dy * dy <= r * r && ((dx + dy) & 1)) spt_add(cx + dx, cy + dy, dimc(HB_RGB(200, 180, 200), q));
    }
}
static void fireworks(float p, int32_t y_hi)
{
    static const int32_t BX[4] = {150, 205, 95, 180}, BY[4] = {22, 12, 30, 34};
    uint32_t b, k;
    for (b = 0; b < 4u; b++) {
        float t = (p - (float)b * 0.15f) * 1.7f, rad;
        uint32_t q;
        const uint8_t *tn = TINT[(b + vis_kicks) & 3u];
        if (t <= 0.0f || t >= 1.0f) continue;
        if (t < 0.15f) {
            int32_t y = y_hi - (int32_t)((float)(y_hi - BY[b] * y_hi / 96) * t / 0.15f);
            spt_add(BX[b], y, C_YELLOW);
            continue;
        }
        t = (t - 0.15f) / 0.85f;
        rad = 5.0f + 34.0f * (1.0f - (1.0f - t) * (1.0f - t));
        q = (uint32_t)(9.0f * (1.0f - t * t * t)) + 1u;
        if (q > 8u) q = 8u;
        for (k = 0; k < 28u; k++) {
            float a = (float)k * (1.0f / 28.0f), cx = fsin1(wrap1(a + 0.25f)), cy = fsin1(a);
            int32_t x = BX[b] + (int32_t)(cx * rad), y = BY[b] * y_hi / 96 + (int32_t)(cy * rad * 0.8f + t * t * 12.0f);
            uint16_t c = dimc(mixc(rgbf((float)tn[0], (float)tn[1], (float)tn[2]), C_WHITE, t < 0.2f ? 10u : 0u), q);
            spt_add(x, y, c); spt_add(x + 1, y, c); spt_add(x, y + 1, c); spt_add(x + 1, y + 1, dimc(c, 6u));
        }
    }
}
/* the confetti: paper squares thrown up, tumbling down */
#define N_CONF 90
static struct { float x, y, vx, vy; uint16_t c; uint8_t on; } cf[N_CONF];
static uint32_t cf_seen;
static void confetti_throw(float cx, float cy)
{
    static const uint16_t CC[6] = {HB_RGB(215, 30, 40), HB_RGB(250, 200, 40), HB_RGB(90, 175, 240), HB_RGB(255, 255, 255),
                                   HB_RGB(60, 180, 90), HB_RGB(235, 70, 130)};
    uint32_t i;
    for (i = 0; i < N_CONF; i++) {
        float a = (float)(urand() % 1000u) * 0.001f, sp = 2.0f + (float)(urand() % 100u) * 0.06f;
        cf[i].x = cx; cf[i].y = cy;
        cf[i].vx = fsin1(wrap1(a + 0.25f)) * sp;
        cf[i].vy = fsin1(a) * sp - 3.0f;
        cf[i].c = CC[urand() % 6u];
        cf[i].on = 1;
    }
}
static void confetti_frame(int32_t y_hi)
{
    uint32_t i;
    for (i = 0; i < N_CONF; i++) {
        int32_t x, y;
        if (!cf[i].on) continue;
        cf[i].vy += 0.35f;
        if (cf[i].vy > 3.0f) cf[i].vy = 3.0f;
        cf[i].vx *= 0.96f;
        cf[i].x += cf[i].vx + fsin1(wrap1((float)((i * 37u + vis_tick) & 63u) * (1.0f / 64.0f))) * 0.6f;
        cf[i].y += cf[i].vy;
        if (cf[i].y > (float)y_hi + 4.0f) { cf[i].on = 0; continue; }
        x = (int32_t)cf[i].x; y = (int32_t)cf[i].y;
        spt_add(x, y, cf[i].c); spt_add(x + 1, y, cf[i].c);
        if ((i + vis_tick) & 1u) { spt_add(x, y + 1, cf[i].c); spt_add(x + 1, y + 1, dimc(cf[i].c, 5u)); }
    }
}

/* ------------------------------------------------------------------------------------------------ the intro */
/* the name's syllables fall on the tarantella's eighths onto majolica tiles: Paz-zia-te Paz-zia, Paz-zia-ta-TA */
#define T_S0 450u
#define T_E 152u                                /* an eighth at 132 */
#define T_TA (T_S0 + 9u * T_E)
#define T_END (T_TA + 1700u)
static const uint8_t SYL_AT[9] = {0, 1, 2, 3, 4, 6, 7, 8, 9};         /* each syllable's eighth */
static const uint8_t SYL_NOTE[9] = {76, 81, 81, 76, 81, 76, 77, 76, 0};
static uint32_t splash_on, splash_t0, splash_last, intro_band;
static patch_t saved_p;
FI uint16_t tile_px(int32_t x, int32_t y, uint32_t lift)
{   /* a lemon-yellow tile, a cobalt ring, a white heart, the corners' quarter circles meeting the next tiles' */
    int32_t u = x % 30, v = y % 30, dx = u < 15 ? 15 - u : u - 15, dy = v < 15 ? 15 - v : v - 15, m = dx + dy;
    uint16_t c = C_YELLOW;
    if (m < 4) c = C_WHITE;
    else if (m >= 7 && m < 10) c = C_COBALT;
    else if (dx * dx + dy * dy >= 15 * 15 + 30) c = C_COBALT;
    else if (m >= 22) c = HB_RGB(60, 150, 210);
    return lift ? mixc(c, C_WHITE, lift) : c;
}
FI uint32_t syl_of(const uint8_t *cut, uint32_t ns, int32_t u)
{
    uint32_t k;
    for (k = 1; k <= ns; k++) if (u < cut[k]) return k - 1u;
    return ns - 1u;
}
static int32_t syl_dy(uint32_t t, uint32_t k)   /* how far above its place a syllable is: falling, then a bounce */
{
    uint32_t t0 = T_S0 + SYL_AT[k] * T_E;
    float p;
    if (t < t0 - 130u) return 999;
    if (t < t0) { p = (float)(t0 - t) / 130.0f; return -(int32_t)(p * p * 80.0f); }
    p = (float)(t - t0) / 160.0f;
    if (p < 1.0f) return -(int32_t)(fsin1(p * 0.5f) * 7.0f);
    return 0;
}
static void splash_rows(uint32_t t, uint32_t y0, uint32_t rows, int32_t shake)
{
    uint32_t yy, x, k = 0, lift = 0;
    int32_t x1 = 120 - L1_W / 2, y1 = 62, x2 = 120 - L2_W / 2, y2 = 118;
    for (k = 0; k < 9u; k++) { uint32_t t0 = T_S0 + SYL_AT[k] * T_E; if (t >= t0 && t < t0 + 120u) lift = 6u - (t - t0) / 20u; }
    for (yy = 0; yy < rows; yy++) {
        int32_t y = (int32_t)(y0 + yy);
        uint16_t *o = strip + yy * 240u;
        for (x = 0; x < 240u; x++) {
            int32_t xi = (int32_t)x + shake, u, v;
            uint16_t c = t >= T_TA ? mixc(tile_px(xi, y + (int32_t)((t - T_TA) / 30u), 0), C_RED, 11u) : tile_px(xi, y, lift);
            uint32_t a;
            /* the two lines: each syllable at its own height */
            u = xi - x1;
            if (u >= 0 && u < L1_W) {
                v = y - y1 - syl_dy(t, syl_of(L1_CUT, L1_NS, u));
                if (v >= 0 && v < L1_H) {
                    if ((a = nib(L1_O, L1_W, u, v)) != 0u) c = mixc(c, HB_RGB(20, 30, 90), a);
                    if ((a = nib(L1, L1_W, u, v)) != 0u) c = mixc(c, C_WHITE, a);
                }
            }
            u = xi - x2;
            if (u >= 0 && u < L2_W) {
                v = y - y2 - syl_dy(t, 5u + syl_of(L2_CUT, L2_NS, u));
                if (v >= 0 && v < L2_H) {
                    if ((a = nib(L2_O, L2_W, u, v)) != 0u) c = mixc(c, HB_RGB(20, 30, 90), a);
                    if ((a = nib(L2, L2_W, u, v)) != 0u) c = mixc(c, t >= T_TA ? C_YELLOW : C_RED, a);
                }
            }
            o[x] = SW(c);
        }
    }
    spt_put((int32_t)y0, (int32_t)rows);
}
static void draw_splash(uint32_t t)
{
    uint32_t y;
    int32_t shake = t >= T_TA && t < T_TA + 350u ? (int32_t)((hash32(t / 30u) & 7u) - 4u) : 0;
    n_spt = 0;
    if (t >= T_TA && cf_seen != 1u) { cf_seen = 1; confetti_throw(120.0f, 140.0f); }
    confetti_frame(240);
    for (y = 0; y < 240u; y += 16u) {
        splash_rows(t, y, 16u, shake);
        H->blit(0, (int32_t)y, 240, 16, strip);
    }
}
static void splash_sounds(uint32_t from, uint32_t to)
{
    uint32_t k;
    for (k = 0; k < 9u; k++) {
        uint32_t at = T_S0 + SYL_AT[k] * T_E - 20u;
        if (from < at && to >= at) push(EV_SYL, SYL_NOTE[k], k == 8u ? 9u : k == 0u || k == 3u || k == 5u ? 0u : k == 4u ? 1u : 2u);
    }
}

/* ------------------------------------------------------------------------------------------------ the panel */
/*   0..16   the scene, and the voice          16..100  the gulf           100..138  the chord, big
 * 138..160  the giro: this bar and the next three        160..240  the four musicians */
#define ST_Y 16
#define ST_H 84
#define ST_ART0 50
static const char *const VOCE_N[N_VOCE] = {"MANDOLINO", "CANTO", "FISARMONICA", "CLARINETTO", "PIANINO", "VIOLINO"};
static const char *const STILE_N[N_STILE] = {"TARANTELLA", "TAMMURRIATA", "CANZONE", "SERENATA", "VALZER", "MARCIA", "NEOMELODICO"};
static const char *const AMB_N[N_AMB] = {"STRADA", "CORTILE", "MARE", "GRAMMOFONO"};
static const char *const NOTE_N[12] = {"DO", "DO#", "RE", "MIb", "MI", "FA", "FA#", "SOL", "LAb", "LA", "SIb", "SI"};
static const char *const Q_N[N_Q] = {"MAGGIORE", "MINORE", "SETTIMA", "MINORE 6", "MAGGIORE", "DIMINUITO"};
static const char *const Q_S[N_Q] = {"", "-", "7", "-6", "", "DIM"};
static char toast[24];
static uint32_t toast_until;
static void say(const char *a, const char *b)
{
    char *d = toast;
    while (*a && d < toast + 22) *d++ = *a++;
    if (b) { if (d < toast + 22) *d++ = ' '; while (*b && d < toast + 22) *d++ = *b++; }
    *d = 0;
    toast_until = H->ms() + 1600u;
}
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
/* text of ours, scale z, into the strip at (x, y0 + ...) */
static void big_text(const char *s, int32_t x, int32_t y, int32_t z, uint16_t c, uint32_t y0, uint32_t rows)
{
    uint32_t len = slen(s), yy;
    int32_t xx;
    for (yy = 0; yy < rows; yy++) {
        int32_t r = ((int32_t)(y0 + yy) - y);
        if (r < 0 || r >= 7 * z) continue;
        for (xx = 0; xx < (int32_t)len * 6 * z && x + xx < 240; xx++)
            if (x + xx >= 0 && lit(s, len, xx / z, r / z)) strip[yy * 240u + (uint32_t)(x + xx)] = SW(c);
    }
}
static void chord_name(char *d, uint32_t root, uint32_t q, uint32_t short_)
{
    d = put_s(d, NOTE_N[root % 12u]);
    if (short_) put_s(d, Q_S[q < N_Q ? q : 0]);
}
static uint32_t drawn_chord = ~0u, drawn_giro = ~0u, drawn_mus[4], drawn_top = ~0u, need_full, t_frame;
static void draw_chord(void)
{
    uint32_t y, now = H->ms();
    char a[24], b[24], *p;
    uint32_t q = cur_q < N_Q ? cur_q : 0;
    int32_t w;
    for (y = 0; y < 38u; y += 16u) {
        uint32_t rows = 38u - y < 16u ? 38u - y : 16u, i;
        uint32_t y0 = 100u + y;
        uint16_t bg = toast_until > now ? C_COBALT : C_BLACK;
        for (i = 0; i < rows * 240u; i++) strip[i] = SW(bg);
        if (toast_until > now) {                /* a button's word, big and alone */
            w = (int32_t)slen(toast) * 12;
            big_text(toast, 120 - w / 2, 112, 2, C_WHITE, y0, rows);
        } else if (chord_on) {
            chord_name(a, cur_root, q, 0);
            big_text(a, 8, 104, 4, C_YELLOW, y0, rows);
            w = (int32_t)slen(a) * 24 + 8;
            big_text(Q_N[q], 8 + w, 106, 2, q == Q_NAP ? C_ORANGE : C_CREAM, y0, rows);
        } else {
            big_text(D.mano ? "ACCORDI SOTTO IL DO" : "PLAY: SI COMINCIA", 8, 106, 2, C_GREY, y0, rows);
        }
        H->blit(0, (int32_t)y0, 240, (int32_t)rows, strip);
    }
    if (toast_until <= now) {                   /* the style and the tempo, small, under the chord */
        p = put_s(b, STILE_N[D.stile]);
        p = put_s(p, "  ");
        p = put_u(p, (uint32_t)((float)P.tempo * tmul + 0.5f));
        put_s(p, " BPM");
        int32_t x = 8 + (chord_on ? (int32_t)slen(a) * 24 + 8 : 0);
        H->text(x, 120, 236 - x, 0, b, acc_on ? C_ORANGE : C_GREY, 0);
    }
}
static void draw_giro(void)
{   /* four boxes: the bar that sounds and the three to come, a line under it filling with the beat */
    uint32_t y, k, i;
    for (y = 0; y < 22u; y += 11u) {
        uint32_t y0 = 138u + y;
        for (i = 0; i < 11u * 240u; i++) strip[i] = SW(C_BLACK);
        for (k = 0; k < 4u; k++) {
            int32_t x0 = (int32_t)k * 60 + 2, xx;
            char s[12];
            uint16_t bg = k ? HB_RGB(28, 34, 60) : (fin ? C_RED : C_YELLOW), fg = k ? C_CREAM : C_NAVY;
            if (D.mano) { if (k) continue; chord_name(s, cur_root, cur_q, 1); }
            else if (fin && k == 0u) put_s(s, fin == 3u ? "TA!" : "FINE");
            else {
                const gch_t *g = giro_at(giro_i + k);
                chord_name(s, pc12((int32_t)D.key + g->d), g->q, 1);
            }
            for (i = 0; i < 11u; i++) {
                uint32_t yy = y0 + i;
                if (yy < 139u || yy > 157u) continue;
                for (xx = x0; xx < x0 + 56; xx++) strip[i * 240u + (uint32_t)xx] = SW(bg);
                if (!k && yy >= 155u) {
                    int32_t f = (int32_t)(vis_step * 56u / (D.barlen ? D.barlen : 16u));
                    for (xx = x0; xx < x0 + f; xx++) strip[i * 240u + (uint32_t)xx] = SW(C_RED);
                }
            }
            if (slen(s) <= 4u) big_text(s, x0 + 28 - (int32_t)slen(s) * 6, 141, 2, fg, y0, 11u);
            else big_text(s, x0 + 28 - (int32_t)slen(s) * 3, 144, 1, fg, y0, 11u);
        }
        if (D.mano) big_text("A MANO", 132, 141, 2, C_GREY, y0, 11u);
        H->blit(0, (int32_t)y0, 240, 11, strip);
    }
}
static const char *mus_name(uint32_t k)
{
    static const char *const N[4] = {"CHITARRA", "SECONDA", "TAMMORRA", "PAZZIA"};
    if (k == 0u && D.stile == ST_MARCIA) return "OTTONI";
    if (k == 2u && D.stile == ST_MARCIA) return "GRANCASSA";
    if (k == 2u && D.stile == ST_NEOMELODICO) return "BATTERIA";
    return N[k];
}
static void draw_musician(uint32_t k, uint32_t v, float pulse_)
{
    int32_t x = (int32_t)(k & 1u) * 120, y = 162 + (int32_t)(k >> 1) * 39, w;
    char t[8];
    uint16_t c = MUS_C[k];
    H->fill(x, y, 120, 38, C_BLACK);
    H->fill(x + 4, y + 4, 8, 8, v ? mixc(dimc(c, 3u), c, (uint32_t)(pulse_ * 16.0f) > 16u ? 16u : (uint32_t)(pulse_ * 16.0f)) : HB_RGB(40, 40, 50));
    H->text(x + 16, y, 100, 0, mus_name(k), v ? C_CREAM : C_GREY, 0);
    put_u(t, v);                                /* the bar, and its number beside it */
    w = (int32_t)v * 80 / 100;
    H->fill(x + 6, y + 24, 80, 8, HB_RGB(30, 30, 42));
    H->fill(x + 6, y + 24, w, 8, c);
    H->text(x + 88, y + 20, 28, 0, t, v ? c : C_GREY, 2);
}
static void draw_top(void)
{
    char s[24], *p = s;
    H->fill(0, 0, 240, 16, C_BLACK);
    if (set.preset >= N_PRESETS) { p = put_s(p, "U"); p = put_u(p, set.preset - N_PRESETS + 1u); }
    else { if (set.preset < 9u) *p++ = '0'; p = put_u(p, set.preset + 1u); }
    p = put_s(p, " ");
    put_s(p, P.name);
    H->text(4, 0, 130, 0, s, C_CREAM, 0);
    H->text(120, 0, 116, 0, VOCE_N[D.lead], C_AZZ, 2);
}
static void stage_rows(uint32_t y0, uint32_t rows)
{
    uint32_t yy, x;
    for (yy = 0; yy < rows; yy++) {
        int32_t ay = ST_ART0 + (int32_t)(y0 + yy) * 3 / 2;
        uint16_t *o = strip + yy * 240u;
        for (x = 0; x < 240u; x++) o[x] = SW(lut[art_ix((int32_t)x * 3 / 2, ay)][glow_x[x]]);
    }
}
static void draw_stage(void)
{
    uint32_t now = H->ms(), y;
    L.hot = clampf(0.85f + vis_beat * 0.4f + vis_peak * 0.15f, 0.7f, 1.4f);
    L.warm = clampf(0.92f + vis_peak * 0.25f + (float)(hash32(now / 160u) & 7u) * 0.012f, 0.8f, 1.3f);
    L.tint = vis_kicks;
    build_lut();
    glow_columns();
    n_spt = 0;
    glints(ST_ART0, vis_gl + vis_peak * 0.3f);
    smoke_frame(ST_ART0);
    if (vis_magic > 0.0f) fireworks(vis_magic, ST_H);
    if (vis_ta > 0.9f && cf_seen != 2u) { cf_seen = 2; confetti_throw(120.0f, 60.0f); }
    if (vis_ta <= 0.0f && cf_seen == 2u) cf_seen = 0;
    confetti_frame(ST_H);
    for (y = 0; y < ST_H; y += 14u) {
        uint32_t yy, x;
        stage_rows(y, 14u);
        if (vis_ta > 0.0f) {                    /* the finale: the name's last word stamped on the gulf */
            int32_t x2 = 120 - L2_W / 2, y2 = 42 - L2_H / 2;
            for (yy = 0; yy < 14u; yy++) {
                int32_t v = (int32_t)(y + yy) - y2;
                if (v < 0 || v >= L2_H) continue;
                for (x = 0; x < (uint32_t)L2_W; x++) {
                    uint32_t a, xi = (uint32_t)x2 + x;
                    uint16_t c = SW(strip[yy * 240u + xi]);
                    if ((a = nib(L2_O, L2_W, (int32_t)x, v)) != 0u) c = mixc(c, HB_RGB(20, 30, 90), a);
                    if ((a = nib(L2, L2_W, (int32_t)x, v)) != 0u) c = mixc(c, C_YELLOW, a);
                    strip[yy * 240u + xi] = SW(c);
                }
            }
        }
        spt_put((int32_t)y, 14);
        H->blit(0, ST_Y + (int32_t)y, 240, 14, strip);
    }
}
static uint8_t key_held[27];
static void leds(void)
{
    uint32_t i;
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_FX, HB_BTN_LFO, HB_BTN_ENV, HB_BTN_SEQ, HB_BTN_PLAY, HB_BTN_REC,
                                   HB_BTN_ARP, HB_BTN_SAVE, HB_BTN_SEL, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = (b == HB_BTN_PLAY && run) || (b == HB_BTN_REC && fin) || (b == HB_BTN_ARP && D.mano) ||
                                   (b == HB_BTN_ENV && hold) || (b == HB_BTN_LFO && D.minor) || (b == HB_BTN_SEL && acc_on);
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) {
        uint32_t n = 29u + 12u * (set.oct < 5u ? set.oct : 2u) + i, on = 0, j;
        if (key_held[i] != HB_NO_NOTE) on = 1;
        for (j = 0; j < NV && !on; j++) if (vis_amp[j] > 0.02f && vis_note[j] == n) on = 1;
        H->led(HB_LED_KEY(i), on ? 2u : 0u);
    }
}
static void end_splash(void);
static void end_intro(void)
{
    if (!intro_band) return;
    intro_band = 0;
    push(EV_ALLOFF, 0, 0);
    push(EV_RUN, 0, 0);
    P = saved_p;
    patch_rev++;
    need_full = 1;
    show_name();
}
static void draw(uint32_t full)
{
    uint32_t now = H->ms(), k, top, cs, gs_;
    hb_key0(H, (int32_t)(29u + 12u * (set.oct < 5u ? set.oct : 2u)));
    if (splash_on) {
        uint32_t t = now - splash_t0;
        if (t < T_END && HB_HOST_HAS(H, blit)) {
            if (now - t_frame >= 40u || full) {
                t_frame = now;
                vis_tick++;
                splash_sounds(splash_last, t);
                splash_last = t;
                draw_splash(t);
            }
            return;
        }
        end_splash();
    }
    if (intro_band && intro_done) end_intro();
    if (need_full) { need_full = 0; full = 1; }
    if (full) {
        H->fill(0, 0, 240, 240, C_BLACK);
        drawn_chord = drawn_giro = drawn_top = ~0u;
        for (k = 0; k < 4u; k++) drawn_mus[k] = ~0u;
        t_frame = 0;
    }
    top = D.lead | set.preset << 4 | (uint32_t)(P.name[0] + P.name[1] * 7 + P.name[2] * 31) << 12;
    if (top != drawn_top) { drawn_top = top; draw_top(); }
    cs = cur_root | cur_q << 4 | chord_on << 8 | D.stile << 9 | (uint32_t)((float)P.tempo * tmul) << 13 | acc_on << 22 |
         (toast_until > now ? 1u : 0u) << 23 | D.mano << 24 | (uint32_t)(toast[0] + toast[1] + toast[3]) << 25;
    if (cs != drawn_chord) { drawn_chord = cs; draw_chord(); }
    gs_ = giro_i | vis_step << 4 | D.stile << 9 | D.key << 12 | D.minor << 16 | D.mano << 17 | fin << 18 | cur_root << 20 | cur_q << 24 | D.song << 28;
    if (gs_ != drawn_giro) { drawn_giro = gs_; draw_giro(); }
    if (now - t_frame >= 45u) {
        static const uint8_t *const V[4] = {&P.chit, &P.sec, &P.tamm, &P.pazzia};
        t_frame = now;
        if (HB_HOST_HAS(H, blit)) draw_stage();
        for (k = 0; k < 4u; k++) {
            uint32_t pq = (uint32_t)(clampf(vis_mus[k], 0.0f, 1.0f) * 8.0f), st = *V[k] | pq << 8 | D.stile << 12;
            if (st != drawn_mus[k]) { drawn_mus[k] = st; draw_musician(k, *V[k], vis_mus[k]); }
        }
        leds();
#ifdef PAZZ_PROFILE
        {
            char pt[24], *pp = put_s(pt, "CPU ");
            pp = put_u(pp, prof_now);
            pp = put_s(pp, " MAX ");
            put_u(pp, prof_max);
            H->text(4, 84, 150, 0, pt, C_WHITE, 0);
        }
#endif
    }
    if (dirty && now - t_save > 2000u) {
        set.magic = SET_MAGIC;
        set.p = P;
        if (!intro_band) H->save(&set, sizeof set);
        dirty = 0;
    }
}

/* ------------------------------------------------------------------------------------------------ the controls */
static void end_splash(void)
{
    if (!splash_on) return;
    splash_on = 0;
    need_full = 1;
    intro_band = 1;                             /* the band plays its four bars on the panel */
    push(EV_ALLOFF, 0, 0);
    push(EV_INTRO, 0, 0);
}
static void stop_intro(void) { if (splash_on) { splash_on = 0; intro_band = 1; } end_intro(); }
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
    switch (HB_EV_KIND(ev)) {
    case HB_EV_KEY_DOWN: stop_intro(); key_down(id, (uint32_t)arg); return;
    case HB_EV_KEY_UP: key_up(id); return;
    case HB_EV_BTN_DOWN:
        if (splash_on || intro_band) { stop_intro(); return; }
        switch (id) {
        case HB_BTN_EDIT: P.lead = (uint8_t)((P.lead + 1u) % N_VOCE); push(EV_ALLOFF, 0, 0); say(VOCE_N[P.lead], 0); break;
        case HB_BTN_FX: P.amb = (uint8_t)((P.amb + 1u) % N_AMB); say(AMB_N[P.amb], 0); break;
        case HB_BTN_LFO: P.minor ^= 1u; say(P.minor ? "MINORE" : "MAGGIORE", 0); break;
        case HB_BTN_ARP: P.mano ^= 1u; say(P.mano ? "A MANO" : "GIRO", 0); break;
        case HB_BTN_ENV: push(EV_HOLD, !latch, 0); say(hold ? "HOLD NO" : "HOLD", 0); return;
        case HB_BTN_SEQ: P.stile = (uint8_t)((P.stile + 1u) % N_STILE); say(STILE_N[P.stile], 0); break;
        case HB_BTN_PLAY: push(EV_RUN, !run, 0); return;
        case HB_BTN_REC: push(EV_FINALE, 0, 0); say("FINALE!", 0); return;
        case HB_BTN_SEL: push(EV_PAZZ, 0, 0); say("PAZZIATA!", 0); return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            say("SALVATO IN U", 0);
            toast[12] = (char)('1' + u); toast[13] = 0;
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "pazziate: saved" : "pazziate: save failed");
            break;
        }
        case HB_BTN_OCT_DOWN: if (set.oct > 0u) set.oct--; break;
        case HB_BTN_OCT_UP: if (set.oct < 4u) set.oct++; break;
        default: return;
        }
        touched();
        return;
    case HB_EV_ENC:
        if (splash_on || intro_band) { stop_intro(); return; }
        switch (id) {
        case HB_ENC_PRESETS: {
            int32_t v = (int32_t)set.preset + (arg > 0 ? 1 : -1);
            push(EV_ALLOFF, 0, 0);
            load_preset((uint32_t)(v < 0 ? 0 : v > N_PRESETS + N_USER - 1 ? N_PRESETS + N_USER - 1 : v));
            return;
        }
        case HB_ENC_ALGORITHM: knob(&P.tempo, arg, 50, 200); return;
        case HB_ENC_SELECT: knob(&P.stile, arg > 0 ? 1 : -1, 0, N_STILE - 1); say(STILE_N[P.stile], 0); return;
        case HB_ENC_KNOB1: knob(&P.chit, arg, 0, 100); return;
        case HB_ENC_KNOB2: knob(&P.sec, arg, 0, 100); return;
        case HB_ENC_KNOB3: knob(&P.tamm, arg, 0, 100); return;
        case HB_ENC_KNOB4: knob(&P.pazzia, arg, 0, 100); return;
        default: return;
        }
    default: return;
    }
}
static void midi(uint32_t st_, uint32_t d1, uint32_t d2)
{
    switch (st_ & 0xF0u) {
    case 0x90: if (d2) stop_intro(); push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = ((float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f)); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) { stop_intro(); push(EV_ALLOFF, 0, 0); load_preset(d1); } break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (1.0f / 127.0f) * 0.6f; break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:
        if (st_ == 0xF8u) {
            uint32_t per = D.spb == 3u ? 8u : 6u;
            clk_cnt++; clk_seen = sample_ctr ? sample_ctr : 1u;
            if (clk_cnt % per == 0u) pending_steps++;
        }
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
static void note(uint32_t ch, uint32_t key, uint32_t vel) { if (vel) stop_intro(); push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
static void cc(uint32_t ch, uint32_t num, uint32_t val) { midi(0xB0u | ch, num, val); }

/* a sound read from flash, back inside its ranges: a bank written by another version, or damaged, must not index
 * past a table or wrap a tempo */
static void patch_fix(patch_t *p)
{
    if (p->lead >= N_VOCE) p->lead = 0;
    if (p->chit > 100u) p->chit = 100;
    if (p->sec > 100u) p->sec = 100;
    if (p->tamm > 100u) p->tamm = 100;
    if (p->pazzia > 100u) p->pazzia = 100;
    if (p->tempo < 50u) p->tempo = 50;
    if (p->tempo > 200u) p->tempo = 200;
    if (p->stile >= N_STILE) p->stile = 0;
    if (p->amb >= N_AMB) p->amb = 0;
    p->mano = p->mano ? 1u : 0u;
    p->minor = p->minor ? 1u : 0u;
    p->key %= 12u;
    if (p->song > N_SONG) p->song = 0;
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
    static const float JG_HZ[4] = {3150.0f, 4280.0f, 5370.0f, 6930.0f};
    uint32_t i;
    H = h;
    hb_play_entry(H, key_play);
    for (i = 0; i < 27u; i++) key_held[i] = HB_NO_NOTE;
    for (i = 0; i < 4u; i++) reso_set(&jg[i], JG_HZ[i], 0.035f + 0.006f * (float)i);
    reso_set(&cn[0], 2350.0f, 0.005f);
    reso_set(&cn[1], 3420.0f, 0.004f);
    reso_set(&tb[0], 920.0f, 0.014f);
    reso_set(&tb[1], 1380.0f, 0.01f);
    reso_set(&pt[0], 3810.0f, 0.5f);
    reso_set(&pt[1], 5230.0f, 0.4f);
    reso_set(&pt[2], 7480.0f, 0.3f);
    for (i = 0; i < 6u; i++) { gnote[i] = 0; gs[i].d = 100.0f; gs[i].g = 0.99f; }
    for (i = 0; i < NV; i++) { vo[i].a.d = vo[i].b.d = 100.0f; }
    sc.a.d = sc.b.d = bks.d = 100.0f;
    if (H->bank_load(&bank, sizeof bank) || bank.magic != BANK_MAGIC) {
        for (i = 0; i < N_USER; i++) bank.p[i] = PRESETS[i];
        bank.magic = BANK_MAGIC;
    }
    if (H->load(&set, sizeof set) || set.magic != SET_MAGIC) {
        set.magic = SET_MAGIC;
        set.preset = 0;
        set.oct = 2;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    saved_p = set.p;
    saved_p.name[12] = 0;
    P = PRESETS[0];                             /* the intro plays on the first scene, in A minor */
    P.key = 9;
    derive();
    derived_rev = patch_rev;
    step = D.barlen - 1u;
    run = 0; hold = latch = ped = 0; n_held = 0; n_phys = 0; dirty = 0;
    splash_on = HB_HOST_HAS(H, blit) ? 1u : 0u;
    if (!splash_on) { P = saved_p; patch_rev++; }
    splash_t0 = H->ms();
    splash_last = 0;
    show_name();
    H->log("pazziate: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; }

HB_DESC = {HB_ABI, "PAZZIATE PAZZIA", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
