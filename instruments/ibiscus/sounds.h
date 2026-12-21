/* SPDX-License-Identifier: GPL-3.0-only */
/* IBISCUS' tables: the sounds, the basses, the beats, the patterns. */
enum { E_VA, E_REED, E_FM };                    /* the three engines */
enum { W_SAW, W_SQR, W_P25, W_TRI, W_SIN, W_ORG, N_WAVE };
enum { M_CHORUS, M_FLANGER, M_PHASER, M_TREM, N_MOT };
enum { PF_OFF, PF_STRUM, PF_STRUM2, PF_SLOP, PF_ARP, PF_ARPUD, PF_ARP2, PF_HARP, PF_PAT, N_PAT = 11, N_PERF = PF_PAT + N_PAT };

/* a sound. VA: two waves (o2: the second's semitones), FM: r1 the modulator's ratio x 2, r2 the second pair's,
 * ix the index; REED: ix the reed's bark. times in 10 ms, the rest 0..100 */
typedef struct {
    char name[13];
    uint8_t eng, w1, w2;
    int8_t o2;
    uint8_t det, mix, nz;                       /* cents, the second's share, noise */
    uint8_t cut, res, env, fd;                  /* the filter: cutoff, resonance, its envelope and decay */
    uint8_t a, d, s, r;
    uint8_t r1, r2, ix, ixd;
    uint8_t lev;
    uint8_t perf, rate, drive, mt, mot, echo, rev;
} snd_t;
#define N_SND 24
static const snd_t SND[N_SND] = {
    /*               eng    w1     w2    o2 det mix nz  cut res env fd   a   d   s   r  r1 r2 ix ixd lev perf    rate drv mt      mot ech rev */
    {"LEMONGRASS",   E_VA,  W_SAW, W_SAW,  0, 11, 50, 0, 50, 22, 34, 60,  1,120, 70, 28, 0, 0, 0, 0, 50, PF_OFF,   30, 10, M_PHASER, 55, 18, 30},
    {"VELVET PAD",   E_VA,  W_SAW, W_P25,  0, 14, 50, 1, 42, 10, 20,120, 35,150, 85, 90, 0, 0, 0, 0, 52, PF_OFF,   30,  0, M_CHORUS, 70, 15, 55},
    {"OLD REED",     E_REED,W_SIN, W_SIN,  0,  0,  0, 0, 78,  5, 15, 50,  0,170,  0, 18, 0, 0,45,40, 74, PF_OFF,   20, 12, M_TREM,   40,  8, 22},
    {"DX PETAL",     E_FM,  W_SIN, W_SIN,  0,  3, 35, 0, 90,  0,  0, 50,  0,190,  0, 22, 2,28,34,55, 74, PF_OFF,   20,  0, M_CHORUS, 45, 12, 30},
    {"BRASS PETAL",  E_VA,  W_SAW, W_SAW,  0,  8, 50, 0, 38, 16, 48, 35,  4, 90, 75, 16, 0, 0, 0, 0, 52, PF_OFF,   20, 12, M_CHORUS, 35, 10, 28},
    {"SUNDAY PWM",   E_VA,  W_SQR, W_P25,  0,  9, 50, 0, 47, 14, 26, 80,  2,140, 70, 34, 0, 0, 0, 0, 46, PF_OFF,   20,  0, M_CHORUS, 60, 20, 32},
    {"MOTH STRINGS", E_VA,  W_SAW, W_SAW, 12, 16, 40, 0, 58,  5,  8, 80, 22,120, 90, 55, 0, 0, 0, 0, 46, PF_OFF,   20,  0, M_PHASER, 65, 12, 50},
    {"POLLEN",       E_VA,  W_SAW, W_SQR, 12,  6, 35, 0, 34, 34, 58, 18,  0, 45,  0, 24, 0, 0, 0, 0, 66, PF_OFF,   20,  0, M_CHORUS, 30, 42, 34},
    {"TIDE POOL",    E_VA,  W_P25, W_SAW,-12, 10, 45, 1, 45, 26, 24, 90, 12,150, 80, 70, 0, 0, 0, 0, 50, PF_OFF,   20,  0, M_FLANGER,65, 30, 50},
    {"NECTAR LEAD",  E_VA,  W_SAW, W_SQR,  0,  7, 50, 0, 52, 30, 34, 45,  1, 80, 80, 14, 0, 0, 0, 0, 48, PF_OFF,   20, 28, M_CHORUS, 25, 35, 24},
    {"HOT REED",     E_REED,W_SIN, W_SIN,  0,  0,  0, 0, 70,  5, 20, 40,  0,180,  0, 18, 0, 0,75,50, 62, PF_OFF,   20, 55, M_PHASER, 45, 15, 22},
    {"GREENHOUSE",   E_FM,  W_SIN, W_SIN,  0,  5, 45, 0, 88,  0,  0, 50,  0,230,  0, 80, 7, 8,30,70, 62, PF_OFF,   20,  0, M_CHORUS, 40, 32, 52},
    {"MARIMBA",      E_FM,  W_SIN, W_SIN,  0,  0, 25, 0, 85,  0,  0, 50,  0, 42,  0, 20, 8,20,26, 8, 86, PF_OFF,   20,  0, M_CHORUS, 10, 18, 34},
    {"NYLON VINE",   E_FM,  W_SIN, W_SIN,  0,  4, 40, 0, 72, 10, 25, 30,  0,110,  0, 18, 6, 2,38,22, 76, PF_STRUM, 32,  5, M_CHORUS, 25, 14, 30},
    {"CHAPEL",       E_VA,  W_ORG, W_ORG, 12,  4, 30, 1, 74,  0,  0, 50,  3, 60,100, 26, 0, 0, 0, 0, 54, PF_OFF,   20,  0, M_CHORUS, 40,  0, 62},
    {"GARAGE ORGAN", E_VA,  W_ORG, W_SQR,  0,  3, 28, 0, 80,  5,  0, 50,  0, 60,100,  6, 0, 0, 0, 0, 48, PF_OFF,   20, 35, M_TREM,   45,  8, 20},
    {"GLASS PAD",    E_FM,  W_SIN, W_SIN,  0,  9, 50, 0, 84,  0,  0, 50, 30,200, 80, 95, 4, 6,26,90, 54, PF_OFF,   20,  0, M_PHASER, 50, 26, 60},
    {"SLOW SUNDAY",  E_REED,W_SIN, W_SIN,  0,  0,  0, 0, 62,  5, 18, 60,  0,190,  0, 40, 0, 0,40,45, 76, PF_SLOP,  45, 10, M_CHORUS, 55, 25, 42},
    {"BIG STRUM",    E_VA,  W_SAW, W_SQR,  0,  9, 45, 0, 44, 20, 42, 40,  0,110, 25, 40, 0, 0, 0, 0, 52, PF_STRUM2,36,  5, M_PHASER, 45, 25, 36},
    {"FIREFLIES",    E_VA,  W_P25, W_SAW, 12,  6, 30, 0, 38, 36, 50, 16,  0, 40,  0, 20, 0, 0, 0, 0, 68, PF_ARP2,  55,  0, M_CHORUS, 40, 50, 40},
    {"HARPA",        E_FM,  W_SIN, W_SIN,  0,  3, 35, 0, 80,  5, 15, 40,  0,130,  0, 60, 4, 2,24,20, 74, PF_HARP,  35,  0, M_CHORUS, 25, 28, 54},
    {"BOSSA REED",   E_REED,W_SIN, W_SIN,  0,  0,  0, 0, 74,  5, 15, 40,  0,140,  0, 12, 0, 0,50,30, 76, PF_PAT+2, 55,  8, M_TREM,   30, 10, 24},
    {"DISCO STABS",  E_VA,  W_SAW, W_SAW,  0, 12, 50, 0, 46, 20, 50, 20,  0, 60, 30, 10, 0, 0, 0, 0, 54, PF_PAT+4, 55, 10, M_CHORUS, 40, 15, 28},
    {"UNDERTOW",     E_VA,  W_SQR, W_SAW,-12, 13, 50, 2, 36, 40, 44,140, 18,200, 70, 99, 0, 0, 0, 0, 50, PF_OFF,   20, 15, M_FLANGER,75, 38, 58},
};
#define N_BASS 12
static const snd_t BASS[N_BASS] = {
    /*               eng    w1     w2    o2 det mix nz  cut res env fd   a   d   s   r  r1 r2 ix ixd lev  (drive) */
    {"ROUND",        E_VA,  W_TRI, W_SIN,  0,  0, 40, 0, 42,  5, 20, 30,  0,150, 60, 10, 0, 0, 0, 0, 78, 0, 0,  8, 0, 0, 0, 0},
    {"FINGER",       E_VA,  W_SAW, W_TRI,  0,  0, 60, 0, 30, 12, 34, 22,  0,120, 45,  9, 0, 0, 0, 0, 80, 0, 0, 12, 0, 0, 0, 0},
    {"PICKED",       E_VA,  W_P25, W_TRI,  0,  0, 45, 2, 34, 15, 44, 10,  0, 90, 35,  7, 0, 0, 0, 0, 78, 0, 0, 18, 0, 0, 0, 0},
    {"BIG EIGHT",    E_VA,  W_SIN, W_SIN,  0,  0, 40, 0, 60,  0, 10, 10,  0,250,  0, 30, 0, 0, 0, 0, 92, 0, 0, 20, 0, 0, 0, 0},
    {"MEADOW",       E_VA,  W_SAW, W_SQR,-12,  6, 45, 0, 28, 25, 30, 45,  1,140, 65, 14, 0, 0, 0, 0, 70, 0, 0,  5, 0, 0, 0, 0},
    {"FIFTHS",       E_VA,  W_ORG, W_ORG,  7,  2, 45, 0, 46,  0,  0, 30,  0, 90,100,  6, 0, 0, 0, 0, 62, 0, 0, 10, 0, 0, 0, 0},
    {"FM KNOCK",     E_FM,  W_SIN, W_SIN,  0,  0, 25, 0, 70,  0,  0, 30,  0,130, 30,  9, 2, 4,46,14, 78, 0, 0,  5, 0, 0, 0, 0},
    {"FUZZ",         E_VA,  W_SQR, W_SAW,  0,  8, 50, 0, 38, 20, 26, 35,  0,120, 70, 10, 0, 0, 0, 0, 54, 0, 0, 80, 0, 0, 0, 0},
    {"ACID",         E_VA,  W_SAW, W_SAW,  0,  3, 20, 0, 24, 66, 52, 18,  0, 90, 50,  6, 0, 0, 0, 0, 62, 0, 0, 35, 0, 0, 0, 0},
    {"REESE",        E_VA,  W_SAW, W_SAW,  0, 24, 50, 0, 32, 15,  8, 60,  1,150, 90, 14, 0, 0, 0, 0, 66, 0, 0, 20, 0, 0, 0, 0},
    {"REED LOW",     E_REED,W_SIN, W_SIN,  0,  0,  0, 0, 55,  0, 20, 30,  0,170, 20, 12, 0, 0,65,30, 82, 0, 0, 15, 0, 0, 0, 0},
    {"PEDAL",        E_VA,  W_SIN, W_ORG,-12,  0, 45, 0, 40,  0,  0, 30,  3, 90,100, 20, 0, 0, 0, 0, 78, 0, 0,  0, 0, 0, 0, 0},
};

