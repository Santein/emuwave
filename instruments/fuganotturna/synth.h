/* SPDX-License-Identifier: GPL-3.0-only */
#ifndef NIGHT_DRIVE_SYNTH_H
#define NIGHT_DRIVE_SYNTH_H
#define VOICES 10u
#define DELAY 4096u

enum { LIVE, ARPEGGIO, LOOP, GROUP, GROUP_STEP };
enum { KICK, CLAP, HAT, OPEN_HAT, DRUMS };
static float left_delay[DELAY], right_delay[DELAY], noise_low, lfo_phase;
static uint32_t head, seed = 0x6da80ed1u;
static float pitch_bend = 1.0f, volume = 1.0f, time_left, step_samples;
static float stem_envelope[SOUNDS];
static uint8_t pedal, tempo;

static float abs_sample(float x) { return x < 0.0f ? -x : x; }
static float max_sample(float a, float b) { return a > b ? a : b; }

static float sine(float phase)
{
    phase -= (float)(int32_t)phase;
    if (phase < 0.0f) phase += 1.0f;
    float x = phase < 0.25f ? 4.0f * phase :
              phase < 0.75f ? 2.0f - 4.0f * phase : 4.0f * phase - 4.0f;
    return x * (1.5f - 0.5f * x * x);
}

static float step_for(uint8_t note)
{
    static const float octave[] = {
        8.1758f,8.6620f,9.1770f,9.7227f,10.3009f,10.9134f,
        11.5623f,12.2499f,12.9783f,13.7500f,14.5676f,15.4339f,
    };
    return octave[note%12u] * (float)(1u << (note/12u)) / RATE;
}

static float saw(float phase, float step)
{
    float sample = 2.0f * phase - 1.0f;
    if (phase < step) {
        float t = phase/step - 1.0f;
        sample += t*t;
    } else if (phase > 1.0f-step) {
        float t = (phase-1.0f)/step + 1.0f;
        sample -= t*t;
    }
    return sample;
}

static float noise(void)
{
    seed = seed * 1664525u + 1013904223u;
    return (float)(int32_t)seed * (1.0f/2147483648.0f);
}

static int32_t output(float x)
{
    if (x > 1.0f) x = 1.0f;
    if (x < -1.0f) x = -1.0f;
    return (int32_t)(x * (1.0f-0.18f*x*x) * 30000.0f);
}

#include "engines.h"

typedef struct {
    Oscillator osc;
    float step, target, filter, env, velocity, age;
    uint32_t until;
    uint8_t note, pitch, instrument, stem, source, held, sustained;
} Voice;

typedef struct {
    Oscillator osc;
    float envelope, tuning;
    uint8_t live;
} Drum;

static Voice voices[VOICES], rhythm;
static Drum drums[DRUMS];

static uint8_t sounding(const Voice *v) { return v->held || v->sustained || v->env > 0.00015f; }

static void trigger_drum(uint8_t drum,uint8_t velocity,uint8_t live,float tuning)
{
    Drum *d = &drums[drum];
    reset_oscillator(&d->osc);
    d->envelope = velocity*(1.0f/127.0f);
    d->live = live;
    d->tuning = tuning;
    if (drum == HAT) drums[OPEN_HAT].envelope *= 0.24f;
}

static void hit(uint8_t drum,uint8_t velocity,uint8_t live) { trigger_drum(drum,velocity,live,1.0f); }

static void kit_key(uint8_t instrument,uint8_t pitch,uint8_t velocity)
{
    uint8_t n = pitch%12u, part;
    switch (instrument) {
    case KICKS: part = KICK; break;
    case CLAPS_SNARES: part = CLAP; break;
    case HATS_CYMBALS: part = n < 6u ? HAT : OPEN_HAT; break;
    default:
        part = n < 2u ? KICK : n < 5u ? CLAP : n < 9u ? HAT : OPEN_HAT;
        break;
    }
    float tuning = instrument == FULL_KIT ? 1.0f : 0.72f+0.065f*n;
    trigger_drum(part,velocity,1,tuning);
}

static void trigger(Voice *v,uint8_t note,uint8_t velocity,uint8_t instrument)
{
    uint8_t stem = stem_of(instrument), midi_pitch = note;
    if (stem == BASS && midi_pitch > 55u) midi_pitch -= 12u;
    if (midi_pitch < 30u) midi_pitch = (uint8_t)(36+midi_pitch%12u);

    uint8_t glide = instrument == GLIDE_BASS && v->instrument == GLIDE_BASS && sounding(v);
    float step = step_for(midi_pitch);
    if (!glide) {
        reset_oscillator(&v->osc);
        v->step = step;
        v->filter = v->env = 0.0f;
    }
    v->target = step;
    v->velocity = velocity*(1.0f/127.0f);
    v->age = 1.0f;
    v->pitch = note;
    v->instrument = instrument;
    v->stem = stem;
    v->held = 1;
    v->sustained = 0;
}

