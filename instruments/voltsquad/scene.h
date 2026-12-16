/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VOLT_SQUAD_SCENE_H
#define VOLT_SQUAD_SCENE_H

#include "lineup.h"
#include "mega-art.h"
#define SCENE_Y 20
#define LINEUP_X ((240 - LINEUP_W) / 2)
#define INK HB_RGB(14, 14, 29)
#define LIGHT HB_RGB(243, 234, 224)
#define SILVER HB_RGB(154, 168, 188)
#define ELECTRIC HB_RGB(123, 232, 247)

typedef struct {
    const char *name, *voice;
    uint16_t color, dark, edge;
} Hero;

static const Hero heroes[PARTS] = {
    {"RUBY", "GTR", HB_RGB(238, 70, 87), HB_RGB(108, 36, 61), HB_RGB(255, 170, 147)},
    {"AZURE", "BASS", HB_RGB(74, 133, 239), HB_RGB(40, 61, 140), HB_RGB(132, 212, 252)},
    {"LIME", "KIT", HB_RGB(139, 204, 68), HB_RGB(54, 95, 55), HB_RGB(205, 241, 130)},
    {"AMBER", "KEYS", HB_RGB(246, 165, 49), HB_RGB(145, 71, 37), HB_RGB(255, 222, 113)},
    {"VIOLET", "SAX", HB_RGB(183, 104, 221), HB_RGB(92, 48, 133), HB_RGB(239, 167, 234)},
};

static uint8_t lineup_sprite[LINEUP_W * LINEUP_H];
static uint8_t mega_sprite[MEGA_W * MEGA_H], mega_layers[MEGA_W * MEGA_H];

static void unpack_sprite(uint8_t *image, int height, const uint16_t *rows, const uint8_t *pixels)
{
    for (int y = 0; y < height; ++y) {
        const uint8_t *from = pixels + rows[y];
        const uint8_t *end = pixels + rows[y + 1];
        while (from < end) {
            uint8_t run = *from++;
            uint32_t count = (run & 127u) + 1u;
            if (run & 128u) {
                uint8_t color = *from++;
                while (count--)
                    *image++ = color;
            } else
                while (count--)
                    *image++ = *from++;
        }
    }
}

typedef struct {
    uint8_t x, y, w, h;
    const uint8_t *frames[3];
} Cel;

#include "poses.h"

static const Cel *const players[] = {
    &ruby_cels, &azure_cels, &left_stick_cels, &right_stick_cels, &kick_cels, &keys_cels, &sax_cels,
};

