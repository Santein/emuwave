/* SPDX-License-Identifier: GPL-3.0-only */
#include <stdint.h>
#include "hb_module.h"

#define RATE 44100.0f
#define NO_NOTE 255u

enum { BASS, LEAD, PAD, KIT, SOUNDS };
enum { NOTE_ON = 1, NOTE_OFF, TRANSPORT, SUSTAIN, PANIC, BEND, VOLUME, RECORD };
static const char *const sounds[] = {"BASS","LEAD","PAD","KIT"};
static const hb_host_t *host;
static uint8_t keys[27];

#include "patch.h"

typedef struct { uint8_t kind, a, b, selection, slot; } Event;
#define EVENTS 64u
static Event events[EVENTS];
static volatile uint32_t posted, received;
static volatile uint8_t release_requested;

static void post_event(uint8_t kind, uint8_t a, uint8_t b, uint8_t slot)
{
    uint32_t index = posted;
    if (index - received == EVENTS) {
        if (kind == NOTE_OFF || kind == PANIC || kind == SUSTAIN) release_requested = 1;
        return;
    }
    events[index % EVENTS] = (Event){kind,a,b,settings.selection,slot};
    __asm__ volatile("" ::: "memory");
    posted = index + 1;
}

static void post(uint8_t kind,uint8_t a,uint8_t b) { post_event(kind,a,b,NO_NOTE); }

static volatile uint32_t stem_levels;  /* Bass, Lead, Pad and Kit, one byte each. */
static volatile uint32_t clock_steps;
static volatile uint8_t running;
static uint32_t next_scene;
static uint8_t sound_dirty = 1;

static uint8_t edit_open, edit_held, edit_shifted;
static const char *notice_label;
static char notice_value[18];
static uint32_t notice_until;
static char indexed_label[18];

static void notice(const char *label,const char *value)
{
    char *p = notice_value;
    while (*value && p < notice_value+sizeof notice_value-1u) *p++ = *value++;
    *p = 0;
    notice_label = label;
    notice_until = host->ms()+1750u;
}

static void format_number(char *out,int value,const char *unit)
{
    if (value < 0) { *out++ = '-'; value = -value; }
    if (value >= 100) *out++ = (char)('0'+value/100);
    if (value >= 10) *out++ = (char)('0'+(value/10)%10);
    *out++ = (char)('0'+value%10);
    while (*unit) *out++ = *unit++;
    *out = 0;
}

static void number_notice(const char *label,int value,const char *unit)
{
    char text[12];
    format_number(text,value,unit);
    notice(label,text);
}

static void indexed_notice(const char *label,const char *value,uint8_t index)
{
    char *p = indexed_label;
    while (*label) *p++ = *label++;
    *p++ = ' ';
    *p++ = (char)('0'+(index+1u)/10u);
    *p++ = (char)('0'+(index+1u)%10u);
    *p++ = '/';
    *p++ = '2';
    *p++ = '0';
    *p = 0;
    notice(indexed_label,value);
}

static uint8_t algorithm_stem(void)
{
    return settings.selection < INSTRUMENTS ? stem_of(settings.selection) : settings.focus;
}

static const char *algorithm_name(void)
{
    return algorithms[settings.patch.algorithm[algorithm_stem()]];
}

#include "synth.h"
#include "road.h"

static uint8_t bound(uint8_t value, int32_t delta, uint8_t lo, uint8_t hi)
{
    if (delta < (int32_t)lo - value) return lo;
    if (delta > (int32_t)hi - value) return hi;
    return (uint8_t)(value+delta);
}

static uint8_t cycle(uint8_t value,int32_t delta,int count)
{
    return (uint8_t)((value+count+delta%count)%count);
}

static void select_instrument(uint8_t selection)
{
    settings.selection = selection;
    if (selection < INSTRUMENTS) settings.instruments[stem_of(selection)] = selection;
    sound_dirty = 1;
    publish_patch();
    indexed_notice("SELECT",selections[selection],selection);
}

