/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NIGHT_DRIVE_ENSEMBLE_H
#define NIGHT_DRIVE_ENSEMBLE_H

static uint8_t group_mode = NO_NOTE, group_dirty, group_held;
static uint8_t group_bass = NO_NOTE, group_lead = NO_NOTE, group_arp = NO_NOTE;
static uint8_t pulse_low = NO_NOTE;

#define ANSWERS 16u
typedef struct { uint32_t step; uint8_t pitch, velocity; } Answer;
static Answer answers[ANSWERS];
static uint8_t next_answer;

static uint8_t ensemble_clock(void)
{
    return group_mode == PULSE || group_mode == RESPONSE;
}

static uint8_t next_held_key(uint8_t after,uint8_t zone)
{
    uint8_t first = NO_NOTE;
    for (unsigned i = 0; i < 128u; ++i) {
        const HeldNote *n = &held[i];
        if (!n->velocity || (n->zone != zone && !(zone == UPPER_KEYS && n->zone == CHORD_KEYS)))
            continue;
        if (first == NO_NOTE) first = (uint8_t)i;
        if (after == NO_NOTE || i > after) return (uint8_t)i;
    }
    return first;
}

static void group_note(uint8_t key,uint8_t stem,uint8_t source,uint8_t short_note)
{
    HeldNote n = held[key];
    n.instrument = audio_settings.instruments[stem];
    if (stem == LEAD || stem == PAD) n.velocity = (uint8_t)((n.velocity*4u+4u)/5u);
    play_live(key,n,source,short_note);
}

static void group_drum(uint8_t pitch,uint8_t velocity)
{
    HeldNote n = {pitch,velocity,audio_settings.instruments[KIT],SOLO_KEY};
    play_live(pitch,n,GROUP_STEP,1);
}

static void clear_group(void)
{
    for (unsigned i = 0; i < 128u; ++i) {
        if (held[i].zone == SOLO_KEY || !held[i].velocity) continue;
        held[i].velocity = 0;
        for (uint8_t stem = BASS; stem <= PAD; ++stem) close_note((uint8_t)i,stem,take_position());
    }
    if (group_bass != NO_NOTE) close_note(group_bass,BASS,take_position());
    if (group_lead != NO_NOTE) close_note(group_lead,LEAD,take_position());
    release_source(GROUP);
    release_source(GROUP_STEP);
    group_bass = group_lead = group_arp = pulse_low = NO_NOTE;
    group_dirty = group_held = 0;
    for (unsigned i = 0; i < ANSWERS; ++i) answers[i].velocity = 0;
}

static void update_selection(void)
{
    uint8_t mode = audio_settings.selection >= INSTRUMENTS ? audio_settings.selection : NO_NOTE;
    if (mode == group_mode) return;
    uint8_t was_clocked = ensemble_clock();
    clear_group();
    group_mode = mode;
    if (ensemble_clock() && !was_clocked && !running && !arp_on) {
        time_left = 0;
        clock_steps = UINT32_MAX;
    }
}

static void group_key_down(Event e)
{
    uint8_t slot = e.slot;
    if (slot == NO_NOTE) {
        int position = (int)e.a-29-12*audio_settings.octave;
        slot = (uint8_t)(position < 0 ? 0 : position > 26 ? 26 : position);
    }
    if (group_mode == SPLIT && slot < 5u) {
        static const uint8_t keys[] = {36,38,41,43,45};
        group_drum(keys[slot],e.b);
        return;
    }
    uint8_t zone = group_mode != SPLIT ? CHORD_KEYS : slot < 13u ? LOWER_KEYS : UPPER_KEYS;
    uint8_t instrument = audio_settings.instruments[zone == LOWER_KEYS ? BASS : PAD];
    held[e.a] = (HeldNote){played_pitch(e.a,instrument),e.b,instrument,zone};
    if (zone != LOWER_KEYS) group_note(e.a,PAD,GROUP,0);
    group_dirty = 1;

    if (group_mode == RESPONSE) {
        uint8_t v = (uint8_t)((e.b*3u+3u)/4u);
        answers[next_answer++ % ANSWERS] = (Answer){clock_steps+3u,held[e.a].pitch,v};
    }
}

static void group_key_up(uint8_t key,uint8_t zone)
{
    if (zone != LOWER_KEYS) release_key(key,GROUP,PAD);
    group_dirty = 1;
}

static void follow_group_key(uint8_t *current,uint8_t next,uint8_t stem)
{
    if (next == *current) return;
    if (*current != NO_NOTE) release_key(*current,GROUP,stem);
    *current = next;
    if (next != NO_NOTE) group_note(next,stem,GROUP,0);
}

static void sync_group(void)
{
    if (!group_dirty || group_mode == NO_NOTE) return;
    group_dirty = 0;
    uint8_t low = NO_NOTE, high = NO_NOTE;
    for (unsigned i = 0; i < 128u; ++i) {
        uint8_t zone = held[i].zone;
        if (!held[i].velocity || zone == SOLO_KEY) continue;
        if (low == NO_NOTE && zone != UPPER_KEYS) low = (uint8_t)i;
        if (zone != LOWER_KEYS) high = (uint8_t)i;
    }
    uint8_t has_notes = low != NO_NOTE || high != NO_NOTE;
    if (group_mode == STACK && has_notes && !group_held) {
        uint8_t key = low != NO_NOTE ? low : high;
        group_drum(36,held[key].velocity);
    }
    group_held = has_notes;
    pulse_low = low;
    follow_group_key(&group_bass,group_mode == PULSE ? NO_NOTE : low,BASS);
    follow_group_key(&group_lead,group_mode == RESPONSE || group_mode == PULSE || arp_on ? NO_NOTE : high,LEAD);
    if (!has_notes) {
        group_arp = NO_NOTE;
        if (group_mode == PULSE) release_source(GROUP_STEP);
    }
}

static void ensemble_step(uint8_t step)
{
    if ((group_mode == PULSE || (arp_on && group_mode != RESPONSE)) && group_held) {
        group_arp = next_held_key(group_arp,UPPER_KEYS);
        if (group_arp != NO_NOTE) group_note(group_arp,LEAD,GROUP_STEP,1);
    }
    if (group_mode == PULSE && group_held) {
        if (!(step & 3u)) {
            if (pulse_low != NO_NOTE) group_note(pulse_low,BASS,GROUP_STEP,1);
            group_drum(step & 4u ? 38 : 36,104);
        } else if ((step & 3u) == 2u) group_drum(41,76);
    }
    if (group_mode == RESPONSE) {
        uint8_t accent = 0;
        for (unsigned i = 0; i < ANSWERS; ++i) {
            Answer *a = &answers[i];
            if (!a->velocity || a->step != clock_steps) continue;
            HeldNote n = {a->pitch,a->velocity,audio_settings.instruments[LEAD],SOLO_KEY};
            play_live(n.pitch,n,GROUP_STEP,1);
            if (accent < a->velocity) accent = a->velocity;
            a->velocity = 0;
        }
        if (accent) group_drum(step & 2u ? 38 : 36,accent);
    }
}

#endif
