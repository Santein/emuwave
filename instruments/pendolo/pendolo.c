/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include "hb_module.h"

enum { MAIN, ENV, LFO, FX, SEQ };
enum { TAKE_IDLE, TAKE_ARMED, TAKE_RECORDING };
enum { EV_NOTE, EV_RELEASE, EV_PLAY, EV_ALIGN, EV_REC, EV_CLEAR, EV_SAVE };
#define MAGIC 0x31444e50u
#define CAPACITY 96
#define TICKS 192
#define RATE 44100
#define Q 65536u

typedef struct {
    uint8_t tick, note, velocity;
} Change;
typedef struct {
    uint8_t count;
    Change changes[CAPACITY];
} Loop;
typedef struct {
    uint8_t material, env[4], lfo[4];
} Part;
typedef struct {
    uint32_t magic;
    Part part[2];
    Loop loops[2];
    uint8_t ratio, preset, bpm, phase, balance, strike;
    uint8_t fx[4], seq[4], octave, scale, arp, arp_style, focus, isolate;
} Project;
_Static_assert(sizeof(Project) <= HB_BANK_MAX, "Project must fit the save bank");
static Project project, snapshot;
static const Project initial = {
    .magic = MAGIC,
    .part = {{0, {0, 42, 27, 45}, {24, 0, 0, 0}}, {8, {0, 48, 20, 45}, {24, 0, 0, 0}}},
    .bpm = 60,
    .balance = 50,
    .strike = 75,
    .fx = {16, 0, 25, 70},
    .seq = {1, 0, 100, 100},
    .octave = 2,
    .focus = 2};
static const uint8_t ratios[20][2] = {{1, 1}, {2, 1}, {3, 1}, {4, 1}, {5, 1},  {3, 2}, {4, 3},
                                      {5, 4}, {6, 5}, {7, 6}, {5, 2}, {5, 3},  {7, 2}, {7, 3},
                                      {7, 4}, {8, 5}, {9, 4}, {9, 7}, {11, 8}, {13, 8}};
typedef struct {
    const char *name;
    uint8_t ratio, a, b, bpm, phase, room, echo;
} Preset;
static const Preset presets[] = {{"FIRST PULSE", 0, 0, 8, 60, 0, 16, 0},
                                 {"SLOW ROOM", 1, 1, 6, 42, 35, 68, 16},
                                 {"DRY WOOD", 6, 3, 4, 96, 0, 0, 0},
                                 {"TWIN BELLS", 7, 5, 7, 82, 16, 45, 12},
                                 {"PORCELAIN", 5, 11, 10, 65, 21, 32, 8},
                                 {"THREE AGAINST TWO", 5, 0, 9, 74, 0, 20, 8},
                                 {"FOUR AGAINST THREE", 6, 3, 6, 88, 0, 22, 10},
                                 {"FIVE AGAINST FOUR", 7, 2, 14, 92, 0, 21, 0},
                                 {"SEVEN STEPS", 14, 12, 16, 105, 14, 14, 0},
                                 {"OFFSET", 9, 6, 0, 58, 50, 31, 24},
                                 {"CLOCK SHOP", 10, 17, 3, 120, 0, 8, 0},
                                 {"BAMBOO FLOOR", 11, 2, 4, 83, 8, 24, 7},
                                 {"THIN ICE", 12, 13, 10, 71, 22, 42, 21},
                                 {"COPPER WIRE", 13, 5, 16, 96, 9, 29, 25},
                                 {"STONE HALL", 14, 12, 1, 49, 26, 74, 13},
                                 {"FELT STUDY", 15, 15, 0, 57, 14, 10, 0},
                                 {"WIRE DUET", 16, 16, 9, 98, 0, 36, 14},
                                 {"NIGHT RELAY", 17, 17, 18, 87, 38, 53, 19},
                                 {"LONG ORBIT", 19, 7, 13, 68, 25, 62, 23},
                                 {"BARE SINE", 18, 19, 19, 51, 0, 0, 0}};