static void select_preset(uint8_t index)
{
    uint8_t arp = settings.patch.arp;
    settings.preset = index;
    settings.patch = presets[index].patch;
    settings.patch.arp = arp;
    settings.selection = presets[index].selection;
    for (uint8_t i = 0; i < SOUNDS; ++i) settings.instruments[i] = presets[index].instruments[i];
    sound_dirty = 1;
    publish_patch();
    indexed_notice("PRESET",presets[index].name,index);
}

static void note(uint32_t channel, uint32_t key, uint32_t velocity)
{
    if (key < 128u) post(velocity ? NOTE_ON : NOTE_OFF,(uint8_t)key,(uint8_t)(velocity & 127u));
}

static void play_key(uint32_t key, uint32_t velocity) { note(0,key,velocity); }

static void cc(uint32_t channel, uint32_t number, uint32_t value)
{
    value &= 127u;
    switch (number) {
    case 7: post(VOLUME,value,0); break;
    case 64: post(SUSTAIN,value >= 64u,0); break;
    case 74:
        settings.patch.tone = (uint8_t)(value*100u/127u);
        publish_patch();
        number_notice("TONE",settings.patch.tone,"%");
        break;
    case 120: case 123: post(PANIC,0,0); break;
    }
}

static void midi(uint32_t status, uint32_t a, uint32_t b)
{
    a &= 127u;
    b &= 127u;
    switch (status & 0xf0u) {
    case 0x80: note(0,a,0); break;
    case 0x90: note(0,a,b); break;
    case 0xb0: cc(0,a,b); break;
    case 0xc0: if (a < SOUNDS) select_instrument(settings.instruments[a]); break;
    case 0xe0: post(BEND,a,b); break;
    case 0xf0:
        if (status == 0xfau || status == 0xfbu) post(TRANSPORT,1,0);
        if (status == 0xfcu) post(TRANSPORT,0,0);
        break;
    }
}

static void panel_key(uint32_t id, uint32_t velocity)
{
    if (id >= 27u) return;
    uint32_t key = hb_key_note(host, 29u + 12u * settings.octave + id,id,velocity);
    if (velocity) {
        keys[id] = key != HB_NO_NOTE ? (uint8_t)key : NO_NOTE;
        if (key < 128u) post_event(NOTE_ON,(uint8_t)key,(uint8_t)velocity,(uint8_t)id);
    } else {
        play_key(keys[id] != NO_NOTE ? keys[id] : key,0);
        keys[id] = NO_NOTE;
    }
}

static void request_save(void)
{
    if (save_request || save_ready) return;
    save_settings = settings;
    __asm__ volatile("" ::: "memory");
    save_request = 1;
}

static void panel_button(uint32_t id)
{
    Patch *p = &settings.patch;
    switch (id) {
    case HB_BTN_PLAY:
        notice("TRANSPORT",running ? "STOP" : "PLAY");
        post(TRANSPORT,2,0);
        return;
    case HB_BTN_GLO:
        ++next_scene;
        notice("ROUTE",scene_titles[(destination+(next_scene-handled_scene)%ROUTES)%ROUTES]);
        return;
    case HB_BTN_SEL:
        p->scale = cycle(p->scale,1,SCALES);
        notice("SCALE",scales[p->scale]);
        break;
    case HB_BTN_OCT_DOWN: case HB_BTN_OCT_UP:
        settings.octave = bound(settings.octave,id == HB_BTN_OCT_UP ? 1 : -1,0,4);
        number_notice("OCTAVE",(int)settings.octave-2,"");
        return;
    case HB_BTN_SAVE:
        request_save();
        return;
    case HB_BTN_REC:
        if (rec_state == REC_IDLE) notice_label = 0;
        else notice("LOOP","CANCELLED");
        post(RECORD,0,0);
        return;
    case HB_BTN_EDIT:
        edit_held = 1;
        edit_shifted = 0;
        return;
    case HB_BTN_HOME:
        edit_open = 0;
        notice("VIEW","DRIVE");
        return;
    case HB_BTN_FX:
        p->fx ^= 1u;
        notice("DELAY",p->fx ? "ON" : "BYPASS");
        break;
    case HB_BTN_ENV:
        p->envelope = cycle(p->envelope,1,ENVELOPES);
        notice("ENVELOPE",envelopes[p->envelope]);
        break;
    case HB_BTN_LFO:
        p->lfo ^= 1u;
        notice("MODULATION",p->lfo ? "ON" : "OFF");
        break;
    case HB_BTN_ARP:
        p->arp ^= 1u;
        notice("ARPEGGIO",p->arp ? "UP 1/16" : "OFF");
        break;
    case HB_BTN_SEQ:
        p->groove = cycle(p->groove,1,PATTERNS);
        notice("PATTERN",grooves[p->groove]);
        break;
    default:
        return;
    }
    publish_patch();
}

