/* SPDX-License-Identifier: GPL-3.0-only */
/* CONTINUE?'s screen: a television picture of our own, drawn into strips of sixteen rows and put on the panel only
 * where it changed. Included by continue.c. Everything is drawn by code; the sprites are ours. */
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
#define C3(r, g, b) SW(HB_RGB(r, g, b))
#define SROWS 16
#define PF0 24                                  /* the level: rows 24 to 199 */
#define PFH 176
#define GY 128                                  /* the ground, from the level's top */
#define CX(c) (8 + (c) * 7)
#define K_BLACK C3(0, 0, 0)
#define K_WHITE C3(252, 252, 252)

static uint32_t need_full, dirty, t_dirty, t_say, say_hero, frame;
static const char *say_s = "";
static void say(const char *s) { say_s = s; say_hero = 0; t_say = H->ms(); }
static void touched(void) { dirty = 1; t_dirty = H->ms(); }

static uint16_t strip[240 * SROWS];
static int32_t s_y0, s_mir;                     /* the strip's top row; not 0: the rows mirrored about this sum */

FI void px(int32_t x, int32_t y, uint16_t c)
{
    if (s_mir) y = s_mir - y;
    y -= s_y0;
    if ((uint32_t)x < 240u && (uint32_t)y < SROWS) strip[y * 240 + x] = c;
}
static void box(int32_t x, int32_t y, int32_t w, int32_t h, uint16_t c)
{
    int32_t i, j, x1 = x + w, y1;
    if (s_mir) y = s_mir - y - h + 1;
    y -= s_y0;
    y1 = y + h;
    if (x < 0) x = 0;
    if (x1 > 240) x1 = 240;
    if (y < 0) y = 0;
    if (y1 > SROWS) y1 = SROWS;
    for (j = y; j < y1; j++) for (i = x; i < x1; i++) strip[j * 240 + i] = c;
}
/* the letters: 5 x 7, a byte a column, space to Z */
static const uint8_t FONT[59][5] = {
    {0,0,0,0,0},{0,0,0x5F,0,0},{0,7,0,7,0},{0x14,0x7F,0x14,0x7F,0x14},{0x24,0x2A,0x7F,0x2A,0x12},{0x23,0x13,8,0x64,0x62},
    {0x36,0x49,0x55,0x22,0x50},{0,0,7,0,0},{0,0x1C,0x22,0x41,0},{0,0x41,0x22,0x1C,0},{0x14,8,0x3E,8,0x14},{8,8,0x3E,8,8},
    {0,0x50,0x30,0,0},{8,8,8,8,8},{0,0x60,0x60,0,0},{0x20,0x10,8,4,2},{0x3E,0x51,0x49,0x45,0x3E},{0,0x42,0x7F,0x40,0},
    {0x42,0x61,0x51,0x49,0x46},{0x21,0x41,0x45,0x4B,0x31},{0x18,0x14,0x12,0x7F,0x10},{0x27,0x45,0x45,0x45,0x39},
    {0x3C,0x4A,0x49,0x49,0x30},{1,0x71,9,5,3},{0x36,0x49,0x49,0x49,0x36},{6,0x49,0x49,0x29,0x1E},{0,0x36,0x36,0,0},
    {0,0x56,0x36,0,0},{8,0x14,0x22,0x41,0},{0x14,0x14,0x14,0x14,0x14},{0,0x41,0x22,0x14,8},{2,1,0x51,9,6},
    {0x32,0x49,0x79,0x41,0x3E},{0x7E,0x11,0x11,0x11,0x7E},{0x7F,0x49,0x49,0x49,0x36},{0x3E,0x41,0x41,0x41,0x22},
    {0x7F,0x41,0x41,0x22,0x1C},{0x7F,0x49,0x49,0x49,0x41},{0x7F,9,9,9,1},{0x3E,0x41,0x49,0x49,0x7A},{0x7F,8,8,8,0x7F},
    {0,0x41,0x7F,0x41,0},{0x20,0x40,0x41,0x3F,1},{0x7F,8,0x14,0x22,0x41},{0x7F,0x40,0x40,0x40,0x40},{0x7F,2,0xC,2,0x7F},
    {0x7F,4,8,0x10,0x7F},{0x3E,0x41,0x41,0x41,0x3E},{0x7F,9,9,9,6},{0x3E,0x41,0x51,0x21,0x5E},{0x7F,9,0x19,0x29,0x46},
    {0x46,0x49,0x49,0x49,0x31},{1,1,0x7F,1,1},{0x3F,0x40,0x40,0x40,0x3F},{0x1F,0x20,0x40,0x20,0x1F},{0x3F,0x40,0x38,0x40,0x3F},
    {0x63,0x14,8,0x14,0x63},{7,8,0x70,8,7},{0x61,0x51,0x49,0x45,0x43}};
