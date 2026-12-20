/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOMENICA_KITS_H
#define DOMENICA_KITS_H
static const uint16_t palette[] = {RED,         BLUE,        RGB(fff3d4), RGB(21223b), RGB(ffc853),
                                   RGB(16ab68), RGB(992e46), RGB(56c3ef), RGB(1e3867), RGB(ffa047),
                                   RGB(9639bf), RGB(ff85af), RGB(8dd539), RGB(2cd1bc), RGB(a4aec9),
                                   RGB(d72d44), RGB(25714d), RGB(76453f), RGB(fff16a), RGB(509baf)};
static const char *const colors[] = {"CORAL",  "BLUE", "IVORY",  "BLACK",  "GOLD",  "GREEN", "BURGUNDY",
                                     "SKY",    "NAVY", "ORANGE", "PURPLE", "PINK",  "LIME",  "MINT",
                                     "SILVER", "RED",  "FOREST", "COCOA",  "LEMON", "TEAL"};
static const char *const patterns[] = {"SOLID",     "HALVES",   "STRIPES",    "HOOPS",    "SASH",
                                       "CHECKS",    "SLEEVES",  "CENTER",     "CROSS",    "CHEVRON",
                                       "BAND",      "QUARTERS", "PINSTRIPES", "YOKE",     "DIAGONAL",
                                       "TWIN BARS", "COLLAR",   "FLANKS",     "GRADIENT", "DIAMONDS"};
typedef struct {
    const char *name;
    uint8_t colors[4], pattern[2];
} Outfit;
static const Outfit outfits[] = {
    {"SUNDAY CUP", {0, 2, 1, 2}, {6, 0}},      {"MILAN DERBY", {15, 3, 1, 3}, {2, 2}},
    {"TURIN DERBY", {2, 3, 6, 2}, {2, 16}},    {"CAPITAL CUP", {6, 9, 7, 2}, {13, 0}},
    {"GENOA DERBY", {1, 15, 1, 2}, {1, 10}},   {"NORTH LONDON", {15, 2, 2, 8}, {6, 0}},
    {"RIO NIGHTS", {4, 5, 7, 2}, {16, 2}},     {"WORLD FINAL", {2, 3, 7, 2}, {9, 2}},
    {"CELTIC PARK", {5, 2, 1, 15}, {3, 16}},   {"LA LIGA", {1, 6, 2, 4}, {2, 17}},
    {"BUENOS AIRES", {8, 4, 2, 15}, {10, 4}},  {"LOW COUNTRIES", {9, 3, 15, 4}, {0, 19}},
    {"RIVIERA", {15, 2, 2, 7}, {14, 15}},      {"ATLANTIC", {16, 15, 2, 8}, {1, 8}},
    {"ADRIATIC", {2, 15, 1, 2}, {5, 7}},       {"NORDIC CUP", {4, 1, 2, 15}, {8, 11}},
    {"NIGHT LEAGUE", {3, 12, 10, 2}, {7, 12}}, {"POSTCARDS", {11, 3, 13, 8}, {15, 9}},
    {"OLD STADIUM", {17, 2, 14, 8}, {11, 13}}, {"FLOODLIGHTS", {19, 18, 3, 11}, {18, 19}}};
static void outfit(int n)
{
    settings.outfit = n;
    for (int i = 0; i < 4; i++)
        settings.colors[i] = outfits[n].colors[i];
    for (int i = 0; i < 2; i++)
        settings.pattern[i] = outfits[n].pattern[i];
}
static uint16_t primary(int side) { return palette[settings.colors[2 * side]]; }
static uint16_t secondary(int side) { return palette[settings.colors[2 * side + 1]]; }
static uint16_t tint(uint16_t a, uint16_t b) { return ((a & 0xf7de) >> 1) + ((b & 0xf7de) >> 1); }
static int pattern(int side, int x, int y)
{
    switch (settings.pattern[side]) {
    case 1:
        return x >= 4;
    case 2:
        return (x / 2) & 1;
    case 3:
        return (y / 2) & 1;
    case 4:
        return absolute(7 - x - y) <= 1;
    case 5:
        return ((x / 2) ^ (y / 2)) & 1;
    case 6:
        return (x < 2 || x > 5) && y < 4;
    case 7:
        return x == 3 || x == 4;
    case 8:
        return x == 3 || y == 3;
    case 9:
        return absolute(x - 3) + y == 4;
    case 10:
        return y == 3 || y == 4;
    case 11:
        return (x < 4) ^ (y < 4);
    case 12:
        return x % 3 == 0;
    case 13:
        return y < 3;
    case 14:
        return x + y >= 7;
    case 15:
        return x == 2 || x == 5;
    case 16:
        return y == 0 || (y == 1 && x >= 3 && x <= 4);
    case 17:
        return x == 0 || x == 7;
    case 18:
        return y > 5 || (y > 2 && ((x + y) & 1));
    case 19:
        return (absolute(x - 3) + absolute(y - 3)) % 4 < 2;
    default:
        return 0;
    }
}
static void kit_preview(int s, int x)
{
    int y = 99;
    uint16_t a = primary(s), b = secondary(s), edge = tint(a, INK);
    oval(x + 4, y + 41, 35, 7, INK);
    oval(x, y + 36, 30, 7, edge);
    oval(x, y + 33, 30, 7, a);
    rect(x - 24, y + 34, 48, 2, b);
    for (int j = -1; j <= 1; j += 2) {
        rect(x + j * 8 - 4, y + 12, 8, 19, b);
        rect(x + j * 8 - 4, y + 20, 8, 3, a);
        rect(x + j * 9 - 6, y + 28, 12, 5, INK);
        rect(x + j * 20 - 4, y - 8, 8, 16, faces[s]);
        rect(x + j * 20 - 4, y - 12, 8, 11, settings.pattern[s] == 6 ? b : a);
    }
    rect(x - 15, y + 5, 30, 12, b);
    rect(x - 1, y + 12, 3, 6, edge);
    rect(x - 17, y - 18, 34, 25, edge);
    for (int row = 0; row < 8; row++)
        for (int col = 0; col < 8; col++)
            rect(x - 16 + 4 * col, y - 18 + 3 * row, 4, 3, pattern(s, col, row) ? b : a);
    rect(x - 10, y - 35, 20, 16, INK);
    rect(x - 8, y - 32, 16, 15, faces[s]);
    rect(x - 9, y - 36, 18, 6, hair[s]);
    rect(x - 5, y - 27, 3, 3, INK);
    rect(x + 4, y - 27, 3, 3, INK);
    rect(x - 2, y - 21, 6, 1, RGB(914145));
}
static void draw_kits(void)
{
    rect(0, 33, 240, 172, INK);
    text(120, 39, 1, "TEAM KIT", GOLD, 1);
    for (int s = 0; s < 2; s++) {
        int x = 62 + s * 116;
        rect(x - 54, 52, 108, 116, s == kit_side ? GOLD : TRIM);
        rect(x - 53, 53, 106, 114, PANEL);
        for (int j = 0; j < 6; j++)
            rect(x - 52, 55 + j * 15, 104, 7, RGB(28435f));
        kit_preview(s, x);
        text(x, 146, 1, targets[s], s == kit_side ? GOLD : WHITE, 1);
        text(x, 157, 1, patterns[settings.pattern[s]], CREAM, 1);
    }
    text(120, 176, 1, "SELECT TEAM   ALGORITHM PATTERN", MUTED, 1);
    text(120, 190, 1, "PRESETS KITS   K1-4 COLORS", WHITE, 1);
}
#endif
