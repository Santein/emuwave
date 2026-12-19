/* SPDX-License-Identifier: GPL-3.0-only */
typedef struct {
    uint8_t r, g, b;
} Pigment;

enum { GRAIN, BLOCK, HOLLOW, METAL, SPRING, GLASS, GLAZE, STONE, FACET, PEARL, FELT, WIRE, AIR, RELAY, FLAT };
enum { ROUND, SQUARE, CRYSTAL, SOFT };
typedef struct {
    Pigment body, highlight, edge;
    uint8_t texture, outline, reach, width;
} Surface;

/* Reach controls the contribution from the other drop on this side of the
   seam. Width, outline and finish stay attached to their own material. */
static const Surface surfaces[] = {
    {{190, 130, 62}, {239, 190, 115}, {91, 55, 31}, GRAIN, ROUND, 89, 27}, /* Maple */
    {{112, 69, 42}, {165, 112, 68}, {65, 40, 30}, GRAIN, SQUARE, 53, 26},  /* Oak */
    {{194, 166, 82}, {238, 210, 113}, {105, 90, 44}, GRAIN, SOFT, 70, 23}, /* Bamboo */
    {{169, 116, 43}, {214, 162, 70}, {86, 56, 29}, BLOCK, SQUARE, 56, 25},
    {{149, 100, 64}, {228, 177, 106}, {86, 55, 34}, HOLLOW, SQUARE, 59, 27},
    {{164, 72, 41}, {232, 152, 90}, {80, 39, 28}, METAL, ROUND, 116, 28},   /* Copper */
    {{106, 124, 132}, {208, 220, 218}, {44, 59, 67}, METAL, ROUND, 39, 25}, /* Steel */
    {{139, 113, 49}, {214, 178, 81}, {66, 57, 38}, METAL, SOFT, 91, 28},
    {{157, 172, 174}, {227, 234, 222}, {81, 98, 105}, METAL, ROUND, 82, 28},
    {{112, 123, 106}, {205, 214, 177}, {56, 66, 54}, SPRING, SOFT, 72, 26},
    {{214, 218, 194}, {255, 246, 218}, {106, 129, 124}, GLASS, ROUND, 85, 25},
    {{220, 207, 175}, {252, 241, 211}, {59, 95, 118}, GLAZE, ROUND, 67, 26},
    {{111, 112, 107}, {174, 171, 150}, {63, 65, 58}, STONE, CRYSTAL, 45, 28},
    {{157, 197, 204}, {237, 247, 233}, {76, 124, 147}, FACET, CRYSTAL, 52, 29},
    {{208, 176, 168}, {253, 224, 220}, {119, 92, 106}, PEARL, SOFT, 86, 26},
    {{109, 49, 60}, {147, 77, 82}, {77, 38, 47}, FELT, SOFT, 48, 27},
    {{184, 154, 95}, {229, 191, 111}, {72, 62, 47}, WIRE, ROUND, 0, 21},
    {{231, 222, 193}, {248, 237, 204}, {127, 123, 109}, AIR, ROUND, 0, 23},
    {{84, 87, 83}, {139, 147, 135}, {44, 49, 46}, RELAY, SQUARE, 47, 24},
    {{124, 136, 104}, {159, 167, 122}, {74, 87, 64}, FLAT, ROUND, 104, 26},
};
_Static_assert(sizeof surfaces / sizeof surfaces[0] == sizeof materials / sizeof materials[0],
               "Each material needs a finish");

enum { FIELD_LEVEL = 32768, FIELD_TABLE_SIZE = 2048 };
static const Pigment ivory = {239, 230, 205};
static uint16_t reciprocal[FIELD_TABLE_SIZE];

typedef struct {
    const Surface *surface;
    int x, y, radius_sq, ripple, age, material, muted, reach;
    unsigned contact;
} Drop;

static uint16_t rgb(Pigment c) { return HB_RGB(c.r, c.g, c.b); }

static Pigment mix_color(Pigment a, Pigment b, int weight)
{
    return (Pigment){(a.r * (256 - weight) + b.r * weight) / 256, (a.g * (256 - weight) + b.g * weight) / 256,
                     (a.b * (256 - weight) + b.b * weight) / 256};
}

static int absolute(int x) { return x < 0 ? -x : x; }

static Drop shape(View d, int side)
{
    int material = project.part[side].material;
    const Surface *style = &surfaces[material];
    int motion = (int)(256.f * wave(d.phase[side] * (1.f / 2048)));
    if (!d.direction[side])
        motion = -motion;
    int age = IMPACT_SAMPLES - d.hit[side];
    int accent = (int)d.hit[side] * (2 + d.velocity[side] / 32) / IMPACT_SAMPLES;
    int radius = style->width + accent;
    int sign = side ? 1 : -1;
    return (Drop){style,
                  120 + sign * (28 + 32 * motion / 256),
                  120 + sign * (10 + 10 * motion / 256),
                  radius * radius,
                  style->width + 4 + age * (14 + d.velocity[side] / 6) / IMPACT_SAMPLES,
                  age,
                  material,
                  project.isolate == 2 - side,
                  style->reach,
                  0};
}

