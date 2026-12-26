/* SPDX-License-Identifier: GPL-3.0-only */
/* HERO'S JOURNEY: an instrument for medieval music, for fm1-dock, made for Emuwave.
 *
 * Twelve stages of the hero's journey, each a sound to play: an instrument of the time, a church mode, a dance, a room.
 *   I    ORDINARY WORLD  a lute          VII  THE CAVE      a portative organ
 *   II   THE CALL        a horn          VIII THE ORDEAL    bagpipes
 *   III  THE REFUSAL     a harp          IX   THE REWARD    a psaltery
 *   IV   THE MENTOR      monks           X    THE ROAD BACK a flute
 *   V    THE THRESHOLD   a hurdy-gurdy   XI   RESURRECTION  bells
 *   VI   THE TRIALS      a shawm         XII  THE RETURN    a vielle
 * What makes it medieval is in the playing: every key falls in the mode (a key outside it plays its neighbour with a
 * grace); ORGANUM adds the voices of the time (parallel fifths and fourths, gymel, fauxbourdon, discant in contrary
 * motion); CANON sings your line again some beats later, as a rota does; a bourdon (drone), with the hurdy-gurdy's
 * buzzing bridge; the six rhythmic modes and the dances; Pythagorean tuning; and a MINSTREL who improvises estampies,
 * each phrase twice, with an open ending and then a closed one, and who falls silent while you play.
 *
 * The panel (HB_F_PANEL: all of it ours; HOME held 1.5 s opens fm1-dock's list):
 *   Keys          play; OCT- / OCT+ the octave
 *   EDIT VOICE    TONE, ATTACK, RELEASE, VIBRATO                        ALGORITHM the breath (bow, bellows, touch)
 *   ENV GRACES    GRACE, OFTEN, SPEED, BREATH                           SELECT another instrument for the stage
 *   GLO MODE      MODE, FINALIS, KEYS, TUNING
 *   LFO ORGANUM   ORGANUM, VOICES, CANON, C.LEVEL
 *   FX ABBEY      ABBEY, DRONE, D.LEVEL, BUZZ
 *   SEQ DANCE     DANCE, TEMPO, DRUMS, BUSY
 *   PLAY the band (drums and drone); ARP the minstrel; SEL the drone held; REC HOLD
 *   PRESETS       the twelve stages, then USER 1-4; SAVE: the sound into a USER slot
 * MIDI: notes, the pitch wheel, CC 1 vibrato, CC 7 volume, CC 11 the breath, CC 64 sustain, PC the stage; start /
 * continue / stop and the clock (F8) run the band.
 *
 * The screen: a page of a manuscript. The stage's miniature, its gold leaf catching the light as you play; your notes
 * as square neumes on a four-line staff; in the lower margin the beast that plays the stage's instrument, and a
 * rabbit knight jousting with a snail, a bar of the dance long (painted with ChatGPT's image generator).
 *
 * Floats (single precision, the FPU's), no double, no libm. */
#include <stdint.h>
#include "hb_module.h"
#include "herosjourney_art.h"

#define SR 44100.0f
#define ISR (1.0f / 44100.0f)
#define NV 12
#define BLK 16
#define PI 3.14159265f
#define FI static inline __attribute__((always_inline))
#define DNZ 1e-18f

/* ------------------------------------------------------------------------------------------------ the instruments */
enum { I_LUTE, I_HORN, I_HARP, I_MONKS, I_HURDY, I_SHAWM, I_ORGAN, I_PIPES, I_PSALTERY, I_FLUTE, I_BELLS, I_VIELLE, N_INST };
enum { K_WAVE, K_PLUCK, K_BELL };
#define F_DUO 1u                                /* two strings or singers a note, a little apart */
#define F_FLAT 2u                               /* no touch: the wind or the wheel is as strong for every key */
#define F_BLOOM 4u                              /* brighter as it gets louder (a horn) */
#define F_ALIVE 8u                              /* each voice wanders in pitch (singers, a bow) */
typedef struct {
    const char *name;
    uint8_t kind, flags;
    float trim;                                 /* its level beside the others */
    float dry, f[3], q[3], g[3];                /* the body: three resonances and what goes around them */
    float cut;                                  /* the voice's lowpass, Hz at TONE 50 */
    float t60, damp, pick;                      /* strings: seconds of ring at middle C, the loop's lowpass, the pluck's */
} inst_t;
static const inst_t INST[N_INST] = {
    {"LUTE", K_PLUCK, F_DUO, 2.2f, 0.75f, {165, 420, 2100}, {2.0f, 2.0f, 1.2f}, {0.7f, 0.5f, 0.35f}, 3000, 4.5f, 0.31f, 0.40f},
    {"HORN", K_WAVE, F_BLOOM, 1.0f, 0.55f, {380, 760, 1500}, {2.0f, 2.5f, 2.5f}, {0.7f, 0.7f, 0.4f}, 1900, 0, 0, 0},
    {"HARP", K_PLUCK, 0, 3.0f, 0.95f, {180, 380, 1500}, {1.5f, 1.5f, 1.2f}, {0.35f, 0.3f, 0.2f}, 2600, 8.0f, 0.24f, 0.17f},
    {"MONKS", K_WAVE, F_DUO | F_ALIVE, 1.9f, 0.06f, {430, 820, 2550}, {5.0f, 6.0f, 9.0f}, {1.6f, 1.1f, 0.4f}, 5200, 0, 0, 0},
    {"HURDY-GURDY", K_WAVE, F_DUO | F_FLAT, 1.0f, 0.5f, {340, 1150, 2900}, {3.0f, 2.5f, 3.0f}, {0.7f, 0.9f, 0.7f}, 5200, 0, 0, 0},
    {"SHAWM", K_WAVE, F_FLAT, 1.0f, 0.25f, {1150, 2300, 3500}, {3.0f, 4.0f, 4.0f}, {1.4f, 0.9f, 0.5f}, 7000, 0, 0, 0},
    {"PORTATIVE", K_WAVE, F_FLAT, 0.66f, 1.0f, {500, 1100, 2400}, {1.5f, 1.5f, 1.5f}, {0.15f, 0.2f, 0.2f}, 5600, 0, 0, 0},
    {"BAGPIPES", K_WAVE, F_FLAT, 1.0f, 0.3f, {900, 1750, 3300}, {3.0f, 3.5f, 4.0f}, {0.9f, 1.1f, 0.7f}, 7000, 0, 0, 0},
    {"PSALTERY", K_PLUCK, F_DUO, 2.1f, 0.8f, {500, 1800, 3800}, {1.5f, 1.5f, 1.5f}, {0.25f, 0.4f, 0.3f}, 6000, 7.0f, 0.13f, 0.62f},
    {"FLUTE", K_WAVE, F_ALIVE, 0.92f, 1.0f, {600, 1300, 2600}, {1.5f, 1.5f, 1.5f}, {0.15f, 0.15f, 0.2f}, 5000, 0, 0, 0},
    {"BELLS", K_BELL, 0, 0.62f, 1.0f, {500, 1300, 2600}, {1.0f, 1.0f, 1.0f}, {0.0f, 0.0f, 0.0f}, 5000, 0, 0, 0},
    {"VIELLE", K_WAVE, F_ALIVE, 1.0f, 0.45f, {290, 680, 2350}, {3.0f, 3.0f, 2.5f}, {0.9f, 0.7f, 0.8f}, 4200, 0, 0, 0},
};

/* ------------------------------------------------------------------------------------------------ the music's rules */
enum { MO_DORIAN, MO_PHRYGIAN, MO_LYDIAN, MO_MIXOLYD, MO_AEOLIAN, MO_IONIAN, N_MODE };
static const char *const MODE_N[N_MODE] = {"DORIAN", "PHRYG", "LYDIAN", "MIXOLYD", "AEOLIAN", "IONIAN"};
static const uint16_t MODE_M[N_MODE] = {       /* bit n: n semitones over the finalis */
    1u | 1u << 2 | 1u << 3 | 1u << 5 | 1u << 7 | 1u << 9 | 1u << 10,
    1u | 1u << 1 | 1u << 3 | 1u << 5 | 1u << 7 | 1u << 8 | 1u << 10,
    1u | 1u << 2 | 1u << 4 | 1u << 6 | 1u << 7 | 1u << 9 | 1u << 11,
    1u | 1u << 2 | 1u << 4 | 1u << 5 | 1u << 7 | 1u << 9 | 1u << 10,
    1u | 1u << 2 | 1u << 3 | 1u << 5 | 1u << 7 | 1u << 8 | 1u << 10,
    1u | 1u << 2 | 1u << 4 | 1u << 5 | 1u << 7 | 1u << 9 | 1u << 11,
};
static const char *const NOTE_N[12] = {"C", "C#", "D", "Eb", "E", "F", "F#", "G", "Ab", "A", "Bb", "B"};
static const char *const KEYS_N[2] = {"MODAL", "FICTA"};       /* every key in the mode, or as written */
static const char *const TUNE_N[2] = {"EQUAL", "PYTHAG"};
/* pure fifths stacked from the finalis, against equal temperament, in cents */
static const float PYTH[12] = {0, -9.8f, 3.9f, -5.9f, 7.8f, -2.0f, 11.7f, 2.0f, -7.8f, 5.9f, -3.9f, 9.8f};
enum { GR_OFF, GR_PLICA, GR_MORDENT, GR_TRILL, GR_TURN, N_GRACE };
static const char *const GRACE_N[N_GRACE] = {"OFF", "PLICA", "MORDENT", "TRILL", "TURN"};
static const int8_t GRACE_S[N_GRACE][7] = {    /* steps of the mode from the note; 99 ends on it */
    {99}, {-1, 99}, {0, -1, 99}, {1, 0, 1, 0, 1, 99}, {1, 0, -1, 99}};
enum { OR_OFF, OR_FIFTH, OR_FOURTH, OR_COMPOS, OR_GYMEL, OR_FAUX, OR_DISCANT, N_ORG };
static const char *const ORG_N[N_ORG] = {"OFF", "FIFTHS", "FOURTHS", "COMPOS", "GYMEL", "FAUXBRD", "DISCANT"};
#define N_CANON 11
static const char *const CANON_N[N_CANON] = {"OFF", "1", "2", "3", "4", "6", "8", "2 AT V", "4 AT V", "8 AT V", "4 VIII"};
static const uint8_t CANON_B[N_CANON] = {0, 1, 2, 3, 4, 6, 8, 2, 4, 8, 4}, CANON_AT[N_CANON] = {0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 2};
enum { DR_OFF, DR_ROOT, DR_FIFTH, DR_FOURTH, DR_OCTAVE, N_DRONE };
static const char *const DRONE_N[N_DRONE] = {"OFF", "ROOT", "FIFTH", "FOURTH", "OCTAVE"};
static const int8_t DRONE_S[N_DRONE][3] = {{0, 0, 0}, {0, 12, 0}, {-12, 0, 7}, {-5, 0, 12}, {-12, 0, 12}};
static const float DRONE_G[N_DRONE][3] = {{0, 0, 0}, {0.75f, 0.3f, 0.35f}, {0.55f, 0.5f, 0.42f}, {0.5f, 0.55f, 0.25f}, {0.55f, 0.55f, 0.3f}};

/* the dances: a character a step, X a beat, x a soft one; the tabor, the nakers, the jingles, the clapper */
typedef struct { const char *name, *l[4]; uint8_t len, spb; } dance_t;
enum { DA_OFF, DA_1, DA_2, DA_3, DA_4, DA_5, DA_6, DA_ESTAMPIE, DA_SALTARELLO, DA_TROTTO, DA_DUCTIA, DA_MARCH, DA_PROCESSION, N_DANCE };
static const dance_t DANCE[N_DANCE] = {
    {"OFF", {"", "", "", ""}, 12, 3},
    {"MODE I", {"X.....x.....", "..x..x..x..x", "X.xX.xX.xX.x", "............"}, 12, 3},      /* trochee: long, short */
    {"MODE II", {"X.....x.....", ".x..x..x..x.", "xX.xX.xX.xX.", "............"}, 12, 3},     /* iamb: short, long */
    {"MODE III", {"X.....X.....", "...xx....xx.", "X..xX.X..xX.", "............"}, 12, 3},    /* dactyl: 3 1 2 */
    {"MODE IV", {"X.....X.....", ".x....xx....", "xX.X..xX.X..", "............"}, 12, 3},     /* anapaest: 1 2 3 */
    {"MODE V", {"X.....X.....", "...x.....x..", "X..X..X..X..", "............"}, 12, 3},      /* spondee: long, long */
    {"MODE VI", {"X.....X.....", "...X.....X..", "XxxXxxXxxXxx", "............"}, 12, 3},     /* tribrach: all short */
    {"ESTAMPIE", {"X..x.xX..X..", "..x..x..x.xx", "x.xX.xx.xX.x", "............"}, 12, 3},
    {"SALTAREL", {"X.xX..X.xX.x", "...X.....Xxx", "XxxXxxXxxXxx", "............"}, 12, 3},
    {"TROTTO", {"X..X.xX..X.x", "..x.x...x.x.", "X.xX.xX.xX.x", "x..x..x..x.."}, 12, 3},
    {"DUCTIA", {"X.....x.X.......", "....X.......X.x.", "x.x.x.x.x.x.x.x.", "............"  "...."}, 16, 4},
    {"MARCH", {"X...X...X.x.X...", "X.xxX.xxX.xxXxxx", "................", "................"}, 16, 4},
    {"PROCESS", {"X.......x.......", "................", "........x.......", "X..............."}, 16, 4},
};