static int32_t slen(const char *s) { int32_t n = 0; while (s[n]) n++; return n; }
static void txt(int32_t x, int32_t y, int32_t k, const char *s, uint16_t c)     /* x < 0: centred */
{
    int32_t i, j;
    if (x < 0) x = (240 - slen(s) * 6 * k + k) / 2;
    if (!s_mir && (y + 7 * k <= s_y0 || y >= s_y0 + SROWS)) return;
    for (; *s; s++, x += 6 * k) {
        const uint8_t *f = FONT[*s >= ' ' && *s <= 'Z' ? *s - ' ' : 0];
        for (i = 0; i < 5; i++) for (j = 0; j < 7; j++) if (f[i] >> j & 1) {
            if (k == 1) px(x + i, y + j, c);
            else box(x + i * k, y + j * k, k, k, c);
        }
    }
}
static void num(char *d, uint32_t v, uint32_t digits)
{
    d[digits] = 0;
    while (digits) { d[--digits] = (char)('0' + v % 10u); v /= 10u; }
}

/* ------------------------------------------------------------------------------------------------ the sprites */
/* 12 x 12 (the bugs 8 x 7), a letter a colour; the last two rows are the legs, in two steps */
static const char *const SPR[NH][14] = {
    {"....PPP.....", "...PP.......", "..KKKKKK....", ".KMMMMMMK...", ".KMKKKKKK...", ".KMKWKWKK...", ".KMMMMMMK...",
     "..KMMMMK.YY.", ".KDMMMMDKY..", ".KKMMMMKK...", "..KDK.KDK...", "..KKK.KKK...", "...KDKDK....", "...KKKKK...."},
    {".KK....KK...", ".KMK..KMK...", ".KMMKKMMK...", ".KMMMMMMK...", ".KMWKMWKK...", ".KMWKMWKK...", ".KMMMMMMKKK.",
     "..KMDDMK.KMK", "..KMMMMKKMK.", "..KMMMMMMK..", "..KMK.KMK...", "..KK...KK...", "...KMKMK....", "...KKKKK...."},
    {"....KKKK....", "..KKMMMMKK..", ".KMMMMMMMMK.", ".KMKKMMKKMK.", "KMMWKMMWKMMK", "KMMMMPPMMMMK", "KMMMPPPPMMMK",
     ".KMMMWWMMMK.", "KWKMMMMMMKWK", "WKWKMMMMKWKW", ".KWKKKKKKWK.", "..K......K..", "W.KKKKKKKK.W", ".WK......KW."},
    {".....YY.....", ".....KK.....", "..KKKKKKKK..", ".KMMMMMMMMK.", ".KMYYMMYYMK.", ".KMYYMMYYMK.", ".KMMMMMMMMK.",
     ".KMKWKWKWMK.", "..KKKKKKKK..", "KKMDDDDDDMKK", ".KDKDKDKDKK.", "..KKKKKKKK..", ".KKDKDKDKDK.", "..KKKKKKKK.."}};
