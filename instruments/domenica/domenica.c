/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include "hb_module.h"
#define SAVE_V1 0x314d4f44u
#define SAVE_V2 0x324d4f44u
#define SAVE_V3 0x334d4f44u
#define MIDI_FIRST_KEY 53u
#define LOOP_TICKS 192u
#define CAPACITY 192
enum { FREE, GUIDED, ARCADE, CONTROL_COUNT };
enum { STADIUM = 1, CHANT = 2, SUPPORT = 4 };
enum { MATCH, LIVE, FLOW, STUDIO };
enum { MAIN, FX, ENV, LFO, SEQ, GAME, KIT };
enum {
    CLASSIC,
    CAPTAIN,
    DOUBLE,
    FIFTH,
    MAJOR,
    MINOR,
    SEVENTH,
    SUSPENDED,
    MARCH,
    SWING,
    GALLOP,
    TERRACE,
    UP,
    DOWN,
    BOUNCE,
    COUNTER,
    STACK,
    SPLIT,
    PULSE,
    RESPONSE
};
typedef struct {
    uint32_t magic;
    uint8_t preset, model, control, force, aim, friction;
    uint8_t crowd, impact, room, tail, switches, reserved;
} Legacy;
typedef struct {
    uint8_t preset, model, control, force, aim, friction, crowd, impact, room, tail, switches;
    uint8_t mode, style, edit, arp, scale, octave, bpm, engine[2], volume[2];
    uint8_t delay, drive, radio, env[4], lfo[4], swing, quantize, loop[2], support;
    uint8_t colors[4], pattern[2], outfit;
} Settings;
typedef struct {
    uint8_t tick, duration, engine, pitch, velocity;
} Hit;
typedef struct {
    uint8_t count;
    Hit hits[CAPACITY];
} Track;
typedef struct {
    uint32_t magic;
    Settings state;
    Track tracks[2];
} Project;
static Project song;
#define settings (song.state)
_Static_assert(sizeof(Project) <= HB_BANK_MAX, "Domenica bank overflow");
static const char *const modes[] = {"MATCH", "LIVE", "FLOW", "STUDIO"};
static const char *const targets[] = {"HOME", "AWAY", "BOTH"};
static const char *const styles[] = {"CLASSIC", "CAPTAIN", "DOUBLE",    "FIFTH", "MAJOR",
                                     "MINOR",   "SEVENTH", "SUSPENDED", "MARCH", "SWING",
                                     "GALLOP",  "TERRACE", "UP",        "DOWN",  "BOUNCE",
                                     "COUNTER", "STACK",   "SPLIT",     "PULSE", "CALL AND RESPONSE"};
static const char *const engines[] = {"TRUMPET",     "TROMBONE",       "TUBA",       "BRASS SECTION",
                                      "HAMMOND",     "ELECTRIC PIANO", "VIBRAPHONE", "TV STRINGS",
                                      "CROWD CHOIR", "STADIUM HORN",   "REFEREE",    "SUPPORTERS",
                                      "BIG DRUM",    "SNARE",          "CLAPS",      "STOMPS",
                                      "PLASTIC",     "FELT",           "GOALPOST",   "LEATHER"};