/* ------------------------------------------------------------------------------------------------ the patch */
typedef struct {
    uint8_t tone, attack, release, vibrato;
    uint8_t grace, often, speed, breath;
    uint8_t mode, finalis, keys, tuning;
    uint8_t organum, voices, canon, clevel;
    uint8_t abbey, drone, dlevel, buzz;
    uint8_t dance, tempo, drums, busy;
    uint8_t inst, stage, pad[2];
    char name[12];
} patch_t;
#define N_PRESETS 12
#define N_USER 4
static const patch_t PRESETS[N_PRESETS] = {
    /* ton atk rel vib   grace      oft spd brt   mode       fin key tun   organum     voi can clv   aby drone      dlv buz   dance         bpm drm bsy  inst stage */
    {50, 0,  45, 0,   GR_MORDENT, 18, 65, 0,   MO_IONIAN, 0, 0, 1,   OR_OFF, 60, 0, 60,      28, DR_ROOT, 25, 0,    DA_DUCTIA, 104, 60, 45,  I_LUTE, 0, {0}, "STAGE I"},
    {55, 22, 28, 12,  GR_OFF, 20, 50, 12,      MO_MIXOLYD, 7, 0, 1,  OR_FOURTH, 65, 0, 60,   52, DR_ROOT, 30, 0,    DA_MARCH, 100, 75, 25,   I_HORN, 1, {0}, "STAGE II"},
    {45, 0,  80, 0,   GR_OFF, 20, 50, 0,       MO_AEOLIAN, 9, 0, 1,  OR_OFF, 60, 3, 55,      55, DR_OFF, 30, 0,     DA_5, 66, 40, 35,        I_HARP, 2, {0}, "STAGE III"},
    {50, 45, 50, 18,  GR_PLICA, 12, 25, 10,    MO_DORIAN, 2, 0, 1,   OR_FOURTH, 75, 0, 60,   85, DR_FIFTH, 45, 0,   DA_PROCESSION, 58, 55, 20, I_MONKS, 3, {0}, "STAGE IV"},
    {55, 8,  15, 15,  GR_MORDENT, 30, 70, 8,   MO_DORIAN, 2, 0, 1,   OR_OFF, 60, 0, 60,      35, DR_FIFTH, 60, 65,  DA_TROTTO, 116, 65, 70,  I_HURDY, 4, {0}, "STAGE V"},
    {50, 5,  10, 14,  GR_MORDENT, 35, 75, 6,   MO_MIXOLYD, 7, 0, 1,  OR_OFF, 60, 0, 60,      32, DR_FIFTH, 35, 0,   DA_ESTAMPIE, 108, 80, 75, I_SHAWM, 5, {0}, "STAGE VI"},
    {42, 14, 30, 0,   GR_OFF, 20, 50, 22,      MO_PHRYGIAN, 4, 0, 1, OR_DISCANT, 80, 0, 60,  78, DR_OCTAVE, 35, 0,  DA_5, 62, 45, 20,        I_ORGAN, 6, {0}, "STAGE VII"},
    {55, 3,  6,  0,   GR_TURN, 40, 85, 0,      MO_PHRYGIAN, 4, 0, 1, OR_OFF, 60, 0, 60,      38, DR_FIFTH, 65, 35,  DA_SALTARELLO, 132, 85, 85, I_PIPES, 7, {0}, "STAGE VIII"},
    {55, 0,  75, 0,   GR_OFF, 20, 50, 0,       MO_LYDIAN, 5, 0, 1,   OR_GYMEL, 60, 7, 50,    48, DR_ROOT, 22, 0,    DA_1, 88, 55, 55,        I_PSALTERY, 8, {0}, "STAGE IX"},
    {50, 8,  16, 25,  GR_TRILL, 22, 75, 30,    MO_DORIAN, 2, 0, 1,   OR_OFF, 60, 0, 60,      40, DR_FIFTH, 28, 0,   DA_SALTARELLO, 120, 70, 80, I_FLUTE, 9, {0}, "STAGE X"},
    {55, 0,  80, 0,   GR_OFF, 20, 50, 0,       MO_IONIAN, 0, 0, 0,   OR_FIFTH, 55, 4, 45,    90, DR_OCTAVE, 30, 0,  DA_PROCESSION, 72, 60, 40, I_BELLS, 10, {0}, "STAGE XI"},
    {55, 16, 22, 30,  GR_PLICA, 25, 60, 12,    MO_MIXOLYD, 7, 0, 1,  OR_GYMEL, 60, 0, 60,    42, DR_FIFTH, 40, 0,   DA_ESTAMPIE, 112, 75, 65, I_VIELLE, 11, {0}, "STAGE XII"},
};
static const char *const STAGE_N[12] = {"Ordinary World", "The Call", "The Refusal", "The Mentor", "The Threshold", "The Trials",
                                       "The Cave", "The Ordeal", "The Reward", "The Road Back", "Resurrection", "The Return"};
static const char *const ROMAN[12] = {"I.", "II.", "III.", "IV.", "V.", "VI.", "VII.", "VIII.", "IX.", "X.", "XI.", "XII."};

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
FI float fsin1(float t)                         /* sin(2 pi t) for t in [0, 1) */
{
    float x = t < 0.25f ? t * 4.0f : t < 0.75f ? 2.0f - t * 4.0f : t * 4.0f - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}
FI float wrap1(float t) { return t >= 1.0f ? t - 1.0f : t; }
FI int32_t ifloor(float x) { int32_t i = (int32_t)x; return (float)i > x ? i - 1 : i; }
FI float frac(float x) { return x - (float)ifloor(x); }
FI float em1(float x)                          /* 1 - e^-x; by its series when x is small (fexp2 is 0.08 % off just under 0) */
{
    if (x < 0.1f) return x * (1.0f - x * (0.5f - x * 0.1666667f));
    return 1.0f - fexp2(-1.442695f * x);
}
FI float k_of_s(float sec) { return sec < 0.0001f ? 1.0f : em1(1.0f / (sec * SR)); }
FI float k_blk(float sec) { return sec < 0.0004f ? 1.0f : em1((float)BLK / (sec * SR)); }
FI float fabsf_(float x) { return x < 0.0f ? -x : x; }
FI float dnz(float x) { return x > -1e-15f && x < 1e-15f ? 0.0f : x; }
static uint32_t seed = 13400612u;
FI float noise(void) { seed = seed * 1664525u + 1013904223u; return (float)(int32_t)seed * (1.0f / 2147483648.0f); }
FI uint32_t rnd(uint32_t n) { seed = seed * 1664525u + 1013904223u; return (seed >> 16) % n; }

/* ------------------------------------------------------------------------------------------------ the wave */
/* one period of the instrument at six bandwidths (a voice reads the one whose top harmonic stays under the ear's), built
 * in the main loop into the table not playing, then swapped. The plucked ones and the bells have one too: the drone's */
#define TL 1024u
#define NLV 6
#define NH 128u
static float tabA[NLV][TL + 1u], tabB[NLV][TL + 1u];
static float (*volatile tab_front)[TL + 1u] = tabA;
static float sintab[TL];
static const uint16_t LV_TOP[NLV] = {128, 64, 32, 16, 8, 4};
static float wave_h(uint32_t inst, uint32_t k)
{
    float fk = (float)k, ik = 1.0f / fk;
    switch (inst) {
    case I_HORN: return k > 40u ? 0.0f : ik * (k < 7u ? 1.0f : 0.7f);
    case I_MONKS: return ik * (1.0f + 0.35f * (float)(k & 1u));
    case I_HURDY: return ik * (0.35f + fabsf_(fsin1(frac(fk * 0.055f))));
    case I_SHAWM: return k > 60u ? 0.0f : k == 1u ? 0.55f : 1.35f * fexp2(-0.09f * fk) * (k & 1u ? 1.0f : 0.85f);
    case I_ORGAN: return k == 1u ? 1.0f : k == 2u ? 0.42f : k == 3u ? 0.2f : k == 4u ? 0.16f : k == 6u ? 0.05f : k == 8u ? 0.05f : 0.0f;
    case I_PIPES: return k > 50u ? 0.0f : k == 1u ? 0.5f : fexp2(-0.11f * fk) * (k & 1u ? 1.25f : 0.8f);
    case I_FLUTE: return k == 1u ? 1.0f : k == 2u ? 0.16f : k == 3u ? 0.13f : k == 4u ? 0.03f : k == 5u ? 0.02f : 0.0f;
    case I_BELLS: return k == 1u ? 1.0f : k == 2u ? 0.3f : k == 4u ? 0.08f : 0.0f;
    case I_VIELLE: return ik * (0.25f + fabsf_(fsin1(frac(fk * 0.0625f))));
    default: return k > 32u ? 0.0f : ik * ik * 1.2f;                   /* the strings' drone: soft, bowed */
    }
}
static uint32_t built_inst = ~0u;
static void build_tables(uint32_t inst)
{
    float (*t)[TL + 1u] = tab_front == tabA ? tabB : tabA;
    float g = 0.0f, e = 0.0f;
    uint32_t lv, i, n;
    for (lv = 0; lv < NLV; lv++) {
        float *tt = t[lv];
        for (i = 0; i < TL; i++) tt[i] = 0.0f;
        for (n = 1; n <= LV_TOP[lv]; n++) {
            float a = wave_h(inst, n);
            uint32_t ph = (n * n * 37u) & (TL - 1u);        /* the harmonics' phases spread: no spike to clip on */
            if (a == 0.0f) continue;
            if (!lv) e += a * a;
            for (i = 0; i < TL; i++) tt[i] += a * sintab[(n * i + ph) & (TL - 1u)];
        }
    }
    g = 1.0f;                                   /* the same power whatever the harmonics: over sqrt(e) */
    for (i = 0; i < 8u; i++) g = 0.5f * (g + e / g);
    g = 0.6f / g;
    for (lv = 0; lv < NLV; lv++) {
        for (i = 0; i < TL; i++) t[lv][i] *= g;
        t[lv][TL] = t[lv][0];
    }
    tab_front = t;
}

/* ------------------------------------------------------------------------------------------------ state */
static const hb_host_t *H;
enum { V_LEAD, V_ORGANUM, V_CANON, V_MINSTREL };
typedef struct {
    float ph, ph2, amp, lp, gain, gl, gr, note, off, drift, dt, vib, lev, last_l, last_r;
    /* a string: its loop's gain, all-pass and lowpass states; a second one for a pair */
    float kg, apx, apy, lpx, el, bx, by, bl;
    uint32_t w;
    float bp[4], bq[4], ba[4];                   /* a bell's partials: each a rotating pair, and its size */
    uint32_t age, orn_t;
    int8_t orn[7];                               /* the grace: semitones from the note, 99: the end */
    uint8_t orn_i, stage, src, kind, pair;      /* stage: 0 off, 1 attack, 2 held, 4 release */
} voice_t;
static voice_t vo[NV];
#define KS_N 1024u
static float ks[NV][KS_N], ks2[NV][KS_N];
static uint32_t age_ctr;
static patch_t P;
static volatile uint32_t patch_rev, derived_rev = ~0u;
static struct {
    const inst_t *in;
    uint32_t inst, kind, flags, mode, fin, modal, organum, canon, dance, spb, len, grace, often, orn_len, drone, busy;
    float ka, kr, cut, vib, breath, voices, clevel, rev, fb, dlev, buzz, drums, step_inc, beat_len, damp, t60, pick, tune;
    float bb[3], ba1[3], ba2[3], trim;
} D;

