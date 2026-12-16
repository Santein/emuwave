/* SPDX-License-Identifier: GPL-3.0-only */
/* Audio-thread routing. Record only the notes actually assigned to each part. */
static uint8_t routed[5][128], wanted[5][128];
static uint32_t energy_age[5], clock16, shortest_gate, gate_age, press_time[128], last_press;
static float free_left;
static int relay, arp_pos, phrase_root = -1, previous_key, fast, phrase_length;
static uint32_t last_tap, previous_release;
typedef struct {
    uint8_t part, key, velocity;
    uint32_t due;
} Echo;
static Echo answers[48];
typedef struct {
    uint8_t part, key;
    uint32_t end;
} Timed;
static Timed timed[40];

static int safe(int k) { return k < 0 ? 0 : k > 127 ? 127 : k; }
static int tune(int n)
{
    static const uint8_t map[][12] = {{0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11},
                                      {0, 0, 2, 3, 3, 5, 5, 7, 8, 8, 10, 10},
                                      {0, 0, 2, 2, 4, 5, 5, 7, 7, 9, 9, 11},
                                      {0, 0, 2, 3, 3, 5, 5, 7, 7, 9, 10, 10},
                                      {0, 0, 0, 3, 3, 5, 5, 7, 7, 7, 10, 10}};
    int d = (n + 8) % 12;
    return safe(n - d + map[project.scale][d]);
}
static void off(int p, int k)
{
    part_off(p, k, LIVE);
    close_note(p, k, take_position());
    routed[p][k] = 0;
}
static void fire(int p, int k, int v)
{
    k = safe(k);
    v = safe(v);
    if (!v)
        v = 1;
    part_on(p, k, v, LIVE);
    record_note(p, k, v);
    if (p == LIME)
        close_note(p, k, take_position());
}
static void hit(int p, int k, int v, int gate)
{
    k = safe(k);
    if (p == LIME) {
        fire(p, k, v);
        return;
    }
    uint32_t length = (uint32_t)(samples_per_step * gate * .01f) + 1;
    for (int i = 0; i < 40; i++)
        if (timed[i].end && timed[i].part == p && timed[i].key == k)
            timed[i].end = 0;
    for (int i = 0; i < 40; i++)
        if (!timed[i].end) {
            timed[i] = (Timed){p, k, gate_age + length};
            if (!shortest_gate || length < shortest_gate)
                shortest_gate = length;
            fire(p, k, v);
            break;
        }
}
static void expire(void)
{
    for (int i = 0; i < 40; i++)
        if (timed[i].end) {
            Timed *e = timed + i;
            int left = (int)(e->end - gate_age);
            if (left <= 0) {
                if (!routed[e->part][e->key])
                    off(e->part, e->key);
                e->end = 0;
            } else if (!shortest_gate || (unsigned)left < shortest_gate)
                shortest_gate = left;
        }
}
static void reply(int p, int k, int v, int delay)
{
    for (int i = 0; i < 48; i++)
        if (!answers[i].velocity) {
            answers[i] = (Echo){p, safe(k), safe(v), clock16 + delay};
            return;
        }
}
static void clear_live(void)
{
    for (int k = 0; k < 128; k++)
        live_notes[k].velocity = 0;
    for (int p = 0; p < 5; p++) {
        for (int k = 0; k < 128; k++) {
            routed[p][k] = 0;
            close_note(p, k, take_position());
        }
        release_part(p, LIVE);
    }
    for (int i = 0; i < 40; i++)
        timed[i].end = 0;
    for (int i = 0; i < 48; i++)
        answers[i].velocity = 0;
    sustain = fast = arp_pos = shortest_gate = phrase_length = 0;
    phrase_root = -1;
}
static void want(int p, int k, int velocity) { wanted[p][safe(k)] = velocity; }
static int zone(int key)
{
    int z = key - 29 - project.octave * 12;
    return z < 0 ? 0 : z > 26 ? 26 : z;
}
static void route(int pressed, int lifted)
{
    int inputs[128], count = 0, vel = 0, lo = 0, hi = 0;
    for (int p = 0; p < 5; p++)
        for (int k = 0; k < 128; k++)
            wanted[p][k] = 0;
    for (int k = 0; k < 128; k++)
        if (live_notes[k].velocity) {
            inputs[count++] = k;
            if (live_notes[k].velocity > vel)
                vel = live_notes[k].velocity;
        }
    if (count) {
        lo = tune(inputs[0]);
        hi = tune(inputs[count - 1]);
    }
    int m = project.form, n = pressed >= 0 ? tune(pressed) : lo;
    int v = pressed >= 0 ? live_notes[pressed].velocity : vel;
    if (!ensemble_mode()) {
        for (int i = 0; i < count; i++) {
            int k = inputs[i], p = live_notes[k].part;
            if (project.arp_on && p == project.selected)
                continue;
            if (p == LIME) {
                if (pressed == k)
                    fire(p, k, v);
            } else
                want(p, tune(k), live_notes[k].velocity);
        }
    } else if (m < 4 && count) {
        want(RUBY, lo, vel);
        want(AZURE, m == 1 ? lo : lo - 12, vel);
        want(VIOLET, m == 1 ? hi + 12 : m == 3 ? tune(hi + 4) : hi, vel);
        for (int i = 0; i < count; i++)
            want(AMBER, tune(inputs[i]), live_notes[inputs[i]].velocity);
        if (m == 2) {
            want(RUBY, lo + 12, vel);
            want(AMBER, lo + 7, vel);
            want(AMBER, hi + 12, vel);
        }
        if (m == 3) {
            want(AMBER, tune(lo + 7), vel);
            want(AMBER, tune(lo + 12), vel);
        }
        if (pressed >= 0)
            fire(LIME, m == 1 ? 62 : 60, v);
    } else if (m == 4) {
        if (lifted >= 0) {
            int strength = 40 + (gate_age - press_time[lifted]) / 650;
            for (int p = 0; p < 5; p++)
                hit(p, p == LIME ? 70 : tune(lifted), safe(strength), 160);
        }
    } else if (m >= 5 && m < 10) {
        for (int i = 0; i < count; i++) {
            int k = inputs[i], a = tune(k), z = zone(k), b = live_notes[k].velocity;
            if (m == 5) {
                int p = z < 5 ? 2 : z < 10 ? 1 : z < 16 ? 0 : z < 22 ? 3 : 4;
                if (p == 2) {
                    if (k == pressed)
                        fire(2, ((int[]){60, 62, 64, 65, 70})[z], b);
                } else
                    want(p, a, b);
            }
            if (m == 6) {
                if (z < 5) {
                    if (k == pressed)
                        fire(2, 60 + z * 2, b);
                } else if (z < 12)
                    want(1, a, b);
                else {
                    want(0, a, b);
                    want(3, a, b);
                    if (b > 105)
                        want(4, a, b);
                }
            }
            if (m == 7) {
                if (z < 13) {
                    want(1, a, b);
                    want(3, a, b);
                    want(3, a + 7, b);
                } else
                    want(0, a, b);
            }
            if (m == 8) {
                if (z < 13) {
                    want(0, a, b);
                    want(1, a, b);
                } else {
                    want(4, a, b);
                    want(3, tune(a + 4), b);
                    if (k == pressed)
                        fire(2, 62, b);
                }
            }
            if (m == 9) {
                want(z < 13 ? 0 : 4, a, b);
                want(1, lo - 12, vel);
                want(3, lo, vel);
            }
        }
    } else if (m >= 15 && m <= 18) {
        if (m == 18) {
            if (pressed >= 0) {
                int p = relay++ % 5;
                hit(p, n, v, 180);
            }
        } else {
            for (int i = 0; i < count; i++)
                want(0, tune(inputs[i]), vel);
            if (pressed >= 0) {
                if (m == 15)
                    reply(4, n, v, 4);
                if (m == 16)
                    for (int p = 1; p < 5; p++)
                        reply(p, n + (p == 1 ? -12 : p == 4 ? 12 : 0), v, 2 * p);
                if (m == 17) {
                    if (phrase_root < 0)
                        phrase_root = n;
                    hit(4, tune(safe(2 * phrase_root - n)), v, 175);
                }
            }
        }
    } else if (m == 19) {
        if (count) {
            want(4, hi, vel);
            if (count >= 2 || fast) {
                want(0, lo, vel);
                want(1, lo - 12, vel);
                if (count == 2 && !fast)
                    want(0, lo + 7, vel);
            }
            if (count >= 3 || fast) {
                for (int i = 0; i < count; i++)
                    want(3, tune(inputs[i]), vel);
            }
            if (pressed >= 0 && (v >= 115 || count >= 3 || fast))
                fire(2, v >= 115 ? 70 : 60, v);
            if (pressed >= 0 && phrase_length >= 3 && count == 1)
                hit((phrase_length % 2) ? 0 : 3, n, v, 70);
        } else if (lifted >= 0) {
            if (gate_age - press_time[lifted] < RATE * .13f)
                hit(0, tune(lifted), 75, 28);
            if (phrase_length > 1)
                reply(4, tune(lifted), 75, 4);
            if (gate_age - previous_release < 1400)
                hit(2, 70, 100, 60);
        }
    }
    for (int p = 0; p < 5; p++) {
        // Monophonic parts retain the lowest bass and highest wind note.
        if (p == AZURE || p == VIOLET) {
            int chosen = -1;
            uint32_t recent = 0;
            for (int k = 0; k < 128; k++)
                if (wanted[p][k]) {
                    if (ensemble_mode()) {
                        if (chosen < 0 || p == VIOLET)
                            chosen = k;
                    } else if (chosen < 0 || live_notes[k].order > recent) {
                        chosen = k;
                        recent = live_notes[k].order;
                    }
                }
            for (int k = 0; k < 128; k++)
                if (k != chosen)
                    wanted[p][k] = 0;
        }
        int reset = 0;
        for (int k = 0; k < 128; k++)
            if (routed[p][k] && !wanted[p][k]) {
                int legato = 0;
                if (p == AZURE || p == VIOLET)
                    for (int j = 0; j < 128; j++)
                        if (wanted[p][j])
                            legato = 1;
                if (legato) {
                    close_note(p, k, take_position());
                    routed[p][k] = 0;
                } else
                    off(p, k);
                reset = 1;
            }
        for (int k = 0; k < 128; k++)
            if (wanted[p][k] && (!routed[p][k] || (reset && (p == 1 || p == 4)))) {
                routed[p][k] = wanted[p][k];
                fire(p, k, wanted[p][k]);
            }
    }
}
static void revoice(uint8_t next)
{
    mode = next;
    for (int i = 0; i < 48; i++)
        answers[i].velocity = 0;
    route(-1, -1);
}
static void rhythmic(int first)
{
    int notes[128], count = 0, v = 0;
    for (int k = 0; k < 128; k++)
        if (live_notes[k].velocity && (ensemble_mode() || project.selected == live_notes[k].part)) {
            notes[count++] = tune(k);
            v = live_notes[k].velocity;
        }
    if (!count)
        return;
    if (!first && gate_age - last_tap < samples_per_step * .35f)
        return;
    last_tap = gate_age;
    int t = first       ? 0
            : transport ? step_number & 15
                        : clock16 & 15,
        lo = notes[0], hi = notes[count - 1], m = project.form;
    if (project.arp_on) {
        int rate = 1 << project.arp[0];
        if (!(t % rate)) {
            int j = arp_pos++ % count;
            if (project.arp_type == 1)
                j = count - 1 - j;
            if (project.arp_type == 2 && count > 1) {
                j = (arp_pos - 1) % (2 * count - 2);
                if (j >= count)
                    j = 2 * count - 2 - j;
            }
            if (project.arp_type == 3)
                j = (rng >> 12) % count;
            hit(project.selected, notes[j] + 12 * ((arp_pos - 1) / count % (project.arp[2] + 1)),
                v + (t % 4 ? 0 : project.arp[3]), (project.arp[1] + 1) * rate);
        }
    }
    if (!ensemble_mode())
        return;
    if (m == 19) {
        if (count < 2 || gate_age - last_press < RATE * .38f)
            return;
        m = 10;
    }
    if (m < 10 || m > 14)
        return;
    int play = m == 10   ? t % 2 == 0
               : m == 11 ? t % 4 != 1
               : m == 12 ? (0x9a52 >> t) & 1
               : m == 13 ? 1
                         : t % 4 == 0;
    if (play) {
        hit(1, lo - 12 + (m == 12 && t % 2 ? 12 : 0), v, m == 14 ? 250 : 68);
        if (count >= 2)
            hit(0, m == 13 ? notes[t % count] : lo, v, m == 11 ? 36 : 78);
        if (count >= 3) {
            if (m == 13)
                hit(3, notes[(t + 1) % count], v, 90);
            else if (t % 4 == 0 || m == 12)
                for (int k = 0; k < count && k < 3; k++)
                    hit(3, notes[k], v, m == 12 ? 40 : 350);
        }
        if (count >= 4)
            hit(4, m == 12 ? hi : notes[(t + 2) % count], v, 85);
    }
    if (play || !(t % 4))
        fire(2,
             count >= 5 && t >= 12 ? 65 + t % 3
             : m == 14             ? (t == 8 ? 62 : 60)
             : t % 8 == 4          ? 62
             : t % 4 && m != 11    ? 64
                                   : 60,
             v);
}
static void rhythm_step(void)
{
    clock16++;
    rhythmic(0);
    for (int i = 0; i < 48; i++) {
        Echo *e = answers + i;
        if (e->velocity && e->due == clock16) {
            hit(e->part, e->key, e->velocity, 117);
            e->velocity = 0;
        }
    }
}
static void leave_key(int key)
{
    live_notes[key].velocity = 0;
    route(-1, key);
    previous_release = gate_age;
}
static void handle_events(void)
{
    while (read_event != write_event) {
        uint32_t i = read_event;
        __asm__ volatile("" ::: "memory");
        Event e = events[i % QUEUE_SIZE];
        __asm__ volatile("" ::: "memory");
        read_event = i + 1;
        switch (e.kind) {
        case NOTE_ON: {
            int elapsed = gate_age - last_press;
            if (live_notes[e.a].velocity)
                leave_key(e.a);
            fast = phrase_length && elapsed >= 0 && elapsed < RATE * .16f;
            if (!phrase_length || elapsed < 0 || elapsed > RATE * .55f) {
                phrase_root = -1;
                phrase_length = 0;
            }
            if (ensemble_mode() && project.form == 19) {
                for (int j = 0; j < 48; j++)
                    answers[j].velocity = 0;
                if (fast && previous_key == e.a)
                    fire(2, 60, e.b);
            }
            previous_key = e.a;
            phrase_length++;
            press_time[e.a] = last_press = gate_age;
            live_notes[e.a] = (Held){e.part, e.b, 1, ++held_order};
            route(e.a, -1);
            rhythmic(1);
            break;
        }
        case NOTE_OFF:
            if (live_notes[e.a].velocity) {
                live_notes[e.a].down = 0;
                if (!sustain || (!ensemble_mode() && live_notes[e.a].part == LIME))
                    leave_key(e.a);
            }
            break;
        case PANIC:
            clear_live();
            break;
        case PEDAL:
            sustain = e.a;
            if (!sustain)
                for (int k = 0; k < 128; k++)
                    if (live_notes[k].velocity && !live_notes[k].down)
                        leave_key(k);
            break;
        case CLEAR_TRACK:
            take.state = REC_IDLE;
            for (int p = 0; p < 5; p++)
                if (p == e.part || e.a) {
                    clear_gate_times(p);
                    project.loop[p].count = 0;
                }
            break;
        case REWIND:
            if (in_transition())
                revoice(mode == ASSEMBLING ? MEGA : SOLO);
            stop_audio_clock();
            step_number = UINT32_MAX;
            samples_left = 0;
            take.state = REC_IDLE;
            clock16 = 0;
            backing = 1;
            start_audio_clock();
            break;
        case TRANSPORT:
            if (e.a == 2 ? !transport : e.a) {
                backing = 1;
                start_audio_clock();
            } else
                stop_audio_clock();
            break;
        case RECORD:
            toggle_record(e.part);
            break;
        case UNITE:
            toggle_assemble();
            break;
        case REVOICE:
            revoice(mode);
            if ((!project.auto_band || !project.backing) && !project.loop[1].count)
                release_part(1, LOOP);
            break;
        case BEND:
            wheel = 1 + ((int)(e.a | (e.b << 7)) - 8192) * (.114f / 8192);
            break;
        case VOLUME:
            gain_cc = e.a / 127.f;
            break;
        case SHIFT_CUE:
        case IMPACT_CUE:
            start_cue(e.kind);
            break;
        }
    }
    if (emergency_release) {
        clear_live();
        emergency_release = 0;
    }
    update_backing_root();
}
