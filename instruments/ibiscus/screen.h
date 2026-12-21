/* SPDX-License-Identifier: GPL-3.0-only */
/* IBISCUS' screen: the instrument itself. A sand shell with its speaker slots, a black panel with a small bright
 * display and nine knobs (three with yellow caps, the bass' in red), a dark deck with the eight chord buttons, the two
 * voicing dials and an octave of keys, all moving with what is played; and in the display a hibiscus: each petal is a
 * note of the chord, and it opens as the note sounds. */
#define HB_BTN_SCL_ HB_BTN_SEL
#define N_PAGE 5u
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
static uint32_t page, page_t, latch, cbtn_vis, drum_mode, want_lsave, vis_dr;
static int32_t turn[7] = {0, 2, -3, 4, 1, -2, 3};
static char toast[20];
static uint32_t toast_until;

static char *put_s(char *p, const char *s) { while (*s) *p++ = *s++; *p = 0; return p; }
static char *put_u(char *p, uint32_t v)
{
    char t[12];
    int32_t n = 0;
    do { t[n++] = (char)('0' + v % 10u); v /= 10u; } while (v && n < 11);
    while (n) *p++ = t[--n];
    *p = 0;
    return p;
}
static void say(const char *a)
{
    uint32_t i;
    for (i = 0; i < 19u && a[i]; i++) toast[i] = a[i];
    toast[i] = 0;
    toast_until = H->ms() + 1300u;
}

/* ------------------------------------------------------------------------------------------------ painting */
typedef struct { uint8_t r, g, b; } rgb_t;
#define ROWS 16
static uint16_t strip[240 * ROWS];
static int32_t sy0, sy1;                        /* the rows the strip holds */
FI uint16_t c565(rgb_t c) { return HB_RGB(c.r, c.g, c.b); }
FI rgb_t mix(rgb_t a, rgb_t b, int32_t t)       /* t of 256 */
{
    rgb_t o;
    o.r = (uint8_t)(a.r + ((b.r - a.r) * t >> 8)); o.g = (uint8_t)(a.g + ((b.g - a.g) * t >> 8)); o.b = (uint8_t)(a.b + ((b.b - a.b) * t >> 8));
    return o;
}
static const rgb_t K_ORANGE = {222, 98, 44}, K_ORANGE2 = {196, 74, 34}, K_SAND = {204, 164, 98}, K_SAND2 = {150, 116, 62},
    K_SAND3 = {226, 192, 130}, K_BLACK = {0, 0, 0}, K_DECK = {54, 51, 50}, K_DECK2 = {40, 38, 37}, K_KEY = {84, 79, 76}, K_KEYL = {30, 28, 28},
    K_DARK = {16, 15, 15}, K_YEL = {250, 194, 56}, K_RED = {242, 78, 42}, K_CREAM = {238, 228, 206}, K_GREY = {104, 100, 98}, K_DIM = {130, 124, 116};