static const char *const scales[] = {"CHROMATIC", "MAJOR", "MINOR", "PENTATONIC", "DORIAN"};
typedef struct {
    const char *name;
    uint8_t home, away, style, bpm, crowd, room, echo, drive, radio, model;
} Scene;
#include "audio.h"
#include "match.h"
static const Scene presets[] = {{"SUNDAY AFTERNOON", 0, 4, CLASSIC, 118, 48, 29, 6, 9, 12, LEATHER},
                                {"OPENING CREDITS", 3, 7, FIFTH, 128, 40, 47, 19, 12, 29, RADIO},
                                {"FINAL RESULTS", 6, 5, DOWN, 88, 22, 43, 30, 4, 25, RADIO},
                                {"SPORTS REPORT", 1, 4, COUNTER, 126, 37, 18, 6, 21, 80, RADIO},
                                {"ITALIAN SUMMER", 0, 7, MAJOR, 105, 49, 56, 22, 10, 5, LEATHER},
                                {"DERBY DAY", 12, 8, PULSE, 136, 82, 42, 19, 26, 6, LEATHER},
                                {"ULTRAS", 15, 11, TERRACE, 112, 92, 55, 5, 33, 2, LEATHER},
                                {"AWAY FANS", 9, 14, RESPONSE, 122, 75, 64, 23, 17, 15, PLASTIC},
                                {"FULL HOUSE", 13, 8, STACK, 129, 95, 52, 10, 16, 3, LEATHER},
                                {"LAST MINUTE", 12, 3, GALLOP, 158, 88, 32, 14, 30, 15, LEATHER},
                                {"MARCHING BAND", 2, 0, MARCH, 116, 42, 22, 4, 12, 18, PLASTIC},
                                {"HALF TIME", 4, 13, SWING, 96, 39, 23, 11, 12, 40, RADIO},
                                {"VICTORY PARADE", 3, 12, DOUBLE, 124, 70, 42, 22, 15, 6, LEATHER},
                                {"CUP FINAL", 7, 0, SUSPENDED, 98, 63, 59, 18, 8, 0, LEATHER},
                                {"CHAMPIONS", 8, 3, STACK, 108, 76, 71, 16, 20, 7, LEATHER},
                                {"KITCHEN TABLE", 16, 17, SPLIT, 102, 0, 8, 0, 2, 0, PLASTIC},
                                {"PLASTIC LEAGUE", 16, 19, BOUNCE, 130, 16, 15, 12, 10, 10, PLASTIC},
                                {"RAINY SUNDAY", 5, 17, MINOR, 78, 27, 64, 43, 3, 38, RADIO},
                                {"GOLDEN GOAL", 18, 6, UP, 142, 54, 51, 28, 12, 4, LEATHER},
                                {"EMPTY STADIUM", 10, 18, CAPTAIN, 70, 0, 81, 56, 6, 14, LEATHER}};
#define PRESET_COUNT (sizeof presets / sizeof presets[0])
static const hb_host_t *host;
static uint8_t page, redraw, key_down[KEY_COUNT], buttons[14], kit_side, edit_chord;
static uint32_t last_frame, menu_until;
static const char *notice_label, *notice_value;
static uint32_t notice_until;
static char notice_number[4];
static uint8_t bound(uint8_t value, int32_t delta, uint8_t max)
{
    if (delta <= -(int32_t)value)
        return 0;
    if (delta >= (int32_t)max - value)
        return max;
    return (uint8_t)(value + delta);
}

static uint8_t turn(uint8_t value, int32_t delta, uint8_t count)
{
    int32_t next = (value + delta % count) % count;
    return (uint8_t)(next < 0 ? next + count : next);
}

static void number(char buf[4], uint8_t n)
{
    uint8_t i = 0;
    if (n >= 100)
        buf[i++] = (char)('0' + n / 100);
    if (n >= 10)
        buf[i++] = (char)('0' + n / 10 % 10);
    buf[i++] = (char)('0' + n % 10);
    buf[i] = 0;
}

static void digits(char *buf, uint8_t n)
{
    buf[0] = (char)('0' + n / 10u);
    buf[1] = (char)('0' + n % 10u);
}

static void notice(const char *label, const char *value, uint32_t now)
{
    notice_label = label;
    notice_value = value;
    notice_until = now + 1900u;
    redraw = 1;
}

static void number_notice(const char *label, uint8_t value, uint32_t now)
{
    number(notice_number, value);
    notice(label, notice_number, now);
}

#include "performance.h"
#include "pitch.h"
static const char *const pages[] = {"MAIN", "FX", "ENV", "LFO", "SEQ", "GAME", "TEAM KIT"};
static const char *const labels[][4] = {
    {"TEMPO", "HOME VOL", "AWAY VOL", "CROWD"},  {"REVERB", "DELAY", "DRIVE", "RADIO"},
    {"ATTACK", "DECAY", "SUSTAIN", "RELEASE"},   {"RATE", "DEPTH", "SHAPE", "DEST"},
    {"SWING", "QUANTIZE", "HOME LP", "AWAY LP"}, {"POWER", "AIM", "FRICTION", "SUPPORT"},
    {"HOME 1", "HOME 2", "AWAY 1", "AWAY 2"}};