static const char *const BUG[8] = {"K.KKKK.K", ".KGGGGK.", "KGRGGRGK", "KGGGGGGK", ".KGKKGK.", "K.K..K.K", ".K.KK.K.", 0};
static const uint16_t HM[NH] = {C3(236, 72, 56), C3(60, 188, 252), C3(172, 124, 72), C3(176, 184, 200)};
static const uint16_t HD[NH] = {C3(148, 28, 40), C3(0, 96, 184), C3(104, 68, 36), C3(96, 104, 128)};
static uint16_t grey_if;
static void sprite(int32_t x, int32_t y, uint32_t h, uint32_t step, uint32_t left, uint32_t shiny)
{
    int32_t i, j, yy = s_mir ? s_mir - y - 11 : y;
    if (yy >= s_y0 + SROWS || yy + 12 <= s_y0) return;
    for (j = 0; j < 12; j++) {
        const char *r = SPR[h][j >= 10 && step ? j + 2 : j];
        for (i = 0; i < 12; i++) {
            char k = r[left ? 11 - i : i];
            uint16_t c;
            if (k == '.') continue;
            c = k == 'K' ? C3(16, 12, 28) : k == 'W' ? K_WHITE : k == 'Y' ? C3(252, 216, 60) : k == 'P' ? C3(252, 140, 180) :
                k == 'D' ? HD[h] : HM[h];
            if (shiny && k == 'M') c = (frame >> 1 & 3u) == 0u ? K_WHITE : HM[(h + (frame >> 1)) & 3u];
            px(x + i, y + j, c);
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the worlds */
typedef struct { uint16_t sky0, sky1, far, near, top, earth, earth2; } wcol_t;
static const wcol_t WC[NW] = {
    {C3(92, 148, 252), C3(148, 196, 252), C3(96, 168, 196), C3(64, 168, 88), C3(96, 216, 64), C3(168, 92, 40), C3(136, 68, 28)},
    {C3(20, 16, 44), C3(36, 28, 72), C3(52, 40, 96), C3(72, 56, 124), C3(96, 220, 200), C3(48, 52, 100), C3(36, 36, 76)},
    {C3(60, 20, 48), C3(128, 44, 56), C3(84, 28, 56), C3(52, 20, 44), C3(188, 180, 180), C3(108, 100, 112), C3(80, 72, 88)},
    {C3(4, 4, 16), C3(12, 8, 40), C3(44, 36, 84), C3(80, 60, 128), C3(228, 224, 240), C3(132, 128, 160), C3(100, 96, 132)},
    {C3(16, 56, 116), C3(24, 80, 144), C3(20, 100, 112), C3(44, 140, 116), C3(236, 208, 140), C3(196, 160, 96), C3(168, 132, 76)},
    {C3(112, 176, 252), C3(160, 208, 252), C3(224, 236, 252), C3(252, 252, 252), C3(252, 252, 252), C3(200, 224, 252), C3(172, 204, 244)},
    {C3(168, 212, 240), C3(204, 230, 248), C3(112, 152, 196), C3(232, 244, 252), C3(252, 252, 252), C3(148, 196, 228), C3(116, 168, 212)},
    {C3(252, 160, 64), C3(252, 200, 108), C3(212, 128, 56), C3(232, 172, 92), C3(248, 216, 140), C3(220, 172, 100), C3(196, 144, 76)}};
static uint32_t scroll;
static uint32_t v_col, v_flip, v_world, v_state;
static float v_x;
static uint32_t lift[NH], lift_note[NH];
static float lift_t[NH], mole_y = 148.0f;

static int32_t tri8(uint32_t x, uint32_t p, int32_t h)  /* a hill's outline, in steps of two pixels */
{
    int32_t v = (int32_t)(x % p);
    v = v * 2 > (int32_t)p ? (int32_t)p - v : v;
    v = v * 2 * h / (int32_t)p;
    return v & ~1;
}
static void ground_rows(void)                   /* the sky, what is far, the ground, for this strip */
{
    const wcol_t *w = &WC[v_world];
    int32_t j, x;
    static uint8_t hf[240], hn[240];
    static uint32_t made = ~0u;
    uint32_t key = scroll * 4u + v_world;
    if (made != key) {
        made = key;
        for (x = 0; x < 240; x++) {
            uint32_t a = (uint32_t)x + scroll / 4u, b = (uint32_t)x + scroll / 2u;
            switch (v_world) {
            case 0: hf[x] = (uint8_t)(GY - 18 - tri8(a, 120, 34)); hn[x] = (uint8_t)(GY - 4 - tri8(b + 30u, 74, 18)); break;
            case 1: hf[x] = (uint8_t)(GY - 10 - tri8(a, 46, 30)); hn[x] = (uint8_t)(GY - tri8(b, 30, 14)); break;
            case 2: hf[x] = (uint8_t)(GY - ((a / 24u) % 3u == 0u ? 62 : (a / 24u) % 3u == 1u ? 40 : 30) + ((a / 6u) & 1u ? 0 : 5));
                    hn[x] = (uint8_t)(GY - 12 - ((b / 8u) & 1u ? 6 : 0)); break;
            case 3: hf[x] = (uint8_t)(GY - 6 - tri8(a + 11u, 90, 16)); hn[x] = (uint8_t)(GY - tri8(b, 52, 10)); break;
            case 4: hf[x] = (uint8_t)(GY - 8 - tri8(a, 18, 44) * ((a / 18u) % 3u == 0u ? 1 : 0)); hn[x] = (uint8_t)(GY - 2 - tri8(b, 24, 10)); break;
            case 5: hf[x] = (uint8_t)(GY - 30 - tri8(a, 60, 18)); hn[x] = (uint8_t)(GY - 8 - tri8(b, 40, 12)); break;
            case 6: hf[x] = (uint8_t)(GY - 10 - tri8(a, 56, 64)); hn[x] = (uint8_t)(GY - 2 - tri8(b + 20u, 90, 16)); break;
            default: hf[x] = (uint8_t)(GY - 4 - (a % 150u < 96u ? tri8(a % 150u, 96, 60) : 0)); hn[x] = (uint8_t)(GY - tri8(b, 84, 10)); break;
            }
        }
    }
    for (j = 0; j < SROWS; j++) {
        int32_t y = s_y0 + j;
        uint16_t *r = &strip[j * 240];
        if (s_mir) y = s_mir - y;
        y -= PF0;
        if (y < 0 || y >= PFH) { for (x = 0; x < 240; x++) r[x] = K_BLACK; continue; }
        if (y < GY) {
            uint16_t sky = y < 48 || (y < 72 && (y & 4)) ? w->sky0 : w->sky1;
            for (x = 0; x < 240; x++) r[x] = y >= (int32_t)hn[x] ? w->near : y >= (int32_t)hf[x] ? w->far : sky;
            if (v_world == 1 && y < 22)         /* the cave's teeth */
                for (x = 0; x < 240; x++) if (y < 6 + tri8((uint32_t)x + scroll / 4u + 13u, 34, 14)) r[x] = w->far;
            if (v_world == 2)                   /* lit windows */
                for (x = 0; x < 240; x++) {
                    uint32_t a = (uint32_t)x + scroll / 4u;
                    if (a % 12u < 3u && y % 14 < 5 && y > (int32_t)hf[x] + 8 && y < (int32_t)hn[x] - 4 && (a / 12u * 7u + (uint32_t)y / 14u) % 3u == 0u)
                        r[x] = C3(252, 188, 60);
                }
        } else {
            int32_t d = y - GY;
            uint32_t soil = ((scroll >> 1) * 7u + (uint32_t)(d >> 1) * 13u) % 23u;
            for (x = 0; x < 240; x++) {
                uint32_t a = (uint32_t)x + scroll;
                if (d < 3) r[x] = w->top;
                else if (d < 6 && (a >> 2 & 1u)) r[x] = w->top;
                else if (v_world == 2) r[x] = (d % 8 == 0 || (a + (d / 8 & 1) * 8u) % 16u == 0u) ? w->earth2 : w->earth;
                else { r[x] = soil < 2u ? w->earth2 : w->earth; if (a & 1u) { soil += 7u; if (soil >= 23u) soil -= 23u; } }
            }
        }
    }
    if (v_world == 3 || v_world == 1) {         /* the stars, or the cave's glints */
        uint32_t k;
        for (k = 0; k < 40u; k++) {
            int32_t sx = (int32_t)((k * 83u + 240u - scroll / 8u % 240u) % 240u), sy = (int32_t)(k * 47u % 84u);
            if (v_world == 1 && k > 12u) break;
            px(sx, PF0 + 24 + sy * 2 / 3, ((frame >> 2) + k) % 11u == 0u ? w->near : v_world == 3 ? K_WHITE : w->top);
        }
        if (v_world == 3) {                     /* a planet with its ring */
            int32_t cx = 196, cy = PF0 + 34, yy;
            for (yy = -13; yy <= 13; yy++) {
                int32_t q = 0;
                while (q * q + yy * yy < 170) q++;
                box(cx - q, cy + yy, q * 2, 1, yy > 3 ? C3(188, 76, 100) : C3(240, 132, 112));
            }
            box(cx - 24, cy, 48, 2, C3(252, 216, 148));
        }
    }
    if (v_world == 4) {                         /* bubbles, going up */
        uint32_t k;
        for (k = 0; k < 14u; k++) {
            int32_t bx = (int32_t)((k * 53u + 240u - scroll / 5u % 240u) % 240u), by = PF0 + 120 - (int32_t)((frame * 2u + k * 37u) % 118u);
            box(bx + (int32_t)((frame / 4u + k) & 1u), by, 2, 2, C3(188, 232, 252));
        }
    }
    if (v_world == 6) {                         /* snow */
        uint32_t k;
        for (k = 0; k < 24u; k++) {
            int32_t fx = (int32_t)((k * 71u + 240u - scroll / 3u % 240u + (frame / 6u + k) % 3u) % 240u), fy = PF0 + (int32_t)((frame + k * 29u) % 126u);
            px(fx, fy, K_WHITE);
        }
    }
    if (v_world == 7) {                         /* the sun */
        int32_t cx = 46, cy = PF0 + 34, yy;
        for (yy = -12; yy <= 12; yy++) {
            int32_t q = 0;
            while (q * q + yy * yy < 150) q++;
            box(cx - q, cy + yy, q * 2, 1, (yy & 3) == 3 && yy > 0 ? C3(252, 200, 108) : C3(252, 236, 140));
        }
    }
    if (v_world == 0 || v_world == 5) {         /* clouds */
        uint32_t k;
        for (k = 0; k < 3u; k++) {
            int32_t cx = (int32_t)((k * 97u + 300u - scroll / 6u % 300u) % 300u) - 30, cy = PF0 + 12 + (int32_t)(k * 17u % 40u);
            box(cx + 6, cy, 14, 4, K_WHITE); box(cx, cy + 4, 28, 5, K_WHITE); box(cx + 2, cy + 9, 24, 2, C3(188, 220, 252));
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the blocks */
static int32_t block_y(uint32_t h, uint32_t n)  /* a note's row (from the level's top) */
{
    int32_t y;
    if (h == H_MOLE) { y = 164 - ((int32_t)n - 28) * 30 / 24; return y < 136 ? 136 : y > 166 ? 166 : y; }
    if (h == H_BOT) return GY - 9;
    y = 108 - ((int32_t)n - 53) * 5 / 2;
    return y < 14 ? 14 : y > 110 ? 110 : y;
}
static void brick(int32_t x, int32_t y, int32_t w, uint32_t h, uint32_t pc, uint32_t hp, uint32_t lit)
{
    uint16_t m = HM[h], d = HD[h], li = K_WHITE;
    int32_t sy = s_mir ? s_mir - y - 12 : y - 6;
    if (sy >= s_y0 + SROWS || sy + 20 <= s_y0) return;      /* not in this strip */
    if (h == H_MOLE) { m = C3(252, 196, 56); d = C3(188, 112, 20); }
    if (lit) { m = K_WHITE; li = C3(252, 240, 160); }
    if (h == H_BOT) {                           /* the drums: crates, bars, coins, a shape for each kind */
        static const uint8_t SH[12] = {0, 0, 1, 1, 2, 2, 2, 3, 3, 3, 4, 5};
        uint32_t s = SH[pc % 12u];
        if (!lit) { m = s == 0u ? C3(216, 128, 56) : s == 1u ? C3(236, 72, 88) : s == 2u ? C3(252, 216, 60) : s == 3u ? C3(124, 92, 220) : C3(84, 220, 120); }
        if (s == 2u) { box(x + 1, y + 4, 4, 5, K_BLACK); box(x + 2, y + 3, 2, 6, m); return; }
        if (s == 5u) { box(x + 2, y - 4, 2, 13, m); box(x - 1, y + 1, 8, 2, m); return; }
        box(x, y + (s ? 2 : 0), 7, s ? 7 : 9, K_BLACK);
        box(x + 1, y + (s ? 3 : 1), 5, s ? 5 : 7, m);
        if (s == 0u) { px(x + 2, y + 3, K_BLACK); px(x + 3, y + 4, K_BLACK); px(x + 4, y + 5, K_BLACK); }
        if (hp < 2u) box(x + 3, y + 3, 2, 4, K_BLACK);
        return;
    }
    box(x, y, w, 8, C3(16, 12, 28));
    box(x + 1, y + 1, w - 2, 6, m);
    box(x + 1, y + 6, w - 2, 1, d);
    box(x + w - 2, y + 1, 1, 6, d);
    box(x + 1, y + 1, w - 3 > 3 ? 3 : w - 3, 1, li);
    if (hp < 2u) { box(x + 2, y + 1, 1, 3, K_BLACK); box(x + 3, y + 3, 1, 3, K_BLACK); px(x + 4, y + 5, K_BLACK); }
}
static float jump_w(void) { return 3.2f; }
static float hero_lift(uint32_t h, float x)     /* how high a hero is: the arcs to the blocks before and after it */
{
    float best = 0.0f, w = jump_w();
    uint32_t c, i;
    for (c = 0; c < COLS; c++) {
        const cell_t *q = &G.w[v_world].c[h][c];
        float d, top, y;
        uint32_t n = 0;
        if (empty(q)) continue;
        for (i = 0; i < 4u; i++) if (q->n[i] && turned(h, q->n[i]) > n) n = turned(h, q->n[i]);
        top = (float)(GY - block_y(h, n));
        d = (float)c - x;
        while (d < -16.0f) d += 32.0f;
        while (d > 16.0f) d -= 32.0f;
        if (d > w) continue;
        if (d < 0.0f) { d = -d - (float)q->len + 0.3f; if (d < 0.0f) d = 0.0f; if (d > w) continue; }
        y = top * (1.0f - d * d / (w * w));
        if (y > best) best = y;
    }
    if (lift[h]) {                              /* and the key you just played */
        float d = lift_t[h], y;
        if (d < w) { y = (float)lift[h] * (1.0f - d * d / (w * w)); if (y > best) best = y; }
        else lift[h] = 0;
    }
    return best;
}
static int32_t hero_y[NH], hero_x[NH];
static void level_strip(uint32_t fade)
{
    uint32_t h, c, i;
    ground_rows();
    for (h = NH; h-- > 0u;)
        for (c = 0; c < COLS; c++) {
            const cell_t *q = &G.w[v_world].c[h][c];
            uint32_t lit, len = q->len;
            int32_t x = CX((int32_t)c);
            if (empty(q)) continue;
            lit = V[h].on && hit_c[h] == c && !V[h].live && V[h].age < 12u && h != H_BOT;
            if (h == H_BOT) lit = v_state == ST_RUN && v_col == c;
            for (i = 0; i < 4u; i++) if (q->n[i]) {
                int32_t y = PF0 + block_y(h, turned(h, q->n[i])) - (lit && V[h].age < 5u ? 2 : 0);
                if (h == H_BOT) { brick(x, y - (int32_t)i * 8, 7, h, q->n[i], q->hp, lit); continue; }
                brick(x, y, (int32_t)len * 7, h, 0, q->hp, lit);
                if (c + len > COLS) brick(x - 224, y, (int32_t)len * 7, h, 0, q->hp, lit);      /* round the edge */
            }
        }
    if (v_state == ST_RUN && rec_on) {          /* where the next block goes */
        int32_t x = CX((int32_t)v_col);
        box(x, PF0 + GY + 3, 7, 1, K_WHITE);
    }
    for (h = NH; h-- > 0u;) {
        int32_t x = hero_x[h], y = hero_y[h];
        uint32_t a = (uint32_t)((int32_t)(v_x * 2.0f)) & 1u;
        if (h == H_MOLE) { for (i = 1; i < 5u; i++) box(x + 3 - (int32_t)i * 7, y + 4 + (int32_t)(i & 1u), 4, 4, C3(40, 24, 20)); }
        sprite(x, y, h, v_state == ST_RUN ? a : 0u, 0, star != 0u);
        if (h == P.hero && (frame & 8u || v_state != ST_RUN)) {
            box(x + 4, y - 7, 5, 2, K_WHITE); box(x + 5, y - 5, 3, 1, K_WHITE); px(x + 6, y - 4, K_WHITE);
        }
    }
    for (i = 0; i < NBUG; i++) {
        const bug_t b = bug[i];
        const cell_t *q;
        int32_t x, y, k, j;
        uint32_t n = 0;
        if (!b.on) continue;
        q = &S.w[v_world].c[b.hero][b.c];
        for (k = 0; k < 4; k++) if (q->n[k]) { n = q->n[k]; break; }
        x = CX(0) + (int32_t)(b.x * 7.0f);
        y = PF0 + block_y(b.hero, turned(b.hero, n)) - (b.hero == H_BOT ? 6 : 7) + (b.st == 1u ? (int32_t)(frame >> 1 & 1u) : 0);
        if (b.st == 2u) {                       /* squashed: flat, then stars */
            int32_t r = 14 - b.t;
            box(x, y + 5, 8, 2, C3(140, 232, 60));
            px(x + 4 + r, y, K_WHITE); px(x + 4 - r, y, K_WHITE); px(x + 4, y - r, K_WHITE);
            px(x + 4 + r, y + 1, C3(252, 216, 60)); px(x + 4 - r, y + 1, C3(252, 216, 60));
            continue;
        }
        for (j = 0; j < 6; j++) for (k = 0; k < 8; k++) {
            char ch = BUG[j == 5 && (frame >> 1 & 1u) ? 6 : j][k];
            if (ch != '.') px(x + k, y + j, ch == 'K' ? C3(20, 28, 12) : ch == 'R' ? C3(252, 40, 60) : C3(140, 232, 60));
        }
    }
    if (fade) {                                 /* the lights go down */
        uint32_t k;
        for (k = 0; k < 240u * SROWS; k++) {
            uint32_t v = SW(strip[k]), g = ((v >> 11) + (v >> 6 & 31u) + (v & 31u)) / (fade > 1u ? 9u : 6u);
            strip[k] = SW((uint16_t)(g << 11 | g << 6 | (g + (g >> 1))));
        }
    }
}

/* ------------------------------------------------------------------------------------------------ the rest of it */
static const char *const HERO_N[NH] = {"KNIGHT", "CAT", "MOLE", "ROBOT"};
static void wname(char *b, uint32_t w) { b[0] = (char)('1' + w / 4u); b[1] = '-'; b[2] = (char)('1' + w % 4u); b[3] = 0; }
static void hud(void)                           /* the top 24 rows: the world, the tempo, the loop */
{
    char b[12];
    uint32_t i, now = v_state, w = now == ST_RUN ? world : want_world;
    wname(b, w);
    txt(8, 3, 1, b, K_WHITE);
    txt(32, 3, 1, WD[w].nm, C3(252, 216, 60));
    if (want_world != world && now == ST_RUN) { wname(b, want_world); txt(80, 3, 1, ">", K_WHITE); txt(88, 3, 1, b, K_WHITE); }
    num(b, G.ws[w].speed, 3); txt(122, 3, 1, b, K_WHITE); txt(142, 3, 1, "BPM", C3(148, 148, 168));
    if (now == ST_RUN && rec_on) { if (frame & 8u) box(190, 3, 7, 7, HM[0]); txt(200, 3, 1, "REC", HM[0]); }
    else if (now == ST_RUN) txt(196, 3, 1, "PLAY", C3(140, 232, 60));
    else txt(196, 3, 1, "STOP", C3(148, 148, 168));
    if (P.game) {
        txt(8, 13, 1, "SCORE", HM[0]);
        num(b, score % 1000000u, 6); txt(42, 13, 1, b, K_WHITE);
        txt(86, 13, 1, "HI", HM[0]);
        num(b, P.hi > score ? P.hi : score, 6); txt(100, 13, 1, b, K_WHITE);
    } else for (i = 0; i < 8u; i++) {           /* the eight beats of the loop */
        uint32_t on = (now == ST_RUN || now == ST_CONT) && v_col / 4u == i;
        box(8 + (int32_t)i * 13, 14, 11, 6, on ? (rec_on ? HM[0] : C3(140, 232, 60)) : (i & 3u) ? C3(48, 48, 64) : C3(80, 80, 104));
    }
    if (P.arp) txt(150, 13, 1, "ARP", C3(252, 216, 60));
    if (v_flip) txt(172, 13, 1, "FLIP", C3(60, 188, 252));
    if (star) txt(200, 13, 1, "STAR", HM[frame & 3u]);
    else if (P.game) txt(200, 13, 1, "GAME", C3(140, 232, 60));
}
static void foot(void)                          /* the bottom 40: what was just done, or the heroes; the four knobs */
{
    static const char *const KN[4] = {"WIDTH", "ECHO", "GLIDE", "TEMPO"};
    const wset_t *ws = &G.ws[world];
    uint32_t i, talk = H->ms() - t_say < 1800u && (say_s[0] || say_hero);
    uint32_t v[4] = {ws->width, ws->echo, ws->glide, (ws->speed - 60u) * 100u / 160u};
    box(0, 200, 240, 1, C3(72, 72, 88));
    if (talk && !say_hero) txt(-1, 206, 1, say_s, C3(252, 216, 60));
    else for (i = 0; i < NH; i++) {
        uint32_t on = i == P.hero;
        const char *s = on ? suit_name(i) : HERO_N[i];
        int32_t x = 4 + (int32_t)i * 59;
        if (on) box(x, 203, 56, 13, HD[i]);
        txt(x + 4, 206, 1, s, on ? K_WHITE : HM[i]);
    }
    for (i = 0; i < 4u; i++) {
        int32_t x = 4 + (int32_t)i * 59;
        txt(x + 4, 220, 1, KN[i], C3(148, 148, 168));
        box(x + 4, 230, 50, 5, C3(48, 48, 64));
        if (i == 0u) {
            int32_t z = (int32_t)v[0] / 2;
            if (z < 25) box(x + 4 + z, 231, 25 - z, 3, HM[1]); else box(x + 29, 231, z - 25, 3, HM[0]);
            box(x + 29, 230, 1, 5, K_WHITE);
        } else box(x + 4, 231, (int32_t)v[i] / 2, 3, i == 1u ? C3(140, 232, 60) : i == 2u ? C3(216, 96, 232) : C3(252, 216, 60));
    }
}
static void title_strip(void)
{
    int32_t i, j;
    uint32_t k;
    static const char T[] = "CONTINUE?";
    for (j = 0; j < SROWS; j++) for (i = 0; i < 240; i++) strip[j * 240 + i] = (s_y0 + j) & 1 ? C3(12, 10, 32) : C3(8, 6, 24);
    for (k = 0; k < 34u; k++) px((int32_t)((k * 71u + frame * (1u + k % 3u) / 2u) % 240u), (int32_t)(k * 53u % 190u), k % 4u ? C3(96, 96, 148) : K_WHITE);
    for (i = 0; i < 9; i++) {                   /* the name, its letters bobbing in turn */
        char c[2] = {T[i], 0};
        uint32_t f = (frame + 60u - (uint32_t)i * 3u) % 60u;
        int32_t x = 13 + i * 24, y = 52 - (f < 10u ? (int32_t)(f < 5u ? f : 10u - f) * 2 : 0);
        txt(x + 3, y + 3, 4, c, HD[0]);
        txt(x, y, 4, c, i == 8 ? C3(252, 216, 60) : C3(252, 108, 72));
    }
    txt(-1, 96, 1, "A CHIPTUNE INSTRUMENT", C3(148, 196, 252));
    if (frame % 24u < 16u) txt(-1, 120, 1, "PLAY THE KEYS", K_WHITE);
    txt(-1, 136, 1, "PLAY: THE LOOP   REC: RECORD", C3(148, 148, 168));
    txt(-1, 148, 1, "PRESETS: EIGHT WORLDS", C3(148, 148, 168));
    box(0, 180, 240, 3, WC[0].top);
    box(0, 183, 240, 17, WC[0].earth);
    for (k = 0; k < NH; k++) {
        int32_t x = (int32_t)((frame * 3u + 260u - k * 20u) % 280u) - 20, y = k == H_MOLE ? 186 : 168;
        uint32_t f = (frame + k * 7u) % 34u;
        if (k < 2u && f < 12u) y -= (int32_t)(f * (12u - f)) / 2;
        sprite(x, y, k, frame >> 1 & 1u, 0, 0);
    }
    {
        int32_t x = (int32_t)((frame * 3u + 160u) % 280u) - 20, a, b;
        for (b = 0; b < 6; b++) for (a = 0; a < 8; a++) {
            char ch = BUG[b == 5 && (frame >> 1 & 1u) ? 6 : b][a];
            if (ch != '.') px(x + a, 174 + b, ch == 'K' ? C3(20, 28, 12) : ch == 'R' ? C3(252, 40, 60) : C3(140, 232, 60));
        }
    }
    foot();
}
static uint32_t s_hash[15];
static uint32_t s_next = 15, s_full;            /* the strip to draw next; 15: the picture is done */
static void screen_begin(uint32_t full)         /* what this picture shows, taken once */
{
    uint32_t h;
    s_next = 0;
    s_full = full;
    frame++;
    v_state = state;
    v_world = world;
    v_col = (uint32_t)col & 31u;
    v_flip = flip;
    if (v_state != ST_RUN && v_state != ST_CONT) v_col = 0;
    v_x = v_state == ST_RUN ? (float)v_col + sf : (float)v_col;
    if (v_state == ST_RUN) scroll += star ? 4u : 2u;
    for (h = 0; h < NH; h++) {
        static uint32_t seen[NH];
        float l;
        if (hit_t[h] != seen[h]) {
            seen[h] = hit_t[h];
            if (V[h].live || hit_c[h] == 255u) {
                uint32_t n = h == H_BOT ? 0u : V[h].n[0];
                lift[h] = n ? (uint32_t)(GY - block_y(h, n)) : 10u;
                lift_t[h] = 0.0f;
            }
        }
        if (h == P.hero && nheld && h != H_BOT) lift_t[h] = 0.0f;
        else lift_t[h] += 0.30f;
        hero_x[h] = CX(0) + (int32_t)(v_x * 7.0f) - 3 - (h == H_B ? 9 : h == H_BOT ? -7 : 0);
        if (h == H_MOLE) {
            float y = V[h].on && V[h].cnt ? (float)block_y(h, V[h].n[0]) - 2.0f : 150.0f;
            mole_y += 0.45f * (y - mole_y);
            hero_y[h] = PF0 + (int32_t)mole_y;
            continue;
        }
        l = v_state == ST_RUN || v_state == ST_STOP ? hero_lift(h, h == H_B ? v_x - 1.3f : v_x) : 0.0f;
        if (h == H_BOT) l *= 0.6f;
        hero_y[h] = PF0 + GY - 12 - (int32_t)l;
    }
}
static void screen_some(uint32_t n)             /* the next n strips: the keys are read between them */
{
    for (; n && s_next < 15u; n--, s_next++) {
        uint32_t k = s_next;
        uint32_t i, hs = 2166136261u;
        const uint32_t *w = (const uint32_t *)(const void *)strip;
        s_y0 = (int32_t)k * SROWS;
        s_mir = 0;
        if (v_state == ST_TITLE) title_strip();
        else {
            uint32_t black = s_y0 + SROWS <= PF0 || s_y0 >= 200 || v_state == ST_OVER;
            if (black) for (i = 0; i < 240u * SROWS; i++) strip[i] = K_BLACK;
            if (v_state != ST_OVER && s_y0 + SROWS > PF0 && s_y0 < 200) {
                s_mir = v_flip ? 2 * PF0 + PFH - 1 : 0;
                level_strip(v_state == ST_CONT ? 1u + (st_t > 300u) : 0u);
                s_mir = 0;
                if (s_y0 < PF0) box(0, 0, 240, PF0, K_BLACK);
                if (s_y0 + SROWS > 200) box(0, 200, 240, 40, K_BLACK);
            }
            if (s_y0 < PF0) hud();
            if (s_y0 + SROWS > 200) foot();
            if (v_state == ST_CONT) {
                char c[2];
                uint32_t n = 9u - st_t / 60u;
                c[0] = (char)('0' + (n > 9u ? 0u : n)); c[1] = 0;
                txt(-1, 46, 4, "CONTINUE?", HD[0]);
                txt(10, 43, 4, "CONTINUE?", C3(252, 216, 60));
                txt(-1, 92, 9, c, st_t % 60u < 8u ? K_WHITE : HM[0]);
                if (st_t % 40u < 28u) txt(-1, 168, 1, "PLAY A NOTE!", K_WHITE);
            }
            if (v_state == ST_OVER) {
                char b[8];
                txt(-1, 84, 4, "GAME OVER", HM[0]);
                num(b, score % 1000000u, 6);
                txt(-1, 126, 2, b, K_WHITE);
                if (score && score >= P.hi) txt(-1, 150, 1, "NEW HIGH SCORE", HM[frame >> 2 & 3u]);
                txt(-1, 176, 1, "YOUR SONG IS SAFE", C3(148, 148, 168));
            }
        }
        for (i = 0; i < 120u * SROWS; i++) hs = (hs ^ w[i]) * 16777619u;
        if (s_full || hs != s_hash[k]) { s_hash[k] = hs; H->blit(0, (int32_t)k * SROWS, 240, SROWS, strip); }
    }
}

/* ------------------------------------------------------------------------------------------------ the lights */
static uint8_t led_was[48];
static void led1(uint32_t slot, uint32_t id, uint32_t on) { if (led_was[slot] != on + 1u) { led_was[slot] = (uint8_t)(on + 1u); H->led(id, on); } }
static uint8_t key_held[27];
static void leds(void)
{
    uint32_t i, k, bad = 0, now = 0, h = P.hero;
    for (i = 0; i < 14u; i++) {
        uint32_t on = (i == HB_BTN_PLAY && state == ST_RUN) || (i == HB_BTN_REC && rec_on && (frame & 4u)) || (i == HB_BTN_SEL && flip) ||
                      (i == HB_BTN_ARP && P.arp) || (i == HB_BTN_GLO && star) || (i == HB_BTN_SEQ && P.game);
        if (i == HB_BTN_HOME || i == HB_BTN_ENV || i == HB_BTN_LFO) continue;
        led1(i, i, on ? 1u : 2u);
    }
    if (state == ST_RUN && P.game)
        for (i = 0; i < NBUG; i++) if (bug[i].on && bug[i].st < 2u) {
            const cell_t *q = &S.w[world].c[bug[i].hero][bug[i].c];
            for (k = 0; k < 4u; k++) if (q->n[k]) bad |= 1u << (turned(bug[i].hero, q->n[k]) % 12u);
        }
    if (h != H_BOT && V[h].on) for (k = 0; k < V[h].cnt; k++) now |= 1u << (V[h].n[k] % 12u);
    for (i = 0; i < 27u; i++) {                 /* blinking: the keys that squash a bug; glowing: what sounds */
        uint32_t pc = (29u + i) % 12u, on = key_held[i] != HB_NO_NOTE ? 1u : bad >> pc & 1u ? (frame & 4u ? 1u : 0u) : now >> pc & 1u ? 2u : 0u;
        led1(16u + i, HB_LED_KEY(i), on);
    }
}
static void draw(uint32_t full)
{
    static uint32_t t_frame;
    uint32_t now = H->ms(), i;
    hb_key0(H, (int32_t)(29u + 12u * P.oct));
    if (need_full) { need_full = 0; full = 1; }
    if (full) for (i = 0; i < 48u; i++) led_was[i] = 0;
#ifdef CONT_PROFILE
    {
        static uint32_t t0, f0, worst;
        uint32_t a = H->ticks();
        if (s_next < 15u) screen_some(1);
        a = H->ticks() - a;
        if (a > worst) worst = a;
        if (now - t0 > 2000u) { H->log_u32("frames in 2 s ", frame - f0); H->log_u32("draw worst us ", worst / 24u); t0 = now; f0 = frame; worst = 0; }
    }
#else
    if (s_next < 15u) screen_some(1);
#endif
    if (full || (s_next >= 15u && now - t_frame >= 40u)) { t_frame = now; screen_begin(full); leds(); }
    if (dirty && now - t_dirty > 3000u) { dirty = 0; H->save(&set, sizeof set); }
}
