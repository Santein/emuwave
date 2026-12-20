/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOMENICA_PITCH_H
#define DOMENICA_PITCH_H
#define LCD_WIDTH 240
#define LCD_HEIGHT 240
#define SCENE_TOP 33
#define SCENE_BOTTOM 205
#define SCENE_PIXELS (LCD_WIDTH * (SCENE_BOTTOM - SCENE_TOP))
#define RGB(h) HB_RGB(((0x##h) >> 16) & 255, ((0x##h) >> 8) & 255, (0x##h) & 255)

#define INK RGB(132037)
#define PANEL RGB(253d5b)
#define CREAM RGB(d4efec)
#define GOLD RGB(ebad56)
#define MUTED RGB(abbcd8)
#define WHITE RGB(fff6df)
#define HOME RGB(ff9268)
#define AWAY RGB(75b9ff)
#define TRIM RGB(4b7f99)

typedef struct {
    int x, y;
} Pt;
/* The pitch, scoreboard and footer share one drawing buffer. */
static uint16_t picture[SCENE_PIXELS], backdrop[SCENE_PIXELS];
static int canvas_top, canvas_bottom;

static void set_canvas(int top, int bottom)
{
    canvas_top = top;
    canvas_bottom = bottom;
}

static void show_canvas(const hb_host_t *h)
{
    if (!HB_HOST_HAS(h, blit))
        return;
    for (int y = canvas_top; y < canvas_bottom; y += 12) {
        int rows = canvas_bottom - y;
        h->blit(0, y, LCD_WIDTH, rows < 12 ? rows : 12, &picture[(y - canvas_top) * LCD_WIDTH]);
    }
}

static const uint8_t font[][5] = {{0x3e, 0x51, 0x49, 0x45, 0x3e},
                                  {0x00, 0x42, 0x7f, 0x40, 0x00},
                                  {0x42, 0x61, 0x51, 0x49, 0x46},
                                  {0x21, 0x41, 0x45, 0x4b, 0x31},
                                  {0x18, 0x14, 0x12, 0x7f, 0x10},
                                  {0x27, 0x45, 0x45, 0x45, 0x39},
                                  {0x3c, 0x4a, 0x49, 0x49, 0x30},
                                  {0x01, 0x71, 0x09, 0x05, 0x03},
                                  {0x36, 0x49, 0x49, 0x49, 0x36},
                                  {0x06, 0x49, 0x49, 0x29, 0x1e},
                                  {0, 0x36, 0x36, 0, 0},
                                  {0x08, 0x08, 0x08, 0x08, 0x08},
                                  {0x7e, 0x11, 0x11, 0x11, 0x7e},
                                  {0x7f, 0x49, 0x49, 0x49, 0x36},
                                  {0x3e, 0x41, 0x41, 0x41, 0x22},
                                  {0x7f, 0x41, 0x41, 0x22, 0x1c},
                                  {0x7f, 0x49, 0x49, 0x49, 0x41},
                                  {0x7f, 0x09, 0x09, 0x09, 0x01},
                                  {0x3e, 0x41, 0x49, 0x49, 0x7a},
                                  {0x7f, 0x08, 0x08, 0x08, 0x7f},
                                  {0, 0x41, 0x7f, 0x41, 0},
                                  {0x20, 0x40, 0x41, 0x3f, 0x01},
                                  {0x7f, 0x08, 0x14, 0x22, 0x41},
                                  {0x7f, 0x40, 0x40, 0x40, 0x40},
                                  {0x7f, 0x02, 0x0c, 0x02, 0x7f},
                                  {0x7f, 0x04, 0x08, 0x10, 0x7f},
                                  {0x3e, 0x41, 0x41, 0x41, 0x3e},
                                  {0x7f, 0x09, 0x09, 0x09, 0x06},
                                  {0x3e, 0x41, 0x51, 0x21, 0x5e},
                                  {0x7f, 0x09, 0x19, 0x29, 0x46},
                                  {0x46, 0x49, 0x49, 0x49, 0x31},
                                  {0x01, 0x01, 0x7f, 0x01, 0x01},
                                  {0x3f, 0x40, 0x40, 0x40, 0x3f},
                                  {0x1f, 0x20, 0x40, 0x20, 0x1f},
                                  {0x7f, 0x20, 0x18, 0x20, 0x7f},
                                  {0x63, 0x14, 0x08, 0x14, 0x63},
                                  {0x03, 0x04, 0x78, 0x04, 0x03},
                                  {0x61, 0x51, 0x49, 0x45, 0x43},
                                  {0, 0, 0x5f, 0, 0},
                                  {0, 0, 0, 0, 0}};