static void key_on(uint8_t key,uint8_t pitch,uint8_t velocity,uint8_t instrument,uint8_t source,uint32_t until)
{
    uint8_t stem = stem_of(instrument);
    if (stem == KIT) { kit_key(instrument,pitch,velocity); return; }
    Voice *slot = &voices[0];
    for (uint8_t i = 0; i < VOICES; ++i) {
        Voice *v = &voices[i];
        if (v->source == source && v->stem == stem &&
            ((v->held && v->note == key) ||
             (instrument == GLIDE_BASS && v->instrument == GLIDE_BASS && sounding(v)))) {
            slot = v;
            break;
        }
        uint8_t active_voice = v->held || v->sustained;
        uint8_t active_slot = slot->held || slot->sustained;
        if (active_voice < active_slot || (active_voice == active_slot && v->env < slot->env)) slot = v;
    }
    trigger(slot,pitch,velocity,instrument);
    slot->note = key;
    slot->source = source;
    slot->until = until;
}

static void release_source(uint8_t source)
{
    for (uint8_t i = 0; i < VOICES; ++i)
        if (voices[i].source == source) voices[i].held = voices[i].sustained = 0;
}

#include "performance.h"

typedef struct { float attack, release, cutoff, decay; } Articulation;
static const Articulation articulations[INSTRUMENTS] = {
    {1.00f,1.00f,0.64f,1.00000f}, {1.65f,1.30f,1.35f,0.99983f},
    {0.91f,0.84f,1.04f,1.00000f}, {0.77f,0.65f,0.83f,1.00000f},
    {1.00f,1.00f,1.00f,1.00000f}, {1.84f,1.72f,1.28f,0.99970f},
    {2.03f,1.38f,1.17f,0.99958f}, {0.77f,0.71f,0.66f,1.00000f},
    {1.00f,1.00f,1.00f,1.00000f}, {0.51f,0.72f,1.23f,1.00000f},
    {0.62f,0.68f,0.65f,1.00000f}, {2.62f,1.49f,1.36f,0.99978f},
};

static float voice_sample(Voice *v,float tone,float bend)
{
    static const float attacks[] = {0.016f,0.008f,0.0008f};
    static const float releases[] = {0.0011f,0.0004f,0.00016f};
    static const float attack_shape[] = {3.8f,1.0f,0.56f};
    static const float release_shape[] = {3.6f,1.0f,0.36f};
    const Articulation *shape = &articulations[v->instrument];
    uint8_t stem = v->stem;
    v->step += (v->target-v->step)*0.00135f;
    float step = v->step*bend;
    v->age *= shape->decay;
    if (v->held || v->sustained)
        v->env += attacks[stem]*attack_shape[active.envelope]*shape->attack*(1.0f-v->env);
    else v->env *= 1.0f-releases[stem]*release_shape[active.envelope]*shape->release;
    uint8_t engine = active.algorithm[stem];
    float raw = engine_sample(&v->osc,engine,stem,step,tone,v->age,electric_key,PCM_LENGTH,16.0f*step);
    if (v->instrument == OCTAVE_BASS) raw = 0.74f*raw+0.32f*sine(v->osc.phase*2.0f);
    if (v->instrument == CHOIR || v->instrument == VOX_LEAD)
        raw = 0.69f*raw+0.22f*sine(v->osc.phase*3.0f)+0.13f*sine(v->osc.phase*5.0f);
    float cutoff = stem == BASS ? 0.06f+0.25f*tone*tone : 0.082f+0.27f*tone;
    if (v->instrument == PICK_BASS || v->instrument == BRASS_STAB) cutoff += 0.18f*v->age;
    v->filter += cutoff*shape->cutoff*(raw-v->filter);
    return v->filter*v->age*v->env*v->velocity;
}

static float drum_sample(Drum *v,uint8_t part,float hiss,float tone,float n)
{
    static const int8_t *const clips[] = {kick_pcm,clap_pcm,hat_pcm,cymbal_pcm};
    static const float tuning[] = {48.0f,170.0f,954.0f,1210.0f};
    float e = v->envelope;
    float f = v->tuning*(tuning[part]+e*(part == KICK ? 85.0f*e : 19.0f));
    if (active.algorithm[KIT] == ANALOG) {
        v->osc.phase = advance(v->osc.phase,f/RATE);
        if (part == KICK) return (0.62f*sine(v->osc.phase)+0.018f*n)*e;
        return e*(part == CLAP ? 0.26f*n+(0.075f+0.14f*tone)*hiss :
                    (0.10f+0.083f*tone)*hiss);
    }
    float raw = engine_sample(&v->osc,active.algorithm[KIT],KIT,f/RATE,tone,e,
                              clips[part],DRUM_LENGTH,(4000.0f/RATE)*v->tuning);
    static const float gain[] = {0.56f,0.31f,0.13f,0.14f};
    return e*(raw*gain[part]+(part == KICK ? 0.0f : 0.042f*hiss));
}

