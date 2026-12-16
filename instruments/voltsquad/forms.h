/* SPDX-License-Identifier: GPL-3.0-only */
/* Articulated parts from the approved 240px animation study. */
static void arm(int x, int y, int s, int ex, int ey, int hx, int hy)
{
    segment(x + 34 * s, y + 46, ex, ey, s, 13);
    oval(ex, ey, 9, 9, O);
    oval(ex, ey, 6, 6, S);
    oval(ex, ey, 3, 3, N);
    segment(ex, ey, hx, hy, s, 14);
    int wx = nearest_int(.25f * ex + .75f * hx), wy = nearest_int(.25f * ey + .75f * hy);
    oval(wx, wy, 9, 8, O);
    oval(wx, wy, 7, 6, S);
    rect(wx - 5, wy - 5, 8, 2, W);
}
static void hand(int x, int y, int s, int grip)
{
    int c = s < 0 ? R : G;
    oval(x, y, 9, 8, O);
    oval(x, y, 7, 6, c);
    for (int k = -1; k <= 1; k++) {
        int d = k * 5;
        rect(x + d - 2, y - 2, 5, grip ? 10 : 8, O);
        rect(x + d - 1, y - 2, 3, grip ? 8 : 6, c);
        rect(x + d - 1, y - 2, 3, 2, s < 0 ? RGB(ffad98) : Y);
    }
}
static void neck(int x, int y, int len, int tilt, int c)
{
    int u = x + len, v = y - tilt;
    line(x, y, u, v, O, 11);
    line(x, y, u, v, W, 8);
    line(x, y, u, v, N, 6);
    for (int i = 0; i < len; i += 6)
        line(x + i, y - tilt * i / len - 3, x + i + 2, y - tilt * i / len + 3, S, 1);
    line(x, y, u, v, W, 1);
    poly(O, u - 4, v - 6, u + 16, v - 10, u + 6, v + 5, u - 2, v + 5);
    poly(c, u - 2, v - 4, u + 12, v - 8, u + 5, v + 3, u, v + 3);
    for (int j = 0; j < 3; j++)
        rect(u + j * 4, v - 9 - j, 3, 3, W);
}