#define RGB(h) HB_RGB((0x##h >> 16) & 255, (0x##h >> 8) & 255, 0x##h & 255)
enum {
    O = RGB(100d22),
    N = RGB(262143),
    W = RGB(fff6e2),
    S = RGB(9996b6),
    D = RGB(504b70),
    G = RGB(ffb320),
    Y = RGB(ffef87),
    B = RGB(bc5311),
    R = RGB(ff354b),
    P = RGB(ff6ebc),
    C = RGB(50faff),
    L = RGB(caff43),
    V = RGB(b085ff),
    A = RGB(578aff)
};
static uint16_t screen[188 * 240];
static int deploy;
static int nearest_int(float v) { return (int)(v + (v < 0 ? -.5f : .5f)); }
static int osc(int t, int size)
{
    static const int wave[] = {0, 20, 38, 56, 71, 83, 92, 98, 100, 98, 92, 83, 71, 56, 38, 20};
    return wave[t & 15] * size * ((t & 16) ? -1 : 1) / 100;
}
static int stroke(int n) { return n ? (15 - n) / 2 : 3; }
static void px(int x, int y, int c)
{
    if ((unsigned)x < 240 && (unsigned)(y - 20) < 188)
        screen[(y - 20) * 240 + x] = __builtin_bswap16(c);
}
static void rect(int x, int y, int w, int h, int c)
{
    if (x < 0) {
        w += x;
        x = 0;
    }
    if (x + w > 240)
        w = 240 - x;
    if (y < 20) {
        h += y - 20;
        y = 20;
    }
    if (y + h > 208)
        h = 208 - y;
    if (w <= 0 || h <= 0)
        return;
    for (int j = 0; j < h; j++) {
        uint16_t *d = screen + (y + j - 20) * 240 + x;
        for (int i = 0; i < w; i++)
            d[i] = __builtin_bswap16(c);
    }
}
static int mag(int v) { return v < 0 ? -v : v; }
static void line(int x, int y, int u, int v, int c, int w)
{
    int dx = mag(u - x), dy = mag(v - y), n = dx > dy ? dx : dy;
    if (!n)
        n = 1;
    for (int i = 0; i <= n; i++)
        rect(x + (u - x) * i / n - w / 2, y + (v - y) * i / n - w / 2, w, w, c);
}
static void oval(int x, int y, int w, int h, int c)
{
    int r = w;
    for (int j = 0; j <= h; j++) {
        while (r > 0 && r * r * h * h > w * w * (h * h - j * j))
            --r;
        rect(x - r, y - j, r * 2 + 1, 1, c);
        if (j)
            rect(x - r, y + j, r * 2 + 1, 1, c);
    }
}
static void polygon(int c, const int *p, int n)
{
    int lo = 240, hi = 0;
    for (int i = 1; i < n; i += 2) {
        if (p[i] < lo)
            lo = p[i];
        if (p[i] > hi)
            hi = p[i];
    }
    for (int y = lo; y < hi; y++) {
        int z[12], count = 0;
        for (int i = 0; i < n; i += 2) {
            int j = i + 2 == n ? 0 : i + 2;
            if ((p[i + 1] > y) == (p[j + 1] > y))
                continue;
            int x = p[i] + (y - p[i + 1]) * (p[j] - p[i]) / (p[j + 1] - p[i + 1]), b = count++;
            while (b && z[b - 1] > x) {
                z[b] = z[b - 1];
                --b;
            }
            z[b] = x;
        }
        for (int i = 0; i + 1 < count; i += 2)
            rect(z[i], y, z[i + 1] - z[i] + 1, 1, c);
    }
}
#define poly(c, ...) polygon(c, (int[]){__VA_ARGS__}, sizeof((int[]){__VA_ARGS__}) / sizeof(int))
static void spark(int x, int y, int c, int r)
{
    rect(x - r, y, 2 * r + 1, 1, c);
    rect(x, y - r, 1, 2 * r + 1, c);
    px(x, y, W);
}
static void layer(int l, int x, int y, int lo, int hi, int side)
{
    static const uint8_t ranges[][2] = {{0, 168}, {26, 106}, {30, 97}, {81, 168}, {26, 106}, {0, 39}};
    if (lo < ranges[l][0])
        lo = ranges[l][0];
    if (hi > ranges[l][1])
        hi = ranges[l][1];
    for (int j = lo; j < hi; ++j)
        for (int i = side == 1 ? 63 : 0; i < (side == -1 ? 63 : 126); ++i) {
            int k = j * 126 + i;
            if (mega_layers[k] == l)
                px(x + i - 63, y + j, mega_colors[mega_sprite[k]]);
        }
}
static void segment(int x, int y, int u, int v, int s, int w)
{
    int n = mag(u - x) + mag(v - y);
    if (!n)
        n = 1;
    for (int j = 0; j < 3; j++) {
        int c = j == 0 ? O : j == 1 ? (s < 0 ? RGB(961431) : B) : (s < 0 ? R : G);
        for (int i = 0; i <= n; i += 3) {
            int r = w / 2 + 3 - 2 * j + 2 * (n - mag(2 * i - n)) / n;
            oval(x + (u - x) * i / n, y + (v - y) * i / n - (j == 2 ? 2 : 0), r, r, c);
        }
    }
    line(x, y - 5, u, v - 5, s < 0 ? RGB(ff9790) : Y, 2);
}
#include "forms.h"
#undef poly