static uint32_t drop_field(int d2, int radius_sq)
{
    unsigned i = (unsigned)d2 / 8;
    return i < FIELD_TABLE_SIZE ? (uint32_t)radius_sq * reciprocal[i] : 0;
}

static int distance_sq(const Drop *drop, int x, int y)
{
    int dx = absolute(x - drop->x), dy = absolute(y - drop->y);
    int xx = dx * dx, yy = dy * dy, square = xx + yy;
    switch (drop->surface->outline) {
    case SQUARE:
        return (3 * square + (xx > yy ? xx : yy)) / 4;
    case CRYSTAL:
        return square + dx * dy / 2;
    case SOFT:
        return square + (yy - xx) / 5;
    default:
        return square;
    }
}

static uint16_t finish(const Drop *d, const Drop *other, uint32_t field, uint32_t core, int x, int y,
                       int seam)
{
    const Surface *m = d->surface;
    int dx = x - d->x, dy = y - d->y, striation = dy + dx / 3;
    int fleck = (x * 19 + y * 33 + (x ^ y) * 7) & 31;
    Pigment c = m->body;
    int light = dy < -7 ? 97 : dy < 9 ? 28 : 0;
    int outline = field < FIELD_LEVEL * 108 / 100;
    int inner = field < FIELD_LEVEL * 119 / 100;
    switch (m->texture) {
    case GRAIN:
        light = (striation + dx * dx / 190 + 80) % (d->material == 2 ? 11 : 7) < 2 ? 90 : light / 2;
        break;
    case BLOCK:
        light = dy < -13 ? 105 : dx < 5 ? 35 : 0;
        break;
    case HOLLOW:
        if (core > FIELD_LEVEL * 2) {
            c = ivory;
            light = 0;
        }
        break;
    case METAL:
        light = striation < -14 ? 92 : striation < -8 ? 218 : striation < 8 ? 42 : 3;
        if (d->material == 5 || d->material == 8)
            light = dy < 7 ? 102 - dy * 3 : 17;
        break;
    case SPRING:
        light = (core / 6800) % 3 == 0 ? 160 : 10;
        break;
    case GLASS:
        c = mix_color(ivory, m->edge, seam ? 55 : 30);
        if (seam)
            c = mix_color(c, other->surface->highlight, (striation & 7) < 3 ? 100 : 52);
        light = striation < -8 && striation > -13 ? 232 : 0;
        if (core > FIELD_LEVEL * 129 / 100 && core < FIELD_LEVEL * 145 / 100)
            c = m->edge;
        break;
    case GLAZE:
        if (inner || (seam && absolute(striation) <= 1))
            c = m->edge;
        break;
    case STONE:
        light = fleck * 5;
        if (inner && fleck < 18)
            c = m->edge;
        break;
    case FACET:
        light = striation < -10 ? 196 : dx > dy ? 72 : 0;
        if (seam && absolute(dx + 2 * dy) < 2)
            c = ivory;
        break;
    case PEARL:
        c = mix_color(c, (Pigment){153, 183, 170}, (dy + 30) * 3);
        light = striation < -7 ? 135 : seam ? 100 : 34;
        break;
    case FELT:
        c = mix_color(c, ivory, inner ? 80 + fleck : fleck * 2);
        light = 0;
        outline = 0;
        break;
    case WIRE:
        c = absolute(striation) <= 1 ? m->edge : ivory;
        light = 0;
        break;
    case AIR:
        c = ivory;
        light = 0;
        outline = inner;
        break;
    case RELAY:
        light = dx < 0 ? 75 : 0;
        break;
    case FLAT:
        light = 0;
        break;
    }
    if (outline)
        c = m->edge;
    else if (inner && m->texture != FELT && m->texture != AIR && m->texture != GLAZE)
        c = mix_color(c, m->highlight, 160);
    else if (light)
        c = mix_color(c, m->highlight, light);
    if (d->muted)
        c = mix_color(c, ivory, 135);
    return rgb(c);
}