static void instrument(int x, int y, int t, int z, int mini)
{
    int c = z ? G : mini ? L : W;
    poly(O, x - 58, y - 2, x - 20, y - 12, x + 16, y - 24, x + 6, y - 6, x + 35, y + 9, x - 10, y + 19,
         x - 52, y + 40, x - 34, y + 10);
    poly(c, x - 53, y - 2, x - 18, y - 10, x + 11, y - 20, x + 3, y - 5, x + 30, y + 9, x - 13, y + 17,
         x - 48, y + 35, x - 30, y + 9);
    poly(N, x - 40, y - 2, x - 13, y - 6, x + 17, y + 8, x - 13, y + 13, x - 43, y + 30, x - 24, y + 7);
    line(x - 48, y + 34, x - 15, y + 16, z ? Y : S, 2);
    line(x - 48, y - 2, x - 16, y - 10, W, 1);
    int n = mini ? 68 : z ? 96 : 91;
    for (int j = mini ? 0 : -7; j <= 8; j += 15) {
        neck(x - 2, y + j, n, nearest_int(n * .43f), c);
        line(x - 25, y + j + 6, x, y + j, W, 2);
        rect(x - 9, y + j - 4, 5, 11, O);
        rect(x - 8, y + j - 3, 2, 8, S);
    }
    for (int j = 0; j < 2; j++)
        oval(x - 18 + j * 7, y + 16 - j * 2, 2, 2, G);
    if (z)
        for (int k = 0; k < 4; k++)
            line(x - 17 + k * 5, y + 13 - k, x - 34 + k * 6, y + 23 - k, C, 2);
}
static void board(int x, int y, int w, int t, int c, int s)
{
    poly(O, x - 3, y - 4, x + w + 3, y - 4, x + w + 8, y + 18, x + w, y + 23, x - 3, y + 22, x - 8, y + 18);
    rect(x - 3, y - 2, w + 6, 21, D);
    rect(x - 3, y - 2, w + 6, 4, c);
    rect(x - 4, y + 17, w + 8, 2, c);
    for (int i = 0; i < w / 5; i++) {
        int p = t % (w / 5);
        rect(x + i * 5, y + 3, 4, 13, i == p || i == p + 3 ? c : W);
        if (i % 7 != 2 && i % 7 != 6)
            rect(x + 3 + i * 5, y + 3, 3, 7, O);
    }
}
static void drum(int x, int y, int r, int c, int t)
{
    rect(x - r - 2, y, 2 * r + 5, r + 1, O);
    oval(x, y + r, r + 2, 5, O);
    rect(x - r, y, r * 2 + 1, r, c);
    oval(x, y + r - 2, r, 4, c);
    for (int i = -1; i <= 1; i++) {
        rect(x + i * (r - 3) - 2, y + 2, 4, r - 2, D);
        rect(x + i * (r - 3) - 2, y + 2, 2, r - 2, W);
    }
    oval(x, y, r + 2, 6, O);
    oval(x, y, r, 5, S);
    oval(x, y - 1, r - 2, 3, t ? W : N);
}
static void cym(int x, int y, int k)
{
    line(x, y, x, 174, O, 4);
    line(x, y, x, 173, S, 2);
    for (int i = -19; i <= 19; i++) {
        int Y0 = y + nearest_int(i * k / 18);
        rect(x + i, Y0 - 1, 1, 6, O);
        rect(x + i, Y0, 1, 3, G);
        px(x + i, Y0, Y);
    }
    oval(x, y - 1, 5, 2, Y);
    rect(x - 1, y - 6, 3, 5, O);
}
static void horn(int x, int y, int s, int lift)
{
    int u = x + 28 * s, v = y - 19 - lift;
    line(x, y, u, v, O, 10);
    line(x, y, u, v, G, 6);
    line(x, y - 2, u, v - 2, Y, 2);
    poly(O, u - 10, v + 2, u - 16, v - 14, u + 16, v - 14, u + 10, v + 4, u, v + 10);
    poly(G, u - 7, v + 1, u - 14, v - 13, u + 14, v - 13, u + 8, v + 2, u, v + 7);
    oval(u, v - 12, 17, 8, O);
    oval(u, v - 12, 15, 6, Y);
    oval(u, v - 12, 12, 5, B);
    oval(u, v - 12, 8, 3, lift > 4 ? W : O);
    for (int j = 0; j < 3; j++) {
        rect(x + s * (j * 5) - 2, y - j * 4 - 10, 4, 10, D);
        rect(x + s * (j * 5) - 2, y - j * 4 - 10, 4, 3, W);
    }
    if (lift > 4)
        for (int j = -1; j < 2; j++)
            line(u + j * 8, v - 22, u + j * 13, v - 30, P, 2);
}
static void wing(int x, int y, int s, int t)
{
    int d = 38 * deploy / 16 + osc(t, 3), v = 20 * deploy / 16 - 5;
    for (int j = 2; j >= 0; j--) {
        int a = x + (60 + d - j * 7) * s, b = y + 12 - v + j * 27;
        poly(O, x + 30 * s, y + 44, a, b, a - 11 * s, b + 28, x + 39 * s, y + 70);
        poly(G, x + 36 * s, y + 45, a - 3 * s, b + 4, a - 13 * s, b + 25, x + 39 * s, y + 66);
        poly(W, x + 36 * s, y + 45, a - 4 * s, b + 5, a - 12 * s, b + 15);
        line(x + 43 * s, y + 53, a - 13 * s, b + 21, N, 4);
        line(x + 43 * s, y + 53, a - 13 * s, b + 21, t % 8 < 3 ? W : C, 2);
    }
}
static void perform_zord(int m, int t, const Performance *play, const uint8_t *notes)
{
    const uint8_t *pulse = play->pulse;
    int beat = t % 8, hit = (int[]){0, 3, 6, 9, 10, 7, 4, 2}[beat], sway = osc(t, 4), x = 120 + sway,
        y = 31 + hit / 3, z = m == 4;
    int strum = stroke(pulse[RUBY] ? pulse[RUBY] : pulse[AZURE]);
    if (!pulse[RUBY] && !pulse[AZURE])
        strum = 0;
    int finger = notes[AMBER] % 12;
    int pad = (notes[LIME] + notes[RUBY]) % 10;
    int a = heroes[m].color;

    if (z)
        for (int s = -1; s <= 1; s += 2)
            wing(x, y, s, t);
    if (m == 3)
        for (int s = -1; s <= 1; s += 2) {
            for (int j = 0; j < 3; j++) {
                int u = x + s * (38 + j * 7);
                line(u, y + 51, u, y + 8 + j * 7, O, 7);
                line(u, y + 51, u, y + 8 + j * 7, G, 4);
                rect(u - 3, y + 7 + j * 7, 7, 3, W);
            }
            horn(x + s * 44, y + 67, s, pulse[VIOLET] ? (s > 0 ? pulse[VIOLET] : pulse[VIOLET] / 2) : 0);
        }
    if (m == 1) {
        for (int s = -1; s <= 1; s += 2) {
            int h = y + 11;
            for (int j = 0; j < 3; j++) {
                line(x + s * (13 + j * 4), h + j * 3, x + s * 17, h + 12 + j * 3, O, 4);
                line(x + s * (13 + j * 4), h + j * 3, x + s * 17, h + 12 + j * 3, C, 2);
            }
        }
    }
    if (m == 1)
        for (int s = -1; s <= 1; s += 2) {
            int g = x + s * 80, h = 77 + osc(t * 2 + s * 5, 5);
            line(x + 32 * s, y + 63, g, h, N, 9);
            line(g, h, g, h + 41, O, 6);
            rect(g - 17, h - 14, 35, 46, O);
            rect(g - 14, h - 11, 29, 39, D);
            for (int j = 0; j < 5; j++) {
                int dh = pulse[j] + 2;
                rect(g - 12 + j * 5, h + 12 - dh, 4, dh + 1, ((int[]){R, A, L, G, V})[j]);
            }
            for (int i = 0; i < 4; i++)
                rect(g - 12 + i * 7, h + 18, 5, 5, (t >> 2) % 4 == i ? W : C);
        }
    if (m == 2) {
        for (int s = -1; s <= 1; s += 2) {
            int u = x + s * 27;
            line(u, 91, u + s * 9, 67, O, 7);
            line(u, 91, u + s * 9, 67, L, 3);
            drum(u + s * 10, 66, 12, G, beat < 3);
        }
        cym(27, 98, osc(play->drums[0] * 3, 4));
        cym(211, 89, osc(play->drums[1] * 3, 5));
        for (int s = -1; s <= 1; s += 2) {
            int u = x + s * 58;
            drum(u, 91, 14, L, beat < 2);
            int p = stroke(play->drums[s > 0]), r = ((int[]){0, 14, 29, 35, 32, 25, 17, 8})[p];
            line(x + 36 * s, y + 53, u - s * 10, 74 - r / 2, O, 7);
            line(x + 36 * s, y + 53, u - s * 10, 74 - r / 2, S, 3);
            line(u - s * 10, 74 - r / 2, u + s * 5, 87 - r, O, 4);
            line(u - s * 10, 74 - r / 2, u + s * 5, 87 - r, Y, 2);
            if (p == 0)
                spark(u, 85, W, 5);
        }
    }
    for (int s = -1; s <= 1; s += 2) {
        int off = nearest_int((s > 0 ? hit : 9 - hit) / 3);
        layer(3, 120, 31, 130, 168, s);
        layer(3, 120 + nearest_int(sway * .5f), 31 + off, 80, 134, s);
    }
    if (z)
        for (int s = -1; s <= 1; s += 2) {
            int k = 13 - deploy * 13 / 16, u = 120 + s * (31 + k), v = 151;
            poly(O, u - 13, v - 6, u, v - 14, u + 13, v - 6, u + 6, v + 11, u, v + 16, u - 6, v + 11);
            poly(G, u - 10, v - 5, u, v - 11, u + 10, v - 5, u + 4, v + 10, u, v + 13, u - 4, v + 10);
            poly(Y, u - 9, v - 5, u, v - 10, u, v + 8);
            poly(N, u - 7, v - 4, u, v, u + 7, v - 4, u, v + 6);
            line(u - 7, v - 6, u, v - 10, W, 2);
            int b = 120 + s * 41;
            line(b - 9, 177, b + 9, 177, O, 7);
            line(b - 8, 176, b + 8, 176, G, 4);
        }
    layer(2, x, y, 0, 168, 0);
    for (int s = -1; s <= 1; s += 2) {
        int r = nearest_int(hit / 3) * (s > 0 ? 1 : -1);
        layer(s < 0 ? 1 : 4, x, y + r, 26, 51, 0);
        if (z || m == 1) {
            int u = x + 38 * s, h = y + 32 + r;
            poly(O, u - 20, h + 4, u - 4, h - 11, u + 14, h - 6, u + 20, h + 9, u + 9, h + 14, u, h + 6,
                 u - 15, h + 11);
            poly(z ? G : C, u - 15, h + 3, u - 3, h - 8, u + 12, h - 4, u + 16, h + 6, u + 10, h + 10, u,
                 h + 3, u - 13, h + 8);
            line(u - 12, h + 2, u - 3, h - 7, W, 2);
            rect(u - 4, h - 3, 9, 5, O);
            rect(u - 3, h - 2, 7, 2, z ? R : A);
        }
    }
    layer(5, x + nearest_int(sway / 2), y - (beat < 2 ? 2 : 0), 0, 44, 0);
    oval(x, y + 49, 4, 4, beat < 3 ? W : a);
    if (z) {
        for (int s = -1; s <= 1; s += 2) {
            line(x + 22 * s, y + 42, x + 8 * s, y + 53, O, 7);
            line(x + 22 * s, y + 41, x + 8 * s, y + 52, G, 5);
            line(x + 22 * s, y + 39, x + 8 * s, y + 50, Y, 2);
        }
        spark(x, y + 49, W, beat < 3 ? 9 : 3);
        int u = x + nearest_int(sway / 2), v = y + 14 - (beat < 2 ? 2 : 0);
        for (int s = -1; s <= 1; s += 2) {
            poly(O, u, v + 8, u + s * 30, v - 12, u + s * 19, v + 6, u, v + 12);
            poly(G, u, v + 8, u + s * 26, v - 9, u + s * 17, v + 4, u, v + 10);
            line(u, v + 8, u + s * 23, v - 6, Y, 1);
        }
        oval(u, v + 6, 3, 4, C);
    }
    if (m == 0 || m == 2 || z) {
        int gx = x - 3, gy = y + 82 + (z ? 4 : 0), k = (notes[RUBY] + notes[AZURE]) % 7,
            f = nearest_int(k * (m == 2 ? 5 : 7)) + 19;
        int sw = ((int[]){-10, -2, 7, 12, 9, 1, -6, -10})[strum], hj = m == 2 ? 0 : notes[RUBY] % 2 ? 8 : -7;
        int hx = gx + f, hy = gy - nearest_int(f * .43f) + hj, rx = gx - 18 + nearest_int(sw * .35f),
            ry = gy + sw + 3;
        if (z) {
            {
                int u = gx - 24, h = gy + 8, off = deploy;
                poly(O, u, h, u - 39 - off, h - 10, u - 23, h + 7, u - 35 - off, h + 28, u + 4, h + 10);
                poly(G, u, h + 2, u - 31 - off, h - 7, u - 19, h + 7, u - 29 - off, h + 24, u + 3, h + 8);
                line(u - 24 - off, h + 21, u, h + 7, Y, 2);
            }
        }
        if (m == 2) {
            drum(33, 147, 19, R, play->drums[0] > 11);
            drum(203, 144, 19, A, play->drums[1] > 11);
        }
        arm(x, y, 1, x + 51 + nearest_int(sway / 2), y + 79 + hj, hx, hy);
        instrument(gx, gy, t, z, m == 2);
        hand(hx, hy, 1, 1);
        arm(x, y, -1, x - 53 - nearest_int(sw / 4), y + 64 + nearest_int(sw / 2), rx, ry);
        hand(rx, ry, -1, 0);
        if (strum == 2 || strum == 3)
            spark(rx + 8, ry + 2, Y, 5);
        if (m == 2) {
            for (int s = -1; s <= 1; s += 2) {
                int p = stroke(play->drums[s > 0]), b = ((int[]){0, 18, 37, 43, 35, 30, 18, 12})[p],
                    u = s < 0 ? 33 : 203, v = s < 0 ? 147 : 144;
                line(x + s * 49, 103, u + s * 6, v - 19 - b / 2, O, 7);
                line(x + s * 49, 103, u + s * 6, v - 19 - b / 2, L, 3);
                line(u + s * 6, v - 19 - b / 2, u - s * 4, v - b, O, 4);
                line(u + s * 6, v - 19 - b / 2, u - s * 4, v - b, W, 2);
                if (!p)
                    spark(u, v - 5, Y, 5);
            }
            oval(120, 166, 19, 19, O);
            oval(120, 166, 16, 16, S);
            oval(120, 166, 14, 14, N);
            poly(beat < 3 ? W : L, 109, 158, 120, 166, 131, 158, 120, 176);
        }
        if (z)
            for (int i = 0; i < 13; i++) {
                int a1 = i * 41 % 220 + 9, b = 192 - (i * 21 + t * 3) % 130;
                if (i % 2)
                    spark(a1, b, Y, 2);
                else
                    line(a1, b, a1 + 2, b - 5, W, 2);
            }
    } else if (m == 1) {
        for (int s = -1; s <= 1; s += 2) {
            int u = 120 + s * 50, v = 130 + 5 * s;
            line(u, 146, u + 5 * s, 177, O, 7);
            line(u, 146, u + 5 * s, 177, S, 3);
            if (s == 1)
                board(u - 31, v, 60, finger, G, 0);
            else {
                rect(u - 34, v - 4, 68, 31, O);
                for (int j = 0; j < 10; j++) {
                    int col = heroes[j % 5].color;
                    rect(u - 31 + j % 5 * 13, v + (j / 5) * 13, 11, 11, pad == j ? W : col);
                    rect(u - 30 + j % 5 * 13, v + (j / 5) * 13, 9, 3, pad == j ? C : D);
                }
            }
            int j = s < 0 ? pad : finger, ux = s < 0 ? u - 26 + (j % 5) * 13 : u - 27 + j * 5,
                uy = v + (s < 0 ? (j / 5) * 13 : 3) - (pulse[s < 0 ? LIME : AMBER] > 6 ? 1 : 8);
            arm(x, y, s, x + 53 * s, 104 + nearest_int(hit / 2), ux, uy);
            hand(ux, uy, s, 0);
        }
    } else {
        int u = x - 49, v = y + 87, p = pulse[AMBER] >= pulse[VIOLET] ? 0 : 8;
        poly(O, u - 14, v - 9, u + 105, v - 9, u + 145, v - 23, u + 150, v - 10, u + 108, v + 14, u + 95,
             v + 29, u - 2, v + 28, u - 22, v + 12);
        poly(P, u - 12, v - 6, u + 105, v - 6, u + 143, v - 19, u + 146, v - 12, u + 104, v + 11, u + 94,
             v + 26, u, v + 25, u - 19, v + 11);
        board(u, v, 95, 2 + finger % 7, V, 0);
        line(u + 106, v + 3, u + 137, v - 11, W, 4);
        for (int s = -1; s <= 1; s += 2) {
            int active = (p < 8) == (s < 0) && (pulse[AMBER] || pulse[VIOLET]),
                hx = s < 0 ? u + 12 + finger % 7 * 5 : u + 108 + osc(t * 2, 9),
                hy = v + (s < 0 ? 4 : 0) - (active ? stroke(pulse[s < 0 ? AMBER : VIOLET]) : 7);
            arm(x, y, s, x + 51 * s, y + 65 + nearest_int(hit / 2), hx, hy);
            hand(hx, hy, s, 0);
            if (active) {
                if (s < 0)
                    rect(hx - 2, v + 6, 4, 10, C);
                spark(hx, hy + 10, C, 3);
            }
        }
    }
}