static int absolute(int x) { return x < 0 ? -x : x; }
static int imax(int a, int b) { return a > b ? a : b; }
static int imin(int a, int b) { return a < b ? a : b; }
static Pt point(int x, int y) { return (Pt){x, y}; }

static void pixel(int x, int y, uint16_t c)
{
    if ((unsigned)x < LCD_WIDTH && y >= canvas_top && y < canvas_bottom)
        picture[(y - canvas_top) * LCD_WIDTH + x] = __builtin_bswap16(c);
}
static void rect(int x, int y, int w, int h, uint16_t c)
{
    uint16_t color = __builtin_bswap16(c);
    int endx = imin(LCD_WIDTH, x + w), endy = imin(canvas_bottom, y + h);
    for (int j = imax(canvas_top, y); j < endy; ++j)
        for (int i = imax(0, x); i < endx; ++i)
            picture[(j - canvas_top) * LCD_WIDTH + i] = color;
}
static void line(Pt a, Pt b, uint16_t c)
{
    int dx = absolute(b.x - a.x), dy = -absolute(b.y - a.y);
    int sx = a.x < b.x ? 1 : -1, sy = a.y < b.y ? 1 : -1, e = dx + dy;
    for (;;) {
        pixel(a.x, a.y, c);
        if (a.x == b.x && a.y == b.y)
            return;
        int n = e * 2;
        if (n >= dy) {
            e += dy;
            a.x += sx;
        }
        if (n <= dx) {
            e += dx;
            a.y += sy;
        }
    }
}
static void polygon(const Pt *p, int n, uint16_t c)
{
    int low = p[0].y, high = low;
    for (int i = 1; i < n; ++i) {
        low = imin(low, p[i].y);
        high = imax(high, p[i].y);
    }
    for (int y = imax(low, canvas_top); y < imin(high, canvas_bottom); ++y) {
        int left = LCD_WIDTH, right = -1;
        for (int i = 0; i < n; ++i) {
            Pt a = p[i], b = p[(i + 1) % n];
            if (a.y > b.y) {
                Pt t = a;
                a = b;
                b = t;
            }
            if (y < a.y || y >= b.y)
                continue;
            int x = a.x + (b.x - a.x) * (y - a.y) / (b.y - a.y);
            left = imin(left, x);
            right = imax(right, x);
        }
        if (right >= left)
            rect(left, y, right - left + 1, 1, c);
    }
}
static void quad(Pt a, Pt b, Pt c, Pt d, uint16_t color)
{
    Pt p[] = {a, b, c, d};
    polygon(p, 4, color);
}
static void oval(int x, int y, int rx, int ry, uint16_t c)
{
    int r1 = rx * rx, r2 = ry * ry;
    for (int a = -ry; a <= ry; ++a) {
        int b = rx;
        while (b > 0 && b * b * r2 + a * a * r1 > r1 * r2)
            --b;
        rect(x - b, y + a, b * 2 + 1, 1, c);
    }
}
static void shadow(int x, int y, int rx, int ry, int strong)
{
    int r1 = rx * rx, r2 = ry * ry;
    for (int a = -ry; a <= ry; ++a) {
        for (int b = -rx; b <= rx; ++b) {
            int dx = x + b, dy = y + a;
            if ((unsigned)dx >= LCD_WIDTH || dy < canvas_top || dy >= canvas_bottom ||
                b * b * r2 + a * a * r1 > r1 * r2)
                continue;
            uint16_t p = __builtin_bswap16(picture[(dy - canvas_top) * LCD_WIDTH + dx]);
            uint16_t half = (p & 0xf7deu) >> 1;
            pixel(dx, dy, strong ? half : (uint16_t)(half + ((half & 0xf7deu) >> 1)));
        }
    }
}
static int glyph(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c == ':')
        return 10;
    if (c == '-')
        return 11;
    if (c >= 'A' && c <= 'Z')
        return c - 'A' + 12;
    if (c == '!')
        return 38;
    return 39;
}
static void text(int x, int y, int size, const char *s, uint16_t c, int centered)
{
    if (centered) {
        int n = 0;
        while (s[n])
            ++n;
        x -= (6 * n - 1) * size / 2;
    }
    for (; *s; ++s, x += 6 * size) {
        const uint8_t *g = font[glyph(*s)];
        for (int i = 0; i < 5; ++i)
            for (int j = 0; j < 7; ++j)
                if (g[i] & (1 << j))
                    rect(x + i * size, y + j * size, size, size, c);
    }
}
static uint32_t rng;
static uint32_t art_random(void)
{
    rng = rng * 1664525u + 1013904223u;
    return rng >> 8;
}

