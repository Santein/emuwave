/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VOLT_SQUAD_BAND_H
#define VOLT_SQUAD_BAND_H

typedef struct {
    uint8_t part, velocity, down;
    uint32_t order;
} Held;

static Held live_notes[128];
static uint32_t held_order;
static uint8_t sustain, transport, backing, mode, queued, energy[5];
static uint8_t backing_root = 40;
static uint32_t step_number = UINT32_MAX, assembly_start;
static float samples_left, samples_per_step, subdivision;
static uint8_t active_tempo;
static uint32_t charge[5];
static uint32_t gate_end[PARTS][128];

static uint8_t ensemble_mode(void) { return mode == MEGA || mode == DISASSEMBLING; }
static uint8_t in_transition(void) { return mode == ASSEMBLING || mode == DISASSEMBLING; }

static struct {
    uint8_t state, part;
    uint32_t from;
    Track track[PARTS];
    uint8_t open[PARTS][128]; /* note index plus one, zero for an untouched key */
} take;

typedef struct {
    uint8_t pulse[PARTS], drums[3], holding;
} Performance;

typedef struct {
    uint8_t running, mode, queued, step, record, record_part, record_bar, activity, loops;
    uint16_t assembly; /* 64 units per beat, in either direction */
    Performance performance;
    uint8_t frame, energy, ultimate, notes[5];
} Display;

static volatile Display view;
static volatile uint8_t save_request, save_ready;

static void clear_gate_times(uint8_t part)
{
    for (uint8_t k = 0; k < 128u; ++k)
        gate_end[part][k] = 0;
    release_part(part, LOOP);
}

static void update_backing_root(void)
{
    for (uint8_t k = 0; k < 128u; ++k) {
        if ((live_notes[k].velocity && (ensemble_mode() || live_notes[k].part != LIME)) ||
            (!(project.muted & (1u << RUBY)) && gate_end[RUBY][k]) ||
            (!(project.muted & (1u << AMBER)) && gate_end[AMBER][k])) {
            backing_root = (uint8_t)(36u + k % 12u);
            return;
        }
    }
}

static uint8_t active_take(void) { return take.state == REC_ACTIVE || take.state == REC_FULL; }

static uint8_t take_position(void)
{
    uint32_t offset = step_number - take.from;
    if (samples_left < 0.5f * subdivision)
        ++offset;
    unsigned q = 1u << project.grid;
    offset = (offset + q / 2) / q * q;
    return (uint8_t)(offset >= LOOP_STEPS ? LOOP_STEPS - 1u : offset);
}

static void close_note(uint8_t part, uint8_t key, uint8_t at)
{
    if (!active_take() || !take.open[part][key])
        return;
    LoopNote *n = &take.track[part].notes[take.open[part][key] - 1u];
    n->length = at > n->start ? at - n->start : 1;
    take.open[part][key] = 0;
}

static void record_note(uint8_t part, uint8_t key, uint8_t velocity)
{
    if (!transport || !active_take() || (take.part != PARTS && part != take.part))
        return;
    uint8_t at = take_position();
    close_note(part, key, at);
    if (take.track[part].count == LOOP_CAPACITY) {
        take.state = REC_FULL;
        return;
    }
    uint8_t index = take.track[part].count++;
    take.track[part].notes[index] = (LoopNote){at, key, velocity, 0};
    take.open[part][key] = index + 1u;
}

static void stop_audio_clock(void)
{
    transport = backing = 0;
    flam = 0;
    for (uint8_t p = 0; p < PARTS; ++p)
        clear_gate_times(p);
}

static uint8_t track_step(const Track *track)
{
    return (uint8_t)((step_number - track->phase) & (LOOP_STEPS - 1u));
}

static void play_loop_note(uint8_t part, LoopNote note, uint32_t until)
{
    gate_end[part][note.key] = until;
    part_on(part, note.key, note.velocity, LOOP);
}

static void start_audio_clock(void)
{
    if (transport)
        return;
    transport = 1;
    if (step_number == UINT32_MAX)
        return;
    /* Resume sustained notes from the current subdivision; one-shot drums wait for their next hit. */
    for (uint8_t part = 0; part < PARTS; ++part) {
        if (part == LIME)
            continue;
        const Track *track = &project.loop[part];
        uint8_t position = track_step(track);
        for (uint8_t j = 0; j < track->count; ++j) {
            LoopNote n = track->notes[j];
            if (n.start <= position && n.start + n.length > position)
                play_loop_note(part, n, step_number + n.start + n.length - position);
        }
    }
}

static void toggle_record(uint8_t part)
{
    if (take.state != REC_IDLE) {
        take.state = REC_IDLE;
        return;
    }
    take.state = REC_ARMED;
    take.part = ensemble_mode() ? PARTS : part;
    if (!transport && mode == SOLO)
        backing = 1;
    start_audio_clock();
}

