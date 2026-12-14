/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NIGHT_DRIVE_PERFORMANCE_H
#define NIGHT_DRIVE_PERFORMANCE_H

enum { REC_IDLE, REC_ARMED, REC_ACTIVE, REC_FULL };
enum { SOLO_KEY, LOWER_KEYS, UPPER_KEYS, CHORD_KEYS };
typedef struct { uint8_t pitch, velocity, instrument, zone; } HeldNote;
static HeldNote held[128];
static Clip take;
static uint8_t open_notes[SOUNDS][128];
static volatile uint8_t rec_state, rec_bar, backing, clip_revision;
static uint32_t take_start, clip_start;
static uint8_t arp_on, arp_last = NO_NOTE;
static int32_t arp_gate;

static uint8_t in_take(void) { return rec_state == REC_ACTIVE || rec_state == REC_FULL; }

static uint8_t played_pitch(uint8_t key,uint8_t instrument)
{
    static const uint16_t modes[] = {0x0fffu,0x05adu,0x06adu};
    if (stem_of(instrument) == KIT || active.scale == CHROMATIC) return key;
    uint16_t notes = modes[active.scale];
    while (key && !(notes & (1u << ((key+8u)%12u)))) --key; /* E is pitch class four. */
    return key;
}

static uint8_t take_position(void)
{
    uint32_t pos = clock_steps-take_start;
    if (time_left < step_samples*0.5f) ++pos;
    return (uint8_t)(pos < CLIP_STEPS ? pos : CLIP_STEPS-1u);
}

static void close_note(uint8_t key,uint8_t stem,uint8_t at)
{
    uint8_t index = open_notes[stem][key];
    if (!in_take() || !index) return;
    ClipNote *n = &take.notes[index-1u];
    n->length = at > n->step ? (uint8_t)(at-n->step) : 1;
    open_notes[stem][key] = 0;
}

static void capture_note(uint8_t key,HeldNote note,uint8_t one_shot)
{
    if (!in_take()) return;
    uint8_t at = take_position(), stem = stem_of(note.instrument);
    if (!one_shot) close_note(key,stem,at);
    if (take.count == CLIP_NOTES) { rec_state = REC_FULL; return; }
    take.notes[take.count++] = (ClipNote){at,1,note.pitch,note.velocity,note.instrument};
    if (!one_shot) open_notes[stem][key] = take.count;
}

static void play_live(uint8_t key,HeldNote n,uint8_t source,uint8_t one_shot)
{
    key_on(key,n.pitch,n.velocity,n.instrument,source,one_shot ? clock_steps+1u : 0u);
    capture_note(key,n,one_shot);
}

static void release_key(uint8_t key,uint8_t source,uint8_t stem)
{
    close_note(key,stem,take_position());
    for (uint8_t i = 0; i < VOICES; ++i) {
        Voice *v = &voices[i];
        if (v->source == source && v->stem == stem && v->note == key && v->held) {
            v->held = 0;
            v->sustained = pedal;
        }
    }
}

#include "ensemble.h"

static void live_release(uint8_t key)
{
    HeldNote n = held[key];
    if (!n.velocity) return;
    held[key].velocity = 0;
    if (n.zone == SOLO_KEY) release_key(key,LIVE,stem_of(n.instrument));
    else group_key_up(key,n.zone);
}

static void live_start(Event e)
{
    if (held[e.a].velocity) live_release(e.a);
    if (e.selection >= INSTRUMENTS) {
        if (e.selection == group_mode) group_key_down(e);
        return;
    }
    HeldNote n = {played_pitch(e.a,e.selection),e.b,e.selection,SOLO_KEY};
    uint8_t drum = stem_of(n.instrument) == KIT;
    if (!drum) held[e.a] = n;
    if (!arp_on || drum) play_live(e.a,n,LIVE,drum);
}

static void clear_live(void)
{
    for (unsigned i = 0; i < 128u; ++i)
        if (held[i].velocity) live_release((uint8_t)i);
    clear_group();
    release_source(LIVE);
    release_source(ARPEGGIO);
    pedal = 0;
    arp_last = NO_NOTE;
}

static void update_arpeggiator(void)
{
    if (arp_on == active.arp) return;
    arp_on = active.arp;
    group_dirty = 1;
    arp_last = NO_NOTE;
    release_source(ARPEGGIO);
    arp_gate = 0;
    if (arp_on) {
        release_source(LIVE);
        for (unsigned i = 0; i < 128u; ++i)
            if (held[i].velocity && held[i].zone == SOLO_KEY)
                close_note((uint8_t)i,stem_of(held[i].instrument),take_position());
        if (!running && group_mode == NO_NOTE) { clock_steps = UINT32_MAX; time_left = 0; }
    } else {
        for (unsigned i = 0; i < 128u; ++i) {
            HeldNote n = held[i];
            if (n.velocity && n.zone == SOLO_KEY) play_live((uint8_t)i,n,LIVE,0);
        }
    }
}

static void start_transport(uint8_t groove)
{
    if (!running) {
        if (!ensemble_clock()) { clock_steps = UINT32_MAX; time_left = 0; }
        clip_start = clock_steps+1u;
    }
    running = 1;
    backing = groove;
}

static void stop_transport(void)
{
    running = backing = 0;
    rec_state = REC_IDLE;
    rhythm.held = 0;
    release_source(LOOP);
}