static int city, focus = -1, fromX[5], fromY[5], fromH[5], posX[5], posY[5], posH[5];
static uint32_t movement;
static uint8_t cell[38 * 37], rest[7][38 * 37], previous[7];
static void prepare_scene(void)
{
    unpack_sprite(lineup_sprite, LINEUP_H, lineup_rows, lineup_pixels);
    unpack_sprite(mega_sprite, MEGA_H, mega_rows, mega_pixels);
    unpack_sprite(mega_layers, MEGA_H, mega_mask_rows, mega_mask_pixels);
    for (int i = 0; i < 7; i++) {
        const Cel *c = players[i];
        for (int j = 0; j < c->w * c->h; j++)
            rest[i][j] = lineup_sprite[(c->y + j / c->w) * 196 + c->x + j % c->w];
        previous[i] = 0;
    }
    focus = -1;
    city = deploy = 0;
}
static void update_poses(const Performance *p, int walking)
{
    uint8_t values[] = {p->pulse[0], p->pulse[1], p->drums[0], p->drums[1],
                        p->drums[2], p->pulse[3], p->pulse[4]};
    for (int i = 0; i < 7; i++) {
        int id = i < 2 ? i : i <= 4 ? 2 : i - 2;
        int frame = values[i] > 3 ? 4 - (values[i] + 3) / 4 : 0;
        if (values[i] >= 12)
            frame = 1;
        if (!frame && i == 6 && p->holding)
            frame = 2;
        if (!frame && walking && id == focus)
            frame = 1 + walking % 3;
        if (frame == previous[i])
            continue;
        previous[i] = frame;
        const Cel *c = players[i];
        const uint8_t *at = frame ? c->frames[frame - 1] : 0;
        if (at) {
            int n = 0;
            while (n < c->w * c->h) {
                int run = *at++, len = 1 + (run & 127);
                if (run & 128) {
                    int k = *at++;
                    while (len--)
                        cell[n++] = k;
                } else
                    while (len--)
                        cell[n++] = *at++;
            }
        }
        for (int j = 0; j < c->w * c->h; j++)
            lineup_sprite[(c->y + j / c->w) * 196 + c->x + j % c->w] = at ? cell[j] : rest[i][j];
    }
}
static void player(int id, int x, int y, int h, int walk, int lead)
{
    static const int box[][4] = {
        {26, 72, 77, 93}, {133, 4, 60, 77}, {65, 5, 62, 68}, {6, 5, 52, 76}, {105, 79, 58, 87}};
    const int *b = box[id];
    int w = b[2] * h / b[3];
    if (h < 4)
        return;
    oval(x, y + 1, w / 2, h / 38 + 1, O);
    if (id == LIME) {
        rect(x - w / 2, y - 2, w, 6, D);
        for (int i = 0; i < w - 3; i += 7)
            rect(x - w / 2 + i, y, 4, 2, walk ? W : L);
    }
    if (lead)
        rect(x - w / 3, y + 3, w * 2 / 3, 1, heroes[id].color);
    int step = walk && id != LIME ? osc(walk * 4, 4) : 0;
    for (int dy = 0; dy < h; dy++) {
        int j = b[1] + dy * b[3] / h;
        for (int dx = 0; dx < w; dx++) {
            int i = b[0] + dx * b[2] / w;
            if ((id == RUBY && j < 81 && i < 52) || (id == RUBY && j < 74 && i > 73) ||
                (id == VIOLET && j < 87 && i > 130) || (id == LIME && j >= 70 && i > 108))
                continue;
            uint16_t c = lineup_colors[lineup_sprite[j * 196 + i]];
            int idx = lineup_sprite[j * 196 + i];
            if (idx == 17 || idx == 92 || idx == 93 || idx == 101 || idx == 102) {
                // The atlas uses the same navy for the sky, visors and inner seams.
                int edge = 0;
                if (dx >= 2 && dx < w - 2 && dy > 0 && dy < h - 1) {
                    for (int a = -1; a <= 1; a += 2) {
                        for (int q = 1; q <= 4; q++) {
                            if (i + a * q < 0 || i + a * q >= 196)
                                break;
                            int k = lineup_sprite[j * 196 + i + a * q];
                            if (k != 17 && k != 92 && k != 93 && k != 101 && k != 102) {
                                edge++;
                                break;
                            }
                        }
                    }
                }
                if (edge < 2)
                    continue;
                c = O;
            }
            if (lead && id != 2 && dy > h / 4 && dy < 3 * h / 4 && project.variant[id] && idx == 49)
                c = heroes[id].dark;
            int leg = dy * 10 > h * 7 ? (dx < w / 2 ? -1 : 1) : 0;
            int off = leg * step;
            if (walk && dy < h * 7 / 10) {
                if (id == RUBY)
                    off += step;
                if (id == AZURE)
                    off -= step * 2;
                if (id == VIOLET)
                    off += step / 2;
            }
            int tilt = walk && id == AMBER && dy > h / 4 && dy < h * 3 / 4 ? (dx - w / 2) * step / 30 : 0;
            if (walk && id == VIOLET && dx > w / 2 && dy < h * 3 / 4)
                tilt += (walk < 5 ? 5 - walk : 0);
            px(x - w / 2 + dx + off, y - h + dy - (off > 0 ? off : 0) + tilt, c);
        }
    }
}
static void stage(Display d, uint32_t now, int phase)
{
    int id = project.selected;
    if (focus != id) {
        for (int i = 0; i < 5; i++) {
            fromX[i] = posX[i];
            fromY[i] = posY[i];
            fromH[i] = posH[i];
        }
        movement = focus < 0 ? now - 500 : now;
        focus = id;
    }
    int dt = now - movement > 430 ? 430 : now - movement;
    int f = dt * 256 / 430;
    f = f * f * (768 - 2 * f) / 65536;
    int order[5], back = 0;
    for (int i = 0; i < 5; i++) {
        int slot = i == id ? -1 : back++;
        int inner = slot == 1 || slot == 2;
        int tx = i == id ? 120 : slot == 0 ? 27 : slot == 1 ? 69 : slot == 2 ? 171 : 213;
        int ty = i == id ? 198 : inner ? 148 : 169;
        int th = i == id ? 110 : inner ? 49 : 57;
        posX[i] = fromX[i] + (tx - fromX[i]) * f / 256;
        posY[i] = fromY[i] + (ty - fromY[i]) * f / 256;
        posH[i] = fromH[i] + (th - fromH[i]) * f / 256;
        int k = i;
        while (k && posY[order[k - 1]] > posY[i]) {
            order[k] = order[k - 1];
            k--;
        }
        order[k] = i;
    }
    int walk = dt < 430 ? 1 + dt / 53 : 0;
    update_poses(&d.performance, walk);
    for (int j = 0; j < 5; j++) {
        int i = order[j], p = phase < 64 ? 0 : phase - 64;
        if (p > 64)
            p = 64;
        int x = posX[i] + (120 - posX[i]) * p / 64, y = posY[i] + (162 - posY[i]) * p / 64;
        int moving = walk && (i == id || fromY[i] != posY[i]);
        if (i == id && phase < 64) {
            for (int s = -1; s <= 1; s += 2) {
                line(x + s * 15, 20, x + s * 41, y, heroes[i].dark, 1);
                rect(x + s * 15 - 4, 20, 9, 5, O);
                rect(x + s * 15 - 3, 24, 7, 2, heroes[i].edge);
            }
            for (int ty = 26; ty < y; ty += 2) {
                int width = 15 + (ty - 20) * 26 / (y - 20);
                for (int tx = x - width; tx < x + width; tx += 2)
                    if (tx >= 0 && tx < 240) {
                        uint16_t *d = screen + (ty - 20) * 240 + tx;
                        *d = __builtin_bswap16(((__builtin_bswap16(*d) & 0xf7de) >> 1) +
                                               ((heroes[i].dark & 0xf7de) >> 1));
                    }
            }

            if (phase > 20) {
                y -= (phase - 20) / 3;
                spark(x, y - 64, heroes[i].edge, phase / 5);
            }
        }
        if (p > 36)
            spark(x, y - 30, heroes[i].color, 6);
        player(i, x, y, posH[i] * (64 - p) / 64, moving ? walk : p / 6, i == id);
    }
}