static void toggle_assemble(void)
{
    if (queued) {
        queued = 0;
        return;
    }
    queued = mode == MEGA || mode == ASSEMBLING ? 2 : 1;
    if (queued == 1) {
        if (!project.loop[AZURE].count)
            release_part(AZURE, LOOP);
        if (!project.loop[LIME].count)
            release_part(LIME, LOOP);
    }
    start_audio_clock();
}

#include "routing.h"
static void record_step(void)
{
    if (take.state == REC_ARMED && !(step_number & 15)) {
        take.state = REC_ACTIVE;
        take.from = step_number;
        for (int p = 0; p < 5; p++) {
            Track *t = &take.track[p];
            t->count = 0;
            t->phase = step_number & 31;
            if (project.overdub) {
                *t = project.loop[p];
                if (t->phase != (step_number & 31)) {
                    for (int j = 0; j < t->count; j++) {
                        LoopNote *n = t->notes + j;
                        n->start = (n->start + 16) % 32;
                        if (n->start + n->length > 32)
                            n->length = 32 - n->start;
                    }
                    t->phase = step_number & 31;
                }
            }
            for (int k = 0; k < 128; k++)
                take.open[p][k] = 0;
            if (p == take.part || take.part == PARTS)
                for (int k = 0; k < 128; k++)
                    if (routed[p][k])
                        record_note(p, k, routed[p][k]);
        }
    } else if (active_take() && step_number - take.from >= LOOP_STEPS) {
        for (int p = 0; p < 5; p++)
            if (p == take.part || take.part == PARTS) {
                for (int k = 0; k < 128; k++)
                    close_note(p, k, 32);
                if (take.track[p].count) {
                    clear_gate_times(p);
                    project.loop[p] = take.track[p];
                }
            }
        take.state = REC_IDLE;
    }
}
static void pattern_step(void)
{
    for (uint8_t part = 0; part < PARTS; ++part) {
        const Track *track = &project.loop[part];
        if (!track->count)
            continue;
        uint8_t position = track_step(track);
        uint8_t released_mono = 0;
        for (uint8_t k = 0; k < 128u; ++k) {
            if (gate_end[part][k] && gate_end[part][k] == step_number) {
                gate_end[part][k] = 0;
                part_off(part, k, LOOP);
                if (part == AZURE || part == VIOLET)
                    released_mono = 1;
            }
        }
        if (released_mono) {
            Gate *g = part == AZURE ? &bass[LOOP].gate : &sax[LOOP].gate;
            if (!g->held) {
                for (uint8_t k = 0; k < 128u; ++k) {
                    uint8_t choice = part == AZURE ? k : 127u - k;
                    if (gate_end[part][choice]) {
                        part_on(part, choice, 94, LOOP);
                        break;
                    }
                }
            }
        }
        for (uint8_t j = 0; j < track->count; ++j) {
            LoopNote n = track->notes[j];
            if (n.start == position)
                play_loop_note(part, n, step_number + n.length);
        }
    }
}

typedef struct {
    uint16_t kick, snare, hat, crash;
} Groove;
static const Groove grooves[] = {
    {0x4a49u, 0x1010u, 0x5555u, 0x0001u},
    {0x9355u, 0x1010u, 0xffffu, 0x0101u},
    {0x2141u, 0x0100u, 0x4545u, 0x0001u},
};

static void backing_step(Groove groove, uint8_t tick, uint8_t style)
{
    uint16_t bit = (uint16_t)(1u << tick);
    if (!project.loop[LIME].count) {
        if (groove.kick & bit)
            drum_hit(KICK, 106, LOOP);
        if (groove.snare & bit)
            drum_hit(SNARE, 111, LOOP);
        if (groove.hat & bit)
            drum_hit(CLOSED_HAT, (tick & 3u) == 0 ? 80 : 54, LOOP);
        if (groove.crash & bit)
            drum_hit(CRASH, 76, LOOP);
    }
    if (!project.loop[AZURE].count) {
        if (!(groove.kick & bit) && (tick & 3u) == 3u) {
            bass[LOOP].gate.held = 0;
        } else if ((groove.kick & bit) || (tick & 3u) == 0) {
            uint8_t interval = tick == 14u ? 7 : tick == 10u && style == CHASE ? 12 : 0;
            part_on(AZURE, (uint8_t)(backing_root + interval), (tick == 0 ? 104 : 86) * project.backing / 100,
                    LOOP);
        }
    }
}