static void encoder(uint32_t id,int32_t value)
{
    if (!value) return;
    Patch *p = &settings.patch;
    switch (id) {
    case HB_ENC_SELECT:
        if (edit_held && settings.selection >= INSTRUMENTS) {
            edit_shifted = 1;
            settings.focus = cycle(settings.focus,value,SOUNDS);
            notice("STEM",sounds[settings.focus]);
        } else select_instrument(cycle(settings.selection,value,SELECTIONS));
        return;
    case HB_ENC_PRESETS:
        select_preset(cycle(settings.preset,value,PRESET_COUNT));
        return;
    case HB_ENC_ALGORITHM: {
        uint8_t stem = algorithm_stem();
        p->algorithm[stem] = cycle(p->algorithm[stem],value,ALGORITHMS);
        indexed_notice("ALGO",algorithm_name(),p->algorithm[stem]);
        break;
    }
    case HB_ENC_KNOB1:
        p->tone = bound(p->tone,value,0,100);
        number_notice("TONE",p->tone,"%");
        break;
    case HB_ENC_KNOB2:
        p->delay = bound(p->delay,value,0,75);
        number_notice(p->fx ? "DELAY" : "DELAY BYPASS",p->delay,"%");
        break;
    case HB_ENC_KNOB3:
        p->bpm = bound(p->bpm,value,72,168);
        number_notice("TEMPO",p->bpm," BPM");
        break;
    case HB_ENC_KNOB4:
        p->drums = bound(p->drums,value,0,100);
        number_notice("DRUM LEVEL",p->drums,"%");
        break;
    default:
        return;
    }
    publish_patch();
}

static void ui(uint32_t event,int32_t value)
{
    uint32_t id = HB_EV_ID(event);
    switch (HB_EV_KIND(event)) {
    case HB_EV_KEY_DOWN: panel_key(id,value > 0 && value <= 127 ? (uint32_t)value : 111); break;
    case HB_EV_KEY_UP: panel_key(id,0); break;
    case HB_EV_BTN_DOWN: panel_button(id); break;
    case HB_EV_BTN_UP:
        if (id == HB_BTN_EDIT && edit_held) {
            edit_held = 0;
            if (!edit_shifted) {
                edit_open ^= 1u;
                notice("VIEW",edit_open ? "CONTROLS" : "DRIVE");
            }
        }
        break;
    case HB_EV_ENC: encoder(id,value); break;
    }
}

static int init(const hb_host_t *h)
{
    host = h;
    load_project(h);
    publish_patch();
    for (uint8_t k = 0; k < 27; ++k) keys[k] = NO_NOTE;
    hb_play_entry(h,play_key);
    return 0;
}

HB_DESC = {
    .abi = HB_ABI, .name = "NIGHT DRIVE", .init = init,
    .note = note, .cc = cc, .ui = ui, .midi = midi,
    .render = render, .draw = draw, .flags = HB_F_PANEL | HB_F_SCREEN | HB_F_ASK,
};