#define PALE RGB(d5eff3)
#define FIELD_LINE RGB(a6d9ba)
#define NET_LIT RGB(ddfbef)
#define NET_MID RGB(83b6ba)
#define NET_LOW RGB(42706e)
#define RED RGB(ff754e)
#define BLUE RGB(4079db)

static Pt project(Vec p)
{
    float d = p.y / 110.0f;
    return point((int)(120 + (p.x - 90) * (0.88f + 0.21f * d)), (int)(75 + 109 * d));
}
static Pt at(float x, float y) { return project((Vec){x, y}); }

static void turf_quad(float x, float y, float a, float b, uint16_t color)
{
    quad(at(x, y), at(a, y), at(a, b), at(x, b), color);
}
static void stripe(float x, float y, float x2, float y2)
{
    Pt a = at(x, y), b = at(x2, y2);
    line(point(a.x, a.y + 1), point(b.x, b.y + 1), NET_LOW);
    line(a, b, FIELD_LINE);
}
static const int8_t sine_ring[24] = {0, 26,  50,  71,  87,  97,  100,  97,  87,  71,  50,  26,
                                     0, -26, -50, -71, -87, -97, -100, -97, -87, -71, -50, -26};
static void chalk_ring(float x, float y, float radius)
{
    for (int i = 0; i < 24; ++i) {
        int j = (i + 1) % 24;
        stripe(x + radius * 0.01f * sine_ring[(i + 6) % 24], y + radius * 0.01f * sine_ring[i],
               x + radius * 0.01f * sine_ring[(j + 6) % 24], y + radius * 0.01f * sine_ring[j]);
    }
}
static const uint16_t faces[] = {RGB(d88966), RGB(f1b484), RGB(b97562), RGB(e8b084), RGB(c28c74)};
static const uint16_t hair[] = {RGB(432e3a), RGB(664537), RGB(343144), RGB(8f5639), RGB(4a3041)};

#include "kits.h"
static const uint16_t spectators[] = {RGB(75486e), RGB(9c5874), RGB(b87872), RGB(60718a),
                                      RGB(4e7a88), RGB(b68258), RGB(255473), RGB(434769)};

static void crowd_band(int top, int rows, int dark)
{
    for (int r = 0; r < rows; ++r) {
        int y = top + r * 6;
        rect(0, y + 3, 240, 3, dark ? RGB(222b49) : RGB(353859));
        for (int x = -4 + r % 2 * 4; x < 240; x += 6) {
            unsigned seed = art_random();
            uint16_t jacket =
                seed & 8 ? tint(primary(x >= 120), spectators[seed & 7u]) : spectators[seed & 7u];
            int pos = x + (int)(seed >> 6) % 3;
            pixel(pos + 1, y, seed & 16u ? RGB(d59b80) : RGB(a57473));
            rect(pos, y + 1, 3, 2, jacket);
            if ((seed & 63u) == 62u)
                rect(pos - 1, y + 1, 5, 1, RGB(cf9a73));
        }
        rect(0, y + 5, 240, 1, dark ? RGB(141c37) : RGB(242e49));
    }
}