/* the patterns: 16 steps; 1..7 a note of the chord, A all of it, L its lower half, U its upper half */
static const char PAT[N_PAT][17] = {
    "A...A...A...A...", "L.U.L.U.L.U.L.U.", "A..A..A...A..A..", "1.UU1.U.1.UU1.UU", "..A...A...A...A.", "A..A..A.A..A..A.",
    "1.3.2.3.1.3.2.3.", "1234.234.234.23.", "A.....A.L.U...U.", "1..U..1.U..1..U.", "A.AA..A.A.A..AA.",
};

/* the beats: kick, snare, closed hat, open hat, rim; swing: how late an odd sixteenth comes (ticks of 24) */
typedef struct { char name[13]; uint8_t bpm, swing; const char *k, *s, *c, *o, *r; } beat_t;
#define N_BEAT 20
#define O16 "................"
static const beat_t BEAT[N_BEAT] = {
    {"SLOW BLOOM",   84, 3, "x.....x.x.......", "....x.......x...", "x.x.x.x.x.x.x.x.", "..............x.", O16},
    {"BOSSA",       124, 0, "x..xx..xx..xx..x", O16,                "x.x.x.x.x.x.x.x.", O16,                "x..x..x...x..x.."},
    {"TRAP",         70, 0, "x......x..x.....", "........x.......", "x.x.xxx.x.xxx.xx", "......x.........", O16},
    {"LATIN",       104, 0, "x..x..x.x..x..x.", "......x.......x.", "xxxxxxxxxxxxxxxx", O16,                "x..x...x..x.x..."},
    {"BIG HOUSE",   122, 0, "x...x...x...x...", "....x.......x...", "x.x.x.x.x.x.x.x.", "..x...x...x...x.", O16},
    {"DISCO",       116, 0, "x...x...x...x...", "....x.......x...", "xx.xxx.xxx.xxx.x", "..x...x...x...x.", O16},
    {"MOTORIK",     144, 0, "x.x.x.x.x.x.x.x.", "....x.......x...", "x.x.x.x.x.x.x.x.", O16,                O16},
    {"PSYCH ROCK",  108, 2, "x..x..x...x.....", "....x..x.x..x...", "x.x.x.x.x.x.x.x.", "..............x.", O16},
    {"BOOM BAP",     90, 6, "x......x..x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", ".......x........", O16},
    {"TECHNO",      130, 0, "x...x...x...x...", O16,                "xxx.xxx.xxx.xxx.", "..x...x...x...x.", "...x..x....x..x."},
    {"HALF TIME",    76, 0, "x.........x.....", "........x.......", "x.x.x.x.x.x.x.x.", O16,                O16},
    {"BREAKS",      134, 0, "x.x.......xx....", "....x..x.x..x..x", "x.x.x.x.x.x.x.x.", "..........x.....", O16},
    {"DUB",          74, 4, "........x.......", "........x.......", "..x...x...x...x.", O16,                "...x......x....."},
    {"SHUFFLE",     100, 8, "x.....x.x.......", "....x.......x...", "x..xx..xx..xx..x", O16,                O16},
    {"MACHINE POP", 112, 0, "x.....x.x.......", "....x.......x...", "x.x.x.x.x.x.x.x.", O16,                "..x..x....x..x.."},
    {"SOUL",         96, 5, "x..x....x.x.....", "....x..x....x...", "x.x.x.x.x.x.x.x.", "......x.........", O16},
    {"BALLAD",       66, 0, "x.......x.x.....", "....x.......x...", "x.x.x.x.x.x.x.x.", O16,                O16},
    {"ELECTRO",     118, 0, "x..x..x...x.....", "....x.......x...", "xxxxxxxxxxxxxxxx", "..............x.", "............x..x"},
    {"DEMBOW",       94, 0, "x...x...x...x...", "...x..x....x..x.", "x.x.x.x.x.x.x.x.", O16,                O16},
    {"RIM ONLY",     80, 2, "x...............", O16,                "..x...x...x...x.", O16,                "....x.......x..."},
};