static const char *const shapes[] = {"SINE", "SAW", "SQUARE", "TRIANGLE"};
static const char *const destinations[] = {"PITCH", "VOLUME", "FILTER", "PAN"};
static const char *const grids[] = {"OFF", "32ND", "16TH", "8TH", "QUARTER"};
static uint8_t *knob(int i)
{
    uint8_t *values[][4] = {{&settings.bpm, &settings.volume[0], &settings.volume[1], &settings.crowd},
                            {&settings.room, &settings.delay, &settings.drive, &settings.radio},
                            {settings.env, settings.env + 1, settings.env + 2, settings.env + 3},
                            {settings.lfo, settings.lfo + 1, settings.lfo + 2, settings.lfo + 3},
                            {&settings.swing, &settings.quantize, settings.loop, settings.loop + 1},
                            {&settings.force, &settings.aim, &settings.friction, &settings.support},
                            {settings.colors, settings.colors + 1, settings.colors + 2, settings.colors + 3}};
    return values[page][i];
}
static const char *knob_text(int i, char *buf)
{
    uint8_t v = *knob(i);
    if (page == KIT)
        return colors[v];
    if (page == LFO && i >= 2)
        return i == 2 ? shapes[v] : destinations[v];
    if (page == SEQ && i == 1)
        return grids[v];
    number(buf, v);
    return buf;
}
static void apply_scene(uint8_t n)
{
    const Scene *p = &presets[n];
    settings.preset = n;
    settings.engine[0] = p->home;
    settings.engine[1] = p->away;
    settings.style = p->style;
    settings.bpm = p->bpm;
    settings.crowd = p->crowd;
    settings.room = p->room;
    settings.delay = p->echo;
    settings.drive = p->drive;
    settings.radio = p->radio;
    settings.model = p->model;
    settings.switches = (settings.switches & SUPPORT) | STADIUM | ((p->crowd >= 70) ? CHANT : 0);
    settings.arp = 0;
}
static void select_preset(uint8_t n, uint32_t now)
{
    apply_scene(n);
    notice("PRESET", presets[n].name, now);
}
static void mode_picker(void)
{
    rect(4, 78, 232, 78, INK);
    rect(5, 79, 230, 1, GOLD);
    text(120, 87, 1, "PLAY MODE", CREAM, 1);
    for (int i = 0; i < 4; i++) {
        int x = 36 + i * 56;
        int active = settings.mode == i;
        rect(x - 26, 100, 52, 48, active ? GOLD : PANEL);
        uint16_t color = active ? INK : WHITE;
        if (i == 3) {
            rect(x - 15, 108, 31, 16, INK);
            for (int k = 0; k < 6; k++) {
                rect(x - 14 + 5 * k, 109, 4, 14, WHITE);
                if (k != 2 && k != 5)
                    rect(x - 11 + 5 * k, 109, 3, 8, INK);
            }
        } else {
            if (i == 2)
                for (int j = 0; j < 3; j++)
                    rect(x - 19 + j * 2, 111 + 4 * j, 12, 2, color);
            int cx = x + (i == 2 ? 5 : i == 1 ? -6 : 0);
            oval(cx, 116, 10, 10, INK);
            oval(cx, 116, 8, 8, WHITE);
            oval(cx, 116, 3, 3, INK);
            for (int j = 0; j < 24; j += 6)
                oval(cx + sine_ring[j] * 7 / 100, 116 + sine_ring[(j + 6) % 24] * 7 / 100, 2, 2, INK);
            if (i == 1) {
                oval(x + 11, 120, 4, 3, color);
                rect(x + 13, 105, 2, 15, color);
                rect(x + 15, 106, 4, 3, color);
            }
        }
        text(x, 134, 1, modes[i], color, 1);
    }
}
static void score_line(void)
{
    char score[] = "00-00", clock[] = "00:00", bpm[4];
    digits(score, match.score[0]);
    digits(score + 3, match.score[1]);
    digits(clock, match.clock / 1000);
    digits(clock + 3, match.clock % 1000 * 60 / 1000);
    set_canvas(0, SCENE_TOP);
    rect(0, 0, 240, 33, INK);
    rect(0, 30, 240, 2, TRIM);
    rect(6, 5, 85, 20, PANEL);
    rect(6, 5, 85, 1, TRIM);
    text(48, 9, 2, modes[settings.mode], WHITE, 1);
    if (settings.mode == STUDIO) {
        number(bpm, settings.bpm);
        text(119, 7, 1, bpm, GOLD, 1);
        text(119, 17, 1, "BPM", MUTED, 1);
        text(165, 7, 1, ticks % 192 < 96 ? "BAR 1" : "BAR 2", WHITE, 1);
        for (int k = 0; k < 8; k++)
            rect(146 + k * 5, 18, 4, 5, (ticks / 24) % 8 == (unsigned)k ? GOLD : TRIM);
        for (int i = 0; i < 2; i++)
            text(212, 7 + 10 * i, 1, i ? "AWAY" : "HOME",
                 song.tracks[i].count && settings.loop[i] ? WHITE : TRIM, 1);
    } else {
        for (int i = 0; i < 2; i++) {
            rect(96 + 72 * i, 6, 8, 18, primary(i));
            rect(96 + 72 * i, 18, 8, 6, secondary(i));
        }
        text(136, 9, 2, score, WHITE, 1);
        text(206, 11, 1, clock, CREAM, 1);
    }
    show_canvas(host);
}
static void footer(uint32_t now)
{
    set_canvas(205, 240);
    rect(0, 205, 240, 35, INK);
    int recording = armed || record_mask;
    if (recording) {
        rect(0, 205, 240, 2, PANEL);
        rect(0, 205, armed ? 240 : (ticks - record_start) * 240 / 192, 2, RED);
    }
    if (notice_label && (int32_t)(notice_until - now) > 0) {
        rect(7, 209, 226, 28, PANEL);
        if (page != MAIN && page != KIT)
            text(12, 213, 1, pages[page], MUTED, 0);
        text(page == MAIN || page == KIT ? 120 : 140, 213, 1, notice_label, GOLD, 1);
        text(120, 225, 1, notice_value, WHITE, 1);
    } else if (page != MAIN) {
        for (int i = 0; i < 4; i++) {
            char buf[4];
            rect(i * 60 + 2, 209, 56, 28, PANEL);
            text(i * 60 + 30, 213, 1, labels[page][i], CREAM, 1);
            text(i * 60 + 30, 225, 1, knob_text(i, buf), GOLD, 1);
        }
    } else {
        for (int s = 0; s < 2; s++) {
            int x = 5 + s * 118;
            rect(x, 209, 5, 11, primary(s));
            rect(x, 217, 5, 3, secondary(s));
            text(x + 9, 211, 1, engines[settings.engine[s]], selected(s) ? GOLD : CREAM, 0);
            if (song.tracks[s].count)
                rect(x + 107, 212, 4, 4, settings.loop[s] ? GOLD : TRIM);
        }
        rect(5, 223, 230, 1, PANEL);
        const char *action = running()                                            ? "ON AIR"
                             : settings.mode != STUDIO && match.clock == MATCH_MS ? "FULL TIME"
                                                                                  : "READY";
        if (settings.mode != STUDIO && running() && (int32_t)(match.action_until - now) > 0)
            action = match.action;
        if (recording)
            action = armed ? "REC ARMED" : "RECORDING";
        text(7, 228, 1, action, recording ? RED : WHITE, 0);
        text(175, 228, 1,
             settings.mode == MATCH ? "5-A-SIDE"
             : settings.arp         ? "ARP UP"
                                    : styles[settings.style],
             MUTED, 1);
    }
    show_canvas(host);
}
static void lamps(void)
{
    for (int i = 0; i < 14; i++) {
        int on = buttons[i] || (i == HB_BTN_FX && page == FX) || (i == HB_BTN_ENV && page == ENV) ||
                 (i == HB_BTN_LFO && page == LFO) || (i == HB_BTN_GLO && page == KIT) ||
                 (i == HB_BTN_EDIT && page == GAME) || (i == HB_BTN_SEL && settings.scale) ||
                 (i == HB_BTN_SEQ && page == SEQ) || (i == HB_BTN_PLAY && running()) ||
                 (i == HB_BTN_REC && (record_mask || armed)) || (i == HB_BTN_ARP && settings.arp);
        host->led(i, on ? 1 : 2);
    }
    for (int i = 0; i < 27; i++)
        host->led(HB_LED_KEY(i), key_down[i] ? 1 : (i == 13 || i % 14 < 5) ? 2 : 0);
}
static void draw(uint32_t full)
{
    uint32_t now = host->ms();
    int was = running();
    advance(now);
    if (was != running())
        redraw = 1;
    static uint32_t score_stamp;
    static uint8_t menu;
    int show = (int32_t)(menu_until - now) > 0;
    if (show != menu) {
        menu = show;
        redraw = 1;
    }
    if (!full && !redraw && now - last_frame < 32)
        return;
    int dirty = redraw || full;
    uint32_t stamp = settings.mode == STUDIO
                         ? ticks / 24
                         : match.clock / 100 + (match.score[0] << 10) + (match.score[1] << 17);
    if (dirty || stamp != score_stamp) {
        score_line();
        score_stamp = stamp;
    }
    if (dirty || (page != KIT && (running() || match.clock == MATCH_MS || now - pulse_at[0] < 500 ||
                                  now - pulse_at[1] < 500))) {
        if (page == KIT) {
            set_canvas(33, 205);
            draw_kits();
        } else
            draw_pitch();
        if (show)
            mode_picker();
        show_canvas(host);
    }
    static uint32_t previous_footer;
    uint32_t footer_state = notice_label && (int32_t)(notice_until - now) > 0 ? notice_until :
        (int32_t)(match.action_until - now) > 0 ? match.action_until : 0;
    if (dirty || record_mask || previous_footer != footer_state) {
        footer(now);
        previous_footer = footer_state;
    }
    if (dirty)
        lamps();
    last_frame = now;
    redraw = 0;
}