static void stands(void)
{
    rect(0, SCENE_TOP, LCD_WIDTH, SCENE_BOTTOM - SCENE_TOP, RGB(172039));
    for (int i = 0; i < 8; ++i)
        rect(0, 30 + i * 3, 240, 3, HB_RGB(44 + i * 4, 50 + i * 2, 88 + i * 3));
    rect(33, 50, 174, 3, RGB(684f68));
    for (int i = 0; i < 23; ++i) {
        int x = i * 11, ht = 4 + art_random() % 10;
        rect(x, 53 - ht, 8, ht, RGB(3b3b58));
        rect(x + 2, 55 - ht, 2, 1, RGB(ac744f));
    }
    crowd_band(51, 4, 0);
    crowd_band(188, 3, 1);
    rect(0, 74, 240, 4, RGB(938182));
    rect(0, 77, 240, 3, RGB(292941));
    quad(at(-10, -5), at(190, -5), at(190, 114), at(-10, 114), RGB(334c5c));
    turf_quad(-7, -3, 187, 113, RGB(517379));
    turf_quad(-5, -1, 185, 111, RGB(166852));
    rect(14, 184, 212, 1, RGB(a1979c));
    for (int i = 0; i < 8; ++i) {
        int x = 10 + i * 28;
        rect(x, 186, 26, 7, i % 2 ? RGB(405589) : RGB(EBad56));
        rect(x + 1, 187, 24, 1, i % 2 ? RGB(7fc4d3) : RGB(fce69d));
        if (i % 2 == 0)
            text(x + 13, 186, 1, i % 4 ? "FM" : "11", RGB(55405b), 1);
    }
}
static void grass(void)
{
    const uint16_t grass[] = {RGB(428c64), RGB(387f5e), RGB(30835f), RGB(287756), RGB(28795a), RGB(207050)};
    const uint16_t speck[] = {RGB(549d74), RGB(478d6b), RGB(438f6f), RGB(358365), RGB(36896b), RGB(2d8061)};
    for (int i = 0; i < 6; ++i)
        turf_quad(0, i * 110.0f / 6.0f, 180, (i + 1) * 110.0f / 6.0f, grass[i]);
    for (int i = 0; i < 2200; ++i) {
        int x = art_random() % 180, y = art_random() % 110;
        Pt p = at((float)x, (float)y);
        unsigned band = (unsigned)(y * 6 / 110);
        pixel(p.x, p.y, speck[band]);
        if (i % 7 == 0)
            pixel(p.x + 1, p.y, grass[band ? band - 1 : 0]);
    }
    stripe(0, 0, 180, 0);
    stripe(0, 110, 180, 110);
    stripe(0, 0, 0, 110);
    stripe(180, 0, 180, 110);
    stripe(90, 0, 90, 110);
    chalk_ring(90, 55, 14);
    Pt p = at(90, 55);
    oval(p.x, p.y, 1, 1, NET_LIT);
    for (int s = 0; s < 2; ++s) {
        int x = s ? 180 : 0, d = s ? -1 : 1;
        stripe(x, 25, x + d * 30, 25);
        stripe(x, 85, x + d * 30, 85);
        stripe(x + d * 30, 25, x + d * 30, 85);
        stripe(x, 39, x + d * 12, 39);
        stripe(x, 71, x + d * 12, 71);
        stripe(x + d * 12, 39, x + d * 12, 71);
        Pt spot = at((float)(x + d * 20), 55);
        oval(spot.x, spot.y, 1, 1, FIELD_LINE);
        Pt f = at((float)x, 0), b = at((float)x, 110);
        pixel(f.x + 2 * d, f.y + 2, NET_LIT);
        pixel(b.x + 2 * d, b.y - 2, NET_LIT);
    }
}

static void build_pitch(void)
{
    rng = 0x9ab3731u;
    set_canvas(SCENE_TOP, SCENE_BOTTOM);
    stands();
    grass();
    for (unsigned i = 0; i < SCENE_PIXELS; ++i)
        backdrop[i] = picture[i];
}

static void goal_net(int right)
{
    float end = right ? 180 : 0, back = right ? 191 : -11;
    Pt a = at(end, 40), b = at(end, 70), c = at(back, 40), d = at(back, 70);
    if (shake[right]) {
        int wobble = (shake[right] / 3) % 2 ? 1 : -1;
        a.x += wobble;
        b.x += wobble;
    }
    int celebrating = settings.mode != STUDIO && match.goal_hold > 64 && right != match.goal;
    int sag = celebrating ? 1 + (int)(match.goal_hold / 4) % 4 : 0;
    c.x += right ? sag : -sag;
    d.x += right ? sag : -sag;
    Pt e = point(a.x, a.y - 11), f = point(b.x, b.y - 11);
    Pt g = point(c.x, c.y - 4), h = point(d.x, d.y - 4);
    quad(c, d, h, g, NET_LOW);
    for (int i = 1; i <= 7; ++i) {
        Pt top = point(e.x + (f.x - e.x) * i / 8, e.y + (f.y - e.y) * i / 8);
        Pt rear = point(g.x + (h.x - g.x) * i / 8, g.y + (h.y - g.y) * i / 8);
        line(top, rear, NET_MID);
        line(rear, point(rear.x, rear.y + 4), NET_MID);
    }
    line(point((e.x + g.x) / 2, (e.y + g.y) / 2), point((f.x + h.x) / 2, (f.y + h.y) / 2), NET_MID);
    line(e, g, NET_LIT);
    line(f, h, NET_LIT);
    line(g, h, NET_MID);
    line(a, e, NET_LIT);
    line(b, f, NET_LIT);
    line(e, f, NET_LIT);
    rect(a.x, a.y - 8, 1, 8, PALE);
    rect(b.x, b.y - 8, 1, 8, PALE);
}