typedef struct {
    const char *name;
    float r2, r3, body, edge, noise, tail;
} Material;
static const Material materials[] = {{"MAPLE", 2.32f, 4.14f, .68f, .24f, .08f, .92f},
                                     {"OAK", 1.94f, 3.8f, .78f, .18f, .13f, .77f},
                                     {"BAMBOO", 2.78f, 5.36f, .51f, .46f, .10f, .67f},
                                     {"WOOD BLOCK", 3.1f, 6.1f, .57f, .44f, .14f, .46f},
                                     {"HOLLOW BOX", 1.56f, 2.77f, .78f, .39f, .21f, .85f},
                                     {"COPPER", 2.21f, 4.62f, .60f, .43f, .04f, 1.30f},
                                     {"STEEL", 2.79f, 5.67f, .46f, .65f, .06f, 1.53f},
                                     {"BRONZE", 2.01f, 3.01f, .75f, .45f, .03f, 1.80f},
                                     {"ALUMINUM", 3.42f, 6.55f, .49f, .54f, .07f, 1.12f},
                                     {"SPRING", 1.039f, 4.83f, .65f, .38f, .06f, 1.55f},
                                     {"GLASS", 2.75f, 5.46f, .60f, .68f, .02f, 1.82f},
                                     {"CERAMIC", 1.79f, 4.95f, .71f, .44f, .09f, 1.18f},
                                     {"STONE", 1.43f, 3.33f, .54f, .33f, .39f, .47f},
                                     {"ICE", 3.65f, 8.35f, .48f, .64f, .25f, .76f},
                                     {"SHELL", 2.47f, 4.19f, .42f, .49f, .27f, .64f},
                                     {"FELT HAMMER", 1.99f, 3.01f, .86f, .08f, .07f, .38f},
                                     {"PLUCKED WIRE", 2.001f, 3.008f, .77f, .53f, .04f, 1.11f},
                                     {"AIR TICK", 1.35f, 6.7f, .24f, .17f, .80f, .30f},
                                     {"RELAY CLICK", 2.65f, 8.2f, .21f, .36f, .70f, .23f},
                                     {"SINE TAP", 1, 1, .95f, 0, 0, .70f}};
static const hb_host_t *host;
typedef struct {
    uint8_t kind, side, note, velocity;
} Event;
static Event queue[128];
static volatile uint32_t written, read_at;
static volatile uint8_t save_ready;
static void post(Event event)
{
    uint32_t index = written;
    if (index - read_at >= 128)
        return;
    queue[index % 128] = event;
    __asm__ volatile("" ::: "memory");
    written = index + 1;
}

typedef struct {
    uint32_t elapsed, period;
    uint8_t note, direction, velocity, arp_index;
    uint8_t loop_note, loop_velocity, has_note;
} Pendulum;
static Pendulum pendulum[2];
static uint16_t order[2][128], order_counter;
static uint8_t applied_phase;
static uint8_t held_note[2][128], playing, take_state, take_mask;
static Loop takes[2];
static uint32_t tick_phase, transport_tick, record_start, random_state = 0xf0739c19u;
static uint8_t key_side[27], key_notes[27], buttons[14], used[14], page;
static uint32_t last_frame, notice_until;
static const char *notice_name, *notice_detail;
static char notice_value[16];
typedef struct {
    uint32_t phase[2];
    uint16_t hit[2];
    uint8_t direction[2], velocity[2], playing, take, tick;
} View;
static volatile View view;
enum { IMPACT_SAMPLES = 8820 };
static uint16_t hit_age[2];
static uint8_t hit_velocity[2];

static float wave(float p)
{
    p -= (float)(int32_t)p;
    if (p < 0)
        p += 1;
    float x = p < .25f ? 4 * p : p < .75f ? 2 - 4 * p : 4 * p - 4;
    return x * (1.5f - .5f * x * x);
}
static float frequency(int note)
{
    static const float hz[] = {8.1758f, 8.662f, 9.177f,  9.723f, 10.301f, 10.913f,
                               11.562f, 12.25f, 12.978f, 13.75f, 14.568f, 15.434f};
    return hz[note % 12] * (1u << (note / 12));
}
static uint32_t interval(int s)
{
    return (60u * RATE * ratios[project.ratio][0]) / (project.bpm * ratios[project.ratio][s]);
}

