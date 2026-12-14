/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NIGHT_DRIVE_WORLD_H
#define NIGHT_DRIVE_WORLD_H

enum { CITY, COAST, TUNNEL, ROUTES };
#define CELLS 12u
#define CELL (8u * 256u)
#define ROAD_SPEED 11u

typedef struct {
    uint8_t shore, towers, canopy, gantry;
} Section;

static Section world[CELLS];
static uint32_t traveled, course_cell, handled_scene, last_step;
static uint8_t course_ready, destination, was_running;
static uint8_t percussion_latch;
static int32_t motion[SOUNDS];

static uint8_t cap_byte(unsigned v) { return v > 255u ? 255u : (uint8_t)v; }

static Section design_section(void)
{
    unsigned bass = (unsigned)(motion[BASS] >> 8);
    unsigned lead = (unsigned)(motion[LEAD] >> 8);
    unsigned pad = (unsigned)(motion[PAD] >> 8);
    unsigned opening = 2u*pad + (destination == COAST ? 190u : 0u);
    unsigned height = lead + (destination == CITY ? 36u : 20u);
    unsigned enclosure = bass + (destination == TUNNEL ? 126u : 0u);
    return (Section){cap_byte(opening),cap_byte(height),cap_byte(enclosure),percussion_latch};
}

static const Section *ahead(unsigned cell)
{
    return &world[(course_cell+cell)%CELLS];
}

static void advance_course(uint32_t dt,uint32_t levels,uint8_t play,uint32_t step)
{
    uint8_t bar = play && was_running && step/16u != last_step/16u;
    was_running = play;
    last_step = step;
    if (handled_scene != next_scene && (!play || bar)) {
        uint32_t skips = next_scene-handled_scene;
        destination = (uint8_t)((destination+skips%ROUTES)%ROUTES);
        handled_scene = next_scene;
    }
    for (unsigned i = 0; i < SOUNDS; ++i) {
        uint8_t level = (uint8_t)(levels >> (i*8u));
        int32_t target = (int32_t)level * 256;
        int time = target > motion[i] ? 290 : 560;
        motion[i] += (target-motion[i])*(int32_t)dt/time;
    }
    uint8_t drums = (uint8_t)(levels >> (8u*KIT));
    if (drums > percussion_latch) percussion_latch = drums;
    if (!course_ready) {
        for (unsigned i = 0; i < CELLS; ++i) world[i] = design_section();
        course_ready = 1;
    }
    uint32_t remainder = traveled % CELL;
    traveled += dt*ROAD_SPEED;
    // The section behind the car is recycled beyond the furthest visible section.
    if (remainder+dt*ROAD_SPEED >= CELL) {
        world[course_cell%CELLS] = design_section();
        ++course_cell;
        percussion_latch = 0;
    }
}

static uint8_t district(const Section *section)
{
    if (section->canopy >= 70u) return TUNNEL;
    if (section->shore >= 72u) return COAST;
    return CITY;
}

#endif