FI void px(int32_t x, int32_t y, rgb_t c, int32_t a)    /* a of 256 over what is there */
{
    uint16_t *d, v;
    rgb_t o;
    if ((uint32_t)x >= 240u || y < sy0 || y >= sy1 || a <= 0) return;
    d = &strip[(y - sy0) * 240 + x];
    if (a < 256) {
        v = SW(*d);
        o.r = (uint8_t)((v >> 8) & 0xF8u); o.g = (uint8_t)((v >> 3) & 0xFCu); o.b = (uint8_t)(v << 3);
        c = mix(o, c, a);
    }
    v = c565(c);
    *d = SW(v);
}
static void rect(int32_t x, int32_t y, int32_t w, int32_t h, rgb_t c)
{
    int32_t i, j, y1 = y + h < sy1 ? y + h : sy1;
    uint16_t v = c565(c);
    v = SW(v);
    if (x < 0) { w += x; x = 0; }
    if (x + w > 240) w = 240 - x;
    for (j = y < sy0 ? sy0 : y; j < y1; j++) for (i = x; i < x + w; i++) strip[(j - sy0) * 240 + i] = v;
}
static void disc(float cx, float cy, float r, rgb_t c)
{
    int32_t x, y, y0 = (int32_t)(cy - r) - 1, y1 = (int32_t)(cy + r) + 2;
    if (y0 < sy0) y0 = sy0;
    if (y1 > sy1) y1 = sy1;
    for (y = y0; y < y1; y++)
        for (x = (int32_t)(cx - r) - 1; x <= (int32_t)(cx + r) + 1; x++) {
            float dx = (float)x - cx, dy = (float)y - cy, a = (r * r - dx * dx - dy * dy) / (2.0f * r) + 0.5f;
            px(x, y, c, (int32_t)(clampf(a, 0.0f, 1.0f) * 256.0f));
        }
}
static void rrect(int32_t x, int32_t y, int32_t w, int32_t h, int32_t r, rgb_t c)      /* rounded corners */
{
    int32_t i, j;
    if (y >= sy1 || y + h <= sy0) return;
    rect(x, y + r, w, h - 2 * r, c);
    rect(x + r, y, w - 2 * r, r, c);
    rect(x + r, y + h - r, w - 2 * r, r, c);
    for (j = 0; j < r; j++) for (i = 0; i < r; i++) {
        float dx = (float)(r - i) - 0.5f, dy = (float)(r - j) - 0.5f;
        int32_t a = (int32_t)(clampf(((float)(r * r) - dx * dx - dy * dy) / (2.0f * (float)r) + 0.5f, 0.0f, 1.0f) * 256.0f);
        px(x + i, y + j, c, a); px(x + w - 1 - i, y + j, c, a);
        px(x + i, y + h - 1 - j, c, a); px(x + w - 1 - i, y + h - 1 - j, c, a);
    }
}
/* the small print: 3 x 5, a bit a pixel, rows from the top */
static const uint16_t F35[36] = {      /* 0..9, A..Z (art/make_font.py) */
    0x7B6F, 0x2C97, 0x73E7, 0x72CF, 0x5BC9, 0x79CF, 0x79EF, 0x7252, 0x7BEF, 0x7BCF, 0x2BED, 0x6BAE,
    0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D,
    0x2B6A, 0x6BA4, 0x2B73, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7};
static void tiny(int32_t x, int32_t y, const char *s, rgb_t c)
{
    for (; *s; s++, x += 4) {
        uint32_t g = *s >= '0' && *s <= '9' ? F35[*s - '0'] : *s >= 'A' && *s <= 'Z' ? F35[*s - 'A' + 10] : 0u, b;
        for (b = 0; b < 15u; b++) if ((g >> (14u - b)) & 1u) px(x + (int32_t)(b % 3u), y + (int32_t)(b / 3u), c, 256);
    }
}
static int32_t tiny_w(const char *s) { int32_t n = 0; while (*s++) n += 4; return n - 1; }