typedef struct {
    float phase[3], step[3], amp, env, decay, gain, attack, bright, noise, onset;
    uint8_t side;
} Voice;
static Voice voices[10];
static uint8_t voice_index;
static float lfo_phase[2], modulation[2];
static int16_t delay_line[16384];
static uint32_t delay_at;
static float limit(float x)
{
    if (x > 1)
        return 1;
    if (x < -1)
        return -1;
    return x * (1.0f - .22f * x * x);
}
static void strike(int s, int note, int velocity, int from_loop)
{
    if (!velocity || project.isolate == (2 - s))
        return;
    hit_age[s] = IMPACT_SAMPLES;
    hit_velocity[s] = velocity;
    const Part *p = &project.part[s];
    const Material *m = &materials[p->material];
    Voice *v = &voices[voice_index++ % 10];
    float hz = frequency(note);
    if (m->r3 * hz > 18000)
        hz = 18000 / m->r3;
    float level = velocity * (.00185f + .000015f * project.strike);
    if (from_loop)
        level *= project.seq[2 + s] * .01f;
    float duration = m->tail * (.014f + .0021f * p->env[1] + .0007f * p->env[3]);
    *v = (Voice){.step = {hz / RATE, hz * m->r2 / RATE, hz * m->r3 / RATE},
                 .amp = level,
                 .env = 1,
                 .decay = 1 - 1 / (duration * RATE),
                 .attack = 1 / (14 + 2.1f * p->env[0] * p->env[0]),
                 .gain = m->body,
                 .bright = m->edge * (1 - .0082f * p->env[2]),
                 .noise = m->noise,
                 .side = s};
}
static void align(void)
{
    tick_phase = transport_tick = 0;
    applied_phase = project.phase;
    for (int s = 0; s < 2; s++) {
        Pendulum *p = &pendulum[s];
        p->period = interval(s);
        p->elapsed = p->period - (s ? p->period * project.phase / 100 : 0);
        p->direction = 0;
        p->loop_velocity = 0;
        p->arp_index = 0;
    }
}
static void remember(int s, int note, int velocity)
{
    if (take_state != TAKE_RECORDING || !(take_mask & (1 << s)))
        return;
    Loop *loop = &takes[s];
    if (loop->count == CAPACITY)
        return;
    static const uint8_t grids[] = {1, 6, 12, 24};
    unsigned q = grids[project.seq[0]], position = transport_tick % TICKS;
    unsigned tick = ((position + q / 2) / q * q) % TICKS;
    loop->changes[loop->count++] = (Change){tick, note, velocity};
}
static void clock_tick(void)
{
    if (take_state == TAKE_RECORDING && transport_tick - record_start >= TICKS) {
        for (int s = 0; s < 2; s++)
            if ((take_mask & (1 << s)) && takes[s].count)
                project.loops[s] = takes[s];
        take_state = TAKE_IDLE;
    }
    if (take_state == TAKE_ARMED && !(transport_tick % 96)) {
        take_state = TAKE_RECORDING;
        record_start = transport_tick;
        takes[0].count = takes[1].count = 0;
        for (int s = 0; s < 2; s++)
            if (take_mask & (1 << s))
                pendulum[s].loop_velocity = 0;
    }
    for (int s = 0; s < 2; s++) {
        if (take_state == TAKE_RECORDING && (take_mask & (1 << s)))
            continue;
        Loop *loop = &project.loops[s];
        for (unsigned j = 0; j < loop->count; j++) {
            Change c = loop->changes[j];
            unsigned at = (c.tick + ((c.tick / 6) & 1) * project.seq[1] * 3 / 100) % TICKS;
            if (at == transport_tick % TICKS) {
                pendulum[s].loop_note = c.note;
                pendulum[s].loop_velocity = c.velocity;
            }
        }
    }
}
static void transport(int play)
{
    if (play && !playing && !transport_tick && !tick_phase)
        clock_tick();
    playing = play;
}
static void events(void)
{
    while (read_at != written) {
        __asm__ volatile("" ::: "memory");
        Event e = queue[read_at++ % 128];
        Pendulum *p = &pendulum[e.side & 1];
        switch (e.kind) {
        case EV_NOTE:
            held_note[e.side][e.note] = e.velocity;
            order[e.side][e.note] = ++order_counter;
            p->note = e.note;
            p->velocity = e.velocity;
            p->has_note = 1;
            remember(e.side, e.note, e.velocity);
            if (!playing)
                strike(e.side, e.note, e.velocity, 0);
            break;
        case EV_RELEASE:
            if (e.note < 128)
                held_note[e.side][e.note] = 0;
            else
                for (int i = 0; i < 128; i++)
                    held_note[e.side][i] = 0;
            break;
        case EV_PLAY:
            transport(e.note == 2 ? !playing : e.note);
            break;
        case EV_ALIGN:
            align();
            if (take_state == TAKE_RECORDING)
                take_state = TAKE_ARMED;
            playing = 0;
            transport(1);
            break;
        case EV_REC:
            if (take_state)
                take_state = TAKE_IDLE;
            else {
                take_mask = e.note;
                take_state = TAKE_ARMED;
                transport(1);
            }
            break;
        case EV_CLEAR:
            for (int s = 0; s < 2; s++)
                if (e.note & (1 << s)) {
                    project.loops[s].count = 0;
                    pendulum[s].loop_velocity = 0;
                }
            take_state = TAKE_IDLE;
            break;
        case EV_SAVE:
            if (!save_ready) {
                snapshot = project;
                __asm__ volatile("" ::: "memory");
                save_ready = 1;
            }
            break;
        }
    }
}
static void crossing(int s)
{
    Pendulum *p = &pendulum[s];
    p->elapsed -= p->period;
    p->period = interval(s);
    if (s && applied_phase != project.phase) {
        int delta = (int)project.phase - applied_phase;
        p->period = (uint32_t)((int)p->period + (int)p->period * delta / 100);
        applied_phase = project.phase;
    }
    p->direction ^= 1;
    int live = 0;
    for (int k = 0; k < 128; k++)
        if (held_note[s][k]) {
            live = 1;
            break;
        }
    if (p->loop_velocity && project.seq[s + 2] && !live) {
        strike(s, p->loop_note, p->loop_velocity, 1);
        return;
    }
    if (!p->has_note)
        return;
    int note = p->note, velocity = p->velocity;
    if (project.arp && live) {
        uint8_t notes[128];
        unsigned count = 0;
        for (unsigned k = 0; k < 128; k++)
            if (held_note[s][k])
                notes[count++] = k;
        unsigned index = p->arp_index++;
        if (project.arp_style == 2 && count > 1) {
            index %= 2 * count - 2;
            if (index >= count)
                index = 2 * count - 2 - index;
        } else if (project.arp_style == 3) {
            for (unsigned k = 1; k < count; k++) {
                uint8_t value = notes[k];
                unsigned j = k;
                while (j && (int16_t)(order[s][value] - order[s][notes[j - 1]]) < 0) {
                    notes[j] = notes[j - 1];
                    j--;
                }
                notes[j] = value;
            }
            index %= count;
        } else {
            index %= count;
            if (project.arp_style == 1)
                index = count - 1 - index;
        }
        note = notes[index];
        velocity = held_note[s][note];
    }
    strike(s, note, velocity, 0);
}
static void render(int32_t *out, uint32_t frames)
{
    events();
    for (int s = 0; s < 2; s++) {
        const uint8_t *l = project.part[s].lfo;
        float p = lfo_phase[s] + frames * (.12f + .095f * l[0]) / RATE;
        p -= (int)p;
        lfo_phase[s] = p;
        float w = l[2] == 0   ? wave(p)
                  : l[2] == 1 ? (p < .5f ? 4 * p - 1 : 3 - 4 * p)
                  : l[2] == 2 ? (p < .5f ? -1 : 1)
                              : ((int)(((uint32_t)(p * 8) + s * 3) * 137u % 31) - 15) / 15.0f;
        modulation[s] = w * l[1] * .01f;
    }
    for (uint32_t f = 0; f < frames; f++) {
        if (playing) {
            tick_phase += project.bpm * 24u;
            if (tick_phase >= 60u * RATE) {
                tick_phase -= 60u * RATE;
                transport_tick++;
                clock_tick();
            }
            for (int s = 0; s < 2; s++)
                if (++pendulum[s].elapsed >= pendulum[s].period)
                    crossing(s);
        }
        float l = 0, r = 0;
        random_state = random_state * 1664525u + 1013904223u;
        float noise = (float)(int32_t)random_state / 2147483648.0f;
        for (int i = 0; i < 10; i++) {
            Voice *v = &voices[i];
            if (v->env < .0009f || v->amp < .0001f)
                continue;
            int s = v->side, dest = project.part[s].lfo[3];
            if (project.isolate == 2 - s)
                continue;
            float m = modulation[s], p = dest == 0 ? 1 + .045f * m : 1;
            for (int k = 0; k < 3; k++) {
                v->phase[k] += v->step[k] * p;
                if (v->phase[k] >= 1)
                    v->phase[k] -= 1;
            }
            float env = v->env;
            float overtone = v->bright * (dest == 1 ? 1 + .7f * m : 1);
            if (v->onset < 1) {
                v->onset += v->attack;
                if (v->onset > 1)
                    v->onset = 1;
            }
            float x = v->amp * env * v->onset *
                      (v->gain * wave(v->phase[0]) +
                       env * (overtone * (.72f * wave(v->phase[1]) + .28f * wave(v->phase[2])) +
                              env * v->noise * noise));
            v->env *= v->decay;
            float width = project.fx[3] * .0045f, pan = (s ? width : -width) + (dest == 3 ? .3f * m : 0);
            float bal = project.balance * .01f;
            x *= (s ? bal : 1 - bal) * 2 * (dest == 2 ? 1 + .6f * m : 1);
            l += x * (.65f - pan);
            r += x * (.65f + pan);
        }
        unsigned j = delay_at++;
        float short_l = delay_line[(j - 997) & 16383] * (1.f / 32768),
              short_r = delay_line[(j - 2339) & 16383] * (1.f / 32768);
        float echo = delay_line[(j - 11377) & 16383] * (1.f / 32768);
        delay_line[j & 16383] = (int16_t)(32767 * limit(.55f * (l + r) + echo * project.fx[2] * .008f +
                                                        (short_l + short_r) * project.fx[0] * .002f));
        out[f * 2] +=
            (int32_t)(30000 * limit(l + short_l * project.fx[0] * .007f + echo * project.fx[1] * .008f));
        out[f * 2 + 1] +=
            (int32_t)(30000 * limit(r + short_r * project.fx[0] * .007f + echo * project.fx[1] * .008f));
    }
    View v = {.playing = playing, .take = take_state, .tick = transport_tick % TICKS};
    for (int s = 0; s < 2; s++) {
        Pendulum *p = &pendulum[s];
        v.phase[s] = (p->elapsed >= p->period) ? 0 : (p->elapsed << 10) / p->period;
        v.direction[s] = p->direction;
        v.hit[s] = project.isolate == 2 - s ? 0 : hit_age[s];
        v.velocity[s] = hit_velocity[s];
        hit_age[s] = hit_age[s] > frames ? hit_age[s] - frames : 0;
    }
    view = v;
}
#define PAPER HB_RGB(239, 231, 207)
#define RULE HB_RGB(186, 174, 144)
#define INK HB_RGB(42, 43, 33)
#define RED HB_RGB(150, 73, 53)
static uint16_t image[240 * 240];
static int shown_focus(void) { return project.focus == 1; }
static int wrap(int n, int delta, int total) { return (n + delta % total + total) % total; }
static uint8_t adjust(int n, int delta, int low, int high)
{
    if (delta > high - n)
        return high;
    if (delta < low - n)
        return low;
    return n + delta;
}
static void number(char *out, unsigned n)
{
    if (n >= 100)
        *out++ = '0' + n / 100;
    if (n >= 10)
        *out++ = '0' + n / 10 % 10;
    *out++ = '0' + n % 10;
    *out = 0;
}
static void announce(const char *label, const char *detail)
{
    notice_name = label;
    notice_detail = detail;
    notice_until = host->ms() + 1500;
}
static void indexed(const char *label, int i)
{
    notice_value[0] = '0' + (i + 1) / 10;
    notice_value[1] = '0' + (i + 1) % 10;
    notice_value[2] = '/';
    notice_value[3] = '2';
    notice_value[4] = '0';
    notice_value[5] = 0;
    announce(label, notice_value);
}
static const char *const focus_name[] = {"A", "B", "BOTH"};
static const char *const grid_name[] = {"OFF", "1/16", "1/8", "1/4"};
static const char *const shape_name[] = {"SINE", "TRIANGLE", "SQUARE", "SAMPLE HOLD"};
static const char *const destination[] = {"PITCH", "TONE", "LEVEL", "PAN"};
static const char *const scale_name[] = {"CHROMATIC", "C MAJOR", "C MINOR", "C PENTATONIC", "C DORIAN"};
static const char *const arp_name[] = {"UP", "DOWN", "BOUNCE", "KEY ORDER"};
static const char *const labels[][4] = {{"TEMPO", "PHASE", "BALANCE", "STRIKE"},
                                        {"ATTACK", "DECAY", "DAMPING", "RELEASE"},
                                        {"RATE", "DEPTH", "SHAPE", "DEST"},
                                        {"ROOM", "DELAY", "FEEDBACK", "WIDTH"},
                                        {"GRID", "SWING", "A LOOP", "B LOOP"}};
