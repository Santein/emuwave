/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NIGHT_DRIVE_PATCH_H
#define NIGHT_DRIVE_PATCH_H

enum {
    ANALOG, PWM, HARD_SYNC, WAVEFOLD, FM, FM_FEEDBACK, FM_PARALLEL, FM_STACK,
    WAVE, PHASE_DISTORTION, ADDITIVE, RING_MOD, STRING_PLUCK, MODAL_BELL, REED_GUIDE,
    FORMANT, FILTERED_NOISE, CLOCKED_NOISE, GRANULAR, PCM, ALGORITHMS
};
enum { SHORT, CLASSIC, LONG, ENVELOPES };
enum { CHROMATIC, E_MINOR, E_DORIAN, SCALES };
enum { CRUISE, CHASE, AFTERHOURS, PATTERNS };
enum {
    SUB_BASS, PICK_BASS, OCTAVE_BASS, GLIDE_BASS,
    SOLO_LEAD, BRASS_STAB, NEON_PLUCK, VOX_LEAD,
    STRINGS, AIR_PAD, CHOIR, NIGHT_KEYS,
    FULL_KIT, KICKS, CLAPS_SNARES, HATS_CYMBALS,
    STACK, SPLIT, PULSE, RESPONSE, SELECTIONS
};
#define INSTRUMENTS STACK
#define INSTRUMENTS_PER_STEM 4u

static const char *const selections[SELECTIONS] = {
    "SUB BASS", "PICK BASS", "OCTAVE BASS", "GLIDE BASS",
    "SOLO LEAD", "BRASS STAB", "NEON PLUCK", "VOX LEAD",
    "STRINGS", "AIR PAD", "CHOIR", "NIGHT KEYS",
    "FULL KIT", "KICKS", "CLAPS & SNARES", "HATS & CYMBALS",
    "STACK", "SPLIT", "PULSE", "CALL & RESPONSE",
};
static const char *const algorithms[ALGORITHMS] = {
    "SUBTRACTIVE", "PWM", "HARD SYNC", "WAVEFOLD",
    "FM 2-OP", "FM FEEDBACK", "FM PARALLEL", "FM STACK",
    "WAVETABLE", "PHASE DISTORT", "ADDITIVE", "RING MOD",
    "STRING PLUCK", "MODAL BELL", "REED WAVEGUIDE", "FORMANT VOICE",
    "FILTERED NOISE", "CLOCKED NOISE", "GRANULAR", "ONE-SHOT PCM",
};
static const char *const envelopes[] = {"SHORT","CLASSIC","LONG"};
static const char *const scales[] = {"CHROMATIC","E MINOR","E DORIAN"};
static const char *const grooves[] = {"CRUISE","CHASE","HALF TIME"};

static uint8_t stem_of(uint8_t instrument) { return instrument/INSTRUMENTS_PER_STEM; }

typedef struct {
    uint8_t tone, delay, bpm, drums;
    uint8_t algorithm[SOUNDS];
    uint8_t envelope, scale, groove, lfo, fx, arp;
} Patch;

typedef struct {
    const char *name;
    Patch patch;
    uint8_t selection;
    uint8_t instruments[SOUNDS];
} Preset;

#define PRESET_COUNT 20
#define PRESET(name,tone,delay,bpm,drums,b,l,p,k,env,scale,groove,lfo,selected,bi,li,pi,ki) \
    {name,{tone,delay,bpm,drums,{b,l,p,k},env,scale,groove,lfo,1,0},selected,{bi,li,pi,ki}}