enum { EV_ON = 1, EV_OFF, EV_ALLOFF, EV_RUN, EV_HOLD, EV_DRONE, EV_MINSTREL };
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
static volatile uint32_t run, minst, drone_on, step = ~0u, bar;
static float step_ph;
static uint32_t clk_cnt, clk_seen, clk_t, pending_steps, sample_ctr = 1u;
static float ext_beat;                          /* a beat of the MIDI clock, in samples (0: none yet) */
static float bend, chvol = 1.0f, breath = 0.8f, breath_s = 0.8f, vib_ph, wheel, vgain = 0.3f;
static float gh_l, gh_r;                        /* where a taken voice stood: it fades in 3 ms, instead of a jump */
static float by1[3], by2[3], x1_, x2_;
static float nz_lp, dc_xl, dc_yl, dc_xr, dc_yr;
static float dp[3], dr_amp, dr_lp, dr_note = 50.0f, bz_env, bz_lp, bz_ph;
/* the canon: what was played, to be sung again */
typedef struct { uint32_t t; uint8_t note, vel, src; } echo_t;
static echo_t cq[128];
static uint32_t cq_w, cq_r;
/* the abbey: four combs and two allpasses a side, at half rate */
#define CB_N 2048u
static float cb[4][CB_N];
static uint32_t cb_len[4], cb_w;
static float cb_lp[4];
static const uint16_t CB_BASE[4] = {1116, 1188, 1277, 1356};
#define AP_N 512u
static float ap[4][AP_N];
static const uint16_t AP_LEN[4] = {278, 220, 290, 232};
static uint32_t ap_w[4], half;
static float rv_acc, rv_l, rv_r, rv_pl, rv_pr;
/* the drums */
static float t_ph, t_pe, t_amp, t_nz, t_g, t_lp, n_ph, n_hz = 180.0f, n_amp, n_nz, n_g, n_lp, j_amp, j_g, j_lp, j_lp2, c_ph, c_amp, c_g;
/* the limiter: it hears 64 samples ahead, holds its gain and lets it up slowly, so the gain never follows the wave */
#define LIM_LA 64u
#define LIM_TOP 0.86f
static float la_l[LIM_LA], la_r[LIM_LA], lim_env, lim_g = 1.0f, lim_d, lim_t = 1.0f;
static uint32_t la_w, lim_hold;

static volatile float vis_amp, vis_on, vis_beat, vis_clash;
static volatile uint32_t vis_step, vis_count, vis_min = 0xFFu;
static struct { uint8_t note, kind, orn; } nq[32];   /* the notes, for the staff */
static volatile uint32_t nq_w;

/* ------------------------------------------------------------------------------------------------ the mode */
FI uint32_t in_mode(int32_t note) { return MODE_M[D.mode] >> (uint32_t)((note - (int32_t)D.fin + 120) % 12) & 1u; }
static int32_t to_mode(int32_t note) { return in_mode(note) ? note : note - 1; }    /* (no mode has two gaps in a row) */
static int32_t mode_step(int32_t note, int32_t k)       /* k steps of the mode from note */
{
    note = to_mode(note);
    while (k > 0) { note++; if (in_mode(note)) k--; }
    while (k < 0) { note--; if (in_mode(note)) k++; }
    return note;
}