/* ------------------------------------------------------------------------------------------------ the instrument */
static const char *const KN[9] = {"SOUND", "PERFORM", "FX", "KEY", "BASS", "LOOP", "BPM", "OPT", "VOL"};
static const uint8_t KX[9] = {14, 42, 66, 88, 114, 138, 161, 184, 206};
/* each panel knob: which encoder turns it on which page */
static float knob_angle(uint32_t i)
{
    int32_t t;
    switch (i) {
    case 0: t = turn[4]; break;
    case 1: t = turn[0]; break;
    case 2: t = turn[1]; break;
    case 3: t = turn[2]; break;
    case 4: t = turn[3]; break;
    case 5: t = (int32_t)set.looplen * 3; break;
    case 6: t = set.bpm; break;
    case 7: t = (int32_t)page * 3; break;
    default: t = (int32_t)(H->master() >> 8); break;
    }
    return wrap1((float)(((t % 24) + 24) % 24) * (1.0f / 24.0f));
}
static void ptr(float cx, float cy, float r0, float r1, float a, rgb_t c)      /* a pointer at a (0 up, turning right) */
{
    float s = lfo(a), k = lfo(wrap1(a + 0.25f)), r;
    for (r = r0; r <= r1; r += 0.7f) disc(cx + s * r, cy - k * r, 0.9f, c);
}
#define PY 108                                  /* the knobs' rows */
#define DY 152                                  /* the deck's */
static void shell(void)                         /* what is around everything: orange, then the sand shell */
{
    int32_t y;
    for (y = sy0; y < sy1; y++) rect(0, y, 240, 1, mix(K_ORANGE2, K_ORANGE, y));
    rrect(1, 0, 238, 238, 12, K_SAND2);
    rrect(1, 0, 238, 234, 12, K_SAND);
    rect(13, 0, 214, 1, K_SAND3);
}
static void paint(void)
{
    uint32_t i;
    int32_t x, y;
    static const char *const PN[2][8] = {{"DIM", "MIN", "MAJ", "SUS", "6", "MIN7", "MAJ7", "9"}, {"HT", "MT", "LT", "OH", "CH", "RIM", "SNR", "KCK"}};
    shell();
    for (i = 0; i < 9u; i++) {                  /* the speakers' slots, left and right on the shell's back */
        x = 18 + (int32_t)i * 8;
        rect(x, 3, 5, 3, K_SAND2); rect(x + 132, 3, 5, 3, K_SAND2);
    }
    rrect(4, 9, 232, 150, 6, K_BLACK);          /* the black panel */
    for (i = 0; i < 9u; i++) {
        float cx = (float)KX[i], cy = (float)PY + 14.0f, a = knob_angle(i);
        uint32_t lit = (i == 3u && set.keymode) || (i == 4u && set.bass) || (i == 5u && lst != L_EMPTY && lst != L_STOP) || (i == 6u && beat_on) || (i == 1u && P.perf);
        rgb_t cap = i < 3u ? K_YEL : i == 4u ? K_RED : K_GREY;
        disc(cx, cy + 2.0f, 9.6f, K_DARK);
        disc(cx, cy + 1.0f, 9.4f, K_DECK2);
        disc(cx, cy, 7.6f, mix(cap, K_BLACK, 90));
        disc(cx, cy - 0.7f, 7.0f, cap);
        ptr(cx, cy - 0.7f, 3.2f, 6.0f, a, i < 3u || i == 4u ? K_DARK : K_CREAM);
        tiny(KX[i] - tiny_w(KN[i]) / 2, PY + 29, KN[i], K_CREAM);
        if (lit) disc(cx + 10.5f, cy - 9.0f, 1.5f, i == 5u && (lst == L_REC || lst == L_DUB) ? K_RED : K_YEL);
    }
    for (y = 0; y < LOGO_H; y++) for (x = 0; x < LOGO_W; x++) px(221 + x, DY - 2 - LOGO_H + y, K_CREAM, LOGO[y * LOGO_W + x] * 17);
    /* the deck */
    rrect(4, DY, 232, 78, 6, K_DECK);
    rect(4, DY, 232, 8, K_DECK);
    rect(4, DY, 232, 1, mix(K_DECK, K_CREAM, 40));
    for (i = 0; i < 8u; i++) {                  /* the chord buttons: the types over the extensions */
        uint32_t on = drum_mode ? (vis_dr >> i) & 1u : (cbtn_vis >> i) & 1u;
        int32_t w = i < 4u ? 0 : 1;
        x = 10 + (int32_t)(i & 3u) * 21; y = DY + 8 + w * 32;
        rrect(x - 1, y - 1, 21, 21, 4, K_DARK);
        rrect(x, y + (on ? 1 : 0), 19, on ? 18 : 17, 4, on ? (w ? K_RED : K_YEL) : i < 4u ? K_DECK2 : K_KEY);
        if (!on) rrect(x + 3, y + 3, 13, 11, 4, i < 4u ? K_DARK : K_DECK);
        tiny(x + 9 - tiny_w(PN[drum_mode][i]) / 2, y + 22, PN[drum_mode][i], on ? K_YEL : K_CREAM);
    }
    disc(111.0f, (float)DY + 24.0f, 15.5f, K_DARK);     /* the big voicing dial, the bass' small one */
    disc(111.0f, (float)DY + 22.5f, 14.0f, (rgb_t){34, 32, 32});
    disc(111.0f, (float)DY + 22.0f, 10.5f, (rgb_t){24, 23, 23});
    ptr(111.0f, (float)DY + 22.0f, 7.0f, 12.0f, wrap1((float)set.win * (1.0f / 24.0f) - (float)(set.win / 24u)), K_YEL);
    tiny(97, DY + 43, "VOICING", K_CREAM);
    disc(111.0f, (float)DY + 61.0f, 8.8f, K_DARK);
    disc(111.0f, (float)DY + 60.0f, 7.8f, (rgb_t){34, 32, 32});
    ptr(111.0f, (float)DY + 60.0f, 3.5f, 6.5f, wrap1((float)set.bwin * (1.0f / 24.0f) - (float)(set.bwin / 24u)), K_RED);
    {                                           /* the keys: an octave, the chord's notes lit in it */
        static const uint8_t WK_[7] = {0, 2, 4, 5, 7, 9, 11}, BK[5] = {1, 3, 6, 8, 10}, BP[5] = {0, 1, 3, 4, 5};
        uint32_t m = vis_mask, r = vis_root;
        rect(130, DY + 1, 106, 77, K_DARK);
        for (i = 0; i < 7u; i++) {
            uint32_t on = (m >> WK_[i]) & 1u;
            x = 131 + (int32_t)i * 15;
            rrect(x, DY - 1, 14, on ? 77 : 75, 3, on ? (WK_[i] == r ? K_YEL : mix(K_YEL, K_KEY, 110)) : K_KEY);
            if (!on) rect(x + 1, DY + 71, 12, 1, K_GREY);
        }
        for (i = 0; i < 5u; i++) {
            uint32_t on = (m >> BK[i]) & 1u;
            x = 131 + (int32_t)BP[i] * 15 + 10;
            rrect(x - 1, DY - 4, 11, on ? 50 : 49, 2, K_KEYL);
            rrect(x, DY - 4, 9, on ? 48 : 45, 2, on ? (BK[i] == r ? K_YEL : mix(K_YEL, K_KEY, 110)) : K_DARK);
        }
        rect(130, DY - 5, 106, 5, K_BLACK);
    }
}
static void paint_rows(int32_t y0, int32_t y1)
{
    for (; y0 < y1; y0 += ROWS) {
        sy0 = y0; sy1 = y0 + ROWS < y1 ? y0 + ROWS : y1;
        paint();
        H->blit(0, sy0, 240, sy1 - sy0, strip);
    }
}