static void set_preset(int n)
{
    const Preset *p = &presets[n];
    project.preset = n;
    project.ratio = p->ratio;
    project.part[0].material = p->a;
    project.part[1].material = p->b;
    project.bpm = p->bpm;
    project.phase = p->phase;
    project.fx[0] = p->room;
    project.fx[1] = p->echo;
    indexed(p->name, n);
}
static void ratio_name(char *text)
{
    int a = ratios[project.ratio][0], b = ratios[project.ratio][1];
    number(text, a);
    text += a >= 10 ? 2 : 1;
    *text++ = ':';
    number(text, b);
}
static void knob(int k, int delta)
{
    int part = shown_focus();
    uint8_t *main[] = {&project.bpm, &project.phase, &project.balance, &project.strike};
    uint8_t *value = page == MAIN  ? main[k]
                     : page == ENV ? &project.part[part].env[k]
                     : page == LFO ? &project.part[part].lfo[k]
                     : page == FX  ? &project.fx[k]
                                   : &project.seq[k];
    int discrete = (page == SEQ && k == 0) || (page == LFO && k >= 2);
    *value = discrete
                 ? wrap(*value, delta, 4)
                 : adjust(*value, delta, page == MAIN && k == 0 ? 36 : 0, page == MAIN && k == 0 ? 180 : 100);
    if (project.focus == 2) {
        if (page == ENV)
            project.part[1].env[k] = *value;
        if (page == LFO)
            project.part[1].lfo[k] = *value;
    }
    const char *detail = notice_value;
    if (discrete)
        detail = page == SEQ ? grid_name[*value] : k == 2 ? shape_name[*value] : destination[*value];
    else
        number(notice_value, *value);
    announce(labels[page][k], detail);
}
static void encoder(int id, int delta)
{
    if (id == HB_ENC_SELECT) {
        if (buttons[HB_BTN_ARP]) {
            used[HB_BTN_ARP] = 1;
            project.arp_style = wrap(project.arp_style, delta, 4);
            announce("ARP", arp_name[project.arp_style]);
        } else {
            project.ratio = wrap(project.ratio, delta, 20);
            ratio_name(notice_value);
            unsigned k = 0;
            while (notice_value[k])
                k++;
            notice_value[k++] = ' ';
            notice_value[k++] = '0' + (project.ratio + 1) / 10;
            notice_value[k++] = '0' + (project.ratio + 1) % 10;
            notice_value[k++] = '/';
            notice_value[k++] = '2';
            notice_value[k++] = '0';
            notice_value[k] = 0;
            announce("RATIO", notice_value);
        }
    } else if (id == HB_ENC_ALGORITHM) {
        int n = wrap(project.part[shown_focus()].material, delta, 20);
        for (int s = 0; s < 2; s++)
            if (project.focus == 2 || project.focus == s)
                project.part[s].material = n;
        indexed(materials[n].name, n);
    } else if (id == HB_ENC_PRESETS)
        set_preset(wrap(project.preset, delta, 20));
    else if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4)
        knob(id - HB_ENC_KNOB1, delta);
}
static int mask(void) { return project.focus == 2 ? 3 : 1 << project.focus; }
static void button_down(int id)
{
    buttons[id] = 1;
    used[id] = 0;
    if (id == HB_BTN_PLAY) {
        if (buttons[HB_BTN_HOME]) {
            used[HB_BTN_HOME] = 1;
            post((Event){.kind = EV_ALIGN});
            announce("PHASE", "ALIGNED");
        } else
            post((Event){.kind = EV_PLAY, .note = 2});
    } else if (id == HB_BTN_REC) {
        if (buttons[HB_BTN_SEQ]) {
            used[HB_BTN_SEQ] = 1;
            post((Event){.kind = EV_CLEAR, .note = mask()});
            announce("LOOP CLEARED", focus_name[project.focus]);
        } else {
            post((Event){.kind = EV_REC, .note = mask()});
            announce(view.take ? "TAKE CANCELED" : "REC ARMED", focus_name[project.focus]);
        }
    } else if (id == HB_BTN_SAVE)
        post((Event){.kind = EV_SAVE});
    else if (id == HB_BTN_GLO) {
        project.isolate = wrap(project.isolate, 1, 3);
        announce("LISTEN", project.isolate ? focus_name[project.isolate - 1] : "BOTH");
    } else if (id == HB_BTN_SEL) {
        project.scale = wrap(project.scale, 1, 5);
        announce("SCALE", scale_name[project.scale]);
    } else if (id == HB_BTN_EDIT) {
        project.focus = wrap(project.focus, 1, 3);
        announce("EDIT", focus_name[project.focus]);
    } else if (id <= HB_BTN_OCT_UP) {
        static const char *const octave[] = {"-2", "-1", "0", "+1", "+2"};
        project.octave = adjust(project.octave, id == HB_BTN_OCT_UP ? 1 : -1, 0, 4);
        hb_key0(host, 53 + 12 * (project.octave - 2));
        announce("OCTAVE", octave[project.octave]);
    }
}
static void button_up(int id)
{
    buttons[id] = 0;
    if (used[id])
        return;
    if (id == HB_BTN_HOME) {
        page = MAIN;
        notice_until = 0;
    } else if (id == HB_BTN_ARP) {
        project.arp ^= 1;
        announce("ARP", project.arp ? arp_name[project.arp_style] : "OFF");
    } else {
        int next = id == HB_BTN_ENV   ? ENV
                   : id == HB_BTN_LFO ? LFO
                   : id == HB_BTN_FX  ? FX
                   : id == HB_BTN_SEQ ? SEQ
                                      : 0;
        if (next) {
            page = page == next ? MAIN : next;
            notice_until = 0;
        }
    }
}
static int scaled(int n)
{
    static const uint8_t map[][12] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11},
                                      {0, 0, 2, 2, 4, 5, 5, 7, 7, 9, 9, 11},
                                      {0, 0, 2, 3, 3, 5, 5, 7, 8, 8, 10, 10},
                                      {0, 0, 2, 2, 4, 4, 4, 7, 7, 9, 9, 9},
                                      {0, 0, 2, 3, 3, 5, 5, 7, 7, 9, 10, 10}};
    return n - n % 12 + map[project.scale][n % 12];
}
static void ui(uint32_t event, int32_t arg)
{
    unsigned id = HB_EV_ID(event);
    switch (HB_EV_KIND(event)) {
    case HB_EV_ENC:
        if (arg)
            encoder(id, arg);
        break;
    case HB_EV_BTN_DOWN:
        if (id < 14)
            button_down(id);
        break;
    case HB_EV_BTN_UP:
        if (id < 14)
            button_up(id);
        break;
    case HB_EV_KEY_DOWN:
        if (id >= 27 || key_notes[id] != 255)
            break;
        key_side[id] = id >= 13;
        key_notes[id] = scaled(53 + 12 * (project.octave - 2) + id);
        post((Event){EV_NOTE, key_side[id], key_notes[id], arg >= 1 && arg <= 127 ? arg : 102});
        break;
    case HB_EV_KEY_UP:
        if (id < 27 && key_notes[id] != 255) {
            post((Event){EV_RELEASE, key_side[id], key_notes[id], 0});
            key_notes[id] = 255;
        }
        break;
    }
}
static uint8_t midi_map[2][128];
static void note(uint32_t channel, uint32_t pitch, uint32_t velocity)
{
    if (pitch >= 128)
        return;
    int side = (channel & 15) == 1 || pitch >= 66;
    if ((channel & 15) == 1)
        side = 1;
    int mapped = velocity ? scaled(pitch) : midi_map[side][pitch];
    if (velocity)
        midi_map[side][pitch] = mapped;
    post((Event){velocity ? EV_NOTE : EV_RELEASE, side, mapped, velocity & 127});
}
static void midi(uint32_t st, uint32_t a, uint32_t b)
{
    if ((st & 240) == 144 || (st & 240) == 128)
        note(st & 15, a, (st & 240) == 144 ? b : 0);
    else if ((st & 240) == 192 && a < 20)
        set_preset(a);
    else if ((st & 240) == 176 && (a == 123 || a == 120)) {
        post((Event){EV_RELEASE, 0, 255, 0});
        post((Event){EV_RELEASE, 1, 255, 0});
    } else if (st == 250)
        post((Event){.kind = EV_ALIGN});
    else if (st == 251 || st == 252)
        post((Event){.kind = EV_PLAY, .note = st == 251});
}
static void pixel(int x, int y, uint16_t c)
{
    if ((unsigned)x < 240 && (unsigned)y < 240)
        image[y * 240 + x] = __builtin_bswap16(c);
}
static void rectangle(int x, int y, int w, int h, uint16_t c)
{
    for (int j = 0; j < h; j++)
        for (int i = 0; i < w; i++)
            pixel(x + i, y + j, c);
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

static void ink_text(int x, int y, int width, int size, const char *label, uint16_t color, int align)
{
    int len = 0;
    while (label[len] && (len + 1) * 6 * size <= width)
        len++;
    if (align == 1)
        x += (width - len * 6 * size) / 2;
    if (align == 2)
        x += width - len * 6 * size;
    for (int k = 0; k < len; k++, x += size * 6) {
        char ch = label[k];
        int i = ch >= '0' && ch <= '9'   ? ch - '0'
                : ch >= 'A' && ch <= 'Z' ? ch - 'A' + 12
                : ch == ':'              ? 10
                : ch == '-'              ? 11
                                         : 39;
        for (int col = 0; col < 5; col++)
            for (int row = 0; row < 7; row++) {
                int set = (font[i][col] >> row) & 1;
                if (ch == '/')
                    set = col == (6 - row) * 4 / 6;
                if (ch == '+')
                    set = (col == 2 && row >= 1 && row <= 5) || (row == 3);
                if (set)
                    rectangle(x + col * size, y + row * size, size, size, color);
            }
    }
}
#include "fusion-art.h"

static void draw(uint32_t full)
{
    uint32_t now = host->ms();
    if (save_ready) {
        __asm__ volatile("" ::: "memory");
        int ok = HB_HOST_HAS(host, bank_save) && host->bank_save &&
                 host->bank_save(&snapshot, sizeof snapshot) == 0;
        save_ready = 0;
        announce("PROJECT", ok ? "SAVED" : "SAVE ERROR");
    }
    if (!full && now - last_frame < 44)
        return;
    last_frame = now;
    View d = view;
    static const uint16_t paper[] = {HB_RGB(246, 237, 214), HB_RGB(243, 234, 211), PAPER,
                                     HB_RGB(236, 228, 203)};
    for (int y = 0; y < 240; y++) {
        uint16_t shade = __builtin_bswap16(paper[y / 60]);
        for (int x = 0; x < 240; x++)
            image[y * 240 + x] = shade;
    }
    rectangle(8, 8, 224, 1, RULE);
    rectangle(8, 231, 224, 1, RULE);
    rectangle(8, 8, 1, 224, RULE);
    rectangle(231, 8, 1, 224, RULE);
    ink_text(14, 22, 212, 1, "P E N D U L U M", INK, 1);
    rectangle(24, 41, 192, 1, RULE);
    rectangle(24, 193, 192, 1, RULE);
    draw_fusion(d);

    if ((int32_t)(notice_until - now) > 0) {
        ink_text(14, 198, 212, 1, notice_name, INK, 0);
        ink_text(124, 213, 101, 1, notice_detail, RED, 2);
        if (page == ENV || page == LFO || notice_name == materials[project.part[shown_focus()].material].name)
            ink_text(14, 213, 105, 1, focus_name[project.focus], RED, 0);
    } else if (page) {
        for (int i = 0; i < 4; i++)
            ink_text(10 + i * 55, 202, 55, 1, labels[page][i], INK, 1);
        if (page == ENV || page == LFO)
            ink_text(12, 216, 216, 1, focus_name[project.focus], RED, 1);
    } else {
        char ratio[8];
        ratio_name(ratio);
        ink_text(18, d.take ? 210 : 203, 204, d.take ? 1 : 2,
                 d.take == TAKE_ARMED       ? "REC ARMED"
                 : d.take == TAKE_RECORDING ? (d.tick < 96 ? "REC 1 / 2" : "REC 2 / 2")
                                            : ratio,
                 d.take ? RED : INK, 1);
    }
    if (d.take == TAKE_RECORDING) {
        for (int i = 0; i < 8; i++)
            rectangle(89 + i * 8, 225, 5, 1, i <= d.tick / 24 ? RED : RULE);
    }
    for (int y = 0; y < 240; y += 12)
        host->blit(0, y, 240, 12, image + y * 240);
    for (int i = 0; i < 14; i++) {
        int on = buttons[i] || (i == HB_BTN_PLAY && d.playing) || (i == HB_BTN_REC && d.take) ||
                 (i == HB_BTN_ARP && project.arp) || (i == HB_BTN_GLO && project.isolate) ||
                 (i == HB_BTN_ENV && page == ENV) || (i == HB_BTN_LFO && page == LFO) ||
                 (i == HB_BTN_FX && page == FX) || (i == HB_BTN_SEQ && page == SEQ);
        host->led(i, on ? 1 : 2);
    }
    for (int i = 0; i < 27; i++)
        host->led(HB_LED_KEY(i), key_notes[i] != 255 ? 1 : 0);
}
static int valid(void)
{
    if (project.magic != MAGIC || project.ratio >= 20 || project.preset >= 20 || project.bpm < 36 ||
        project.bpm > 180 || project.focus > 2 || project.isolate > 2 || project.scale > 4 ||
        project.octave > 4 || project.arp_style > 3 || project.arp > 1 || project.seq[0] > 3 ||
        project.phase > 100 || project.balance > 100 || project.strike > 100)
        return 0;
    for (int j = 0; j < 4; j++)
        if (project.fx[j] > 100 || project.seq[j] > 100)
            return 0;
    for (int s = 0; s < 2; s++) {
        Part *p = &project.part[s];
        if (p->material >= 20 || p->lfo[2] > 3 || p->lfo[3] > 3 || project.loops[s].count > CAPACITY)
            return 0;
        for (int j = 0; j < 4; j++)
            if (p->env[j] > 100 || p->lfo[j] > 100)
                return 0;
        for (int j = 0; j < project.loops[s].count; j++) {
            Change c = project.loops[s].changes[j];
            if (c.note >= 128 || c.tick >= TICKS || !c.velocity || c.velocity >= 128)
                return 0;
        }
    }
    return 1;
}
static int init(const hb_host_t *h)
{
    host = h;
    project = initial;
    if (HB_HOST_HAS(h, bank_load) && h->bank_load &&
        (h->bank_load(&project, sizeof project) != 0 || !valid()))
        project = initial;
    align();
    for (unsigned i = 0; i < FIELD_TABLE_SIZE; ++i)
        reciprocal[i] = FIELD_LEVEL / (i * 8 + 4);
    for (int i = 0; i < 27; i++)
        key_notes[i] = 255;
    hb_key0(host, 53 + 12 * (project.octave - 2));
    return 0;
}
HB_DESC = {.abi = HB_ABI,
           .name = "PENDOLO",
           .flags = HB_F_SCREEN | HB_F_PANEL,
           .init = init,
           .render = render,
           .draw = draw,
           .ui = ui,
           .midi = midi,
           .note = note};