/* ------------------------------------------------------------------------------------------------ the voices */
static void derive(void)
{
    const patch_t *p = &P;
    uint32_t bpm = p->tempo < 40u ? 40u : p->tempo, i;
    float a = (float)p->attack * 0.01f, r = (float)p->release * 0.01f, ab = (float)p->abbey * 0.01f, tone, sz;
    const dance_t *da = &DANCE[p->dance < N_DANCE ? p->dance : 0u];
    D.inst = p->inst < N_INST ? p->inst : 0u;
    D.in = &INST[D.inst];
    D.kind = D.in->kind; D.flags = D.in->flags;
    D.trim = D.in->trim;
    D.mode = p->mode < N_MODE ? p->mode : 0u;
    D.fin = p->finalis % 12u;
    D.modal = !p->keys;
    D.tune = p->tuning ? 0.01f : 0.0f;
    D.grace = p->grace < N_GRACE ? p->grace : 0u;
    D.often = p->often;
    D.orn_len = (uint32_t)((0.125f - (float)p->speed * 0.00095f) * (SR / (float)BLK));
    D.organum = p->organum < N_ORG ? p->organum : 0u;
    D.voices = (float)p->voices * 0.01f;
    D.canon = p->canon < N_CANON ? p->canon : 0u;
    D.clevel = (float)p->clevel * 0.01f;
    tone = fexp2(((float)p->tone - 50.0f) * 0.045f);
    D.cut = D.in->cut * tone;
    D.ka = k_of_s((0.002f + 0.9f * a * a) * 0.4f);
    if (D.kind == K_PLUCK) D.kr = k_of_s(0.03f + 1.6f * r * r);
    else if (D.kind == K_BELL) D.kr = k_of_s(0.05f + 2.5f * r * r);
    else D.kr = k_of_s(0.012f + 0.9f * r * r);
    D.damp = clampf(D.in->damp * (1.7f - 0.014f * (float)p->tone), 0.02f, 0.5f);
    D.pick = clampf(D.in->pick * tone, 0.05f, 0.95f);
    D.t60 = D.in->t60 * (0.45f + 0.011f * (float)p->release);
    D.vib = (float)p->vibrato * 0.0055f;                      /* semitones, up to 0.55 */
    D.breath = (float)p->breath * 0.0038f;
    D.rev = ab * (0.35f + 0.5f * ab);
    sz = 0.42f + 1.0f * ab;
    for (i = 0; i < 4u; i++) cb_len[i] = (uint32_t)((float)CB_BASE[i] * sz);
    D.fb = 0.70f + 0.215f * ab;
    D.drone = p->drone < N_DRONE ? p->drone : 0u;
    D.dlev = (float)p->dlevel * 0.0062f;
    D.buzz = (float)p->buzz * 0.01f;
    D.dance = p->dance < N_DANCE ? p->dance : 0u;
    D.spb = da->spb; D.len = da->len;
    D.step_inc = (float)bpm * (float)D.spb / 60.0f * ISR;
    D.beat_len = SR * 60.0f / (float)bpm;
    D.drums = (float)p->drums * 0.01f;
    D.busy = p->busy;
    for (i = 0; i < 3u; i++) {                  /* the body: band-pass resonances, 1 at their peak (times g) */
        float w = D.in->f[i] * ISR, sn = fsin1(w), cs = fsin1(w + 0.25f), al = sn / (2.0f * D.in->q[i]), n = 1.0f / (1.0f + al);
        D.bb[i] = al * n * D.in->g[i];
        D.ba1[i] = -2.0f * cs * n;
        D.ba2[i] = (1.0f - al) * n;
    }
}
static uint32_t gated(void)
{
    uint32_t i, n = 0;
    for (i = 0; i < NV; i++) if (vo[i].stage == 1u || vo[i].stage == 2u) n++;
    return n;
}
static void v_grace(voice_t *v, int32_t note, uint32_t g)
{
    uint32_t i;
    for (i = 0; i < 7u; i++) {
        int32_t s = GRACE_S[g][i];
        v->orn[i] = s == 99 ? 99 : (int8_t)(s ? mode_step(note, s) - note : 0);
        if (s == 99) break;
    }
    v->orn_i = 0;
    v->orn_t = 0;
    v->off = v->orn[0] == 99 ? 0.0f : (float)v->orn[0];
}
static void trig(int32_t note, uint32_t vel, uint32_t src, uint32_t kind, uint32_t grace)
{
    uint32_t i, pick = 0;
    float best = 1e9f, vl = (float)vel * (1.0f / 127.0f), pan, g;
    voice_t *v;
    while (note > 103) note -= 12;
    while (note < 28) note += 12;
    for (i = 0; i < NV; i++) if (vo[i].stage && vo[i].src == src && vo[i].kind == kind && (int32_t)vo[i].note == note) { pick = i; best = -1.0f; break; }
    if (best > 0.0f)
        for (i = 0; i < NV; i++) {              /* a free one, else the quietest let go, else the oldest (the echoes first) */
            float a;
            if (!vo[i].stage) { pick = i; break; }
            a = vo[i].stage == 4u ? vo[i].amp * vo[i].lev : 4.0f + (vo[i].kind == V_LEAD ? 0x200000 : 0) + (float)(int32_t)(vo[i].age - age_ctr + 0x100000u);
            if (a < best) { best = a; pick = i; }
        }
    v = &vo[pick];
    if (v->stage) { gh_l += v->last_l; gh_r += v->last_r; }
    v->pair = 0;
    if (D.flags & F_DUO && (D.kind != K_PLUCK || kind == V_LEAD || kind == V_MINSTREL)) {
        uint32_t np = 0;                        /* courses of two strings for the melody, five at once at most */
        for (i = 0; i < NV; i++) np += vo[i].stage && vo[i].pair && i != pick;
        v->pair = D.kind != K_PLUCK || np < 5u;
    }
    v->stage = 1;
    v->src = (uint8_t)src; v->kind = (uint8_t)kind;
    v->note = (float)note;
    v->age = ++age_ctr;
    v->ph = (float)rnd(1000u) * 0.001f; v->ph2 = 0.37f;
    v->amp = D.kind == K_WAVE ? 0.0f : 1.0f;
    v->lp = v->last_l = v->last_r = 0.0f;
    v->vib = 0.0f; v->drift = 0.0f; v->dt = 0.0f; v->lev = 1.0f;
    v->w = 0; v->apx = v->apy = v->lpx = v->el = v->bx = v->by = v->bl = 0.0f;
    v->bp[0] = v->bp[1] = v->bp[2] = v->bp[3] = 0.0f;
    v->ba[0] = 0.32f; v->ba[1] = 0.55f; v->ba[2] = 0.34f * (0.5f + 0.5f * vl); v->ba[3] = 0.3f * vl;
    for (i = 0; i < 4u; i++) v->bq[i] = v->ba[i];
    g = D.flags & F_FLAT ? 0.85f + 0.15f * vl : 0.3f + 0.7f * vl;
    if (kind == V_ORGANUM) g *= D.voices;
    else if (kind == V_CANON) g *= D.clevel;
    else if (kind == V_MINSTREL) g *= 0.85f;
    v->gain = g;
    pan = kind == V_ORGANUM ? -0.35f : kind == V_CANON ? 0.55f : ((float)note - 64.0f) * 0.008f;
    pan = clampf(pan, -0.6f, 0.6f);
    v->gl = 1.0f - pan * 0.7f; v->gr = 1.0f + pan * 0.7f;
    v_grace(v, note, grace);
    if (kind == V_LEAD || kind == V_MINSTREL) {
        uint32_t w = nq_w;
        nq[w & 31u].note = (uint8_t)note; nq[w & 31u].kind = (uint8_t)kind; nq[w & 31u].orn = grace != 0u;
        nq_w = w + 1u;
        vis_on = 1.0f;
        if (!run) bz_env = 1.0f;
    }
}
static void untrig(uint32_t src, uint32_t kind)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (vo[i].src == src && vo[i].kind == kind && (vo[i].stage == 1u || vo[i].stage == 2u)) vo[i].stage = 4;
}
static void cq_push(uint32_t note, uint32_t vel, uint32_t src)
{
    echo_t *e;
    float bl = ext_beat > 0.0f && sample_ctr - clk_seen < 22050u && clk_seen ? ext_beat : D.beat_len;
    if (!D.canon || cq_w - cq_r >= 128u) return;
    e = &cq[cq_w & 127u];
    e->t = sample_ctr + (uint32_t)(bl * (float)CANON_B[D.canon]);
    e->note = (uint8_t)note; e->vel = (uint8_t)vel; e->src = (uint8_t)src;
    cq_w++;
}
static int32_t last_lead = -1, last_disc = -1;
/* a note of the melody (yours, or the minstrel's: src 128 up), with the voices organum gives it */
static void sing(uint32_t key, uint32_t vel, uint32_t src, uint32_t kind)
{
    int32_t n = (int32_t)key, m;
    uint32_t grace = 0;
    if (D.modal && !in_mode(n)) { n = to_mode(n); grace = D.grace ? D.grace : GR_MORDENT; }
    else if (D.grace && rnd(100u) < D.often) grace = D.grace;
    trig(n, vel, src, kind, grace);
    cq_push((uint32_t)n, vel, src);
    switch (D.organum) {
    case OR_FIFTH: trig(n + 7, vel, src, V_ORGANUM, 0); break;
    case OR_FOURTH: trig(n - 5, vel, src, V_ORGANUM, 0); break;
    case OR_COMPOS: trig(n - 12, vel, src, V_ORGANUM, 0); trig(n - 5, vel, src, V_ORGANUM, 0); break;
    case OR_GYMEL: trig(mode_step(n, 2), vel, src, V_ORGANUM, 0); break;
    case OR_FAUX: trig(mode_step(n, -3), vel, src, V_ORGANUM, 0); trig(mode_step(n, -5), vel, src, V_ORGANUM, 0); break;
    case OR_DISCANT: {                           /* against the melody's motion, always on a unison, a fourth, a fifth or an octave */
        static const int8_t CONS[6] = {-12, -7, -5, 0, 7, 12};
        int32_t best = 99, dir = last_lead < 0 ? 0 : n > last_lead ? -1 : n < last_lead ? 1 : 0;
        uint32_t i;
        m = n - 7;
        for (i = 0; i < 6u; i++) {
            int32_t c = n + CONS[i], d = last_disc < 0 ? CONS[i] + 7 : c - last_disc, cost;
            cost = (d < 0 ? -d : d) + (dir && ((d > 0 && dir < 0) || (d < 0 && dir > 0)) ? 9 : 0) + (CONS[i] == 0 ? 3 : 0) + (in_mode(c) ? 0 : 20);
            if (cost < best) { best = cost; m = c; }
        }
        last_disc = m;
        trig(m, vel, src, V_ORGANUM, 0);
        break;
    }
    default: break;
    }
    last_lead = n;
}
static void unsing(uint32_t src, uint32_t kind)
{
    uint32_t i;
    for (i = 0; i < NV; i++)
        if (vo[i].src == src && (vo[i].kind == kind || vo[i].kind == V_ORGANUM) && (vo[i].stage == 1u || vo[i].stage == 2u)) vo[i].stage = 4;
    cq_push(0, 0, src);
}
static void all_voices_off(void)
{
    uint32_t i;
    for (i = 0; i < NV; i++) if (vo[i].stage) vo[i].stage = 4;
    cq_r = cq_w;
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

/* ------------------------------------------------------------------------------------------------ the minstrel */
/* He makes estampies: a phrase (punctum) of eight beats, six of them its own and two an ending all the phrases share;
 * each phrase twice, first with the open ending (it stops on the second or the fifth), then the closed one (the
 * finalis). Four phrases and he starts another tune. While you play he listens; he comes in again near your last note. */
#define NO_DEG (-128)
static int8_t mel[32], end_open[8], end_clos[8];   /* degrees from the finalis, a step each */
static uint32_t m_step, m_phrase, m_rest, m_src, m_on, m_oct_note = 66u;
static void m_beat(int8_t *o, int32_t *deg, int32_t goal, uint32_t spb)
{
    uint32_t i, bits, r = rnd(100u);
    if (spb == 3u) bits = r < D.busy * 45u / 100u ? 7u : r < 25u + D.busy / 2u ? 5u : r < 85u ? 1u : 3u;    /* sss, LS, one long, SL */
    else bits = r < D.busy / 3u ? 15u : r < D.busy ? 5u : r < 70u ? 1u : 13u;
    for (i = 0; i < spb; i++) {
        uint32_t q;
        o[i] = NO_DEG;
        if (!(bits >> i & 1u)) continue;
        q = rnd(100u);
        o[i] = (int8_t)*deg;
        if (q < 62u) *deg += *deg < goal ? 1 : *deg > goal ? -1 : (rnd(2u) ? 1 : -1);     /* by step, toward where the phrase goes */
        else if (q < 78u) *deg += rnd(2u) ? 2 : -2;
        else if (q < 90u) *deg += rnd(2u) ? 1 : -1;
        *deg = *deg < -2 ? -1 : *deg > 9 ? 8 : *deg;
    }
}
static void m_compose(uint32_t phrase, uint32_t spb)
{
    static const int8_t START[4] = {0, 4, 4, 7}, TOP[4] = {4, 7, 8, 4};
    int32_t d = START[phrase & 3u];
    uint32_t b, i;
    if (!(phrase & 3u)) {                       /* a new tune: its two endings */
        int32_t o = rnd(2u) ? 1 : 4;
        for (i = 0; i < 8u; i++) end_open[i] = end_clos[i] = NO_DEG;
        end_open[0] = (int8_t)(o + 1); end_open[spb - 1u] = (int8_t)(o - 1); end_open[spb] = (int8_t)o;
        end_clos[0] = 2; end_clos[spb == 3u ? 1u : 2u] = 1; end_clos[spb - 1u] = -1; end_clos[spb] = 0;
    }
    for (b = 0; b < 6u; b++) m_beat(&mel[b * spb], &d, b < 3u ? TOP[phrase & 3u] : 2, spb);
    mel[0] = START[phrase & 3u];
}
static void m_note_off(void) { if (m_on) { unsing(m_src, V_MINSTREL); m_on = 0; vis_min = 0xFFu; } }
static void minstrel_step(void)
{
    uint32_t spb = D.spb, len = 8u * spb, s = m_step, bt = s / spb, i;
    int32_t dg;
    if (n_phys || n_held) { m_note_off(); m_rest = spb; m_oct_note = last_lead > 0 ? (uint32_t)last_lead : m_oct_note; m_step = 0; return; }
    if (m_rest) { m_rest--; return; }
    if (s >= len) { s = m_step = 0; bt = 0; }
    if (s == 0u && step % spb) return;          /* he starts on a beat */
    if (s == 0u && !(m_phrase & 1u)) m_compose(m_phrase >> 1, spb);
    dg = bt < 6u ? mel[s] : (m_phrase & 1u ? end_clos : end_open)[s - 6u * spb];
    if (s == len - 1u) m_note_off();            /* a breath between the phrases */
    else if (dg != NO_DEG) {
        int32_t base = (int32_t)D.fin + 60, n;
        while (base > (int32_t)m_oct_note + 4) base -= 12;
        while (base < (int32_t)m_oct_note - 8) base += 12;
        n = mode_step(base, dg);
        m_note_off();
        m_src = 128u + (m_src + 1u) % 16u;      /* each note its own, so the canon can let each go */
        sing((uint32_t)n, s % spb ? 78u + rnd(14u) : 98u + rnd(14u), m_src, V_MINSTREL);
        m_on = 1;
        vis_min = (uint32_t)n;
    }
    i = s + 1u;
    if (i >= len) { i = 0; m_phrase = (m_phrase + 1u) & 7u; }
    m_step = i;
}

/* ------------------------------------------------------------------------------------------------ the band */
static void hit(uint32_t which, float g)
{
    switch (which) {
    case 0: t_ph = 0.0f; t_pe = 1.0f; t_amp = 1.0f; t_nz = 1.0f; t_g = g; vis_beat = 1.0f; break;
    case 1: n_ph = 0.0f; n_hz = g > D.drums * 0.8f ? 168.0f : 238.0f; n_amp = 1.0f; n_nz = 1.0f; n_g = g; break;
    case 2: j_amp = 1.0f; j_g = g; break;
    case 3: c_ph = 0.0f; c_amp = 1.0f; c_g = g; break;
    default: break;
    }
}
static void on_step(void)
{
    const dance_t *q = &DANCE[D.dance];
    uint32_t i, s;
    step = step + 1u;
    s = step % D.len;
    vis_step = s;
    if (run && s == 0u) { bar++; vis_clash = 1.0f; }
    if (run && D.dance)
        for (i = 0; i < 4u; i++) {
            char c = q->l[i][s];
            if (c == 'X') { hit(i, D.drums); if (i == 0u || (i == 2u && !(s % D.spb))) bz_env = 1.0f; }     /* the wrist turns the wheel with the dance */
            else if (c == 'x') hit(i, D.drums * 0.5f);
        }
    if (run && !D.dance && !(s % D.spb)) bz_env = 1.0f;
    if (minst) minstrel_step();
}

static void events(void)
{
    while (evr != evw) {
        uint32_t k = evq[evr & 63u].k, a = evq[evr & 63u].a, b = evq[evr & 63u].b, i;
        evr++;
        switch (k) {
        case EV_ON:
            if (latch && !ped && !n_phys) {      /* a new chord after a latched one lets the old one go */
                for (i = 0; i < n_held; i++) unsing(held[i], V_LEAD);
                n_held = 0;
            }
            if (!phys_has(a)) { phys[a >> 5] |= 1u << (a & 31u); n_phys++; }
            held_add(a);
            sing(a, b, a, V_LEAD);
            break;
        case EV_OFF:
            if (phys_has(a)) { phys[a >> 5] &= ~(1u << (a & 31u)); n_phys--; }
            if (hold) break;
            held_del(a);
            unsing(a, V_LEAD);
            break;
        case EV_HOLD:                           /* a: on or off; 2: from the pedal (CC 64), else REC */
            if (a & 2u) ped = a & 1u; else latch = a & 1u;
            hold = latch | ped;
            if (!hold)
                for (i = 0; i < n_held;) {
                    if (phys_has(held[i])) { i++; continue; }
                    unsing(held[i], V_LEAD);
                    held_del(held[i]);
                }
            break;
        case EV_RUN:
            run = a;
            if (a && !minst) { step = ~0u; step_ph = 0.999f; bar = 0; }
            break;
        case EV_MINSTREL:
            minst = a;
            if (a) { m_phrase = 0; m_step = 0; m_rest = 0; if (!run) { step = ~0u; step_ph = 0.999f; } }
            else m_note_off();
            break;
        case EV_DRONE: drone_on = a; break;
        case EV_ALLOFF:
            all_voices_off();
            m_on = 0;
            n_held = 0;
            phys[0] = phys[1] = phys[2] = phys[3] = 0;
            n_phys = 0;
            break;
        default: break;
        }
    }
    while (cq_r != cq_w && (int32_t)(sample_ctr - cq[cq_r & 127u].t) >= 0) {      /* the canon's turn */
        const echo_t *e = &cq[cq_r & 127u];
        cq_r++;
        if (!e->vel) untrig(e->src, V_CANON);
        else {
            uint32_t at = CANON_AT[D.canon];
            untrig(e->src, V_CANON);
            trig(at == 1u ? mode_step(e->note, 4) : at == 2u ? e->note + 12 : e->note, e->vel, e->src, V_CANON, 0);
        }
    }
}

/* ------------------------------------------------------------------------------------------------ render */
FI uint32_t lv_of(float hz)
{
    float top = 17000.0f / hz;
    return top >= 128.0f ? 0u : top >= 64.0f ? 1u : top >= 32.0f ? 2u : top >= 16.0f ? 3u : top >= 8.0f ? 4u : 5u;
}
FI float rd(const float *t, float ph)
{
    float x = ph * (float)TL;
    uint32_t i = (uint32_t)x;
    return t[i] + (x - (float)i) * (t[i + 1u] - t[i]);
}
static void v_wave(voice_t *v, uint32_t n, float *bl, float *br, float (*tabs)[TL + 1u], float hz)
{
    const float *t = tabs[lv_of(hz)];
    float inc = hz * ISR, inc2 = inc * (1.0042f + v->dt * 0.0009f), ph = v->ph, ph2 = v->ph2, amp = v->amp, lp = v->lp, c, w, gl, gr, o = 0.0f,
          ka = D.ka, kr = D.kr;
    uint32_t i, st = v->stage, duo = v->pair;
    w = 2.0f * PI * ISR * (D.cut * (0.35f + 0.8f * breath_s) * (D.flags & F_BLOOM ? 0.25f + 0.95f * amp * v->gain : 1.0f) + hz * 1.2f);
    c = w / (1.0f + w);
    gl = v->gain * v->gl * D.trim; gr = v->gain * v->gr * D.trim;
    if (duo) { inc *= 0.9979f; gl *= 0.66f; gr *= 0.66f; }
    for (i = 0; i < n; i++) {
        float s;
        if (st == 1u) { amp += (1.04f - amp) * ka; if (amp >= 1.0f) { amp = 1.0f; st = 2u; } }
        else if (st == 4u) amp -= amp * kr;
        ph += inc; if (ph >= 1.0f) ph -= 1.0f;
        s = rd(t, ph);
        if (duo) { ph2 += inc2; if (ph2 >= 1.0f) ph2 -= 1.0f; s += rd(t, ph2); }
        lp += (s - lp) * c;
        o = lp * amp;
        bl[i] += o * gl; br[i] += o * gr;
    }
    if (st == 4u && amp < 0.0006f) st = 0u;
    v->ph = ph; v->ph2 = ph2; v->amp = amp; v->lp = dnz(lp); v->stage = (uint8_t)st;
    v->last_l = o * gl; v->last_r = o * gr;
    v->lev = v->gain;
}
/* a string: a delay of one period with a lowpass and an all-pass (its fine tuning) in the loop, set going by a burst */
static void v_string(voice_t *v, uint32_t n, float *bl, float *br, float *b, float *b2, float hz)
{
    float s = D.damp, P_, f, c, c2, amp = v->amp, kr = v->stage == 4u ? D.kr : 0.0f, g, gl, gr, z = 0.0f, pk = 0.0f, ek = D.pick * (0.55f + 0.55f * breath_s),
          apx = v->apx, apy = v->apy, lpx = v->lpx, el = v->el, bx = v->bx, by = v->by, bll = v->bl, o = 0.0f;
    uint32_t i, Di, Di2, w = v->w, duo = v->pair;
    if (hz > 2600.0f) hz = 2600.0f;
    P_ = SR / hz - s;
    Di = (uint32_t)(P_ - 0.5f); f = P_ - (float)Di; c = (1.0f - f) / (1.0f + f);
    P_ = SR / (hz * 1.0022f) - s;
    Di2 = (uint32_t)(P_ - 0.5f); f = P_ - (float)Di2; c2 = (1.0f - f) / (1.0f + f);
    if (Di > KS_N - 1u) Di = KS_N - 1u;
    if (Di2 > KS_N - 1u) Di2 = KS_N - 1u;
    if (ek > 0.95f) ek = 0.95f;
    g = 1.0f - em1(6.90776f / (hz * D.t60 * fexp2((60.0f - v->note) * 0.035f)));
    gl = v->gain * v->gl * D.trim; gr = v->gain * v->gr * D.trim;
    if (w >= Di && w >= Di2) {                   /* ringing (nearly always): the bare loops, a string at a time */
        float t[BLK];
        for (i = 0; i < n; i++) {
            float x = b[(w + i - Di) & (KS_N - 1u)], y = c * (x - apy) + apx;
            apx = x; apy = y;
            z = y + s * (lpx - y); lpx = y;
            b[(w + i) & (KS_N - 1u)] = z * g + DNZ;
            t[i] = z;
        }
        if (duo)
            for (i = 0; i < n; i++) {
                float x = b2[(w + i - Di2) & (KS_N - 1u)], y = c2 * (x - by) + bx;
                bx = x; by = y;
                z = y + s * (bll - y); bll = y;
                b2[(w + i) & (KS_N - 1u)] = z * g + DNZ;
                t[i] = (t[i] + z) * 0.6f;
            }
        for (i = 0; i < n; i++) {
            amp -= amp * kr;
            o = t[i] * amp;
            if (o > pk) pk = o;
            bl[i] += o * gl; br[i] += o * gr;
        }
        w += n;
    } else
    for (i = 0; i < n; i++) {
        float x, y;
        if (w < Di || (duo && w < Di2)) el += (noise() - el) * ek;
        x = w >= Di ? b[(w - Di) & (KS_N - 1u)] : el;
        y = c * (x - apy) + apx; apx = x; apy = y;
        z = y + s * (lpx - y); lpx = y;
        b[w & (KS_N - 1u)] = z * g + DNZ;
        if (duo) {
            float y2, z2;
            x = w >= Di2 ? b2[(w - Di2) & (KS_N - 1u)] : el;
            y2 = c2 * (x - by) + bx; bx = x; by = y2;
            z2 = y2 + s * (bll - y2); bll = y2;
            b2[w & (KS_N - 1u)] = z2 * g + DNZ;
            z = (z + z2) * 0.6f;
        }
        w++;
        amp -= amp * kr;
        o = z * amp;
        if (fabsf_(o) > pk) pk = fabsf_(o);
        bl[i] += o * gl; br[i] += o * gr;
    }
    if (v->stage == 1u) v->stage = 2;
    v->lev += (pk - v->lev) * (pk > v->lev ? 1.0f : 0.01f);
    if (v->lev < 0.0004f || amp < 0.0006f) v->stage = 0;
    v->w = w; v->amp = amp; v->apx = apx; v->apy = apy; v->lpx = lpx; v->el = el; v->bx = bx; v->by = by; v->bl = bll;
    v->last_l = o * gl; v->last_r = o * gr;
}
/* a bell: four partials, each a rotating pair (two multiplies a sample), fading by the block */
static void v_bell(voice_t *v, uint32_t n, float *bl, float *br, float hz)
{
    static const float R[4] = {0.5f, 1.0f, 2.0f, 2.98f}, DK[4] = {2.0f, 1.28f, 0.64f, 0.18f};
    float gl = v->gain * v->gl * D.trim, gr = v->gain * v->gr * D.trim, amp = v->amp, kr = v->stage == 4u ? D.kr : 0.0f, o = 0.0f, sum = 0.0f, t[BLK], tl;
    uint32_t i, k;
    for (i = 0; i < n; i++) t[i] = 0.0f;
    tl = (0.4f + 0.012f * (float)P.release) * fexp2((60.0f - v->note) * 0.03f);
    for (k = 0; k < 4u; k++) {
        float w = hz * R[k] * 0.5f * ISR, e, x = v->bp[k], y = v->bq[k], g = k < 2u ? 1.0f : 0.4f + 0.75f * breath_s, q;
        if (w > 0.2f || v->ba[k] < 0.0002f) continue;
        e = 2.0f * PI * w;                      /* 2 sin(pi f / fs), by its series: fsin1 is 4 % off near 0 */
        e = 2.0f * e * (1.0f - e * e * (0.1666667f - e * e * 0.0083333f));
        for (i = 0; i < n; i++) { x += e * y; y -= e * x; t[i] += x * g; }
        q = 1.0f - k_blk(DK[k] * tl);
        v->bp[k] = x * q; v->bq[k] = y * q;
        v->ba[k] *= q;
        sum += v->ba[k];
    }
    for (i = 0; i < n; i++) {
        amp -= amp * kr;
        o = t[i] * amp;
        bl[i] += o * gl; br[i] += o * gr;
    }
    if (v->stage == 1u) v->stage = 2;
    v->amp = amp; v->lev = sum;
    if (sum * amp < 0.0006f) v->stage = 0;
    v->last_l = o * gl; v->last_r = o * gr;
}
static float bl_[BLK], br_[BLK];
static void block(int32_t *out, uint32_t n, float (*tabs)[TL + 1u])
{
    uint32_t i, j, cnt = 0, gate, dr_t = D.drone;
    float vsin, asum = 0.0f, peak = 0.0f, dt_ = 0.0f, dk, dhz[3], dcut, z, bzk, rev = D.rev, bi, trimv;
    const float *dt[3];
    int midi_clk = sample_ctr - clk_seen < 22050u && clk_seen;

    vib_ph = wrap1(vib_ph + 5.3f * (float)BLK * ISR);
    vsin = fsin1(vib_ph);
    breath_s += (breath - breath_s) * 0.03f;
    if (!midi_clk && (run || minst))
        for (i = 0; i < n; i++) {
            step_ph += D.step_inc;
            if (step_ph >= 1.0f) { step_ph -= 1.0f; on_step(); }
        }
    for (i = 0; i < n; i++) bl_[i] = br_[i] = 0.0f;
    for (j = 0; j < NV; j++) {
        voice_t *v = &vo[j];
        float p, tgt = 0.0f, hz;
        if (!v->stage) continue;
        if (v->orn[v->orn_i] != 99) {           /* the grace, a step at a time */
            tgt = (float)v->orn[v->orn_i];
            if (++v->orn_t >= D.orn_len) { v->orn_t = 0; v->orn_i++; }
        }
        v->off += (tgt - v->off) * 0.22f;
        v->vib += (1.0f - v->vib) * 0.0012f;
        if (D.flags & F_ALIVE) { v->drift += (noise() * 1.2f - v->drift) * 0.012f; }
        v->dt += (noise() * 6.0f - v->dt) * 0.004f;
        p = v->note + v->off + bend + (D.vib + wheel) * v->vib * vsin + v->drift * 0.45f;
        p += PYTH[(uint32_t)((int32_t)v->note - (int32_t)D.fin + 120) % 12u] * D.tune;
        hz = note_hz(p);
        if (D.kind == K_PLUCK) v_string(v, n, bl_, br_, ks[j], ks2[j], hz);
        else if (D.kind == K_BELL) v_bell(v, n, bl_, br_, hz);
        else v_wave(v, n, bl_, br_, tabs, hz);
        if (v->stage) { cnt++; asum += v->amp * v->lev; }
    }
    {
        float tg = cnt > 2u ? 0.34f / (1.0f + 0.10f * (float)(cnt - 2u)) : 0.34f;
        vgain += (tg - vgain) * (tg < vgain ? 0.05f : 0.004f);
    }
    /* the drone: under the keys, the band and the minstrel, or held by SEL */
    gate = dr_t && (drone_on || gated() || run || minst);
    dk = gate ? k_of_s(0.12f) : k_of_s(0.45f);
    dt_ = gate ? D.dlev : 0.0f;
    {
        float base = (float)(D.fin + 48u);
        if (base > 54.0f) base -= 12.0f;
        dr_note = base;
        for (i = 0; i < 3u; i++) {
            float nn = base + (float)DRONE_S[dr_t][i];
            nn += PYTH[(uint32_t)(DRONE_S[dr_t][i] + 24) % 12u] * D.tune;
            dhz[i] = note_hz(nn);
            dt[i] = tabs[lv_of(dhz[i])];
            dhz[i] *= ISR;
        }
    }
    dcut = 2.0f * PI * ISR * (D.cut * 0.55f + 200.0f); dcut = dcut / (1.0f + dcut);
    bzk = k_of_s(0.055f);
    bi = note_hz(dr_note + 12.0f) * ISR;
    trimv = breath_s * 0.75f + 0.4f;
    for (i = 0; i < n; i++) {
        float l = (bl_[i] + gh_l) * vgain, r = (br_[i] + gh_r) * vgain, m, y, d, x;
        gh_l *= 0.9925f; gh_r *= 0.9925f;
        z = noise();
        if (D.breath > 0.0f && asum > 0.0f) {   /* the breath and the bow's rosin */
            nz_lp += (z - nz_lp) * 0.35f;
            d = (z - nz_lp) * D.breath * (asum > 2.0f ? 2.0f : asum) * 0.3f;
            l += d; r += d;
        }
        l *= trimv; r *= trimv;
        dr_amp += (dt_ - dr_amp) * dk;
        if (dr_amp > 0.0002f) {
            const float *g = DRONE_G[dr_t];
            dp[0] = wrap1(dp[0] + dhz[0]); dp[1] = wrap1(dp[1] + dhz[1]); dp[2] = wrap1(dp[2] + dhz[2]);
            x = rd(dt[0], dp[0]) * g[0] + rd(dt[1], dp[1]) * g[1] + rd(dt[2], dp[2]) * g[2];
            dr_lp += (x - dr_lp) * dcut;
            l += dr_lp * dr_amp * 0.5f; r += dr_lp * dr_amp * 0.5f;
        }
        /* the body */
        m = (l + r) * 0.5f;
        y = 0.0f;
        d = m - x2_;
        for (j = 0; j < 3u; j++) {
            float q = D.bb[j] * d - D.ba1[j] * by1[j] - D.ba2[j] * by2[j];
            by2[j] = by1[j]; by1[j] = q;
            y += q;
        }
        x2_ = x1_; x1_ = m;
        l = l * D.in->dry + y; r = r * D.in->dry + y;
        /* the hurdy-gurdy's dog: the loose bridge that buzzes when the wheel is pushed */
        if (bz_env > 0.0005f && D.buzz > 0.0f && dr_amp > 0.0002f) {
            bz_ph = wrap1(bz_ph + bi);
            x = (bz_ph < 0.22f ? 1.0f : -0.28f) * (0.75f + 0.35f * z);
            bz_lp += (x - bz_lp) * 0.22f;
            d = (x - bz_lp) * bz_env * D.buzz * dr_amp * 0.42f;
            l += d; r += d * 0.85f;
            bz_env -= bz_env * bzk;
        }
        /* the band */
        x = 0.0f;
        if (t_amp > 0.0005f) {                  /* the tabor: a low skin and its gut snare */
            t_ph = wrap1(t_ph + (82.0f + 55.0f * t_pe) * ISR);
            t_pe *= 0.9975f; t_amp *= 0.99972f; t_nz *= 0.9989f;
            t_lp += (z - t_lp) * 0.18f;
            x += (fsin1(t_ph) * t_amp * 0.62f + t_lp * t_nz * 0.42f) * t_g;
        }
        d = 0.0f;
        if (n_amp > 0.0005f) {                  /* the nakers: a pair of small kettles */
            n_ph = wrap1(n_ph + n_hz * (1.0f + 0.12f * n_nz) * ISR);
            n_amp *= 0.99945f; n_nz *= 0.9972f;
            n_lp += (z - n_lp) * 0.4f;
            d = (fsin1(n_ph) * n_amp * 0.4f + n_lp * n_nz * 0.32f) * n_g;
        }
        y = 0.0f;
        if (j_amp > 0.0005f) {                  /* the jingles */
            j_lp += (z - j_lp) * 0.55f;
            j_lp2 += ((z - j_lp) - j_lp2) * 0.7f;
            j_amp *= 0.99915f;
            y = j_lp2 * j_amp * j_g * 0.15f;
        }
        if (c_amp > 0.0005f) {                  /* a small bell for the procession, a clapper for the trotto */
            c_ph = wrap1(c_ph + (D.spb == 4u ? 1318.5f : 1900.0f) * ISR);
            c_amp *= D.spb == 4u ? 0.99992f : 0.997f;
            y += fsin1(c_ph) * c_amp * c_g * 0.09f;
        }
        l += x + d * 0.75f + y * 1.2f; r += x + d * 1.2f + y * 0.8f;
        l *= chvol; r *= chvol;
        /* the abbey */
        rv_acc += (l + r) * 0.5f;
        if ((half ^= 1u) == 0u) {
            if (rev > 0.0f) {
                float in = rv_acc * 0.115f, c[4], ol, orr;
                for (j = 0; j < 4u; j++) {
                    float q = cb[j][(cb_w - cb_len[j]) & (CB_N - 1u)];
                    cb_lp[j] += (q - cb_lp[j]) * 0.62f;
                    cb[j][cb_w & (CB_N - 1u)] = in + cb_lp[j] * D.fb + DNZ;
                    c[j] = q;
                }
                cb_w++;
                ol = c[0] - c[1] + c[2] - c[3];
                orr = c[0] + c[1] - c[2] - c[3];
                for (j = 0; j < 4u; j++) {
                    float *q = j < 2u ? &ol : &orr, bo = ap[j][(ap_w[j] - AP_LEN[j]) & (AP_N - 1u)], vin = *q + bo * 0.5f;
                    ap[j][ap_w[j] & (AP_N - 1u)] = vin;
                    ap_w[j]++;
                    *q = bo - vin * 0.5f;
                }
                rv_pl = rv_l; rv_pr = rv_r;
                rv_l = ol * rev; rv_r = orr * rev;
            }
            rv_acc = 0.0f;
            l += (rv_pl + rv_l) * 0.5f; r += (rv_pr + rv_r) * 0.5f;       /* (the half rate's samples joined) */
        } else { l += rv_l; r += rv_r; }
        d = l - dc_xl + 0.9975f * dc_yl; dc_xl = l; dc_yl = d; l = d;
        d = r - dc_xr + 0.9975f * dc_yr; dc_xr = r; dc_yr = d; r = d;
        /* the limiter */
        d = fabsf_(l) > fabsf_(r) ? fabsf_(l) : fabsf_(r);
        if (d > peak) peak = d;
        x = la_l[la_w]; y = la_r[la_w];
        la_l[la_w] = l; la_r[la_w] = r;
        la_w = (la_w + 1u) & (LIM_LA - 1u);
        lim_g += lim_d;
        if (lim_d < 0.0f ? lim_g < lim_t : lim_g > lim_t) { lim_g = lim_t; lim_d = 0.0f; }
        out[2u * i] += (int32_t)(clampf(x * lim_g, -1.0f, 1.0f) * 30000.0f);
        out[2u * i + 1u] += (int32_t)(clampf(y * lim_g, -1.0f, 1.0f) * 30000.0f);
    }
    if (peak >= lim_env) { lim_env = peak; lim_hold = 69u; }
    else if (lim_hold) lim_hold--;
    else lim_env += (peak - lim_env) * 0.0024f;
    lim_t = lim_env > LIM_TOP ? LIM_TOP / lim_env : 1.0f;
    z = (lim_t - lim_g) * (1.0f / (float)(LIM_LA - BLK));       /* there before the peak comes out */
    lim_d = z < 0.0f && lim_d < z ? lim_d : z;
    sample_ctr += n;
    vis_amp = peak;
    vis_count = cnt;
    if (vis_beat > 0.0f) vis_beat *= 0.995f;
    if (vis_clash > 0.0f) vis_clash *= 0.997f;
}
static void flush_states(void)
{
    uint32_t j;
    nz_lp = dnz(nz_lp); gh_l = dnz(gh_l); gh_r = dnz(gh_r); dr_amp = dnz(dr_amp); dr_lp = dnz(dr_lp); bz_lp = dnz(bz_lp); bz_env = dnz(bz_env);
    dc_xl = dnz(dc_xl); dc_yl = dnz(dc_yl); dc_xr = dnz(dc_xr); dc_yr = dnz(dc_yr); x1_ = dnz(x1_); x2_ = dnz(x2_);
    t_amp = dnz(t_amp); t_nz = dnz(t_nz); t_lp = dnz(t_lp); n_amp = dnz(n_amp); n_nz = dnz(n_nz); n_lp = dnz(n_lp);
    j_amp = dnz(j_amp); j_lp = dnz(j_lp); j_lp2 = dnz(j_lp2); c_amp = dnz(c_amp); lim_env = dnz(lim_env);
    rv_l = dnz(rv_l); rv_r = dnz(rv_r);
    for (j = 0; j < 3u; j++) { by1[j] = dnz(by1[j]); by2[j] = dnz(by2[j]); }
    for (j = 0; j < 4u; j++) cb_lp[j] = dnz(cb_lp[j]);
    t_pe = dnz(t_pe);
    vis_beat = dnz(vis_beat);
    vis_clash = dnz(vis_clash);
    for (j = 0; j < NV; j++) vo[j].off = dnz(vo[j].off);
}
#ifdef HERO_PROFILE
static volatile uint32_t prof_worst, prof_last;
#endif
static void render(int32_t *out, uint32_t n)
{
    uint32_t o;
    float (*tabs)[TL + 1u] = tab_front;
    if (derived_rev != patch_rev) {
        uint32_t was = D.kind;
        derived_rev = patch_rev;
        derive();
        if (was != D.kind)                      /* a string cannot go on as a pipe: they fade where they stand */
            for (o = 0; o < NV; o++)
                if (vo[o].stage) { gh_l += vo[o].last_l; gh_r += vo[o].last_r; vo[o].stage = 0; }
    }
    events();
    while (pending_steps) { pending_steps--; if (run || minst) on_step(); }
    flush_states();
    for (o = 0; o < n; o += BLK) block(out + 2u * o, n - o < BLK ? n - o : BLK, tabs);
}

/* ------------------------------------------------------------------------------------------------ the settings */
#define SET_MAGIC 0x314F5248u                   /* "HRO1" */
#define BANK_MAGIC 0x424F5248u                  /* "HROB" */
static struct { uint32_t magic; uint8_t preset, oct, page, next; patch_t p; } set;   /* next: the USER slot SAVE takes next (bits 0, 1), those it took (2..5) */
static struct { uint32_t magic; patch_t p[N_USER]; } bank;
static uint32_t save_slot(void);
static uint32_t dirty, t_save, t_touch;
enum { PG_VOICE, PG_GRACES, PG_MODE, PG_ORGANUM, PG_ABBEY, PG_DANCE, N_PAGES };
static void touched(void) { dirty = 1; t_save = H->ms(); patch_rev++; }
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
static void show_name(void)
{
    static char s[56];
    char *d = put_s(s, "HERO'S JOURNEY ");
    if (set.preset < N_PRESETS) d = put_s(d, STAGE_N[set.preset]);
    else d = put_u(put_s(d, "USER "), set.preset - N_PRESETS + 1u);
    if (HB_HOST_HAS(H, sound_name)) H->sound_name(s);
}
static void load_preset(uint32_t i)
{
    set.preset = (uint8_t)i;
    P = i < N_PRESETS ? PRESETS[i] : bank.p[(i - N_PRESETS) % N_USER];
    P.name[11] = 0;
    set.p = P;
    show_name();
    touched();
}

/* ------------------------------------------------------------------------------------------------ the page */
#define VELLUM HB_RGB(236, 220, 184)
#define INK HB_RGB(52, 34, 24)
#define FADED HB_RGB(140, 112, 80)
#define RUBRIC HB_RGB(178, 30, 24)
#define LAPIS HB_RGB(28, 58, 140)
#define LEAF HB_RGB(204, 150, 40)
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
#define MX 40                                   /* the miniature */
#define MY 42
#define TX 34                                   /* the title, the words, the staff and the margin: x from here */
#define TW 206
#define SY 172                                  /* the staff and the beasts, one picture: rows SY..239 */
#define SH 68
#define OV_Y 158                                /* the knobs, when they come up, from here down */
static uint16_t cbuf[TW * SH];
static uint32_t splash_on, splash_t0, need_full, t_stage;
static float an_a, an_on, an_kx, an_glint;

static uint16_t mix565(uint32_t a, uint32_t b, uint32_t t)      /* a to b, t of 4 */
{
    uint32_t r = ((a >> 11) * (4u - t) + (b >> 11) * t) >> 2, g = ((a >> 5 & 63u) * (4u - t) + (b >> 5 & 63u) * t) >> 2,
             l = ((a & 31u) * (4u - t) + (b & 31u) * t) >> 2;
    return (uint16_t)(r << 11 | g << 5 | l);
}
static uint16_t lit(uint16_t c, float g)
{
    float r = (float)(c >> 11) * g, gg = (float)((c >> 5) & 63u) * g, b = (float)(c & 31u) * g;
    uint32_t ri = r > 31.0f ? 31u : (uint32_t)r, gi = gg > 63.0f ? 63u : (uint32_t)gg, bi = b > 31.0f ? 31u : (uint32_t)b;
    return (uint16_t)(ri << 11 | gi << 5 | bi);
}
/* the bare page: vellum and its ivy, from their runs */
static void draw_page(void)
{
    uint32_t y, x, at = 0, r = 0;
    for (y = 0; y < 240u; y++) {
        uint16_t *o = cbuf + r * 240u;
        for (x = 0; x < 240u;) {
            uint32_t b = PAGE_RLE[at++], n = b & 15u;
            uint16_t c = SW(PAGE_PAL[b >> 4]);
            if (!n) n = (uint32_t)PAGE_RLE[at++] + 1u;
            while (n-- && x < 240u) o[x++] = c;
        }
        if (++r == 40u) { H->blit(0, (int32_t)(y - 39u), 240, 40, cbuf); r = 0; }
    }
}
/* blackletter (two bits a pixel) into cbuf, w wide; returns the pen */
typedef struct { const char *ch; const uint16_t *off; const uint8_t *adv, *wd; const int8_t *lsb; const uint8_t *px; uint32_t h; } frk_t;
static const frk_t FR = {FRK_CH, FRK_OFF, FRK_ADV, FRK_W, FRK_LSB, FRK_PX, FRK_H}, BG = {BIG_CH, BIG_OFF, BIG_ADV, BIG_W, BIG_LSB, BIG_PX, BIG_H};
static int32_t frk_text(const frk_t *f, uint32_t bw, int32_t x, const char *s, uint16_t c)
{
    for (; *s; s++) {
        uint32_t g = 0, gx, gy, w, bpr;
        const uint8_t *d;
        while (f->ch[g] && f->ch[g] != *s) g++;
        if (!f->ch[g]) continue;
        w = f->wd[g]; bpr = (w + 3u) >> 2; d = f->px + f->off[g];
        for (gy = 0; gy < f->h; gy++)
            for (gx = 0; gx < w; gx++) {
                uint32_t v = d[gy * bpr + (gx >> 2)] >> (6u - 2u * (gx & 3u)) & 3u;
                int32_t px = x + f->lsb[g] + (int32_t)gx;
                if (v && px >= 0 && px < (int32_t)bw) cbuf[gy * bw + (uint32_t)px] = SW(mix565(VELLUM, c, v == 3u ? 4u : v));
            }
        x += f->adv[g];
    }
    return x;
}
static void cb_clear(uint32_t n) { uint32_t i; for (i = 0; i < n; i++) cbuf[i] = SW(VELLUM); }
static void words(int32_t x, int32_t y, int32_t w, const char *s, uint16_t c, uint32_t center)      /* the host's letters, on vellum */
{
    int32_t tw = H->text_w(0, s);
    H->cv_begin(w, 16, VELLUM);
    H->cv_text(center == 1u ? (w - tw) / 2 : center ? w - tw : 0, 0, 0, s, c);
    H->cv_blit(x, y);
}
static void draw_title(void)
{
    int32_t x;
    char t[12];
    cb_clear(TW * FRK_H);
    if (set.preset < N_PRESETS) {
        x = frk_text(&FR, TW, 6, ROMAN[set.preset], LAPIS);
        frk_text(&FR, TW, x + 7, STAGE_N[set.preset], RUBRIC);
    } else {
        put_u(put_s(t, "User "), set.preset - N_PRESETS + 1u);
        frk_text(&FR, TW, 6, t, RUBRIC);
    }
    H->blit(TX, 19, TW, FRK_H, cbuf);
}
static void draw_words(void)                    /* LUTE   D DORIAN */
{
    char t[40], *p;
    const inst_t *in = &INST[P.inst < N_INST ? P.inst : 0];
    H->fill(TX, 156, TW, 16, VELLUM);
    words(MX, 156, 92, in->name, INK, 0);
    p = put_s(t, NOTE_N[P.finalis % 12u]);
    p = put_s(p, " ");
    put_s(p, MODE_N[P.mode < N_MODE ? P.mode : 0]);
    words(MX + 92, 156, 78, t, RUBRIC, 2);
}
/* the miniature in its gold frame, the leaf catching the light as you play */
static void draw_frame(void)
{
    H->fill(MX - 3, MY - 3, MINI_W + 6, MINI_H + 6, INK);
    H->fill(MX - 2, MY - 2, MINI_W + 4, MINI_H + 4, LEAF);
    H->fill(MX - 1, MY - 1, MINI_W + 2, MINI_H + 2, INK);
}
static void draw_mini(uint32_t now)
{
    uint32_t a = P.stage < 12u ? P.stage : 0u, y, x, k, r = 0;
    uint16_t pal[3][16], gold = MINI_GOLD[a];
    float g = 0.94f + 0.16f * an_a, u = (float)(now - t_stage) * (1.0f / 600.0f);
    int32_t gl = (int32_t)an_glint, open = u < 1.0f ? (int32_t)(u * (2.0f - u) * 84.0f) : 84;     /* a new stage opens like a book */
    for (k = 0; k < 16u; k++) {
        uint32_t au = gold >> k & 1u;
        pal[0][k] = SW(lit(MINI_PAL[a][k], au ? g + 0.12f * an_a : g));
        pal[1][k] = SW(au ? lit(MINI_PAL[a][k], g + 0.18f) : lit(MINI_PAL[a][k], g));
        pal[2][k] = SW(au ? lit(MINI_PAL[a][k], g + 0.42f) : lit(MINI_PAL[a][k], g));
    }
    for (y = 0; y < MINI_H; y++) {
        const uint8_t *s = &MINI_PX[a][y * (MINI_W / 2u)];
        uint16_t *o = cbuf + r * MINI_W;
        int32_t e = ((int32_t)y >> 1) - gl;
        for (x = 0; x < MINI_W; x += 2u) {
            uint32_t b = s[x >> 1];
            int32_t d = (int32_t)x + e, q;       /* the glint: a slanted band that crosses the leaf */
            d = d < 0 ? -d : d;
            q = d < 7 ? 2 : d < 16 ? 1 : 0;
            o[x] = pal[q][b >> 4];
            o[x + 1u] = pal[q][b & 15u];
        }
        if (open < 84)
            for (x = 0; x < MINI_W; x++)
                if ((int32_t)x < 84 - open || (int32_t)x >= 84 + open) o[x] = SW(VELLUM);
        if (++r == 56u) { H->blit(MX, MY + (int32_t)(y - 55u), MINI_W, 56, cbuf); r = 0; }
    }
}
/* a beast into the margin's picture: x, y its top left there, sh how far its head leans over its feet, flip: facing left */
static void beast(const uint8_t *px, const uint16_t *pal, int32_t w, int32_t h, int32_t x, int32_t y, float sh, int32_t squash)
{
    int32_t i, j;
    uint32_t bpr = (uint32_t)(w + 1) / 2u;
    for (j = 0; j < h - squash; j++) {
        int32_t sj = squash ? j * h / (h - squash) : j, yy = y + squash + j, dx = (int32_t)(sh * (float)(h - j));
        const uint8_t *s = px + (uint32_t)sj * bpr;
        if (yy < 0 || yy >= SH) continue;
        for (i = 0; i < w; i++) {
            uint32_t c = i & 1 ? s[i >> 1] & 15u : s[i >> 1] >> 4;
            int32_t xx = x + i + dx;
            if (c && xx >= 0 && xx < TW) cbuf[yy * TW + xx] = SW(pal[c]);
        }
    }
}
FI void dot(int32_t x, int32_t y, uint16_t c) { if (x >= 0 && x < TW && y >= 0 && y < SH) cbuf[y * TW + x] = SW(c); }
static int32_t degree_of(int32_t note)           /* steps of the mode over the finalis, in the octave the staff shows */
{
    int32_t n = to_mode(note) - (int32_t)D.fin, o = 0, k, d = 0;
    while (n >= 12) { n -= 12; o++; }
    for (k = 1; k <= n; k++) if (MODE_M[D.mode] >> k & 1u) d++;
    d += 7 * o - 35;                             /* 0: the finalis over C4 */
    while (d > 6) d -= 7;
    while (d < -1) d += 7;
    return d;
}
static void draw_margin(uint32_t now, float dts)
{
    uint32_t i, j, w = nq_w, n, in = P.inst < N_INST ? P.inst : 0u, sp = D.len ? D.len : 12u;
    int32_t hop, y, sx, ky;
    float bph, sway;
    cb_clear(TW * SH);
    /* the staff: four red lines, a C clef, the last notes as neumes */
    for (j = 0; j < 4u; j++) for (i = 6; i < 174u; i++) cbuf[(2u + j * 5u) * TW + i] = SW(HB_RGB(206, 96, 74));
    for (j = 0; j < 9u; j++) { dot(9, 3 + (int32_t)j, INK); dot(10, 3 + (int32_t)j, INK); }
    for (j = 0; j < 4u; j++) for (i = 0; i < 3u; i++) { dot(11 + (int32_t)j, 2 + (int32_t)i, INK); dot(11 + (int32_t)j, 10 + (int32_t)i, INK); }
    n = w < 13u ? w : 13u;
    for (i = 0; i < n; i++) {
        uint32_t q = (w - n + i) & 31u;
        int32_t nx = 22 + (int32_t)i * 12, a, b, ny = 17 - degree_of(nq[q].note) * 5 / 2;
        uint16_t c = nq[q].kind == V_MINSTREL ? LAPIS : INK;
        if (nq[q].orn) {                         /* a grace: the lozenge */
            for (a = -3; a <= 3; a++) for (b = -3; b <= 3; b++) if ((a < 0 ? -a : a) + (b < 0 ? -b : b) <= 3) dot(nx + 2 + a, ny + b, c);
        } else {
            for (a = 0; a < 5; a++) for (b = -2; b <= 2; b++) dot(nx + a, ny + b, c);
            if (i + 1u == n) for (b = 0; b < 9; b++) dot(nx + 4, ny + b, c);      /* the last one has its tail */
        }
    }
    /* the snail and the knight: a joust a bar long */
    bph = run ? ((float)vis_step + step_ph) / (float)sp : 0.0f;
    {
        float to = run ? (bph < 0.8f ? bph * 1.25f : (1.0f - bph) * 5.0f) : 0.0f;
        an_kx += (to - an_kx) * (dts * 14.0f > 1.0f ? 1.0f : dts * 14.0f);
    }
    ky = SH - KNIGHT_H - 1 - (run ? (int32_t)(4.0f * fabsf_(fsin1(frac(step_ph * 0.5f + (float)(vis_step & 1u) * 0.5f)))) : 0);
    sx = 153 + (run ? (int32_t)(6.0f * vis_clash) : (int32_t)(2.0f * fsin1(frac((float)now * 0.00015f))));
    y = SH - SNAIL_H - 1 - (run ? (int32_t)(9.0f * vis_clash * (1.0f - vis_clash) * 4.0f * 0.5f) : 0);
    beast(SNAIL_PX, SNAIL_PAL, SNAIL_W, SNAIL_H, sx, y, 0.0f, run ? (int32_t)(6.0f * vis_clash) : 0);
    beast(KNIGHT_PX, KNIGHT_PAL, KNIGHT_W, KNIGHT_H, 62 + (int32_t)(an_kx * 34.0f), ky, 0.0f, 0);
    /* the beast that plays: it hops at a note, and sways while one lasts */
    hop = (int32_t)(an_on * 7.0f);
    sway = an_a > 0.03f ? 0.05f * fsin1(frac((float)now * 0.0011f)) * (an_a > 0.4f ? 1.0f : an_a * 2.5f) : 0.0f;
    beast(BEAST_PX[in], BEAST_PAL[in], BEAST_W, BEAST_H, 4, SH - BEAST_H - 1 - hop, sway, an_on > 0.75f ? 0 : (int32_t)(vis_beat * 3.0f));
    H->blit(TX, SY, TW, SH, cbuf);
}

/* ------------------------------------------------------------------------------------------------ the knobs */
typedef struct { const char *name; uint8_t off, lo, hi; const char *const *names; } prm_t;
static const char *DANCE_N[N_DANCE];            /* (filled at the start from DANCE) */
#define F_(f) ((uint8_t)__builtin_offsetof(patch_t, f))
static const prm_t PRM[N_PAGES][4] = {
    {{"TONE", F_(tone), 0, 100, 0}, {"ATTACK", F_(attack), 0, 100, 0}, {"RELEASE", F_(release), 0, 100, 0}, {"VIBRATO", F_(vibrato), 0, 100, 0}},
    {{"GRACE", F_(grace), 0, N_GRACE - 1, GRACE_N}, {"OFTEN", F_(often), 0, 100, 0}, {"SPEED", F_(speed), 0, 100, 0}, {"BREATH", F_(breath), 0, 100, 0}},
    {{"MODE", F_(mode), 0, N_MODE - 1, MODE_N}, {"FINALIS", F_(finalis), 0, 11, NOTE_N}, {"KEYS", F_(keys), 0, 1, KEYS_N}, {"TUNING", F_(tuning), 0, 1, TUNE_N}},
    {{"ORGANUM", F_(organum), 0, N_ORG - 1, ORG_N}, {"VOICES", F_(voices), 0, 100, 0}, {"CANON", F_(canon), 0, N_CANON - 1, CANON_N}, {"C.LEVEL", F_(clevel), 0, 100, 0}},
    {{"ABBEY", F_(abbey), 0, 100, 0}, {"DRONE", F_(drone), 0, N_DRONE - 1, DRONE_N}, {"D.LEVEL", F_(dlevel), 0, 100, 0}, {"BUZZ", F_(buzz), 0, 100, 0}},
    {{"DANCE", F_(dance), 0, N_DANCE - 1, DANCE_N}, {"TEMPO", F_(tempo), 40, 180, 0}, {"DRUMS", F_(drums), 0, 100, 0}, {"BUSY", F_(busy), 0, 100, 0}},
};
#undef F_
static const char *const PAGE_N[N_PAGES] = {"THE VOICE", "THE GRACES", "THE MODE", "ORGANUM", "THE ABBEY", "THE DANCE"};
static const char *const HINT_N[N_PAGES] = {"SELECT: BEAST", "ALGO: BREATH", "", "CANON IN BEATS", "SEL: DRONE", "ARP: MINSTREL"};
static uint32_t drawn_page = ~0u, drawn_vals[4], drawn_title = ~0u, drawn_words = ~0u, t_frame, ov_on;
static void draw_params(void)
{
    static const uint16_t BAR_C[4] = {RUBRIC, LAPIS, HB_RGB(62, 112, 50), LEAF};
    uint32_t k;
    for (k = 0; k < 4u; k++) {
        const prm_t *q = &PRM[set.page][k];
        int32_t w;
        uint32_t v = ((const uint8_t *)&P)[q->off];
        char d[16];
        if (v == drawn_vals[k]) continue;
        drawn_vals[k] = v;
        if (q->names) put_s(d, q->names[v > q->hi ? q->hi : v]); else put_u(d, v);
        H->cv_begin(60, 56, VELLUM);
        H->cv_text((60 - H->text_w(0, q->name)) / 2, 0, 0, q->name, FADED);
        H->cv_text((60 - H->text_w(0, d)) / 2, 20, 0, d, INK);
        w = (int32_t)((v - q->lo) * 48u / (uint32_t)(q->hi - q->lo));
        H->cv_rect(5, 42, 50, 8, INK);
        H->cv_rect(6, 43, 48, 6, VELLUM);
        H->cv_rect(6, 43, w, 6, BAR_C[k]);
        H->cv_blit((int32_t)k * 60, OV_Y + 24);
    }
}
static void draw_overlay_frame(void)
{
    H->fill(0, OV_Y - 2, 240, 242 - OV_Y, VELLUM);
    H->fill(4, OV_Y - 2, 232, 1, RUBRIC);
    H->fill(4, OV_Y, 232, 1, LEAF);
    words(6, OV_Y + 4, 92, PAGE_N[set.page], RUBRIC, 0);
    words(98, OV_Y + 4, 136, HINT_N[set.page], FADED, 2);
}
static uint8_t key_held[27];
FI uint32_t key0(void) { return 53u + 12u * set.oct - 24u; }
static void leds(void)
{
    static const uint8_t PAGE_BTN[N_PAGES] = {HB_BTN_EDIT, HB_BTN_ENV, HB_BTN_GLO, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ};
    static const uint8_t USED[] = {HB_BTN_EDIT, HB_BTN_GLO, HB_BTN_ENV, HB_BTN_LFO, HB_BTN_FX, HB_BTN_SEQ, HB_BTN_PLAY,
                                   HB_BTN_REC, HB_BTN_ARP, HB_BTN_SAVE, HB_BTN_SEL, HB_BTN_OCT_DOWN, HB_BTN_OCT_UP};
    uint32_t i;
    for (i = 0; i < sizeof USED; i++) {
        uint32_t b = USED[i], on = (ov_on && b == PAGE_BTN[set.page]) || (b == HB_BTN_PLAY && run) || (b == HB_BTN_REC && hold) ||
                                   (b == HB_BTN_SEL && drone_on) || (b == HB_BTN_ARP && minst);
        H->led(b, on ? 1u : 2u);
    }
    for (i = 0; i < 27u; i++) {                 /* lit: held, or the minstrel's note (play along); the glow: the mode */
        uint32_t n = key0() + i;
        H->led(HB_LED_KEY(i), key_held[i] != HB_NO_NOTE || vis_min == n ? 1u : in_mode((int32_t)n) ? 2u : 0u);
    }
}
static void draw_splash(void)
{
    draw_page();
    cb_clear(TW * BIG_H);
    frk_text(&BG, TW, 14, "Hero's", LAPIS);
    H->blit(TX, 52, TW, BIG_H, cbuf);
    cb_clear(TW * BIG_H);
    frk_text(&BG, TW, 40, "Journey", RUBRIC);
    H->blit(TX, 94, TW, BIG_H, cbuf);
    words(TX, 146, TW - 6, "TWELVE STAGES,", INK, 1);
    words(TX, 164, TW - 6, "TWELVE INSTRUMENTS", INK, 1);
    cb_clear(TW * SH);
    beast(KNIGHT_PX, KNIGHT_PAL, KNIGHT_W, KNIGHT_H, 40, SH - KNIGHT_H - 1, 0.0f, 0);
    beast(SNAIL_PX, SNAIL_PAL, SNAIL_W, SNAIL_H, 130, SH - SNAIL_H - 1, 0.0f, 0);
    H->blit(TX, 188, TW, 240 - 188, cbuf + (uint32_t)TW * (SH - 52));
}
static void draw(uint32_t full)
{
    static uint32_t last, splash_drawn;
    uint32_t now = H->ms(), sig;
    float dts;
    hb_key0(H, (int32_t)key0());
    if (P.inst != built_inst) { built_inst = P.inst; build_tables(P.inst < N_INST ? P.inst : 0u); }
    if (splash_on) {
        if (now - splash_t0 < 1900u) {
            if (full || !splash_drawn) { splash_drawn = 1; draw_splash(); }
            return;
        }
        splash_on = 0;
        need_full = 1;
    }
    if (need_full) { need_full = 0; full = 1; t_stage = now; }
    if (full) {
        draw_page();
        draw_frame();
        drawn_title = drawn_page = drawn_words = ~0u;
        t_frame = 0; ov_on = 0;
    }
    if (drawn_title != set.preset) { if (drawn_title != ~0u) t_stage = now; drawn_title = set.preset; draw_title(); }
    if (t_touch && now - t_touch < 3500u) {     /* the knobs, for 3.5 s after one is touched */
        if (!ov_on || drawn_page != set.page) {
            uint32_t k;
            ov_on = 1;
            drawn_page = set.page;
            for (k = 0; k < 4u; k++) drawn_vals[k] = ~0u;
            draw_overlay_frame();
        }
        draw_params();
    } else if (ov_on) {                         /* and the page closes over them */
        ov_on = 0;
        draw_page();
        draw_frame();
        draw_title();
        drawn_words = ~0u;
        t_frame = 0;
    }
    sig = P.inst | (uint32_t)P.mode << 8 | (uint32_t)P.finalis << 16;
    if (!ov_on && sig != drawn_words) { drawn_words = sig; draw_words(); }
    if (now - t_frame >= 40u) {
        float amp = clampf(vis_amp * 1.6f, 0.0f, 1.0f);
        dts = last ? (float)(now - last) * 0.001f : 0.04f;
        if (dts > 0.2f) dts = 0.2f;
        last = now;
        t_frame = now;
        an_a += (amp - an_a) * (amp > an_a ? 0.5f : 0.12f);
        an_on = vis_on > an_on ? vis_on : an_on * 0.72f;
        vis_on = 0.0f;
        an_glint += dts * (60.0f + 260.0f * an_a);
        if (an_glint > 330.0f) an_glint = -60.0f;
        draw_mini(now);
        if (!ov_on) draw_margin(now, dts);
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
    uint32_t note = hb_key_note(H, key0() + k, k, vel ? vel : 100u);
    if (k < 27u) key_held[k] = (uint8_t)note;
    if (note != HB_NO_NOTE) push(EV_ON, note, vel ? vel : 100u);
}
static void key_up(uint32_t k)
{
    if (k < 27u && key_held[k] != HB_NO_NOTE) { push(EV_OFF, key_held[k], 0); key_held[k] = HB_NO_NOTE; }
}
static void key_play(uint32_t note, uint32_t vel) { push(vel ? EV_ON : EV_OFF, note & 127u, vel); }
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
        case HB_BTN_EDIT: page(PG_VOICE); break;
        case HB_BTN_ENV: page(PG_GRACES); break;
        case HB_BTN_GLO: page(PG_MODE); break;
        case HB_BTN_LFO: page(PG_ORGANUM); break;
        case HB_BTN_FX: page(PG_ABBEY); break;
        case HB_BTN_SEQ: page(PG_DANCE); break;
        case HB_BTN_PLAY: push(EV_RUN, !run, 0); return;
        case HB_BTN_ARP: push(EV_MINSTREL, !minst, 0); page(PG_DANCE); return;      /* (BUSY is his) */
        case HB_BTN_REC: push(EV_HOLD, !latch, 0); return;
        case HB_BTN_SEL:
            if (!drone_on && !P.drone) { P.drone = DR_FIFTH; touched(); }       /* a stage with no drone gets one */
            push(EV_DRONE, !drone_on, 0);
            return;
        case HB_BTN_SAVE: {
            uint32_t u = set.preset >= N_PRESETS ? set.preset - N_PRESETS : save_slot();
            bank.p[u] = P;
            bank.magic = BANK_MAGIC;
            set.preset = (uint8_t)(N_PRESETS + u);
            H->log(H->bank_save(&bank, sizeof bank) == 0 ? "hero: saved" : "hero: save failed");
            show_name();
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
        case HB_ENC_ALGORITHM: breath = clampf(breath + (float)arg * 0.02f, 0.05f, 1.0f); return;
        case HB_ENC_SELECT: {                    /* the same stage on another instrument */
            int32_t v = (int32_t)P.inst + (arg > 0 ? 1 : -1);
            P.inst = (uint8_t)(v < 0 ? N_INST - 1 : v >= N_INST ? 0 : v);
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
    switch (st & 0xF0u) {
    case 0x90: if (d2) end_splash(); push(d2 ? EV_ON : EV_OFF, d1 & 127u, d2); break;
    case 0x80: push(EV_OFF, d1 & 127u, 0); break;
    case 0xE0: bend = ((float)(int32_t)((d1 | d2 << 7) - 8192u) * (2.0f / 8192.0f)); break;
    case 0xC0: if (d1 < N_PRESETS + N_USER) load_preset(d1); break;
    case 0xB0:
        switch (d1) {
        case 1: wheel = (float)d2 * (0.6f / 127.0f); break;
        case 7: chvol = (float)d2 * (1.0f / 100.0f); break;
        case 11: breath = clampf((float)d2 * (1.0f / 127.0f), 0.05f, 1.0f); break;
        case 64: push(EV_HOLD, 2u | (d2 >= 64u), 0); break;
        case 120: case 123: push(EV_ALLOFF, 0, 0); break;
        default: break;
        }
        break;
    case 0xF0:
        if (st == 0xF8u) {
            uint32_t per = 24u / (D.spb ? D.spb : 4u);
            clk_cnt++;
            clk_seen = sample_ctr;
            if (clk_cnt % 24u == 0u) {           /* the clock's own beat, for the canon */
                float b = (float)(sample_ctr - clk_t);
                clk_t = sample_ctr;
                ext_beat = b > 8000.0f && b < 90000.0f ? b : 0.0f;
            }
            if (clk_cnt % per == 0u) pending_steps++;
        }
        else if (st == 0xFAu) {
            clk_seen = sample_ctr;   /* the clock leads from here: no step of our own before its first tick */
            push(EV_RUN, 1, 0); clk_cnt = 23u; pending_steps = 0; }     /* step 0 on the first clock */
        else if (st == 0xFBu) { clk_seen = sample_ctr; run = 1; }
        else if (st == 0xFCu) run = 0;
        break;
    default: break;
    }
}
static void note(uint32_t ch, uint32_t key, uint32_t vel) { (void)ch; if (vel) end_splash(); push(vel ? EV_ON : EV_OFF, key & 127u, vel); }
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
    if (p->inst >= N_INST) p->inst = 0;
    if (p->stage >= 12u) p->stage = 0;
    p->name[sizeof p->name - 1u] = 0;
}
/* SAVE from a stage: the first USER slot still as it came, then each in turn */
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
    for (i = 0; i < N_DANCE; i++) DANCE_N[i] = DANCE[i].name;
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
        set.page = PG_VOICE;
        set.p = PRESETS[0];
    }
    for (i = 0; i < N_USER; i++) patch_fix(&bank.p[i]);
    patch_fix(&set.p);
    if (set.page >= N_PAGES) set.page = PG_VOICE;
    if (set.oct > 4u) set.oct = 2;
    if (set.preset >= N_PRESETS + N_USER) set.preset = 0;
    P = set.p;
    built_inst = P.inst;
    build_tables(P.inst);
    derive();
    derived_rev = patch_rev;
    run = 0; minst = 0; drone_on = 0; hold = latch = ped = 0; n_held = 0; n_phys = 0; dirty = 0;
    splash_on = 1;
    splash_t0 = H->ms();
    show_name();
    H->log("hero: ready");
    return 0;
}
static void release(void) { push(EV_ALLOFF, 0, 0); run = 0; minst = 0; }

HB_DESC = {HB_ABI, "HERO'S JOURNEY", init, release, note, cc, render, ui, draw, 0, 0,
           HB_F_SCREEN | HB_F_PANEL | HB_F_MIDI_RT | HB_F_ASK, midi};
