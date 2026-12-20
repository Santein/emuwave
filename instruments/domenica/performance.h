/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef DOMENICA_PERFORMANCE_H
#define DOMENICA_PERFORMANCE_H
/* 24 ticks per quarter. Recorded hits store the rendered pitch and instrument,
   so changing the performance never re-arpeggiates an existing part. */
typedef struct {
    uint32_t last, held_since;
    uint8_t previous, velocity, run, rise, hold, active;
} Phrase;
static Phrase phrase[2];
static uint32_t ticks, fraction, last_time, record_start, pulse_at[2], accent_at;
static uint8_t record_mask, armed, studio_run, pulse_note[2], pulse_sound[2], pulse_level[2];
static uint8_t recording_key[2][CAPACITY], pressed[KEY_COUNT];
static uint32_t recording_tick[2][CAPACITY];
static uint8_t arp_index[2];
static uint32_t last_hit[2];
typedef struct {
    uint32_t due;
    uint8_t pitch, velocity, side;
} Reply;
static Reply replies[32];

static int running(void) { return settings.mode == STUDIO ? studio_run : match.playing; }
static int selected(int side) { return settings.edit == 2 || settings.edit == side; }
static void close_hit(int key);
static void stop_notes(void)
{
    music_event((Trigger){.kind = MUTE_ALL});
    for (int i = 0; i < KEY_COUNT; i++) {
        if (pressed[i])
            close_hit(i);
        key_down[i] = pressed[i] = 0;
    }
    for (int i = 0; i < 32; i++)
        replies[i].velocity = 0;
    for (int i = 0; i < 2; i++) {
        phrase[i] = (Phrase){0};
        arp_index[i] = 0;
    }
}
static uint8_t pitch_of(int s, int k)
{
    static const uint8_t map[][13] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12},
                                      {0, 0, 2, 2, 4, 5, 5, 7, 7, 9, 9, 11, 12},
                                      {0, 0, 2, 3, 3, 5, 5, 7, 8, 8, 10, 10, 12},
                                      {0, 0, 2, 2, 4, 4, 7, 7, 7, 9, 9, 12, 12},
                                      {0, 0, 2, 3, 3, 5, 5, 7, 7, 9, 10, 10, 12}};
    int note = 60 + map[settings.scale][k] + 12 * (settings.octave - 2);
    if (settings.style == SPLIT)
        note += s ? 12 : -12;
    return note;
}
static void finish_recording(void)
{
    if (record_mask) {
        for (int s = 0; s < 2; s++)
            if (record_mask & (1 << s))
                for (int i = 0; i < song.tracks[s].count; i++)
                    if (recording_key[s][i] != 255)
                        song.tracks[s].hits[i].duration =
                            bound(0, ticks - recording_tick[s][i] + 1, LOOP_TICKS);
    }
    record_mask = armed = 0;
    redraw = 1;
}
static void close_hit(int key)
{
    for (int s = 0; s < 2; s++)
        if (record_mask & (1 << s))
            for (int i = 0; i < song.tracks[s].count; i++)
                if (recording_key[s][i] == key) {
                    song.tracks[s].hits[i].duration = bound(0, ticks - recording_tick[s][i] + 1, LOOP_TICKS);
                    recording_key[s][i] = 255;
                }
}
static void play_hit(int s, Hit h, int key, int playback)
{
    if (!playback && armed && (armed & (1 << s))) {
        if (!song.tracks[0].count && !song.tracks[1].count) {
            for (int i = 0; i < 32; ++i)
                if (replies[i].velocity)
                    replies[i].due -= ticks;
            /* The first phrase defines the downbeat. Keep the others phase locked. */
            ticks = 0;
            fraction = 0;
            last_hit[0] = last_hit[1] = 0;
        }
        record_mask = armed;
        armed = 0;
        record_start = ticks;
        for (int i = 0; i < 2; i++)
            if (record_mask & (1 << i)) {
                song.tracks[i].count = 0;
                settings.loop[i] = 100;
                music_event((Trigger){.kind = STOP_TRACK, .side = i});
            }
        notice_label = 0;
        redraw = 1;
    }
    if (!playback && (record_mask & (1 << s))) {
        Track *t = &song.tracks[s];
        if (t->count < CAPACITY) {
            int i = t->count++;
            static const uint8_t grid[] = {1, 3, 6, 12, 24};
            int q = grid[settings.quantize];
            Hit copy = h;
            copy.tick = (((ticks % LOOP_TICKS + q / 2) / q) * q) % LOOP_TICKS;
            recording_tick[s][i] = ticks;
            recording_key[s][i] = h.duration ? 255 : key;
            if (!copy.duration)
                copy.duration = 1;
            t->hits[i] = copy;
        } else
            notice("LOOP", "FULL", last_time);
    }
    if (settings.mode == MATCH)
        return;
    if (playback)
        h.velocity = h.velocity * settings.loop[s] / 100;
    if (!h.velocity)
        return;
    music_event((Trigger){!playback && settings.style == CAPTAIN ? GLIDE_NOTE : PLAY_NOTE, key, s, h.engine,
                          h.pitch, h.velocity, h.duration});
    pulse_at[s] = last_time;
    pulse_note[s] = h.pitch;
    pulse_sound[s] = h.engine;
    pulse_level[s] = h.velocity;
}
static void strike(int s, int key, int pitch, int velocity, int duration)
{
    play_hit(s, (Hit){0, duration, settings.engine[s], pitch, velocity}, key, 0);
}
static int collect(int s, uint8_t keys[])
{
    int count = 0;
    for (int k = s * 14; k < s * 14 + 13; k++)
        if (pressed[k])
            keys[count++] = k;
    return count;
}
static int rhythmic(void)
{
    return settings.arp || (settings.style >= MARCH && settings.style <= COUNTER) || settings.style == PULSE;
}
static void phrase_step(int s, int first)
{
    uint8_t keys[13];
    int count = collect(s, keys);
    if (!count)
        return;
    int mode = settings.arp ? UP : settings.style;
    int step_index = ticks % 24, gate = 8;
    if (!first) {
        int fire = step_index == 0 || step_index == 12;
        if (mode == MARCH)
            fire = step_index == 0;
        if (mode == SWING)
            fire = step_index == 0 || step_index == 16;
        if (mode == GALLOP)
            fire = step_index == 0 || (step_index >= 12 && step_index % 6 == 0);
        if (mode == TERRACE)
            fire = (ticks % 96 == 0 || ticks % 96 == 18 || ticks % 96 == 36 || ticks % 96 == 60 ||
                    ticks % 96 == 72);
        if (mode == COUNTER)
            fire = step_index == 6 || step_index == 18;
        if (!fire || ticks - last_hit[s] < 4)
            return;
    }
    last_hit[s] = ticks;
    if (mode == GALLOP)
        gate = 4;
    if (mode == MARCH)
        gate = 15;
    int pos = arp_index[s]++;
    int target = mode == PULSE ? s ^ (pos & 1) : s;
    if (mode >= UP && mode <= COUNTER) {
        int j = pos % count;
        if (mode == DOWN)
            j = count - 1 - j;
        if (mode == BOUNCE && count > 1) {
            j = pos % (2 * count - 2);
            if (j >= count)
                j = 2 * count - 2 - j;
        }
        keys[0] = keys[j];
        count = 1;
    }
    for (int i = 0; i < count; i++) {
        int k = keys[i];
        strike(target, 230, pitch_of(s, k % 14), pressed[k] * (step_index ? 85 : 100) / 100, gate);
    }
}
static void perform(int key, int v)
{
    int s = key > 13, n = pitch_of(s, key % 14), style = settings.style;
    pressed[key] = v;
    if (rhythmic()) {
        uint8_t keys[13];
        if (collect(s, keys) == 1) {
            arp_index[s] = 0;
            phrase_step(s, 1);
        }
        return;
    }
    if (style == CAPTAIN) {
        for (int i = s * 14; i < s * 14 + 13; i++)
            if (i != key && pressed[i])
                close_hit(i);
    }
    strike(s, key, n, v, 0);
    if (style == DOUBLE)
        strike(s, key, n + 12, v * 3 / 4, 0);
    if (style >= FIFTH && style <= SUSPENDED) {
        strike(s, key, n + 7, v * 3 / 4, 0);
        if (style != FIFTH)
            strike(s, key, n + (style == MINOR ? 3 : style == SUSPENDED ? 5 : 4), v * 3 / 4, 0);
        if (style == SEVENTH)
            strike(s, key, n + 10, v * 2 / 3, 0);
    }
    if (style == STACK)
        strike(!s, key, n, v, 0);
    if (style == RESPONSE)
        for (int i = 0; i < 32; i++)
            if (!replies[i].velocity) {
                replies[i] = (Reply){ticks + 24, n, v * 4 / 5, !s};
                break;
            }
}
static void loop_step(void)
{
    if (record_mask && ticks - record_start >= LOOP_TICKS)
        finish_recording();
    int pos = ticks % LOOP_TICKS;
    for (int s = 0; s < 2; s++) {
        if (!(record_mask & (1 << s)) && settings.loop[s] && settings.mode != MATCH) {
            const Track *t = &song.tracks[s];
            for (int i = 0; i < t->count; i++) {
                Hit h = t->hits[i];
                int at = h.tick;
                if ((at / 12) % 2)
                    at = (at + settings.swing * 6 / 100) % LOOP_TICKS;
                if (at == pos)
                    play_hit(s, h, 240 + s, 1);
            }
        }
        if (rhythmic())
            phrase_step(s, 0);
    }
    for (int j = 0; j < 32; j++)
        if (replies[j].velocity && replies[j].due == ticks) {
            Reply r = replies[j];
            strike(r.side, 230, r.pitch, r.velocity, 16);
            replies[j].velocity = 0;
        }
}
/* Musical gestures direct runners. Only the physics code can kick the ball
   or award a goal. This path is never called by the loop player. */