static void advance_step(uint8_t style)
{
    ++step_number;
    uint8_t tick = (uint8_t)(step_number & 15u);
    if (in_transition() && overdrive && !(tick & 3))
        start_cue(IMPACT_CUE);
    if (in_transition() && step_number - assembly_start >= 16u)
        revoice(mode == ASSEMBLING ? MEGA : SOLO);
    if (!tick && queued && !in_transition()) {
        mode = queued == 1 ? ASSEMBLING : DISASSEMBLING;
        assembly_start = step_number;
        queued = 0;
    }
    record_step();
    pattern_step();
    update_backing_root();
    if (project.auto_band && backing && project.backing && mode == SOLO && queued != 1)
        backing_step(grooves[style], tick, style);
    rhythm_step();
    subdivision = samples_per_step * (1 + ((step_number & 1) ? -1 : 1) * project.swing * .0035f);
    samples_left += subdivision;
}

static void render(int32_t *out, uint32_t frames)
{
    if (active_tempo != project.tempo) {
        float length = RATE * 15.0f / project.tempo;
        if (active_tempo) {
            samples_left *= length / samples_per_step;
            subdivision *= length / samples_per_step;
        } else
            subdivision = length;
        samples_per_step = length;
        active_tempo = project.tempo;
    }
    handle_events();
    uint8_t style = project.groove;
    for (uint8_t p = 0; p < PARTS; ++p) {
        target_level[p] = (project.muted & (1u << p)) ? 0.0f : project.level[p] * 0.01f;
        mix_tone[p] = project.tone[p] * 0.01f;
    }
    parameters(frames);
    for (uint32_t i = 0; i < frames; ++i) {
        if (transport && --samples_left <= 0.0f)
            advance_step(style);
        if (!transport && --free_left <= 0) {
            free_left = samples_per_step;
            rhythm_step();
        }
        gate_age++;
        if (shortest_gate && !--shortest_gate)
            expire();
        audio_mix(out + i * 2u);
    }
    uint8_t activity = 0, loops = 0;
    Performance motion = {.pulse = {0}};
    for (uint8_t p = 0; p < PARTS; ++p) {
        if (project.loop[p].count)
            loops |= (uint8_t)(1u << p);
        if (attacks[p] && project.level[p] && !(project.muted & (1u << p))) {
            activity |= (uint8_t)(1u << p);
            motion.pulse[p] = (uint8_t)((attacks[p] * 15u + PERFORMANCE_SAMPLES - 1u) / PERFORMANCE_SAMPLES);
        }
        attacks[p] = attacks[p] > frames ? (uint16_t)(attacks[p] - frames) : 0;
    }
    for (uint8_t i = 0; i < 3; ++i) {
        if (activity & (1u << LIME))
            motion.drums[i] =
                (uint8_t)((drum_attacks[i] * 15u + PERFORMANCE_SAMPLES - 1u) / PERFORMANCE_SAMPLES);
        drum_attacks[i] = drum_attacks[i] > frames ? (uint16_t)(drum_attacks[i] - frames) : 0;
    }
    if ((sax[LIVE].gate.held || sax[LOOP].gate.held) && project.level[VIOLET] &&
        !(project.muted & (1u << VIOLET)))
        motion.holding |= (uint8_t)(1u << VIOLET);
    if (save_request && !save_ready) {
        flash_copy = project;
        save_request = 0;
        __asm__ volatile("" ::: "memory");
        save_ready = 1;
    }
    uint16_t phase = 0;
    if (in_transition()) {
        float progress = (float)(step_number - assembly_start) + (1.0f - samples_left / subdivision);
        if (progress < 0.0f)
            progress = 0.0f;
        phase = (uint16_t)(progress * 16.0f);
    }
    uint8_t rec_bar = active_take() && step_number - take.from >= 16u ? 1u : 0u;
    Display next = (Display){transport,  mode,      queued,  (uint8_t)(step_number & 31u),
                             take.state, take.part, rec_bar, activity,
                             loops,      phase,     motion,  0,
                             0,          0,         {0}};
    next.frame = transport ? (step_number & 31) * 2 + (samples_left < subdivision * .5f) : 0;
    int total = 0;
    for (int p = 0; p < 5; p++) {
        next.notes[p] = last_note[p];
        if (activity & (1 << p)) {
            energy_age[p] = 0;
            if (energy[p] < 20) {
                charge[p] += frames;
                if (charge[p] >= 1800) {
                    energy[p]++;
                    charge[p] -= 1800;
                }
            }
        } else {
            energy_age[p] += frames;
            if (energy[p] && energy_age[p] > 22050) {
                energy[p]--;
                energy_age[p] = 0;
            }
        }
        total += energy[p];
    }
    next.energy = total;
    if (mode == SOLO && !queued)
        overdrive = 0;
    else if (total == 100 && !overdrive) {
        overdrive = 1;
        start_cue(IMPACT_CUE);
    } else if (mode == MEGA && total < 65)
        overdrive = 0;
    next.ultimate = overdrive;
    view = next;
}

#endif