static const Preset presets[PRESET_COUNT] = {
    PRESET("MIDNIGHT RUN",54,24,116,68,ANALOG,ANALOG,ANALOG,ANALOG,CLASSIC,CHROMATIC,CRUISE,0,SUB_BASS,SUB_BASS,SOLO_LEAD,STRINGS,FULL_KIT),
    PRESET("WET ASPHALT",43,37,112,62,PWM,PHASE_DISTORTION,WAVE,ANALOG,CLASSIC,E_MINOR,CRUISE,1,STACK,PICK_BASS,SOLO_LEAD,AIR_PAD,FULL_KIT),
    PRESET("CROSS TOWN",68,22,121,73,HARD_SYNC,RING_MOD,ADDITIVE,PCM,SHORT,E_DORIAN,CHASE,0,BRASS_STAB,OCTAVE_BASS,BRASS_STAB,NIGHT_KEYS,FULL_KIT),
    PRESET("NIGHT SIGNAL",57,38,105,66,FM_FEEDBACK,FORMANT,FM_PARALLEL,FILTERED_NOISE,CLASSIC,E_MINOR,CRUISE,1,RESPONSE,SUB_BASS,VOX_LEAD,CHOIR,FULL_KIT),
    PRESET("NEON COAST",71,49,108,58,ANALOG,WAVE,WAVE,ANALOG,LONG,E_DORIAN,CRUISE,1,AIR_PAD,SUB_BASS,NEON_PLUCK,AIR_PAD,FULL_KIT),
    PRESET("PALM LIGHTS",65,35,102,57,PWM,STRING_PLUCK,ADDITIVE,PCM,CLASSIC,E_DORIAN,AFTERHOURS,1,SPLIT,PICK_BASS,NEON_PLUCK,AIR_PAD,FULL_KIT),
    PRESET("VIOLET TIDE",48,61, 96,48,FM,WAVE,GRANULAR,FILTERED_NOISE,LONG,E_MINOR,CRUISE,1,CHOIR,SUB_BASS,SOLO_LEAD,CHOIR,FULL_KIT),
    PRESET("OCEAN GLASS",77,63,107,53,WAVE,MODAL_BELL,ADDITIVE,FM_PARALLEL,LONG,CHROMATIC,CRUISE,0,NIGHT_KEYS,SUB_BASS,NEON_PLUCK,NIGHT_KEYS,FULL_KIT),
    PRESET("AFTER HOURS",38,56, 88,42,WAVE,FM,WAVE,WAVE,LONG,E_MINOR,AFTERHOURS,1,STRINGS,SUB_BASS,SOLO_LEAD,STRINGS,FULL_KIT),
    PRESET("LAST CALL",42,58, 84,45,ANALOG,REED_GUIDE,FORMANT,PCM,LONG,E_MINOR,AFTERHOURS,1,RESPONSE,GLIDE_BASS,VOX_LEAD,AIR_PAD,FULL_KIT),
    PRESET("SOFT FOCUS",33,60, 92,41,ADDITIVE,STRING_PLUCK,GRANULAR,FILTERED_NOISE,LONG,E_DORIAN,AFTERHOURS,0,AIR_PAD,SUB_BASS,NEON_PLUCK,AIR_PAD,FULL_KIT),
    PRESET("BACKSEAT CHOIR",58,47, 98,54,FM,REED_GUIDE,FORMANT,PCM,LONG,E_MINOR,AFTERHOURS,1,CHOIR,SUB_BASS,VOX_LEAD,CHOIR,FULL_KIT),
    PRESET("STEEL FM",76,24,126,76,FM,FM,ANALOG,FM,SHORT,E_MINOR,CHASE,0,SOLO_LEAD,SUB_BASS,SOLO_LEAD,STRINGS,FULL_KIT),
    PRESET("COLD ALLOY",78,25,128,73,FM_FEEDBACK,FM_STACK,MODAL_BELL,FM_PARALLEL,SHORT,E_DORIAN,CHASE,0,PICK_BASS,PICK_BASS,BRASS_STAB,NIGHT_KEYS,FULL_KIT),
    PRESET("RELAY STATION",67,38,120,71,RING_MOD,FM_PARALLEL,PHASE_DISTORTION,CLOCKED_NOISE,CLASSIC,E_MINOR,CHASE,0,RESPONSE,PICK_BASS,NEON_PLUCK,NIGHT_KEYS,FULL_KIT),
    PRESET("CHROME ECHO",64,54,122,67,WAVEFOLD,MODAL_BELL,FM_PARALLEL,FM_STACK,CLASSIC,CHROMATIC,CRUISE,1,NEON_PLUCK,OCTAVE_BASS,NEON_PLUCK,STRINGS,FULL_KIT),
    PRESET("HOT PURSUIT",83,14,144,82,ANALOG,WAVE,FM,WAVE,SHORT,CHROMATIC,CHASE,0,SUB_BASS,SUB_BASS,SOLO_LEAD,STRINGS,FULL_KIT),
    PRESET("TUNNEL RUSH",73,18,151,84,HARD_SYNC,WAVEFOLD,FM_STACK,PCM,SHORT,E_MINOR,CHASE,0,PULSE,GLIDE_BASS,SOLO_LEAD,STRINGS,FULL_KIT),
    PRESET("HEADLIGHTS",88,22,138,79,PHASE_DISTORTION,PWM,WAVE,CLOCKED_NOISE,SHORT,E_DORIAN,CHASE,1,STACK,OCTAVE_BASS,BRASS_STAB,AIR_PAD,FULL_KIT),
    PRESET("FINAL EXIT",79,31,158,87,WAVEFOLD,FM_STACK,GRANULAR,FM_FEEDBACK,SHORT,E_MINOR,CHASE,0,PULSE,PICK_BASS,NEON_PLUCK,CHOIR,FULL_KIT),
};
#undef PRESET

typedef struct {
    Patch patch;
    uint8_t selection, octave, preset, focus, instruments[SOUNDS];
} Settings;
static Settings settings, audio_settings;
static Settings published[2];
static Patch active;
static volatile uint8_t published_slot;