static void tactics(int key, int v, uint32_t now)
{
    if (match.goal_hold)
        return;
    int s = key > 13, k = key % 14;
    Phrase *p = &phrase[s];
    uint8_t keys[13];
    int count = collect(s, keys);
    if (!v) {
        if (!count && p->hold == 1 && now - p->held_since < 210 && !match.goal_hold) {
            team_command(s, 5, 75, now);
        }
        if (!count)
            p->hold = 0;
        return;
    }
    int recent = p->active && now - p->last < 430;
    int repeat = recent && p->previous == k;
    p->run = recent && p->previous != k ? p->run + 1 : 1;
    p->rise = recent && p->velocity + 5 < v ? p->rise + 1 : 0;
    p->last = p->held_since = now;
    p->velocity = v;
    p->previous = k;
    p->active = 1;
    p->hold = 1;
    int cmd = k < 4 ? 12 : k < 9 ? 5 : 7;
    if (count == 1 && (v >= 114 || (repeat && k >= 9))) {
        cmd = 8;
        p->hold = 2;
    } else if (count >= 2) {
        cmd = 11;
        p->hold = 2;
    } else if (p->rise >= 2) {
        cmd = 9;
        p->hold = 2;
    } else if (p->run >= 3) {
        cmd = 6;
        p->hold = 2;
    } else if (k >= 9)
        p->hold = 2;
    team_command(s, cmd, v, now);
    if (cmd == 12) {
        flick(s, nearest(s, match.ball.p, 255), SHORT_PASS, v / 2);
        match_message("BUILD UP", s, now);
    }
    if (cmd == 6) {
        for (int i = 1; i <= 2; i++) {
            Piece *runner = &match.teams[s][i];
            if (match.chosen[s] != i)
                settle((Vec){clampf(match.ball.p.x + (s ? -1 : 1) * (i == 1 ? 28 : 12), 10, 170),
                             i == 1 ? 29 : 81},
                       runner);
        }
        match_message("TRIANGLE", s, now);
    }
    if (cmd == 9) {
        int partner = nearest(s, match.ball.p, match.chosen[s]);
        settle(add(match.ball.p, (Vec){s ? 12 : -12, 10}), &match.teams[s][partner]);
        match_message("PRESS", s, now);
    }
}
static void advance(uint32_t now)
{
    uint32_t dt = now - last_time;
    last_time = now;
    if (settings.mode != STUDIO) {
        int was = match.playing;
        advance_match(now);
        if (was && !match.playing) {
            stop_notes();
            finish_recording();
        }
    } else
        match.tick = now;
    if (!running()) {
        audio_run = 0;
        return;
    }
    audio_run = settings.mode != STUDIO;
    fraction += (dt > 500 ? 500 : dt) * settings.bpm * 24u;
    while (fraction >= 60000) {
        fraction -= 60000;
        ticks++;
        loop_step();
    }
    if (settings.mode == FLOW && !match.goal_hold)
        for (int s = 0; s < 2; s++) {
            Phrase *p = &phrase[s];
            if (p->hold == 1 && now - p->held_since >= 320) {
                int i = nearest(s, match.ball.p, 255);
                Vec target = add(match.ball.p, (Vec){s ? 8 : -8, 0});
                settle(target, &match.teams[s][i]);
                match_message("SHIELD", s, now);
                p->hold = 2;
            }
            if (p->active && !p->hold && now - p->last > 1700) {
                team_command(s, 12, 55, now);
                p->active = 0;
            }
        }
}
#endif