static void set_play(uint8_t run, uint32_t now)
{
    int resume = !running() && run;
    if (settings.mode == STUDIO)
        studio_run = run;
    else {
        if (run && match.clock >= MATCH_MS)
            reset_match(now);
        if (run != match.playing) {
            match.playing = run;
            sound_event(SFX_WHISTLE, run ? 75 : 61, 64);
        }
    }
    if (resume && ticks == 0 && !fraction)
        loop_step();
    if (!run) {
        stop_notes();
        pulse_at[0] = pulse_at[1] = accent_at = 0;
    }
    audio_run = match.playing && settings.mode != STUDIO;
    redraw = 1;
}
static void command_key(uint32_t key, uint32_t velocity, uint32_t now)
{
    if (key >= KEY_COUNT)
        return;
    key_down[key] = velocity != 0;
    redraw = 1;
    if (!velocity) {
        if (pressed[key]) {
            pressed[key] = 0;
            close_hit(key);
            music_event((Trigger){.kind = STOP_KEY, .key = key});
            if (settings.mode == FLOW && match.playing)
                tactics(key, 0, now);
        }
        return;
    }
    menu_until = now;
    notice_label = 0;
    if (key == KEY_HALF) {
        if (settings.mode == STUDIO) {
            if (!studio_run)
                set_play(1, now);
            accent_at = now;
            for (int s = 0; s < 2; s++)
                strike(s, 230, pitch_of(s, 0), velocity, 10);
        } else {
            if (match.clock >= MATCH_MS)
                reset_match(now);
            kickoff(now, match.playing);
            if (!match.playing)
                set_play(1, now);
            else
                sound_event(SFX_WHISTLE, 72, 64);
        }
        return;
    }
    if (!running() && (settings.mode == STUDIO || !match.clock))
        set_play(1, now);
    int s = key > 13;
    if (running() && (settings.mode != MATCH || armed || record_mask))
        perform(key, velocity);
    if (settings.mode == STUDIO)
        return;
    if (!match.playing) {
        notice("MATCH", match.clock == MATCH_MS ? "PLAY FOR NEW MATCH" : "PLAY TO RESUME", now);
        return;
    }
    if (settings.mode == FLOW)
        tactics(key, velocity, now);
    else
        team_command(s, key % 14, velocity, now);
}
static void change_mode(int delta, uint32_t now)
{
    int run = running();
    stop_notes();
    pulse_at[0] = pulse_at[1] = accent_at = 0;
    settings.mode = turn(settings.mode, delta, 4);
    if (settings.mode == STUDIO)
        studio_run = run;
    else
        match.playing = run && match.clock < MATCH_MS;
    audio_run = settings.mode != STUDIO && match.playing;
    page = MAIN;
    menu_until = now + 1200;
    notice("PLAY MODE", modes[settings.mode], now);
}
static void button(uint32_t id, uint32_t now)
{
    redraw = 1;
    if (buttons[HB_BTN_HOME] && id != HB_BTN_HOME) {
        if (id == HB_BTN_REC) {
            if (settings.mode != STUDIO) {
                stop_notes();
                finish_recording();
            }
            reset_match(now);
            audio_run = 0;
            notice("MATCH", "NEW MATCH", now);
            return;
        }
        if (id == HB_BTN_ARP || id == HB_BTN_SEL) {
            sound_event(id == HB_BTN_ARP ? SFX_STING : SFX_WHISTLE, 109, 64);
            notice("ON AIR", id == HB_BTN_ARP ? "TV STING" : "WHISTLE", now);
            return;
        }
    }
    switch (id) {
    case HB_BTN_OCT_DOWN:
    case HB_BTN_OCT_UP: {
        static const char *const octaves[] = {"-2", "-1", "0", "1", "2"};
        settings.octave = bound(settings.octave, id ? 1 : -1, 4);
        notice("OCTAVE", octaves[settings.octave], now);
        break;
    }
    case HB_BTN_FX:
    case HB_BTN_ENV:
    case HB_BTN_LFO:
    case HB_BTN_SEQ:
    case HB_BTN_GLO: {
        int next = id == HB_BTN_FX    ? FX
                   : id == HB_BTN_ENV ? ENV
                   : id == HB_BTN_LFO ? LFO
                   : id == HB_BTN_SEQ ? SEQ
                                      : KIT;
        page = page == next ? MAIN : next;
        notice_label = 0;
        if (page == KIT)
            kit_side = settings.edit == 1;
        if (page == SEQ)
            notice("LOOP TARGET", targets[settings.edit], now);
        break;
    }
    case HB_BTN_SEL:
        settings.scale = turn(settings.scale, 1, 5);
        notice("SCALE", scales[settings.scale], now);
        break;
    case HB_BTN_EDIT:
        edit_chord = 0;
        break;
    case HB_BTN_HOME:
        page = MAIN;
        notice_label = 0;
        menu_until = now;
        break;
    case HB_BTN_SAVE: {
        if (record_mask)
            finish_recording();
        int ok = HB_HOST_HAS(host, bank_save) && host->bank_save(&song, sizeof song) == 0;
        notice("PROJECT", ok ? "SAVED" : "NOT SAVED", host->ms());
        break;
    }
    case HB_BTN_ARP:
        settings.arp ^= 1;
        notice("ARPEGGIATOR", settings.arp ? "UP" : "OFF", now);
        break;
    case HB_BTN_PLAY:
        set_play(!running(), now);
        notice(modes[settings.mode], running() ? "PLAYING" : "PAUSED", now);
        break;
    case HB_BTN_REC:
        if (buttons[HB_BTN_SEQ]) {
            finish_recording();
            for (int s = 0; s < 2; s++)
                if (selected(s)) {
                    song.tracks[s].count = 0;
                    music_event((Trigger){.kind = STOP_TRACK, .side = s});
                }
            notice("LOOP CLEARED", targets[settings.edit], now);
        } else if (record_mask || armed) {
            finish_recording();
            notice("LOOP", "STOPPED", now);
        } else {
            if (!running())
                set_play(1, now);
            armed = settings.edit == 2 ? 3 : 1 << settings.edit;
            notice("REC ARMED", targets[settings.edit], now);
        }
        break;
    }
}
static void encoder(uint32_t id, int32_t delta, uint32_t now)
{
    if (!delta)
        return;
    if (id == HB_ENC_SELECT && buttons[HB_BTN_HOME]) {
        change_mode(delta, now);
        return;
    }
    if (id == HB_ENC_SELECT && buttons[HB_BTN_EDIT]) {
        edit_chord = 1;
        page = GAME;
        notice_label = 0;
        redraw = 1;
        return;
    }
    if (id >= HB_ENC_KNOB1 && id <= HB_ENC_KNOB4) {
        int i = id - HB_ENC_KNOB1;
        uint8_t *v = knob(i);
        if (page == KIT) {
            *v = turn(*v, delta, 20);
            kit_side = i / 2;
            build_pitch();
        } else if (page == MAIN && i == 0)
            *v = 40 + bound(*v - 40, delta, 160);
        else if (page == LFO && i >= 2)
            *v = turn(*v, delta, 4);
        else if (page == SEQ && i == 1)
            *v = turn(*v, delta, 5);
        else
            *v = bound(*v, delta, 100);
        if (page == MAIN && i == 3)
            settings.switches |= STADIUM;
        if (page == GAME && i == 3)
            settings.switches = (settings.switches & ~SUPPORT) | (*v ? SUPPORT : 0);
        if (page == SEQ && i >= 2 && !*v)
            music_event((Trigger){.kind = STOP_TRACK, .side = i - 2});
        notice(labels[page][i], knob_text(i, notice_number), now);
        return;
    }
    if (page == KIT) {
        if (id == HB_ENC_SELECT) {
            kit_side = turn(kit_side, delta, 2);
            notice("TEAM KIT", targets[kit_side], now);
        }
        if (id == HB_ENC_ALGORITHM) {
            settings.pattern[kit_side] = turn(settings.pattern[kit_side], delta, 20);
            notice(kit_side ? "AWAY PATTERN" : "HOME PATTERN", patterns[settings.pattern[kit_side]], now);
        }
        if (id == HB_ENC_PRESETS) {
            outfit(turn(settings.outfit, delta, 20));
            build_pitch();
            notice("TEAM KIT", outfits[settings.outfit].name, now);
        }
    } else if (id == HB_ENC_SELECT) {
        settings.arp = 0;
        settings.style = turn(settings.style, delta, 20);
        notice("SELECT", styles[settings.style], now);
    } else if (id == HB_ENC_ALGORITHM) {
        uint8_t n = turn(settings.engine[settings.edit == 1], delta, 20);
        for (int s = 0; s < 2; s++)
            if (selected(s))
                settings.engine[s] = n;
        notice(targets[settings.edit], engines[n], now);
    } else if (id == HB_ENC_PRESETS)
        select_preset(turn(settings.preset, delta, 20), now);
}