static void skyline(int m, int t, int energy, int beat, int floor_y)
{
    static const uint16_t sky[][3] = {{RGB(1d194c), RGB(522879), RGB(ba406e)},
                                      {RGB(101947), RGB(20428e), RGB(2a88bf)},
                                      {RGB(101337), RGB(244056), RGB(468e7b)},
                                      {RGB(261755), RGB(653787), RGB(e66a9a)},
                                      {RGB(231245), RGB(722553), RGB(d75043)}};
    int a = heroes[m].color;
    city += energy > city ? 1 : energy < city ? -1 : 0;
    for (int y = 20; y < 180; y += 4) {
        int k = y < 84 ? 0 : 1, v = y < 84 ? y - 20 : y - 84;
        if (v > 64)
            v = 64;
        int c = sky[m][k], b = sky[m][k + 1];
        rect(0, y, 240, 4,
             (((c >> 11) * (64 - v) + (b >> 11) * v) / 64 << 11) |
                 ((((c >> 5 & 63) * (64 - v) + (b >> 5 & 63) * v) / 64) << 5) |
                 (((c & 31) * (64 - v) + (b & 31) * v) / 64));
    }
    for (int i = 0; i < 53; i++)
        px(i * 73 % 240, 23 + i * i * 7 % 78, (i + t) % 38 ? S : W);
    oval(192, 62, 17, 17, m == 1 ? C : Y);
    for (int i = 0; i < 4; i++)
        rect(173, 66 + i * 4, 40, 1 + i / 2, sky[m][2]);
    for (int k = 0; k < 3; k++)
        for (int i = -1; i < 22; i++) {
            int x = i * (12 + 4 * k) + k * 5,
                h = 100 + ((i + 2) * 73 + k * 19) % 49 + k * 21 - city * (i % 3 + 2) / 11, w = 10 + k * 4;
            if (h >= 177 || x > 240)
                continue;
            int c = k == 0 ? RGB(483a76) : k == 1 ? RGB(292655) : RGB(151633);
            rect(x, h, w, 177 - h, c);
            rect(x + 3, h - 4, w - 6, 5, c);
            rect(x + 4, h - 10, 1, 11, c);
            if ((t + i) % 16 < 8)
                px(x + 4, h - 11, R);
            rect(x, h, 2, 177 - h, RGB(483579));
            for (int j = 0; h + 4 + j * 5 < 177; j++)
                for (int v = 3; v < w - 1; v += 4)
                    if ((i * 3 + j * j + v + k) % 7 < 4)
                        rect(x + v, h + 3 + j * 5, 2, 2, (j * 7 + i * 13 + v) % 100 < city ? a : RGB(6562ae));
        }
    if (city > 16) {
        for (int s = -1; s <= 1; s += 2) {
            int x = 120 + s * 88, top = 179 - (city - 16) / 2;
            rect(x - 10, top, 21, 178 - top, O);
            for (int j = 0; j < 2 && top + 10 + 19 * j < 180; j++) {
                oval(x, top + 10 + 19 * j, 9, 9, D);
                oval(x, top + 10 + 19 * j, 7, 7, N);
                oval(x, top + 10 + 19 * j, beat == j ? 4 : 2, beat == j ? 4 : 2, beat == j ? a : O);
            }
        }
    }
    if (city > 34) {
        int x = (t * 4) % 270 - 32;
        rect(x, 132, 34, 4, S);
        rect(x + 30, 132, 4, 2, Y);
        for (int i = 1; i < 8; i++)
            rect(x + 4 * i, 132, 2, 2, N);
    }
    for (int s = -1; s <= 1; s += 2) {
        int x = 120 + 111 * s, h = 151 - city * 2 / 3;
        rect(x - 6, h, 12, 177 - h, O);
        for (int j = h; j < 174; j += 10) {
            line(x - 4, j, x + 4, j + 9, D, 1);
            line(x + 4, j, x - 4, j + 9, D, 1);
        }
        for (int j = 0; j < 4; j++) {
            oval(x, h + 6 + j * 13, 5, 5, N);
            oval(x, h + 6 + j * 13, 3, 3, beat == j ? W : a);
        }
        if (city > 60 && beat == 0 && t % 8 < 2) {
            line(x, 20, x + s * 7, 41, W, 2);
            line(x + s * 7, 41, x - s * 12, 43, C, 2);
            line(x - s * 12, 43, x, 68, W, 2);
        }
    }
    // A continuous deck behind all five feet, with seams that widen toward the camera.
    rect(0, floor_y, 240, 208 - floor_y, N);
    rect(0, floor_y, 240, 1, a);
    rect(0, floor_y + 1, 240, 2, O);
    for (int i = -10; i <= 10; i++)
        line(120 + i * (floor_y < 160 ? 13 : 20), floor_y + 3, 120 + 36 * i, 207, RGB(423764), 1);
    int depth = 207 - floor_y;
    static const int seams[] = {13, 30, 52, 79, 99};
    for (unsigned i = 0; i < sizeof seams / sizeof seams[0]; i++) {
        int y = floor_y + depth * seams[i] / 100;
        rect(0, y, 240, 1, i == 4 ? a : RGB(39334f));
    }
    for (int i = 0; i < city / 2; i++) {
        int x = i * 47 % 240, y = 207 - i % 4;
        oval(x, y, 3, 3, O);
        line(x, y, x + 2, y - 3 - ((i + beat) % 3), O, 2);
        px(x + 3, y - 5, heroes[i % 5].color);
    }
}
static void draw_scene(const hb_host_t *h, Display d, uint32_t now)
{
    int phase = d.mode == ASSEMBLING      ? d.assembly
                : d.mode == DISASSEMBLING ? 256 - d.assembly
                : d.mode == MEGA          ? 256
                                          : 0;
    int m = d.mode == SOLO ? project.preset / 4 : d.ultimate ? 4 : project.form / 5;
    int t = d.running ? d.frame : (now / 65) % 64;
    // The concert deck recedes once the individual performers have converged.
    int floor_y = phase < 128 ? 133 : phase < 192 ? 133 + 44 * (phase - 128) / 64 : 177;
    skyline(m, t, d.energy, (t / 8) % 4, floor_y);
    if (phase < 128)
        stage(d, now, phase);
    else if (phase < 240) {
        static const int dx[] = {-105, 0, 0, 105, 0}, dy[] = {6, -90, 88, 6, -76},
                         start[] = {164, 145, 128, 164, 188};
        for (int i = 0; i < 5; i++) {
            int f = phase - start[i];
            if (f < 0)
                continue;
            if (f < 38)
                spark(120 + dx[i] / 2, 95 + dy[i] / 2, heroes[i].edge, 7);
            if (f > 38)
                f = 38;
            layer(i + 1, 120 + dx[i] * (38 - f) / 38, 31 + dy[i] * (38 - f) / 38, 0, 168, 0);
        }
        for (int j = 0; j < 5; j++) {
            int k = phase - start[j];
            if (k >= 0 && k <= 42) {
                int x = 120 + dx[j] * (42 - k) / 42, y = 100 + dy[j] * (42 - k) / 42;
                for (int q = -1; q <= 1; q += 2)
                    line(x + q * 7, y - 14, x + q * (14 + k / 3), y - 20 - k / 2, heroes[j].edge, 2);
                spark(x, y, heroes[j].edge, 3 + k % 8);
            }
        }
        if (phase >= 210)
            spark(120, 80, W, (phase - 210) / 2);
    } else {
        if (m != 4)
            deploy = 0;
        else if (deploy < 16)
            deploy++;
        perform_zord(m, t, &d.performance, d.notes);
    }
    if (phase < 240)
        deploy = 0;
    for (int y = 0; y < 188; y += 8)
        h->blit(0, 20 + y, 240, y == 184 ? 4 : 8, screen + y * 240);
}
#endif
