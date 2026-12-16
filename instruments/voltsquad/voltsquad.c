/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include "hb_module.h"
#include "project.h"
#include "audio.h"
#include "band.h"
#include "scene.h"

enum { MAIN, EDIT, FX, ENV, LFO, SEQ, ARP };
static const hb_host_t *host;
static uint8_t page, keys[27], held[14], used[14], refresh;
static uint32_t last_frame, status_until, confirm_until;
static const char *status, *detail;
static char amount[4], index_text[4];
static const char *const voices[] = {"POWER GUITAR", "LEAD GUITAR", "PALM MUTE",     "CLEAN GUITAR",
                                     "PICK BASS",    "SLAP BASS",   "SYNTH BASS",    "FRETLESS",
                                     "FULL KIT",     "DOUBLE KICK", "TOMS",          "ELECTRONIC KIT",
                                     "KEYTAR LEAD",  "ARENA ORGAN", "POWER PAD",     "SYNTH BRASS",
                                     "TENOR SAX",    "ALTO SAX",    "ELECTRIC WIND", "BATTLE BRASS"};
static const char *const algorithms[] = {"SUBTRACTIVE",    "PWM",
                                         "HARD SYNC",      "WAVEFOLD",
                                         "FM CLASSIC",     "FM FEEDBACK",
                                         "FM PARALLEL",    "FM STACK",
                                         "PLUCKED STRING", "KARPLUS STRONG",
                                         "REED MODEL",     "MODAL RESONANCE",
                                         "WAVETABLE",      "PHASE DISTORTION",
                                         "ADDITIVE",       "RING MOD",
                                         "NOISE EXCITER",  "SAMPLE ATTACK",
                                         "BIT CRUSHER",    "SYNTH PCM"};
static const char *const layouts[] = {"POWER STACK",  "UNISON RUSH",  "WALL OF SOUND",  "HERO HARMONY",
                                      "FINAL STRIKE", "FIVE FORCES",  "RHYTHM SECTION", "GUITAR HERO",
                                      "BRASS ATTACK", "TWIN LEADS",   "POWER MARCH",    "METAL GALLOP",
                                      "FUNK REACTOR", "TURBO ARP",    "HALF TIME",      "CALL AND RESPONSE",
                                      "ECHO SQUAD",   "MIRROR FORCE", "RELAY RACE",     "ULTIMATE FUSION"};
static const char *const family[] = {"STACK", "SPLIT", "PULSE", "RESPONSE"};
static const char *const patches[] = {
    "MIGHTY VOLTAGE", "SATURDAY MORNING", "TEENAGE HEROES", "POWER UP",        "ANGEL DISTRICT",
    "SCHOOLS OUT",    "SKATE PARK",       "JUICE BAR",      "MONSTER ATTACK",  "DOUBLE TROUBLE",
    "FINAL BOSS",     "CRITICAL HIT",     "CYBER COMMAND",  "DIGITAL THUNDER", "ARCADE WARRIORS",
    "NEON ARMOR",     "FALLEN HERO",      "LAST CHANCE",    "VICTORY PARADE",  "ULTIMATE FUSION"};