static void ui(uint32_t event, int32_t arg)
{
    uint32_t id = HB_EV_ID(event);
    uint32_t now = host->ms();
    advance(now);
    switch (HB_EV_KIND(event)) {
    case HB_EV_KEY_DOWN:
        if (id < KEY_COUNT && !key_down[id])
            command_key(id, arg > 0 && arg <= 127 ? (uint32_t)arg : 93, now);
        break;
    case HB_EV_KEY_UP:
        command_key(id, 0, now);
        break;
    case HB_EV_BTN_DOWN:
        if (id < 14) {
            buttons[id] = 1;
            button(id, now);
        }
        break;
    case HB_EV_BTN_UP:
        if (id < 14) {
            if (id == HB_BTN_EDIT && buttons[id] && !edit_chord) {
                settings.edit = turn(settings.edit, 1, 3);
                notice("EDIT", targets[settings.edit], now);
            }
            buttons[id] = 0;
            redraw = 1;
        }
        break;
    case HB_EV_ENC:
        encoder(id, arg, now);
        break;
    }
}

static void note(uint32_t ch, uint32_t n, uint32_t velocity)
{
    (void)ch;
    if (n < MIDI_FIRST_KEY || n >= MIDI_FIRST_KEY + KEY_COUNT)
        return;
    uint32_t now = host->ms();
    advance(now);
    command_key(n - MIDI_FIRST_KEY, velocity & 127u, now);
}

