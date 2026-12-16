/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef VOLT_SQUAD_PROJECT_H
#define VOLT_SQUAD_PROJECT_H

#define RATE 44100.0f
#define NO_KEY 255u
#define LOOP_STEPS 32u
#define LOOP_CAPACITY 80u

enum { RUBY, AZURE, LIME, AMBER, VIOLET, PARTS };
enum { LIVE, LOOP, SOURCES };
enum { DRIVE, CHASE, FINALE, GROOVES };
enum { SOLO, ASSEMBLING, MEGA, DISASSEMBLING };
enum { REC_IDLE, REC_ARMED, REC_ACTIVE, REC_FULL };
enum {
    NOTE_ON = 1,
    NOTE_OFF,
    PANIC,
    PEDAL,
    TRANSPORT,
    RECORD,
    UNITE,
    BEND,
    VOLUME,
    SHIFT_CUE,
    IMPACT_CUE,
    CLEAR_TRACK,
    REWIND,
    REVOICE
};

typedef struct {
    uint8_t start, key, velocity, length;
} LoopNote;

typedef struct {
    uint8_t count, phase;
    LoopNote notes[LOOP_CAPACITY];
} Track;

#define PROJECT_MAGIC 0x33544c56u
#define LEGACY_MAGIC 0x32544c56u
typedef struct {
    uint32_t magic;
    uint8_t selected, octave, tempo, groove, muted;
    uint8_t level[PARTS], tone[PARTS];
    Track loop[PARTS];
    uint8_t padding[3];
    uint8_t variant[5], engine[5], pan[5], character[5], expression[5], drive[5];
    uint8_t env[5][4], lfo[5][4], fx[4], arp[4];
    uint8_t preset, form, auto_band, scale, arp_on, arp_type, fx_type, overdub, swing, grid, backing, boost;
} Project;
#define OLD_SIZE __builtin_offsetof(Project, variant)
_Static_assert(OLD_SIZE == 1632 && sizeof(Project) <= HB_BANK_MAX, "bank");
#define ALL_FIVE(a) {a, a, a, a, a}
#define ENV_INIT {0, 20, 78, 16}
#define LFO_INIT {40, 4, 0, 0}

static const Project defaults = {
    .magic = PROJECT_MAGIC,
    .octave = 2,
    .tempo = 150,
    .groove = DRIVE,
    .engine = {9, 8, 11, 0, 10},
    .pan = {35, 50, 50, 68, 58},
    .character = ALL_FIVE(52),
    .expression = ALL_FIVE(25),
    .drive = {68, 19, 10, 9, 10},
    .env = {ENV_INIT, ENV_INIT, ENV_INIT, ENV_INIT, ENV_INIT},
    .lfo = {LFO_INIT, LFO_INIT, LFO_INIT, LFO_INIT, LFO_INIT},
    .fx = {23, 9, 12, 16},
    .arp = {1, 67, 1, 18},
    .auto_band = 1,
    .backing = 82,
    .grid = 0,
    .level = {78, 70, 72, 66, 65},
    .tone = {61, 58, 60, 57, 55},
};
static Project project;
static Project flash_copy;

static uint8_t valid_project(void)
{
    if (project.form >= 20 || project.preset >= 20 || project.arp_type >= 4 || project.scale >= 5 ||
        project.fx_type >= 4 || project.grid > 2 || project.arp[0] > 3 || project.arp[2] > 3)
        return 0;
    for (int p = 0; p < 5; p++)
        if (project.variant[p] > 3 || project.engine[p] >= 20 || project.lfo[p][2] > 3 ||
            project.lfo[p][3] > 3)
            return 0;
    for (unsigned i = OLD_SIZE; i < sizeof project; i++)
        if (((uint8_t *)&project)[i] > 100)
            return 0;
    if (project.magic != PROJECT_MAGIC || project.selected >= PARTS || project.octave > 4 ||
        project.tempo < 65 || project.tempo > 190 || project.groove >= GROOVES ||
        project.muted >= 1u << PARTS)
        return 0;
    for (uint8_t i = 0; i < PARTS; ++i) {
        const Track *track = &project.loop[i];
        if (project.level[i] > 100 || project.tone[i] > 100 || track->count > LOOP_CAPACITY ||
            (track->phase != 0 && track->phase != 16))
            return 0;
        for (uint8_t j = 0; j < track->count; ++j) {
            LoopNote n = track->notes[j];
            if (n.start >= LOOP_STEPS || n.key > 127 || !n.velocity || n.velocity > 127 || !n.length ||
                n.length > LOOP_STEPS - n.start)
                return 0;
        }
    }
    return 1;
}

typedef struct {
    uint8_t kind, a, b, part;
} Event;
#define QUEUE_SIZE 64u
static Event events[QUEUE_SIZE];
static volatile uint32_t write_event, read_event;
static volatile uint8_t emergency_release;

static void post(uint8_t kind, uint8_t a, uint8_t b)
{
    uint32_t slot = write_event;
    if (slot - read_event == QUEUE_SIZE) {
        if (kind == NOTE_OFF || kind == PANIC || kind == PEDAL)
            emergency_release = 1;
        return;
    }
    events[slot % QUEUE_SIZE] = (Event){kind, a, b, project.selected};
    __asm__ volatile("" ::: "memory");
    write_event = slot + 1u;
}

#endif