typedef struct {
    uint16_t edge, shade, main, light, shorts, boot;
} Kit;
static void figurine(const Piece *p, int team, int role)
{
    Pt a = project(p->p);
    uint16_t main = primary(team), trim = secondary(team);
    Kit colors = {tint(main, INK), tint(main, tint(main, INK)), main, tint(main, WHITE), trim, INK};
    const Kit *k = &colors;
    int x = a.x, y = a.y, dir = p->face ? 1 : -1;
    float speed = length(p->v);
    int lean = p->windup ? -dir * 2 : speed > 1.3f ? dir * 3 : speed > 0.4f ? dir : 0;
    int near = y > 132 ? 1 : 0;
    int height = 19 + 2 * near;
    int base = 7 + near;
    int h = y - height;
    int moving = p->run != 0 && p->action != REFORM;
    shadow(x + 4, y + 2, base + 4, 4, 0);
    if (speed > 0.9f) {
        Pt b = project(sub(p->p, scale(p->v, 3.8f)));
        line(b, point(x - dir * 6, y + 1), NET_LOW);
        if (speed > 2.0f)
            pixel(b.x + 2, b.y - 1, FIELD_LINE);
    }
    if (moving && match.chosen[team] == role) {
        rect(x - base - 3, y - 3, 1, 5, PALE);
        rect(x + base + 3, y - 3, 1, 5, PALE);
        pixel(x - base - 2, y + 2, k->light);
        pixel(x + base + 2, y + 2, k->light);
    }
    oval(x, y + 1, base, 3, k->edge);
    rect(x - base, y - 2, base * 2 + 1, 3, k->shade);
    oval(x, y - 2, base, 3, k->main);
    rect(x - base + 2, y - 3, base + 1, 1, k->light);
    rect(x + 2, y + 1, base - 3, 1, k->main);
    pixel(x + base - 1, y - 2, PALE);
    rect(x - 4, y - 5, 8, 2, k->edge);
    quad(point(x - 4, y - 9), point(x + 4, y - 9), point(x + 3, y - 5), point(x - 4, y - 5), k->shorts);
    rect(x - 1, y - 7, 2, 2, k->shade);
    pixel(x - 3, y - 6, PALE);
    quad(point(x + lean - 4, h + 6), point(x + lean + 4, h + 6), point(x + 4, y - 9), point(x - 4, y - 9),
         k->edge);
    quad(point(x + lean - 3, h + 7), point(x + lean + 4, h + 7), point(x + 3, y - 10), point(x - 3, y - 10),
         k->main);
    int rows = y - 9 - (h + 7);
    for (int row = 0; row < rows; row++)
        for (int col = 0; col < 8; col++) {
            int cross = pattern(team, col, row * 7 / (rows - 1));
            uint16_t shirt = role ? (cross ? trim : main) : (cross ? main : trim);
            pixel(x - 3 + col + lean * (rows - row) / rows, h + 7 + row, col == 0 ? tint(shirt, INK) : shirt);
        }
    if (!role)
        rect(x + lean - 3, h + 7, 7, 1, GOLD);
    pixel(x + lean + 2, h + 8, PALE);
    int arm = (p->pose >= 5 && p->pose <= 7) ? 2 : 0;
    pixel(x + lean - 5, h + 8 + arm, k->edge);
    rect(x + lean - 5, h + 9 + arm, 2, 1, k->shade);
    rect(x + lean + 4, h + 8 - arm, 2, 2, k->edge);
    pixel(x + lean + 5, h + 9 - arm, faces[role]);
    if (arm || p->pose > 9) {
        int lift = p->pose > 9 ? 5 : 3;
        for (int j = -1; j <= 1; j += 2) {
            line(point(x + lean + 4 * j, h + 8), point(x + lean + 7 * j, h + 8 - lift), role ? main : trim);
            rect(x + lean + 7 * j - 1, h + 6 - lift, 2, 2, faces[role]);
        }
    }
    rect(x + lean - 2, h + 1, 5, 5, k->edge);
    rect(x + lean - 1, h + 2, 4, 4, faces[role]);
    rect(x + lean - 2, h, 5, 2, hair[(role + team) % 5]);
    pixel(x + lean + dir, h + 3, PALE);
    pixel(x + lean + dir + 1, h + 3, k->edge);
    pixel(x + lean, h + 5, RGB(844b50));
    if (p->windup) {
        int fx = x - dir * 10;
        line(point(fx - dir * 6, y - 9), point(fx, y - 5), PALE);
        line(point(fx - dir * 6, y - 6), point(fx - dir * 2, y - 4), k->light);
    } else if (p->pose == 6 || p->pose == 7) {
        pixel(x + dir * (base + 1), y - 6, PALE);
        pixel(x + dir * (base + 4), y - 5, k->light);
        pixel(x + dir * (base + 3), y - 2, PALE);
    }
}