static void render(int32_t *out, uint32_t frames)
{
    audio_settings = published[published_slot];
    active = audio_settings.patch;
    if (active.bpm != tempo) {
        float next = RATE*15.0f/active.bpm;
        if (tempo) time_left *= next/step_samples;
        step_samples = next;
        tempo = active.bpm;
    }
    update_selection();
    update_arpeggiator();
    events_to_audio();
    float tone = active.tone*0.01f, wet = active.fx ? active.delay*0.007f : 0.0f;
    float drum_level = active.drums*0.01f;
    float peaks[SOUNDS] = {0,0,0,0};
    for (uint32_t i = 0; i < frames; ++i) {
        if (arp_gate > 0 && --arp_gate <= 0) release_source(ARPEGGIO);
        if ((running || arp_on || ensemble_clock()) && --time_left <= 0.0f) groove_step();
        lfo_phase = advance(lfo_phase,4.7f/RATE);
        float bend = pitch_bend*(active.lfo ? 1.0f+0.009f*sine(lfo_phase) : 1.0f);
        float low = 0, lead_l = 0, lead_r = 0, pad_l = 0, pad_r = 0;
        float drums_l = 0, drums_r = 0;
        if (sounding(&rhythm)) low = 0.254f*voice_sample(&rhythm,tone,bend);
        for (uint8_t k = 0; k < VOICES; ++k) {
            Voice *v = &voices[k];
            if (!sounding(v)) continue;
            float sample = voice_sample(v,tone,bend);
            if (v->stem == BASS) low += 0.37f*sample;
            else {
                float gain = v->stem == PAD ? 0.21f : 0.29f;
                float l = sample*(k & 1u ? gain : gain*0.70f);
                float r = sample*(k & 1u ? gain*0.70f : gain);
                if (v->stem == LEAD) { lead_l += l; lead_r += r; }
                else { pad_l += l; pad_r += r; }
            }
        }
        float n = noise();
        noise_low += 0.19f*(n-noise_low);
        static const float decay[] = {0.00050f,0.00084f,0.0034f,0.00053f};
        static const float drum_length[] = {1.8f,1.0f,0.68f};
        for (uint8_t d = 0; d < DRUMS; ++d) {
            Drum *v = &drums[d];
            if (v->envelope < 0.00015f) continue;
            float gain = v->live ? 0.87f : drum_level;
            float sample = drum_sample(v,d,n-noise_low,tone,n);
            float pan = active.lfo && d != KICK ? 0.89f+0.11f*sine(lfo_phase) : 1.0f;
            drums_l += gain*sample*(d == HAT ? 0.60f : 1.0f)*pan;
            drums_r += gain*sample*(d == OPEN_HAT ? 0.60f : 1.0f);
            v->envelope *= 1.0f-decay[d]*drum_length[active.envelope];
        }
        peaks[BASS] = max_sample(peaks[BASS],abs_sample(low));
        peaks[LEAD] = max_sample(peaks[LEAD],max_sample(abs_sample(lead_l),abs_sample(lead_r)));
        peaks[PAD] = max_sample(peaks[PAD],max_sample(abs_sample(pad_l),abs_sample(pad_r)));
        peaks[KIT] = max_sample(peaks[KIT],max_sample(abs_sample(drums_l),abs_sample(drums_r)));
        float left = lead_l+pad_l+drums_l, right = lead_r+pad_r+drums_r;
        uint32_t at = head++ & (DELAY-1u);
        float dl = left_delay[(at-2879u)&(DELAY-1u)], dr = right_delay[(at-3899u)&(DELAY-1u)];
        left_delay[at] = left + 0.31f*dr;
        right_delay[at] = right + 0.31f*dl;
        left += wet*dl;
        right += wet*dr;
        left = (left+low)*volume;
        right = (right+low)*volume;
        *out++ += output(left);
        *out++ += output(right);
    }

    float drop = 1.0f - frames * (1.0f/6300.0f);
    if (drop < 0.0f) drop = 0.0f;
    uint32_t levels = 0;
    for (uint8_t stem = 0; stem < SOUNDS; ++stem) {
        static const float scale[] = {900.0f,950.0f,1650.0f,775.0f};
        stem_envelope[stem] = max_sample(peaks[stem]*volume,stem_envelope[stem]*drop);
        uint32_t level = (uint32_t)(stem_envelope[stem]*scale[stem]);
        levels |= (level > 255u ? 255u : level) << (8u*stem);
    }
    stem_levels = levels;
    if (save_request && !save_ready) {
        flash_copy.magic = PROJECT_MAGIC;
        flash_copy.settings = save_settings;
        flash_copy.clip = clip;
        save_request = 0;
        __asm__ volatile("" ::: "memory");
        save_ready = 1;
    }
}
#endif
