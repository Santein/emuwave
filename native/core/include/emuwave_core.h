// Emuwave's emulator core (native/core, Rust): the FM-1 machine on an engine thread, and its front panel.
#pragma once
#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

typedef struct {
    bool booted;
    bool halted;
    uint64_t ms;
    float speed;
    float load;
    uint64_t starved;
    uint64_t boots;
    uint64_t lcd_rev;
} EwStats;

void ew_start(uint32_t lead_frames);
void ew_set_lead(uint32_t lead_frames);
int32_t ew_boot(const uint8_t *pkg, size_t pkg_len, const uint8_t *sectors, size_t sectors_len, uint32_t mhz,
                uint32_t script_ms, const uint8_t *script, size_t script_len);
void ew_key(uint32_t id, bool down);
void ew_enc(uint32_t enc, int32_t clicks);
void ew_pot(uint32_t value);
void ew_midi(const uint8_t *bytes, size_t len);
void ew_pull(float *left, float *right, uint32_t n);
void ew_view(uint16_t *lcd, float *leds, EwStats *stats);
size_t ew_halt_message(char *buf, size_t cap);
uint64_t ew_save_revision(void);
size_t ew_save_copy(uint8_t *buf, size_t cap);

uint32_t ew_panel_width(void);
uint32_t ew_panel_height(void);
uint32_t ew_panel_theme_count(void);
const char *ew_panel_theme_name(uint32_t i);
void ew_panel_draw(uint32_t theme, const uint16_t *lcd, const float *leds, const uint8_t *down, const int32_t *enc,
                   const uint32_t *turning, uint32_t pot, uint32_t *out);
int32_t ew_panel_hit(float x, float y);
uint32_t ew_panel_enc_id(uint32_t i);