typedef struct {
    uint8_t tempo, groove;
    const char *parts;
    uint8_t engines[5], effects[4];
} Patch;
static const Patch presets[] = {{150, 0, "00000", {9, 8, 11, 0, 10}, {23, 9, 12, 16}},
                                {138, 0, "10033", {8, 0, 17, 14, 4}, {30, 14, 26, 10}},
                                {145, 1, "00010", {9, 0, 17, 1, 10}, {18, 16, 5, 21}},
                                {160, 1, "21033", {5, 8, 11, 2, 7}, {21, 7, 9, 28}},
                                {110, 2, "31011", {8, 6, 11, 14, 10}, {16, 15, 37, 8}},
                                {125, 0, "00010", {8, 9, 17, 0, 10}, {12, 8, 11, 38}},
                                {165, 1, "20100", {9, 8, 19, 12, 10}, {10, 7, 8, 30}},
                                {105, 2, "31031", {14, 8, 17, 4, 11}, {15, 9, 25, 9}},
                                {155, 0, "22023", {5, 2, 11, 6, 7}, {28, 4, 6, 40}},
                                {180, 1, "21100", {9, 6, 17, 2, 10}, {12, 6, 0, 45}},
                                {170, 1, "01223", {5, 9, 11, 14, 7}, {44, 10, 26, 32}},
                                {140, 2, "22302", {15, 5, 18, 3, 7}, {20, 26, 8, 44}},
                                {128, 0, "12332", {4, 12, 17, 6, 13}, {28, 24, 17, 11}},
                                {132, 1, "22302", {5, 7, 11, 4, 2}, {21, 22, 12, 24}},
                                {145, 1, "10302", {1, 0, 18, 12, 13}, {17, 15, 20, 20}},
                                {118, 2, "32322", {12, 1, 19, 12, 4}, {38, 29, 44, 7}},
                                {82, 2, "33020", {8, 9, 17, 14, 10}, {55, 31, 20, 4}},
                                {96, 2, "13220", {9, 8, 11, 0, 10}, {48, 24, 26, 9}},
                                {135, 0, "00033", {9, 8, 17, 14, 11}, {32, 16, 20, 15}},
                                {160, 1, "11123", {5, 9, 11, 12, 7}, {38, 20, 32, 31}}};