static void toggle_record(void)
{
    if (rec_state != REC_IDLE) { rec_state = REC_IDLE; return; }
    if (!running) start_transport(0);
    rec_state = REC_ARMED;
    rec_bar = 0;
}

static void events_to_audio(void)
{
    while (posted != received) {
        uint32_t index = received;
        __asm__ volatile("" ::: "memory");
        Event e = events[index % EVENTS];
        __asm__ volatile("" ::: "memory");
        received = index + 1;
        switch (e.kind) {
        case NOTE_ON: live_start(e); break;
        case NOTE_OFF: live_release(e.a); break;
        case SUSTAIN:
            pedal = e.a;
            if (!pedal) for (uint8_t i = 0; i < VOICES; ++i) voices[i].sustained = 0;
            break;
        case PANIC: clear_live(); break;
        case VOLUME: volume = e.a * (1.0f/127.0f); break;
        case BEND:
            pitch_bend = 1.0f + (float)((int32_t)(e.a | ((uint32_t)e.b << 7))-8192) * (0.115f/8192.0f);
            break;
        case TRANSPORT:
            if (e.a == 1 || (e.a == 2 && !running)) start_transport(1);
            else stop_transport();
            break;
        case RECORD: toggle_record(); break;
        }
    }
    if (release_requested) { release_requested = 0; clear_live(); }
    sync_group();
}

static void clip_step(void)
{
    if (rec_state == REC_ARMED && (clock_steps & 15u) == 0) {
        take_start = clock_steps;
        take.count = 0;
        for (uint8_t stem = 0; stem < SOUNDS; ++stem)
            for (unsigned i = 0; i < 128u; ++i) open_notes[stem][i] = 0;
        rec_state = REC_ACTIVE;
        for (unsigned i = 0; i < VOICES; ++i) {
            const Voice *v = &voices[i];
            if (v->held && (v->source == LIVE || v->source == GROUP)) {
                HeldNote n = {v->pitch,(uint8_t)(v->velocity*127.0f+0.5f),v->instrument,SOLO_KEY};
                capture_note(v->note,n,0);
            }
        }
    } else if (in_take()) {
        uint32_t elapsed = clock_steps-take_start;
        rec_bar = elapsed >= 16u;
        if (elapsed >= CLIP_STEPS) {
            for (uint8_t stem = 0; stem < SOUNDS; ++stem)
                for (unsigned i = 0; i < 128u; ++i) close_note((uint8_t)i,stem,CLIP_STEPS);
            if (take.count) {
                release_source(LOOP);
                clip = take;
                clip_start = clock_steps;
                ++clip_revision;
            }
            rec_state = REC_IDLE;
        }
    }
    if (!clip.count) return;
    uint8_t step = (uint8_t)((clock_steps-clip_start) & (CLIP_STEPS-1u));
    for (uint8_t i = 0; i < clip.count; ++i) {
        const ClipNote *n = &clip.notes[i];
        if (n->step == step) key_on(n->pitch,n->pitch,n->velocity,n->instrument,LOOP,clock_steps+n->length);
    }
}

static void arpeggio_step(void)
{
    release_source(ARPEGGIO);
    arp_last = next_held_key(arp_last,SOLO_KEY);
    if (arp_last == NO_NOTE) return;
    play_live(arp_last,held[arp_last],ARPEGGIO,1);
    arp_gate = (int32_t)(step_samples*0.58f);
}

typedef struct { uint16_t kick, clap, hat, open, bass; } Rhythm;

static void groove_step(void)
{
    static const Rhythm patterns[] = {
        {0x1111u,0x1010u,0x44c4u,0x4000u,0x4955u},
        {0x1595u,0x1010u,0x7777u,0x0808u,0xad55u},
        {0x0141u,0x0100u,0x4444u,0x8000u,0x4141u},
    };
    uint8_t step = (uint8_t)(++clock_steps & 15u);
    time_left += step_samples;
    for (uint8_t i = 0; i < VOICES; ++i) {
        Voice *v = &voices[i];
        if ((v->source == LOOP || v->source == GROUP_STEP) && v->held && v->until == clock_steps)
            v->held = 0;
    }
    if (running) clip_step();
    if (arp_on) arpeggio_step();
    if (group_mode != NO_NOTE) ensemble_step(step);
    if (!backing) return;
    Rhythm pattern = patterns[active.groove];
    uint16_t bit = (uint16_t)(1u << step);
    if ((bit & pattern.kick) && !(group_mode == PULSE && group_held)) hit(KICK,109,0);
    if ((bit & pattern.clap) && !(group_mode == PULSE && group_held)) hit(CLAP,93,0);
    if ((bit & pattern.open) && !(group_mode == PULSE && group_held)) hit(OPEN_HAT,70,0);
    else if ((bit & pattern.hat) && !(group_mode == PULSE && group_held)) hit(HAT,75,0);
    if ((bit & pattern.bass) && !group_held) {
        uint8_t lowest = NO_NOTE;
        for (unsigned i = 0; i < 128u; ++i)
            if (held[i].velocity && held[i].pitch < lowest) lowest = held[i].pitch;
        uint8_t root = lowest == NO_NOTE ? 40 : (uint8_t)(36+lowest%12u);
        trigger(&rhythm,root,step%4u == 0 ? 99 : 74,audio_settings.instruments[BASS]);
    } else rhythm.held = 0;
}

#endif
