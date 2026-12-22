/* SPDX-License-Identifier: GPL-3.0-only */
/* IBISCUS' screen shows what the panel cannot say by itself: the chord, its notes and where they sit; a hibiscus, a petal
 * for each note, opening as it sounds; what each chord button is (their print says ENV, LFO..); and what the four knobs
 * do on this page. No picture of a control: the real ones are around it, and nobody can turn a drawn one. */
#define HB_BTN_SCL_ HB_BTN_SEL
#define N_PAGE 5u
#define SW(c) ((uint16_t)(((uint32_t)(c) >> 8) | ((uint32_t)(c) << 8)))
static uint32_t page, latch, cbtn_vis, drum_mode, want_lsave, vis_dr;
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
FI uint16_t c565(rgb_t c) { return HB_RGB(c.r, c.g, c.b); }
FI rgb_t mix(rgb_t a, rgb_t b, int32_t t)       /* t of 256 */
{
    rgb_t o;
    o.r = (uint8_t)(a.r + ((b.r - a.r) * t >> 8)); o.g = (uint8_t)(a.g + ((b.g - a.g) * t >> 8)); o.b = (uint8_t)(a.b + ((b.b - a.b) * t >> 8));
    return o;
}
#define C_WHITE HB_RGB(255, 255, 255)
#define C_YEL HB_RGB(250, 194, 56)
#define C_RED HB_RGB(242, 98, 56)
#define C_GREY HB_RGB(168, 162, 154)
#define C_CELL HB_RGB(46, 43, 42)
#define C_BAR HB_RGB(66, 62, 60)
#define C_INK HB_RGB(28, 14, 8)
/* the small print: 3 x 5, a bit a pixel, rows from the top */
static const uint16_t F35[36] = {      /* 0..9, A..Z (art/make_font.py) */
    0x7B6F, 0x2C97, 0x73E7, 0x72CF, 0x5BC9, 0x79CF, 0x79EF, 0x7252, 0x7BEF, 0x7BCF, 0x2BED, 0x6BAE,
    0x3923, 0x6B6E, 0x79A7, 0x79A4, 0x396B, 0x5BED, 0x7497, 0x126A, 0x5BAD, 0x4927, 0x5FED, 0x6B6D,
    0x2B6A, 0x6BA4, 0x2B73, 0x6BAD, 0x388E, 0x7492, 0x5B6F, 0x5B6A, 0x5BFD, 0x5AAD, 0x5A92, 0x72A7};
static void tiny(int32_t x, int32_t y, int32_t z, const char *s, uint16_t c)      /* on the canvas, z pixels a dot */
{
    for (; *s; s++, x += 4 * z) {
        uint32_t g = *s >= '0' && *s <= '9' ? F35[*s - '0'] : *s >= 'A' && *s <= 'Z' ? F35[*s - 'A' + 10] : *s == '#' ? 0x5F7Du : 0u, b;
        for (b = 0; b < 15u; b++) if ((g >> (14u - b)) & 1u) H->cv_rect(x + (int32_t)(b % 3u) * z, y + (int32_t)(b / 3u) * z, z, z, c);
    }
}
static int32_t tiny_w(const char *s, int32_t z) { int32_t n = 0; while (*s++) n += 4 * z; return n - z; }