static void publish_patch(void)
{
    uint8_t next = published_slot ^ 1u;
    published[next] = settings;
    __asm__ volatile("" ::: "memory");
    published_slot = next;
}

#define CLIP_NOTES 96u
#define CLIP_STEPS 32u
typedef struct { uint8_t step, length, pitch, velocity, instrument; } ClipNote;
typedef struct { uint8_t count; ClipNote notes[CLIP_NOTES]; } Clip;

#define PROJECT_MAGIC 0x33414755u
#define PROJECT_V2_MAGIC 0x32414755u
#define LEGACY_MAGIC 0x31414755u
typedef struct {
    uint32_t magic;
    Settings settings;
    Clip clip;
} Project;
typedef struct {
    uint32_t magic;
    Patch patch;
    uint8_t sound, octave, preset;
    Clip clip;
} ProjectV2;
typedef struct {
    uint32_t magic;
    uint8_t sound, tone, space, bpm, octave, drums;
} LegacySettings;

static Clip clip;
static Project flash_copy;
static union { LegacySettings v1; ProjectV2 v2; } legacy_copy;
static Settings save_settings;
static volatile uint8_t save_request, save_ready;

static uint8_t valid_settings(const Settings *s)
{
    const Patch *p = &s->patch;
    if (s->selection >= SELECTIONS || s->focus >= SOUNDS || s->octave > 4 || s->preset >= PRESET_COUNT ||
        p->tone > 100 || p->delay > 75 || p->bpm < 72 || p->bpm > 168 || p->drums > 100 ||
        p->envelope >= ENVELOPES || p->scale >= SCALES || p->groove >= PATTERNS ||
        p->lfo > 1 || p->fx > 1 || p->arp > 1) return 0;
    for (uint8_t i = 0; i < SOUNDS; ++i)
        if (p->algorithm[i] >= ALGORITHMS || stem_of(s->instruments[i]) != i) return 0;
    return 1;
}

static uint8_t valid_clip(const Clip *take,uint8_t instruments)
{
    if (take->count > CLIP_NOTES) return 0;
    for (uint8_t i = 0; i < take->count; ++i) {
        const ClipNote *n = &take->notes[i];
        if (n->step >= CLIP_STEPS || !n->length || n->length > CLIP_STEPS-n->step ||
            n->pitch > 127u || !n->velocity || n->velocity > 127u || n->instrument >= instruments) return 0;
    }
    return 1;
}

static void load_project(const hb_host_t *h)
{
    settings = (Settings){presets[0].patch,SUB_BASS,2,0,BASS,{SUB_BASS,SOLO_LEAD,STRINGS,FULL_KIT}};
    if (!HB_HOST_HAS(h,bank_load)) return;
    if (!h->bank_load(&flash_copy,sizeof flash_copy) && flash_copy.magic == PROJECT_MAGIC &&
        valid_settings(&flash_copy.settings) && valid_clip(&flash_copy.clip,INSTRUMENTS)) {
        settings = flash_copy.settings;
        clip = flash_copy.clip;
        return;
    }
    if (!h->bank_load(&legacy_copy.v2,sizeof legacy_copy.v2) && legacy_copy.v2.magic == PROJECT_V2_MAGIC) {
        const ProjectV2 *old = &legacy_copy.v2;
        if (old->sound >= SOUNDS || old->preset >= 5u || !valid_clip(&old->clip,SOUNDS)) return;
        static const uint8_t engine_map[] = {ANALOG,FM,WAVE};
        Settings imported = settings;
        imported.selection = imported.instruments[old->sound];
        imported.octave = old->octave;
        imported.preset = 4u*old->preset;
        imported.patch = old->patch;
        for (uint8_t i = 0; i < SOUNDS; ++i) {
            uint8_t a = old->patch.algorithm[i];
            if (a >= sizeof engine_map) return;
            imported.patch.algorithm[i] = engine_map[a];
        }
        if (valid_settings(&imported)) {
            settings = imported;
            clip = old->clip;
            for (uint8_t i = 0; i < clip.count; ++i)
                clip.notes[i].instrument *= INSTRUMENTS_PER_STEM;
        }
        return;
    }
    if (!h->bank_load(&legacy_copy.v1,sizeof legacy_copy.v1) && legacy_copy.v1.magic == LEGACY_MAGIC) {
        const LegacySettings *old = &legacy_copy.v1;
        if (old->sound >= SOUNDS) return;
        Settings imported = settings;
        imported.selection = imported.instruments[old->sound];
        imported.octave = old->octave;
        imported.patch.tone = old->tone;
        imported.patch.delay = old->space;
        imported.patch.bpm = old->bpm;
        imported.patch.drums = old->drums;
        if (valid_settings(&imported)) settings = imported;
    }
}

#endif