/* ------------------------------------------------------------------------------------------------ the hibiscus */
#define FW 66
#define FX0 166
#define FY0 13
static uint8_t f_a[FW * FW], f_r[FW * FW];      /* each point's angle (of 256) and distance (of 255) */
static float petal[5], glowf;
static uint16_t fbuf[FW * 11];
static void flower_init(void)
{
    int32_t x, y;
    for (y = 0; y < FW; y++) for (x = 0; x < FW; x++) {
        float dx = (float)x - 32.5f, dy = (float)y - 32.5f, ax = fabsf_(dx), ay = fabsf_(dy), d2 = dx * dx + dy * dy, r = 20.0f, t, a;
        uint32_t i;
        for (i = 0; i < 7u; i++) r = 0.5f * (r + d2 / r);
        t = ax > ay ? ay / ax : ax / ay;
        a = t * (0.125f + 0.0434f * (1.0f - t));            /* atan(t) / 2 pi */
        if (ay > ax) a = 0.25f - a;
        if (dx < 0.0f) a = 0.5f - a;
        if (dy < 0.0f) a = 1.0f - a;
        f_a[y * FW + x] = (uint8_t)(int32_t)(wrap1(a) * 255.9f);
        f_r[y * FW + x] = (uint8_t)clampi((int32_t)(r * 7.0f), 0, 255);
    }
}
static void flower(void)
{
    static const rgb_t HEART = {92, 8, 26}, DEEP = {206, 34, 40}, PET = {246, 92, 52}, EDGE = {255, 172, 112}, STEM = {255, 214, 90};
    float tgt, pk = clampf(vis_peak * 1.3f, 0.0f, 1.0f), so[5];
    uint32_t i, n = vis_mask ? vis_nn : 0u;
    int32_t x, y, y0;
    glowf += (pk - glowf) * 0.3f;
    for (i = 0; i < 5u; i++) {                  /* a petal a note; past five, all of them wider */
        tgt = i < n ? 0.80f + (n > 5u ? 0.06f : 0.0f) + 0.13f * glowf : 0.40f + 0.12f * glowf;
        petal[i] += (tgt - petal[i]) * 0.25f;
        so[i] = petal[i] * 226.0f;
    }
    for (y0 = 0; y0 < FW; y0 += 11) {
        for (y = y0; y < y0 + 11; y++) for (x = 0; x < FW; x++) {
            uint32_t a = (f_a[y * FW + x] + 64u + 25u) & 255u, r = f_r[y * FW + x], s = a * 5u, p = (s >> 8) % 5u;
            float u = (float)(int32_t)(s & 255u) * (1.0f / 128.0f) - 1.0f, R, t;     /* -1..1 across the petal */
            rgb_t c = {0, 0, 0};
            uint16_t v;
            float u2 = u * u, ruf = ((s >> 4) & 3u) == 1u ? 5.0f : 0.0f;
            R = so[p] * (1.0f - 0.42f * u2 * u2 - 0.14f * u2) - ruf;
            if ((float)r < R) {
                t = (float)r / R;
                if (t < 0.28f) c = mix(HEART, DEEP, (int32_t)(t * 3.5f * 256.0f));
                else if (t < 0.8f) c = mix(DEEP, PET, (int32_t)((t - 0.28f) * 1.92f * 256.0f));
                else c = mix(PET, EDGE, (int32_t)((t - 0.8f) * 5.0f * 256.0f));
                if (u < -0.8f) c = mix(c, HEART, (int32_t)((-0.8f - u) * 640.0f));      /* the next petal's shade */
                if (((s & 255u) + 8u) % 42u < 5u && t > 0.2f && t < 0.85f) c = mix(c, HEART, 50);     /* the veins */
                if (petal[p] < 0.6f) c = mix(c, HEART, 90);
            }
            v = c565(c);
            fbuf[(y - y0) * FW + x] = SW(v);
        }
        for (i = 0; i < 24u; i++) {             /* the column of stamens, leaning up to the right */
            int32_t k, w = i > 15u ? 1 : 0;
            float q = (float)i * (0.85f + 0.25f * glowf);
            int32_t sx = 33 + (int32_t)(q * 0.62f), yy = 32 - (int32_t)(q * 0.78f);
            for (k = -w; k <= 1 + w; k++) {
                int32_t xx = sx + k, jy = yy + (w && (i & 1u) ? k : 0);
                uint16_t v = c565(i > 15u && ((i + (uint32_t)(k + 2)) & 1u) ? STEM : (rgb_t){255, 236, 170});
                if (jy >= y0 && jy < y0 + 11 && xx >= 0 && xx < FW) fbuf[(jy - y0) * FW + xx] = SW(v);
            }
        }
        H->blit(FX0, FY0 + y0, FW, 11, fbuf);
    }
}