/* ------------------------------------------------------------------------------------------------ the hibiscus */
#define FW 84
#define FROWS 12
#define FX0 154
#define FY0 4
static uint8_t f_a[FW * FW], f_r[FW * FW];      /* each point's angle (of 256) and distance (of 255) */
static float petal[5], glowf;
static uint16_t fbuf[FW * FROWS];
static void flower_init(void)
{
    int32_t x, y;
    for (y = 0; y < FW; y++) for (x = 0; x < FW; x++) {
        float dx = (float)x - 41.5f, dy = (float)y - 41.5f, ax = fabsf_(dx), ay = fabsf_(dy), d2 = dx * dx + dy * dy, r = 20.0f, t, a;
        uint32_t i;
        for (i = 0; i < 7u; i++) r = 0.5f * (r + d2 / r);
        t = ax > ay ? ay / ax : ax / ay;
        a = t * (0.125f + 0.0434f * (1.0f - t));            /* atan(t) / 2 pi */
        if (ay > ax) a = 0.25f - a;
        if (dx < 0.0f) a = 0.5f - a;
        if (dy < 0.0f) a = 1.0f - a;
        f_a[y * FW + x] = (uint8_t)(int32_t)(wrap1(a) * 255.9f);
        f_r[y * FW + x] = (uint8_t)clampi((int32_t)(r * 5.5f), 0, 255);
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
    for (y0 = 0; y0 < FW; y0 += FROWS) {
        for (y = y0; y < y0 + FROWS; y++) for (x = 0; x < FW; x++) {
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
        for (i = 0; i < 30u; i++) {             /* the column of stamens, leaning up to the right */
            int32_t k, w = i > 19u ? 1 : 0;
            float q = (float)i * (0.85f + 0.25f * glowf);
            int32_t sx = 42 + (int32_t)(q * 0.62f), yy = 41 - (int32_t)(q * 0.78f);
            for (k = -w; k <= 1 + w; k++) {
                int32_t xx = sx + k, jy = yy + (w && (i & 1u) ? k : 0);
                uint16_t v = c565(i > 19u && ((i + (uint32_t)(k + 2)) & 1u) ? STEM : (rgb_t){255, 236, 170});
                if (jy >= y0 && jy < y0 + FROWS && xx >= 0 && xx < FW) fbuf[(jy - y0) * FW + xx] = SW(v);
            }
        }
        H->blit(FX0, FY0 + y0, FW, FROWS, fbuf);
    }
}

/* ------------------------------------------------------------------------------------------------ the words */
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
static void say_from(const char *what, uint32_t note)   /* a voicing dial: the lowest note it allows */
{
    char s[20];
    put_u(put_s(put_s(s, what), NN[note % 12u]), note / 12u - 1u);
    say(s);
}
#define TW 152
static void draw_top(uint32_t now)              /* 0..151, 0..91: the sound, the chord, its notes and where they sit */
{
    char s[48], *p = s;
    uint32_t i;
    int32_t x;
    H->cv_begin(TW, 92, 0);
    if (toast_until > now) H->cv_text(6, 4, 0, toast, C_YEL);
    else {
        if (set.preset >= N_SND) *p++ = 'U';
        p = put_u(p, set.preset >= N_SND ? set.preset - N_SND + 1u : set.preset + 1u);
        *p++ = ' ';
        put_s(p, P.name);
        H->cv_text(6, 4, 0, s, C_YEL);
    }
    p = s;
    if (vis_nn) {
        if (vis_single) { p = put_s(p, NN[vis_n[0] % 12u]); put_u(p, vis_n[0] / 12u - 1u); }
        else chord_name(p, vis_root, vis_type);
    } else put_s(p, "Ibiscus");
    i = H->text_w(1, s) < TW - 6;
    H->cv_text(6, i ? 24 : 32, i, s, C_WHITE);
    p = s; *p = 0;
    if (vis_nn && !vis_single) {
        for (i = 0; i < vis_nn && p - s < 40; i++) {
            char *q = p;
            if (i) p = put_s(p, " ");
            p = put_s(p, NN[vis_n[i] % 12u]);
            if (H->text_w(0, s) > TW - 6) { *q = 0; break; }
        }
    } else if (!vis_nn) put_s(s, set.keymode ? "PLAY A KEY" : "HOLD MAJ + KEY");
    H->cv_text(6, 60, 0, s, C_GREY);
    /* C1 to C8: the window the voicing dial moves, the notes in it, the bass in red */
#define AT(n) (6 + ((int32_t)(n) - 24) * 140 / 84)
    H->cv_rect(6, 84, 140, 1, C_BAR);
    x = AT(set.win);
    H->cv_rect(x, 83, AT(set.win + 12u) - x, 3, C_BAR);
    if (vis_nn) {
        for (i = 0; i < vis_nn; i++) H->cv_rect(AT(vis_n[i]), 81, 2, 7, C_YEL);
        if (vis_bass < 128u) H->cv_rect(AT(vis_bass), 81, 2, 7, C_RED);
    }
    H->cv_blit(0, 0);
}
static void draw_buttons(void)                  /* 92..157: what the chord buttons are, laid out as they are */
{
    static const char *const PN[2][8] = {{"DIM", "MIN", "MAJ", "SUS", "6", "MIN7", "MAJ7", "9"}, {"HI TOM", "MI TOM", "LO TOM", "OPEN", "HAT", "RIM", "SNARE", "KICK"}},
        *const BN[8] = {"ENV", "LFO", "EDIT", "GLO", "ARP", "SEQ", "PLAY", "REC"},          /* what is printed on them */
        *const KN[8] = {"F", "G", "A", "B", "", "F#", "G#", "A#"};           /* and the pads' keys */
    uint32_t i, on;
    H->cv_begin(240, 66, 0);
    for (i = 0; i < 8u; i++) {
        int32_t x = 4 + (int32_t)(i & 3u) * 59, y = i < 4u ? 0 : 33;
        uint16_t bg, fg;
        const char *n = PN[drum_mode][i];
        on = ((drum_mode ? vis_dr : cbtn_vis) >> i) & 1u;
        bg = on ? (i < 4u ? C_YEL : C_RED) : C_CELL;
        fg = on ? C_INK : C_WHITE;
        H->cv_rect(x + 1, y, 53, 30, bg);
        H->cv_rect(x, y + 1, 55, 28, bg);
        H->cv_text(x + 28 - H->text_w(0, n) / 2, y + 2, 0, n, fg);
        fg = on ? C_INK : C_GREY;
        if (set.nopads || !KN[i][0]) tiny(x + 28 - tiny_w(BN[i], 1) / 2, y + 21, 1, BN[i], fg);
        else {
            tiny(x + 4, y + 21, 1, BN[i], fg);
            tiny(x + 51 - tiny_w(KN[i], 1), y + 21, 1, KN[i], on ? fg : C_YEL);
        }
    }
    H->cv_blit(0, 92);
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
    default: put_s(p, set.nopads ? "OFF" : "KEYS"); return;
    }
    put_u(p, v);
}
static uint32_t frac(uint32_t k)                /* the same, as a bar: 0..100 */
{
    switch (page * 4u + k) {
    case 0: return P.perf * 100u / (N_PERF - 1u);
    case 1: return P.fx;
    case 2: return set.keymode ? (set.key + 1u) * 100u / 24u : 0u;
    case 3: return set.bass * 100u / N_BASS;
    case 4: return P.rate;
    case 5: return (set.bpm - 40u) / 2u;
    case 6: return set.beat * 100u / (N_BEAT - 1u);
    case 7: return set.looplen * 20u;
    case 8: return P.tone;
    case 9: return P.mot;
    case 10: return P.echo;
    case 11: return P.rev;
    case 12: return set.style * 100u / (N_STYLE - 1u);
    case 13: return set.bmode * 100u / (N_BM - 1u);
    case 14: return set.quant * 100u / 6u;
    case 15: return set.open * 100u;
    case 16: return set.vch;
    case 17: return set.vba;
    case 18: return set.vbe;
    default: return set.nopads ? 0u : 100u;
    }
}
static void draw_page(void)                     /* 158..239: KNOB1 to KNOB4 on this page, and which page it is */
{
    static const char *const N[N_PAGE][4] = {{"PERFORM", "FX", "KEY", "BASS"}, {"RATE", "BPM", "BEAT", "LOOP"},
        {"TONE", 0, "ECHO", "REVERB"}, {"STYLE", "B MODE", "QUANT", "VOICING"}, {"CHORDS", "BASS", "BEATS", "PADS"}};
    static const char *const MN[N_MOT] = {"CHORUS", "FLANGER", "PHASER", "TREMOLO"},
        *const TITLE[N_PAGE] = {"PLAY", "TIME", "EFFECTS", "OPTIONS", "VOLUMES"},
        *const LS[6] = {"FX: NEXT", "COUNT-IN", "LOOP REC", "LOOP PLAY", "LOOP DUB", "LOOP STOP"};
    char s[20];
    const char *n;
    uint32_t k, l = lst < 6u ? lst : 0u;
    H->cv_begin(240, 82, 0);
    H->cv_rect(4, 2, 232, 1, C_BAR);
    for (k = 0; k < 4u; k++) {
        int32_t x = 5 + (int32_t)k * 60;
        if (k) H->cv_rect(x - 4, 10, 1, 39, C_BAR);
        n = N[page][k] ? N[page][k] : MN[SND[P.snd].mt];
        tiny(x, 11, 2, n, C_GREY);
        value(k, s);
        H->cv_text(x, 25, 0, s, C_WHITE);
        H->cv_rect(x, 45, 50, 3, C_BAR);
        H->cv_rect(x, 45, (int32_t)(frac(k) / 2u), 3, C_YEL);
    }
    put_s(put_s(put_u(s, page + 1u), "/5 "), TITLE[page]);
    H->cv_text(6, 60, 0, s, C_YEL);
    H->cv_text(234 - H->text_w(0, LS[l]), 60, 0, LS[l], l == L_REC || l == L_DUB || l == L_COUNT ? C_RED : C_GREY);
    H->cv_blit(0, 158);
}
static void screen_init(void) { flower_init(); }
static uint32_t vis_dr_t;
static void screen(uint32_t full, uint32_t now)
{
    static uint32_t d_top = ~0u, d_page = ~0u, d_btn = ~0u, t_f;
    uint32_t k, i;
    if (now - t_f < 40u && !full) return;       /* 25 pictures a second */
    t_f = now;
    if (vis_drum) { vis_dr = vis_drum; vis_drum = 0; vis_dr_t = now; }
    else if (now - vis_dr_t > 120u) vis_dr = 0;
    if (full) { H->fill(0, 0, 240, 240, 0); d_top = d_page = d_btn = ~0u; }
    k = vis_rev * 131u + set.preset * 7u + set.keymode * 3u + set.nopads * 5u + set.win * 1009u + (toast_until > now ? 7919u + toast_until : 0u) + (uint32_t)P.name[0];
    if (k != d_top) { d_top = k; draw_top(now); }
    k = cbtn_vis | drum_mode << 8 | set.nopads << 9 | (drum_mode ? vis_dr << 10 : 0u);
    if (k != d_btn) { d_btn = k; draw_buttons(); }
    for (k = page, i = 0; i < 4u; i++) { char s[16], *p = s; value(i, s); k = k * 31u + frac(i); while (*p) k = k * 31u + (uint32_t)*p++; }
    k = k * 31u + SND[P.snd].mt * 7u + lst;
    if (k != d_page) { d_page = k; draw_page(); }
    flower();
}