static void connector(const Drop *a, const Drop *b)
{
    int wire = a->surface->texture == WIRE || b->surface->texture == WIRE;
    int air = a->surface->texture == AIR || b->surface->texture == AIR;
    int felt = a->surface->texture == FELT || b->surface->texture == FELT;
    int rigid = a->material == 6 || b->material == 6;
    int relay = a->surface->texture == RELAY || b->surface->texture == RELAY;
    if (!wire && !air && !(felt && rigid) && !relay)
        return;
    if (a->x > b->x) {
        const Drop *swap = a;
        a = b;
        b = swap;
    }
    int span = b->x - a->x;
    if (span < 14 || span > (wire ? 80 : air ? 61 : 57))
        return;
    int progress = a->age < b->age ? a->age : b->age;
    for (int x = a->x; x <= b->x; x++) {
        int p = x - a->x, y = a->y + (b->y - a->y) * p / span;
        if (wire && progress < IMPACT_SAMPLES) {
            int bend = (int)(wave(progress * (5.f / IMPACT_SAMPLES)) * (IMPACT_SAMPLES - progress) *
                             (4.f / IMPACT_SAMPLES));
            y += bend * 4 * p * (span - p) / (span * span);
        }
        const Drop *owner = p * 2 <= span ? a : b;
        int weight = owner->muted ? 152 : air && !wire ? 112 : 15;
        uint16_t c = rgb(mix_color(owner->surface->edge, ivory, weight));
        int width = wire || air ? 1 : relay ? 4 : 5;
        if (!air || wire || x % 3)
            rectangle(x, y - width / 2, 1, width, c);
    }
}

static void draw_fusion(View d)
{
    static int previous_gap;
    static int opening;
    Drop drops[2] = {shape(d, 0), shape(d, 1)};
    int gap = absolute(drops[1].x - drops[0].x);
    if (gap != previous_gap)
        opening = gap > previous_gap;
    previous_gap = gap;
    int air_release = d.playing && opening && gap > 41 && gap < 83 ? gap - 41 : 0;
    for (int s = 0; s < 2; s++) {
        Drop *p = &drops[s];
        p->contact = gap < 62 ? 62 - gap : 0;
        int finish_type = p->surface->texture;
        if (finish_type == SPRING || p->material == 7) {
            int bounce = p->age < IMPACT_SAMPLES ? (int)(wave(p->age * (1.f / IMPACT_SAMPLES)) * 14) : 0;
            p->reach += bounce * (int)p->contact / 62;
        }
        if (finish_type == RELAY)
            p->reach = gap < 57 ? 81 : 0;
    }
    for (int x = 25; x < 216; x += 5)
        pixel(x, 120, HB_RGB(192, 174, 137));
    connector(&drops[0], &drops[1]);
    int first = drops[0].x < drops[1].x ? drops[0].x : drops[1].x;
    int last = drops[0].x > drops[1].x ? drops[0].x : drops[1].x;
    first -= 58;
    last += 58;
    if (first < 10)
        first = 10;
    if (last > 229)
        last = 229;
    for (int y = 63; y <= 179; ++y) {
        for (int x = first; x <= last; ++x) {
            int d0 = distance_sq(&drops[0], x, y), d1 = distance_sq(&drops[1], x, y);
            if (drops[0].surface->texture == FELT) {
                int dx = x - drops[0].x, dy = y - drops[0].y;
                d0 += (dx * dx - dy * dy / 2) * (int)drops[0].contact / 62;
            }
            if (drops[1].surface->texture == FELT) {
                int dx = x - drops[1].x, dy = y - drops[1].y;
                d1 += (dx * dx - dy * dy / 2) * (int)drops[1].contact / 62;
            }
            uint32_t a = drop_field(d0, drops[0].radius_sq);
            uint32_t b = drop_field(d1, drops[1].radius_sq);
            int side = a < b;
            const Drop *p = &drops[side], *q = &drops[1 - side];
            uint32_t own = side ? b : a, other = side ? a : b;
            int flow = q->reach ? p->reach : 0;
            uint32_t field = own + (other * flow) / 100;
            if (field >= FIELD_LEVEL) {
                int neck = other > FIELD_LEVEL / 4 && own < FIELD_LEVEL * 2;
                uint16_t c = finish(p, q, field, own, x, y, neck);
                if (neck && p->surface->texture == METAL && q->surface->texture == METAL && p->reach > 60 &&
                    q->reach > 60) {
                    int weight = (int)(other * 92 / own);
                    c = rgb(mix_color(p->surface->body, q->surface->highlight, weight));
                    if (p->muted)
                        c = rgb(mix_color(p->surface->body, ivory, 152));
                }
                pixel(x, y, c);
            } else {
                for (int s = 0; s < 2; ++s) {
                    const Drop *r = &drops[s];
                    if (air_release && r->surface->texture == AIR && !r->muted) {
                        int dx = x - r->x, dy = y - r->y, radius = 23 + air_release / 2;
                        if (absolute(dx * dx + dy * dy - radius * radius) < radius)
                            pixel(x, y, rgb(mix_color(ivory, r->surface->edge, 160 - air_release * 3)));
                    }
                    if (r->age >= IMPACT_SAMPLES)
                        continue;
                    int radius = r->ripple, dx = x - r->x, dy = y - r->y;
                    if (dy * dy * 3 > radius * radius && r->surface->texture != AIR)
                        continue;
                    int ring = dx * dx + dy * dy - radius * radius;
                    if (absolute(ring) < radius) {
                        int opacity = (IMPACT_SAMPLES - r->age) * 144 / IMPACT_SAMPLES;
                        pixel(x, y, rgb(mix_color(ivory, r->surface->body, opacity)));
                    }
                }
            }
        }
    }
}