/* ------------------------------------------------------------------------------------------------ the display */
/* (the host's letters are capitals only: "min" in full and sharps, or Em would read as E major, Db as DB) */
static const char *const NN[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
static char *chord_name(char *p, uint32_t root, uint32_t t)
{
    uint32_t ty = t & 15u, x6 = t & X_6, b7 = t & X_M7, m7 = t & X_MAJ7, x9 = t & X_9;
    p = put_s(p, NN[root % 12u]);
    switch (ty) {
    case T_DIM: if (b7) { p = put_s(p, "min7b5"); b7 = 0; } else { p = put_s(p, "dim"); if (x6 && !(t & X_FLAT)) { p = put_s(p, "7"); x6 = 0; } } break;
    case T_MIN: p = put_s(p, "min"); break;
    case T_DIM | T_MAJ: p = put_s(p, "aug"); break;
    case T_MAJ | T_SUS: p = put_s(p, "5"); break;
    case T_DIM | T_MIN: p = put_s(p, "q4"); break;
    case T_MIN | T_MAJ: p = put_s(p, "7#9"); b7 = 0; break;
    default: break;
    }
    if (m7) p = put_s(p, "maj");
    if (b7 || m7) p = put_s(p, x9 && !(t & X_FLAT) ? "9" : "7");
    if (x6) p = put_s(p, (t & X_FLAT) ? "b6" : "6");
    if (x9 && (!(b7 || m7) || (t & X_FLAT))) p = put_s(p, (t & X_FLAT) ? "b9" : x6 ? "/9" : "add9");
    if (ty == T_SUS) p = put_s(p, "sus");
    if (ty == (T_MIN | T_SUS)) p = put_s(p, "sus2");
    return p;
}
static void draw_top(uint32_t now)              /* x 6..165, y 12..81: the sound, the chord, its notes */
{
    char s[48], *p = s;
    uint32_t i;
    const uint16_t W = 0xFFFFu, Y = c565(K_YEL), G = c565(K_DIM);
    H->cv_begin(158, 68, 0);
    if (toast_until > now) H->cv_text(2, 0, 0, toast, Y);
    else {
        if (set.preset >= N_SND) *p++ = 'U';
        p = put_u(p, set.preset >= N_SND ? set.preset - N_SND + 1u : set.preset + 1u);
        *p++ = ' ';
        put_s(p, P.name);
        H->cv_text(2, 0, 0, s, Y);
    }
    p = s;
    if (vis_nn) {
        if (vis_single) { p = put_s(p, NN[vis_n[0] % 12u]); put_u(p, vis_n[0] / 12u - 1u); }
        else chord_name(p, vis_root, vis_type);
    } else put_s(p, "Ibiscus");
    H->cv_text(2, 17, H->text_w(1, s) < 156, s, W);
    p = s;
    if (vis_nn && !vis_single) {
        for (i = 0; i < vis_nn && p - s < 24; i++) { if (i) *p++ = ' '; p = put_s(p, NN[vis_n[i] % 12u]); }
        H->cv_text(2, 51, 0, s, G);
    } else if (!vis_nn) H->cv_text(2, 51, 0, set.keymode ? "PLAY A KEY" : "EDIT = MAJ + KEY", G);
    if (set.view && vis_nn) {                   /* geek out: where the notes sit, C1 to C8, and the window */
        H->cv_rect(2, 48, 154, 1, c565(K_DECK));
        H->cv_rect(2 + ((int32_t)set.win - 24) * 154 / 84, 47, 22, 3, c565(K_DECK2));
        for (i = 0; i < vis_nn; i++) H->cv_rect(2 + ((int32_t)vis_n[i] - 24) * 154 / 84, 46, 2, 5, Y);
        if (vis_bass < 128u) H->cv_rect(2 + ((int32_t)vis_bass - 24) * 154 / 84, 46, 2, 5, c565(K_RED));
    }
    H->cv_blit(6, 12);
}
static const char *const PF_N[PF_PAT] = {"OFF", "STRUM", "STRUM2", "SLOP", "ARP", "ARP UD", "ARP 2", "HARP"};
static void value(uint32_t k, char *p)
{
    static const char *const L[6] = {"1 BAR", "2 BAR", "4 BAR", "8 BAR", "16BAR", "FREE"}, *const S[4] = {"SIMPLE", "ADV", "FREE", "LATCH"},
        *const B[4] = {"CHORD", "UNISON", "SINGLE", "SOLO"}, *const Q[7] = {"OFF", "1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"},
        *const DV[6] = {"1/4", "1/8", "1/8T", "1/16", "1/16T", "1/32"};
    uint32_t v = 0;
    switch (page * 4u + k) {
    case 0: if (P.perf >= PF_PAT) put_u(put_s(p, "PAT "), P.perf - PF_PAT + 1u); else put_s(p, PF_N[P.perf]); return;
    case 1: v = P.fx; break;
    case 2: if (set.keymode) { p = put_s(p, NN[set.key % 12u]); put_s(p, set.key < 12u ? " MAJ" : " MIN"); } else put_s(p, "OFF"); return;
    case 3: { uint32_t i; const char *s = set.bass ? BASS[set.bass - 1u].name : "OFF"; for (i = 0; i < 6u && s[i]; i++) *p++ = s[i]; *p = 0; return; }
    case 4: if (P.perf >= PF_ARP && P.perf != PF_HARP) { put_s(p, DV[clampi(P.rate * 6 / 101, 0, 5)]); return; } v = P.rate; break;
    case 5: v = set.bpm; break;
    case 6: { uint32_t i; for (i = 0; i < 6u && BEAT[set.beat].name[i]; i++) *p++ = BEAT[set.beat].name[i]; *p = 0; return; }
    case 7: put_s(p, L[set.looplen]); return;
    case 8: v = P.tone; break;
    case 9: v = P.mot; break;
    case 10: v = P.echo; break;
    case 11: v = P.rev; break;
    case 12: put_s(p, S[set.style]); return;
    case 13: put_s(p, B[set.bmode]); return;
    case 14: put_s(p, Q[set.quant]); return;
    case 15: put_s(p, set.open ? "OPEN" : "CLOSE"); return;
    case 16: v = set.vch; break;
    case 17: v = set.vba; break;
    case 18: v = set.vbe; break;
    default: put_s(p, set.view ? "GEEK" : "CHORD"); return;
    }
    put_u(p, v);
}
static void draw_page(void)                     /* y 80..107: the page's four knobs */
{
    static const char *const N[N_PAGE][4] = {{"PERFORM", "FX", "KEY", "BASS"}, {"RATE", "BPM", "BEAT", "LOOP"},
        {"TONE", 0, "ECHO", "REVERB"}, {"STYLE", "BASS MODE", "QUANTIZE", "VOICING"}, {"CHORDS", "BASS", "BEATS", "VIEW"}};
    static const char *const MN[N_MOT] = {"CHORUS", "FLANGER", "PHASER", "TREMOLO"};
    static const rgb_t C[4] = {{250, 194, 56}, {250, 194, 56}, {180, 174, 166}, {242, 78, 42}};
    char s[16];
    uint32_t k;
    int32_t x;
    sy0 = 81; sy1 = 88;                         /* the names, small; and which page this is */
    rect(0, 81, 240, 7, K_BLACK);
    rect(0, 81, 1, 7, K_ORANGE); rect(239, 81, 1, 7, K_ORANGE); rect(1, 81, 3, 7, K_SAND); rect(236, 81, 3, 7, K_SAND);
    for (k = 0; k < 4u; k++) { const char *n = N[page][k] ? N[page][k] : MN[SND[P.snd].mt]; tiny(9 + (int32_t)k * 56, 82, n, C[k]); }
    H->blit(0, 81, 240, 7, strip);
    H->cv_begin(228, 17, 0);
    for (k = 0; k < 4u; k++) { value(k, s); H->cv_text(2 + (int32_t)k * 56, 0, 0, s, 0xFFFFu); }
    H->cv_blit(6, 88);
    sy0 = 105; sy1 = 107;
    rect(0, 105, 240, 2, K_BLACK);
    rect(0, 105, 1, 2, K_ORANGE); rect(239, 105, 1, 2, K_ORANGE); rect(1, 105, 3, 2, K_SAND); rect(236, 105, 3, 2, K_SAND);
    for (x = 0; x < (int32_t)N_PAGE; x++) rect(88 + x * 12, 105, 9, 1, x == (int32_t)page ? K_YEL : K_DECK);
    H->blit(0, 105, 216, 1, strip);
}
static void screen_init(void) { flower_init(); }
static uint32_t vis_dr_t;
static void screen(uint32_t full, uint32_t now)
{
    static uint32_t d_top = ~0u, d_page = ~0u, d_kn = ~0u, d_deck = ~0u, t_f;
    uint32_t k, i;
    if (now - t_f < 40u && !full) return;       /* 25 pictures a second */
    t_f = now;
    if (vis_drum) { vis_dr = vis_drum; vis_drum = 0; vis_dr_t = now; }
    else if (now - vis_dr_t > 120u) vis_dr = 0;
    if (full) { paint_rows(0, 240); d_top = d_page = d_kn = d_deck = ~0u; }
    k = vis_rev * 131u + set.preset * 7u + set.keymode * 3u + set.view * 5u + (set.view ? set.win : 0u) + (toast_until > now ? 7919u + toast_until : 0u) + (uint32_t)P.name[0];
    if (k != d_top) { d_top = k; draw_top(now); }
    for (k = page, i = 0; i < 4u; i++) { char s[16], *p = s; value(i, s); while (*p) k = k * 31u + (uint32_t)*p++; }
    k += (uint32_t)SND[P.snd].mt << 24;
    if (k != d_page) { d_page = k; draw_page(); }
    for (k = 0, i = 0; i < 5u; i++) k = k * 29u + (uint32_t)turn[i];
    k = k * 31u + set.bpm + set.looplen * 7u + page * 11u + (H->master() >> 8) * 13u + lst * 1009u + beat_on * 5003u + set.keymode * 17u + set.bass * 19u + P.perf * 23u;
    if (k != d_kn) { d_kn = k; paint_rows(PY, PY + 38); }
    k = vis_mask | cbtn_vis << 12 | drum_mode << 20 | vis_dr << 21;
    k = k * 33u + set.win * 7u + set.bwin * 577u + vis_root * 13u;
    if (k != d_deck) { d_deck = k; paint_rows(PY + 38, 236); }
    flower();
}