static void control(uint32_t ch, uint32_t cc, uint32_t v)
{
    (void)ch;
    v &= 127u;
    if (cc == 7)
        midi_volume = (uint8_t)v;
    else if (cc == 74) {
        settings.impact = (uint8_t)(v * 100u / 127u);
        number_notice("IMPACTS", settings.impact, host->ms());
    } else if (cc == 120 || cc == 123) {
        stop_notes();
        redraw = 1;
    }
}

static void midi(uint32_t st, uint32_t a, uint32_t b)
{
    uint32_t now = host->ms();
    switch (st & 0xf0u) {
    case 0x80:
        note(st & 15u, a, 0);
        break;
    case 0x90:
        note(st & 15u, a, b);
        break;
    case 0xb0:
        control(st & 15u, a, b);
        break;
    case 0xc0:
        if (a < PRESET_COUNT)
            select_preset((uint8_t)a, now);
        break;
    case 0xf0:
        if (st == 0xfau || st == 0xfbu || st == 0xfcu) {
            advance(now);
            set_play(st != 0xfcu, now);
        }
        break;
    }
}

static int valid_project(void)
{
    const uint8_t *raw = (const uint8_t *)&settings;
    for (unsigned i = 0; i < sizeof settings; i++)
        if (raw + i != &settings.bpm && raw[i] > 100)
            return 0;
    if (song.magic != SAVE_V3 || settings.preset >= 20 || settings.style >= 20 || settings.mode >= 4 ||
        settings.model >= MODEL_COUNT || settings.control >= CONTROL_COUNT || settings.edit >= 3 ||
        settings.scale >= 5 || settings.octave > 4 || settings.bpm < 40 || settings.bpm > 200 ||
        settings.outfit >= 20 || settings.lfo[2] >= 4 || settings.lfo[3] >= 4 || settings.quantize >= 5)
        return 0;
    for (int i = 0; i < 4; i++)
        if (settings.colors[i] >= 20)
            return 0;
    for (int s = 0; s < 2; s++) {
        if (settings.engine[s] >= 20 || settings.pattern[s] >= 20 || song.tracks[s].count > CAPACITY)
            return 0;
        for (int j = 0; j < song.tracks[s].count; j++) {
            Hit h = song.tracks[s].hits[j];
            if (h.tick >= 192 || h.duration == 0 || h.duration > 192 || h.engine >= 20 || h.pitch > 127 ||
                h.velocity > 127)
                return 0;
        }
    }
    return 1;
}
static void load_settings(void)
{
    if (HB_HOST_HAS(host, bank_load) && !host->bank_load(&song, sizeof song) && valid_project())
        return;
    song.magic = SAVE_V3;
    song.tracks[0].count = song.tracks[1].count = 0;
    settings = (Settings){.mode = FLOW,
                          .control = GUIDED,
                          .force = 57,
                          .aim = 58,
                          .friction = 39,
                          .impact = 61,
                          .tail = 34,
                          .switches = SUPPORT,
                          .support = 52,
                          .volume = {80, 80},
                          .env = {4, 19, 75, 12},
                          .lfo = {38, 0, 0, 0},
                          .loop = {100, 100},
                          .octave = 2};
    apply_scene(0);
    outfit(0);
    Legacy p;
    if (host->load(&p, sizeof p))
        return;
    if (p.magic == SAVE_V1) {
        settings.impact = bound(p.model, 0, 100);
        settings.tail = bound(p.control, 0, 100);
        settings.room = bound(p.force, 0, 100);
        return;
    }
    if (p.magic != SAVE_V2 || p.model >= MODEL_COUNT || p.control >= CONTROL_COUNT || p.force > 100 ||
        p.aim > 100 || p.friction > 100 || p.crowd > 100 || p.impact > 100 || p.room > 100 || p.tail > 100 ||
        p.switches > 7)
        return;
    settings.model = p.model;
    settings.control = p.control;
    settings.force = p.force;
    settings.aim = p.aim;
    settings.friction = p.friction;
    settings.crowd = p.crowd;
    settings.impact = p.impact;
    settings.room = p.room;
    settings.tail = p.tail;
    settings.switches = p.switches;
    settings.support = (p.switches & SUPPORT) ? 52 : 0;
}
static int init(const hb_host_t *h)
{
    host = h;
    load_settings();
    reset_audio();
    last_time = h->ms();
    reset_match(last_time);
    ticks = fraction = 0;
    menu_until = last_time;
    armed = record_mask = studio_run = 0;
    pulse_at[0] = pulse_at[1] = accent_at = 0;
    for (int i = 0; i < 14; i++)
        buttons[i] = 0;
    stop_notes();
    build_pitch();
    page = MAIN;
    redraw = 1;
    notice_label = 0;
    hb_key0(host, MIDI_FIRST_KEY);
    return 0;
}
static void release(void)
{
    audio_run = 0;
    match.playing = 0;
}

HB_DESC = {
    .abi = HB_ABI,
    .name = "DOMENICA",
    .init = init,
    .release = release,
    .note = note,
    .cc = control,
    .render = render,
    .ui = ui,
    .draw = draw,
    .flags = HB_F_SCREEN | HB_F_PANEL,
    .midi = midi,
};