static const char *const labels[][4] = {
    {"TONE", "DRIVE", "TEMPO", "GROOVE"},  {"LEVEL", "PAN", "CHAR", "EXPR"},
    {"REVERB", "DELAY", "CHORUS", "DIST"}, {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"},
    {"RATE", "DEPTH", "SHAPE", "DEST"},    {"LEVEL", "SWING", "GRID", "BACKING"},
    {"RATE", "GATE", "OCTAVES", "ACCENT"}};
static const char *const character[] = {"PICKUP", "PLUCK", "TUNING", "OSC MIX", "BREATH"},
                         *const expression[] = {"MUTE", "SLIDE", "DYNAMICS", "RESONANCE", "GROWL"};
static const char *const groove_names[] = {"DRIVE", "CHASE", "FINALE"},
                         *const scales[] = {"CHROMATIC", "E MINOR", "E MAJOR", "E DORIAN", "E PENTATONIC"},
                         *const arps[] = {"UP", "DOWN", "BOUNCE", "RANDOM"},
                         *const effects[] = {"STUDIO", "STADIUM", "TAPE", "CAVERN"};
static int wrap(int k, int d, int n) { return (k + d % n + n) % n; }
static int selection(void) { return project.selected * 4 + project.variant[project.selected]; }
static void message(const char *s, const char *value)
{
    status = s;
    detail = value;
    status_until = host->ms() + 1450;
    refresh = 1;
}

static uint8_t bounded(uint8_t value, int32_t delta, uint8_t lo, uint8_t hi)
{
    if (delta < (int32_t)lo - value)
        return lo;
    if (delta > (int32_t)hi - value)
        return hi;
    return (uint8_t)(value + delta);
}

static void numeric(char out[4], uint8_t value)
{
    uint8_t n = 0;
    if (value >= 100)
        out[n++] = (char)('0' + value / 100u);
    if (value >= 10)
        out[n++] = (char)('0' + value / 10u % 10u);
    out[n++] = (char)('0' + value % 10u);
    out[n] = 0;
}

static void position(int n, const char *label)
{
    index_text[0] = '0' + (n + 1) / 10;
    index_text[1] = '0' + (n + 1) % 10;
    index_text[2] = 0;
    message(label, index_text);
}
static uint8_t *knob(int k)
{
    int p = project.selected;
    uint8_t *values[][4] = {
        {project.tone + p, project.drive + p, &project.tempo, &project.groove},
        {project.level + p, project.pan + p, project.character + p, project.expression + p},
        {project.fx, project.fx + 1, project.fx + 2, project.fx + 3},
        {project.env[p], project.env[p] + 1, project.env[p] + 2, project.env[p] + 3},
        {project.lfo[p], project.lfo[p] + 1, project.lfo[p] + 2, project.lfo[p] + 3},
        {project.level + p, &project.swing, &project.grid, &project.backing},
        {project.arp, project.arp + 1, project.arp + 2, project.arp + 3}};
    return values[page][k];
}
static const char *label(int i)
{
    return page == EDIT && i > 1 ? (i == 2 ? character[project.selected] : expression[project.selected])
                                 : labels[page][i];
}
static const char *value(int k, char *buf)
{
    static const char *const waves[] = {"SINE", "SAW", "SQUARE", "TRI"},
                             *const dest[] = {"PITCH", "LEVEL", "TONE", "PAN"},
                             *const rates[] = {"1/16", "1/8", "1/4", "1/2"};
    int n = *knob(k);
    if (page == MAIN && k == 3)
        return groove_names[n];
    if (page == SEQ && k == 2)
        return rates[n];
    if (page == LFO && k > 1)
        return k == 2 ? waves[n] : dest[n];
    if (page == ARP && k == 0)
        return rates[n];
    numeric(buf, n + (page == ARP && k == 2));
    return buf;
}
static void encoder(int id, int delta)
{
    int p = project.selected;
    if (id >= 2 && id <= 5) {
        int k = id - 2;
        uint8_t *v = knob(k);
        int n = (page == SEQ && k == 2) || (page == MAIN && k == 3)             ? 3
                : (page == LFO && k > 1) || (page == ARP && (k == 0 || k == 2)) ? 4
                                                                                : 0;
        *v = n                        ? wrap(*v, delta, n)
             : page == MAIN && k == 2 ? bounded(*v, delta, 65, 190)
                                      : bounded(*v, delta, 0, 100);
        if (page == SEQ && k == 3 && !*v)
            post(REVOICE, 0, 0);
        message(label(k), value(k, amount));
        return;
    }
    if (id == HB_ENC_PRESETS) {
        int n = project.preset = wrap(project.preset, delta, 20);
        const Patch *s = presets + n;
        project.groove = s->groove;
        project.tempo = s->tempo;
        for (int i = 0; i < 5; i++) {
            project.variant[i] = s->parts[i] - '0';
            project.engine[i] = s->engines[i];
        }
        for (int i = 0; i < 4; i++)
            project.fx[i] = s->effects[i];
        position(n, patches[n]);
        return;
    }
    if (id == HB_ENC_ALGORITHM) {
        int n = project.engine[p] = wrap(project.engine[p], delta, 20);
        position(n, algorithms[n]);
        return;
    }
    if (id != 0)
        return;
    if (held[6] || held[11]) {
        used[6] = used[11] = 1;
        project.selected = wrap(p, delta, 5);
        if (held[11])
            page = SEQ;
        message("FOCUS", heroes[project.selected].name);
    } else if (held[13]) {
        used[13] = 1;
        project.overdub ^= 1;
        message("RECORD", project.overdub ? "OVERDUB" : "REPLACE");
    } else if (held[10]) {
        used[10] = 1;
        project.arp_type = wrap(project.arp_type, delta, 4);
        message("ARP", arps[project.arp_type]);
    } else if (held[2]) {
        used[2] = 1;
        project.fx_type = wrap(project.fx_type, delta, 4);
        message("FX", effects[project.fx_type]);
    } else if (view.mode == MEGA || held[7]) {
        used[7] = 1;
        int n = project.form = wrap(project.form, delta, 20);
        position(n, layouts[n]);
        post(REVOICE, 0, 0);
    } else {
        int n = wrap(selection(), delta, 20);
        project.selected = n / 4;
        project.variant[n / 4] = n % 4;
        position(n, voices[n]);
    }
    refresh = 1;
}
static void down(int id)
{
    held[id] = 1;
    used[id] = 0;
    refresh = 1;
    if (held[8] && id != 8) {
        used[8] = used[id] = 1;
        if (id == 12)
            post(REWIND, 0, 0);
        if (id == 7)
            post(SHIFT_CUE, 0, 0);
        if (id == 13) {
            uint32_t now = host->ms();
            if ((int32_t)(confirm_until - now) > 0) {
                post(CLEAR_TRACK, 1, 0);
                confirm_until = 0;
                message("ALL LOOPS", "CLEARED");
            } else {
                confirm_until = now + 3500;
                message("CLEAR ALL", "REC AGAIN");
            }
        }
        if (id == 11) {
            project.auto_band ^= 1;
            post(REVOICE, 0, 0);
            message("BACKING", project.auto_band ? "AUTO" : "MANUAL");
        }
        if (id == 2) {
            project.boost ^= 1;
            message("HARMONICS", project.boost ? "ON" : "OFF");
        }
        return;
    }
    if (held[11] && (id == 12 || id == 13)) {
        used[id] = used[11] = 1;
        if (id == 13) {
            post(CLEAR_TRACK, 0, 0);
            message("CLEARED", heroes[project.selected].name);
        } else {
            int b = 1 << project.selected;
            project.muted ^= b;
            message(heroes[project.selected].name, project.muted & b ? "MUTE" : "ON");
        }
        return;
    }
    if (id == 12)
        post(TRANSPORT, 2, 0);
    if (id == 9)
        save_request = 1;
    if (id < 2) {
        project.octave = bounded(project.octave, id ? 1 : -1, 0, 4);
        message("OCTAVE", ((const char *[]){"-2", "-1", "0", "+1", "+2"})[project.octave]);
    }
    if (id == 3) {
        project.scale = wrap(project.scale, 1, 5);
        message("SCALE", scales[project.scale]);
        post(REVOICE, 0, 0);
    }
}
static void up(int id)
{
    if (!held[id])
        return;
    held[id] = 0;
    refresh = 1;
    if (used[id])
        return;
    int next = id == 2 ? FX : id == 4 ? ENV : id == 5 ? LFO : id == 6 ? EDIT : id == 11 ? SEQ : -1;
    if (next >= 0) {
        page = page == next ? MAIN : next;
        status = 0;
    }
    if (id == 8) {
        page = MAIN;
        status = 0;
    }
    if (id == 13) {
        post(RECORD, 0, 0);
        status = 0;
        page = MAIN;
    }
    if (id == 7) {
        post(UNITE, 0, 0);
        status = 0;
        page = MAIN;
    }
    if (id == 10) {
        project.arp_on ^= 1;
        page = project.arp_on ? ARP : MAIN;
        post(REVOICE, 0, 0);
        message("ARP", project.arp_on ? arps[project.arp_type] : "OFF");
    }
}
static void draw_panel(Display d)
{
    int z = d.mode == MEGA, part = project.selected;
    int n = z ? project.form : selection();
    uint16_t color = heroes[part].edge;
    char num[4];
    num[0] = '0' + (n + 1) / 10;
    num[1] = '0' + (n + 1) % 10;
    num[2] = 0;
    host->fill(0, 0, 240, 20, INK);
    host->fill(0, 18, 240, 2, color);
    host->text(3, 1, 24, 0, num, color, 1);
    host->text(30, 1, 142, 0, z ? (d.ultimate ? "OVERDRIVE" : layouts[n]) : voices[n], LIGHT, 0);
    host->text(172, 1, 66, 0,
               d.queued                  ? "NEXT"
               : d.mode == ASSEMBLING    ? "FUSE"
               : d.mode == DISASSEMBLING ? "RETURN"
               : z                       ? family[n / 5]
                                         : heroes[part].name,
               color, 2);
    host->fill(0, 208, 240, 32, INK);
    for (int i = 0; i < 5; i++) {
        const Hero *hero = &heroes[i];
        int x = i * 48 + 4;
        host->fill(x, 208, 40, 2, hero->dark);
        if (energy[i])
            host->fill(x, 208, 2 * energy[i], 2, hero->color);
        if (d.activity & (1 << i))
            host->fill(x, 210, 2 * d.performance.pulse[i], 1, hero->edge);
        if ((project.muted >> i) & 1)
            host->fill(x, 208, 40, 2, SILVER);
        if (d.loops & (1 << i))
            host->fill(x, 211, 4, 3, hero->edge);
    }
    if (status) {
        host->text(4, 216, 150, 0, status, LIGHT, 0);
        host->text(154, 216, 82, 0, detail, color, 2);
    } else if (page) {
        for (int i = 0; i < 4; i++) {
            char v[4];
            host->text(i * 60, 211, 60, 0, label(i), color, 1);
            host->text(i * 60, 224, 60, 0, value(i, v), LIGHT, 1);
        }
        return;
    } else {
        const char *info = d.record == REC_ARMED  ? "REC ARMED"
                           : d.record == REC_FULL ? "FULL"
                           : d.record             ? d.record_bar ? "REC 2/2" : "REC 1/2"
                           : z                    ? (d.ultimate ? "ULTIMATE" : "SYMPHOTRON")
                           : project.auto_band    ? "AUTO"
                                                  : "MANUAL";
        host->text(4, 215, 82, 0, info, d.record ? R : LIGHT, 0);
        numeric(num, project.tempo);
        host->text(88, 215, 38, 0, num, LIGHT, 1);
        host->text(128, 215, 38, 0, "BPM", SILVER, 0);
        numeric(num, d.energy);
        host->text(166, 215, 35, 0, "NRG", G, 0);
        host->text(201, 215, 35, 0, num, G, 2);
    }
    for (int i = 0; i < 16; i++)
        host->fill(4 + i * 14, 235, 12, 3, d.running && i == d.step % 16 ? W : i % 4 ? D : color);
}
static void draw(uint32_t full)
{
    uint32_t now = host->ms();
    if (save_ready) {
        __asm__ volatile("" ::: "memory");
        int ok = HB_HOST_HAS(host, bank_save) && !host->bank_save(&flash_copy, sizeof flash_copy);
        save_ready = 0;
        message("PROJECT", ok ? "SAVED" : "SAVE ERROR");
    }
    if (!full && !refresh && now - last_frame < 43)
        return;
    if (status && (int32_t)(now - status_until) >= 0)
        status = 0;
    Display d = view;
    draw_scene(host, d, now);
    draw_panel(d);
    for (int i = 0; i < 14; i++)
        host->led(i, held[i] || (i == 7 && (d.queued || d.mode)) || (i == 12 && d.running) ||
                             (i == 13 && d.record) || (i == 10 && project.arp_on) || (i == 2 && page == FX) ||
                             (i == 4 && page == ENV) || (i == 5 && page == LFO) || (i == 6 && page == EDIT) ||
                             (i == 11 && page == SEQ)
                         ? 1
                         : 2);
    for (int i = 0; i < 27; i++)
        host->led(HB_LED_KEY(i), keys[i] == NO_KEY ? 0 : 2);
    hb_key0(host, 29 + project.octave * 12);
    refresh = 0;
    last_frame = now;
}

static void key_play(uint32_t key, uint32_t velocity)
{
    post(velocity ? NOTE_ON : NOTE_OFF, (uint8_t)(key & 127u), (uint8_t)(velocity & 127u));
}

static void panel_key(uint32_t id, uint32_t velocity)
{
    if (id >= 27u)
        return;
    uint32_t key = hb_key_note(host, 29u + 12u * project.octave + id, id, velocity);
    if (velocity) {
        keys[id] = (uint8_t)key;
        if (key != HB_NO_NOTE)
            key_play(key, velocity);
    } else {
        if (keys[id] != NO_KEY)
            key_play(keys[id], 0);
        else if (key != HB_NO_NOTE)
            key_play(key, 0);
        keys[id] = NO_KEY;
    }
}

static void ui(uint32_t event, int32_t arg)
{
    uint32_t id = HB_EV_ID(event);
    switch (HB_EV_KIND(event)) {
    case HB_EV_KEY_DOWN:
        panel_key(id, arg > 0 && arg <= 127 ? (uint32_t)arg : 110u);
        break;
    case HB_EV_KEY_UP:
        panel_key(id, 0);
        break;
    case HB_EV_BTN_DOWN:
        if (id < 14)
            down(id);
        break;
    case HB_EV_BTN_UP:
        if (id < 14)
            up(id);
        break;
    case HB_EV_ENC:
        if (arg)
            encoder(id, arg);
        break;
    }
}

static void midi(uint32_t status_byte, uint32_t a, uint32_t b)
{
    a &= 127u;
    b &= 127u;
    switch (status_byte & 0xF0u) {
    case 0x80:
        key_play(a, 0);
        break;
    case 0x90:
        key_play(a, b);
        break;
    case 0xB0:
        if (a == 7)
            post(VOLUME, (uint8_t)b, 0);
        else if (a == 64)
            post(PEDAL, b >= 64u, 0);
        else if (a == 74) {
            project.tone[project.selected] = (uint8_t)(b * 100u / 127u);
            refresh = 1;
        } else if (a == 120 || a == 123)
            post(PANIC, 0, 0);
        break;
    case 0xC0:
        if (a < PARTS) {
            project.selected = (uint8_t)a;
            refresh = 1;
        }
        break;
    case 0xE0:
        post(BEND, (uint8_t)a, (uint8_t)b);
        break;
    case 0xF0:
        if (status_byte == 0xFAu || status_byte == 0xFBu)
            post(TRANSPORT, 1, 0);
        else if (status_byte == 0xFCu)
            post(TRANSPORT, 0, 0);
        break;
    }
}

static void note(uint32_t channel, uint32_t key, uint32_t velocity) { key_play(key, velocity); }
static void control(uint32_t channel, uint32_t a, uint32_t b) { midi(0xB0u | channel, a, b); }

static int init(const hb_host_t *h)
{
    host = h;
    page = MAIN;
    status = 0;
    confirm_until = 0;
    refresh = 1;
    if (!HB_HOST_HAS(h, bank_load) || h->bank_load(&project, sizeof project) || !valid_project()) {
        project = defaults;
        if (HB_HOST_HAS(h, bank_load) && !h->bank_load(&flash_copy, OLD_SIZE) &&
            flash_copy.magic == LEGACY_MAGIC) {
            for (unsigned i = 4; i < OLD_SIZE; i++)
                ((uint8_t *)&project)[i] = ((uint8_t *)&flash_copy)[i];
            if (!valid_project())
                project = defaults;
        }
    }
    for (uint8_t k = 0; k < 27; ++k)
        keys[k] = NO_KEY;
    uint8_t flags = 0;
    for (uint8_t p = 0; p < PARTS; ++p)
        if (project.loop[p].count)
            flags |= (uint8_t)(1u << p);
    view.loops = flags;
    prepare_scene();
    hb_play_entry(h, key_play);
    return 0;
}

HB_DESC = {
    .abi = HB_ABI,
    .name = "VOLT SQUAD",
    .init = init,
    .note = note,
    .cc = control,
    .render = render,
    .ui = ui,
    .draw = draw,
    .flags = HB_F_SCREEN | HB_F_PANEL | HB_F_ASK,
    .midi = midi,
};