static void football(void)
{
    Ball center = {.p = {90, 55}, .spin = (uint8_t)(ticks * 4)};
    const Ball *ball = settings.mode == STUDIO ? &center : &match.ball;
    Pt a = project(ball->p);
    if (settings.mode == STUDIO && accent_at && last_time - accent_at < 350) {
        int d = (last_time - accent_at) / 17;
        a.y -= d * (20 - d) / 5;
        for (int i = 0; i < 24; i += 3)
            pixel(a.x + sine_ring[i] * d / 80, a.y + sine_ring[(i + 6) % 24] * d / 80, GOLD);
    }
    int r = a.y > 120 ? 4 : 3;
    int travel = length(ball->v) > 3.6f;
    if (travel) {
        Pt b = project(sub(ball->p, scale(ball->v, 2.1f)));
        line(b, point(a.x, a.y - 1), FIELD_LINE);
    }
    shadow(a.x + 2, a.y + 1, r + 2, 2, 1);
    oval(a.x, a.y - 2, r, r, RGB(25333c));
    oval(a.x - 1, a.y - 3, r - 1, r - 1, PALE);
    int spin = (ball->spin / 16) % 6;
    pixel(a.x - 1 + spin % 3, a.y - 4 + (spin / 3), RGB(34414a));
    pixel(a.x + 1, a.y - 2, NET_LOW);
    pixel(a.x - 2, a.y - 4, WHITE);
}

static void actors(void)
{
    Piece display[10];
    for (int i = 0; i < 10; i++) {
        int s = i / 5, role = i % 5;
        Piece p = match.teams[s][role];
        int age = pulse_at[s] ? (int)((uint32_t)(last_time - pulse_at[s]) / 12) : 999;
        int delay = (role + 5 - pulse_note[s] % 5) % 5 * 3;
        int t = age - delay;
        if (settings.mode == STUDIO) {
            p = (Piece){.p = starting_point(s, role), .face = !s};
            int phase = (ticks / 2 + role * 4 + s * 12) % 24;
            p.p.y += sine_ring[phase] * .055f;
            p.p.x += sine_ring[(phase + 6) % 24] * .06f;
        } else if (match.clock == MATCH_MS && match.score[s] > match.score[!s]) {
            int k = (last_time / 140 + role * 2) % 24;
            p.p = (Vec){90 + sine_ring[k] * .66f, 55 + sine_ring[(k + 6) % 24] * .38f};
            p.face = k < 6 || k >= 18;
            p.pose = 12;
        }
        if (t >= 0 && t < 24 && settings.mode != MATCH) {
            float reach = (settings.mode == STUDIO ? 9 : 2) * pulse_level[s] / 127.0f;
            float offset = sine_ring[t / 2] * reach * .01f;
            p.p.x += s ? -offset : offset;
            p.p.y += (role % 2 ? 1 : -1) * offset * .55f;
            p.pose = t < 6 ? 6 : t < 15 ? 12 : 2;
            if (settings.mode == STUDIO) {
                p.face = (t < 12) != s;
                p.v.x = (p.face ? 1 : -1) * .8f;
            }
        }
        display[i] = p;
    }
    float depth[11];
    int order[11];
    for (int i = 0; i < 11; ++i) {
        int d = i;
        Vec p = i == 10 ? (settings.mode == STUDIO ? (Vec){90, 55} : match.ball.p) : display[i].p;
        float z = p.y;
        while (d && depth[d - 1] > z) {
            depth[d] = depth[d - 1];
            order[d] = order[d - 1];
            --d;
        }
        depth[d] = z;
        order[d] = i;
    }
    goal_net(0);
    goal_net(1);
    for (int i = 0; i < 11; ++i) {
        int a = order[i];
        if (a == 10)
            football();
        else
            figurine(&display[a], a / 5, a % 5);
    }
}

static void pennant(int x, int y, int phase, uint16_t tone, uint16_t light)
{
    rect(x, y, 1, 16, RGB(d7bfc1));
    quad(point(x + 1, y), point(x + 10 + phase, y + phase), point(x + 10 + phase, y + 6 + phase),
         point(x + 1, y + 6), tone);
    line(point(x + 1, y + 2), point(x + 10 + phase, y + 2 + phase), light);
}
static void light_rack(int x, int y)
{
    rect(x + 7, y, 3, 27, RGB(526078));
    rect(x + 8, y, 1, 27, RGB(8090a7));
    rect(x, y, 17, 9, RGB(323850));
    rect(x + 1, y + 1, 15, 7, RGB(566482));
    for (int a = 0; a < 4; ++a) {
        rect(x + 2 + a * 4, y + 2, 2, 2, RGB(fffab9));
        rect(x + 2 + a * 4, y + 5, 2, 1, RGB(b5c3a9));
    }
}
static void ambience(void)
{
    int beat = (int)(ticks / 4);
    light_rack(9, 40);
    light_rack(214, 40);
    pennant(40, 47, beat % 5 - 2, primary(0), secondary(0));
    pennant(185, 46, (beat + 3) % 5 - 2, primary(1), secondary(1));
    pennant(215, 173, (beat + 1) % 5 - 2, primary(1), secondary(1));
    pennant(23, 174, (beat + 2) % 5 - 2, primary(0), secondary(0));
    if (running()) {
        for (int i = 0; i < 14; i++) {
            int side = i >= 7, x = 7 + i * 17;
            int hot = pulse_at[side] && last_time - pulse_at[side] < 360;
            int chant = hot && (pulse_sound[side] == 8 || pulse_sound[side] == 11);
            int y = 66 - (ticks % 24 < 7 ? 2 : 0) - (hot ? 3 : 0) + i % 3;
            rect(x, y, 2, 2, RGB(eabb91));
            rect(x - 1, y + 2, 4, 3, primary(side));
            if (chant || match.goal_hold || (hot && pulse_sound[side] < 4)) {
                rect(x - 3, y - 2, 1, 5, CREAM);
                rect(x + 4, y - 2, 1, 5, CREAM);
                rect(x - 4, y - 3, 10, 2, primary(side));
                rect(x - 1, y - 3, 3, 2, secondary(side));
            }
        }
        for (int n = 0; n < 21; ++n) {
            int x = (n * 31 + beat * 6) % 222 + 9, y = 58 + (n * 11) % 12;
            if (match.goal_hold || n % 3 == 0)
                rect(x, y, 3, 1, n % 2 ? PALE : RGB(f1ad78));
        }
    }
}

static void goal_banner(void)
{
    int elapsed = 104 - match.goal_hold;
    int x = 50;
    if (elapsed < 14)
        x = -139 + elapsed * 189 / 14;
    if (match.goal_hold < 12)
        x += (12 - match.goal_hold) * 17;
    rect(x, 38, 139, 19, RGB(25273e));
    rect(x, 37, 139, 1, RGB(b9efe3));
    rect(x, 38, 50, 16, tint(primary(match.goal), INK));
    text(x + 25, 41, 1, "GOAL!", WHITE, 1);
    text(x + 94, 42, 1, match.goal ? "AWAY" : "HOME", PALE, 1);
}

static void draw_pitch(void)
{
    set_canvas(SCENE_TOP, SCENE_BOTTOM);
    for (unsigned i = 0; i < SCENE_PIXELS; ++i)
        picture[i] = backdrop[i];
    ambience();
    actors();
    if (match.goal_hold && settings.mode != STUDIO) {
        for (int j = 0; j < 52; j++) {
            int age = 104 - match.goal_hold;
            int x = (j * 47 + age / 3) % 240, y = 38 + (j * 13 + age) % 109;
            rect(x, y, 2, 2, j % 2 ? primary(match.goal) : secondary(match.goal));
        }
        goal_banner();
    }
}

#endif
