/* SPDX-License-Identifier: MPL-2.0 */
/* PolyMaestro DSP interface:
 *   - 8-voice Polymoog 203a / 280a emulation with per-voice analog card drift
 *   - Dual rank Sawtooth + PWM Pulse + Sub-Octave oscillator bank per voice
 *   - Per-voice 24 dB/oct Moog Transistor Ladder VCF + Direct/VCF blend (203a style)
 *   - Iconic Stereo 3-Band Polymoog Resonator Filter Bank (LOW / MID / HIGH, LP/BP/HP)
 *   - Dual-LFO 3-Phase Solina/Polymoog BBD Ensemble Chorus (OFF / DUO / ENSEM / SYMPH)
 *   - Lush 6-Stage Stereo Analog Phaser
 *   - Warm Stereo Tape Echo
 *   - Velvet Cathedral Modulated Reverb with optional Octave Shimmer Halo
 *   - 56 Factory Presets (16 Original Polymoog + 40 New Varied) + 64 User Slots */
#pragma once
#include <stdint.h>

#define PM_VOICES     8u
#define PM_NORIG      16u       /* P00..P15: Authentic Original Polymoog 203a/280a presets */
#define PM_NFACTORY   56u       /* P00..P55: 16 Original + 40 Brand-New varied presets */
#define PM_NUSER      64u       /* U00..U63: 64 saveable User Internal slots */

/* Preset categories for easy browsing & color coding */
enum {
    PM_CAT_ORIG = 0,            /* Authentic Polymoog 203a / 280a factory preset */
    PM_CAT_CHOIR,               /* Lush choirs & vocal strings */
    PM_CAT_SYNTH,               /* 70s/80s synth-pop, prog & Berlin school */
    PM_CAT_SPACE,               /* Ambient, cosmic & cathedral textures */
    PM_CAT_KEYS,                /* Keys, mallets, harps & acoustic */
    PM_CAT_BASS                 /* Basses, leads & funk */
};

/* Polymoog 3-Band Resonator Filter Bank mode */
enum {
    PM_RES_OFF = 0,             /* Bypass */
    PM_RES_LP,                  /* Warm 3-band low-pass emphasis */
    PM_RES_BP,                  /* Classic Polymoog resonant formant bandpass (Vox Humana!) */
    PM_RES_HP                   /* Airy high-pass brilliance */
};

/* Triple-BBD Ensemble Chorus lushness modes */
enum {
    PM_ENS_OFF = 0,             /* Dry */
    PM_ENS_DUO,                 /* Gentle warm stereo BBD duo chorus */
    PM_ENS_ENSEM,               /* Classic 3-phase Solina / Polymoog String Ensemble */
    PM_ENS_SYMPH                /* Ultra-wide Symphony Orchestra dual-LFO ensemble */
};

/* Voice allocation modes */
enum {
    PM_VMODE_POLY8 = 0,         /* 8-voice lush polyphony */
    PM_VMODE_UNI4,              /* 4-voice massive stacked unison */
    PM_VMODE_MONO               /* Legato mono with glide */
};

/* Preset record: 52 bytes exact (32 presets + 16 B header = 1680 B <= PLAT_STORE_MAX) */
typedef struct {
    char    name[12];           /* 11 ASCII chars + NUL */
    uint8_t cat;                /* PM_CAT_* (0..5) */
    /* Dual-Rank Oscillator & Sub Bank */
    uint8_t saw_lvl;            /* 0..100 sawtooth rank level */
    uint8_t pls_lvl;            /* 0..100 pulse/PWM rank level */
    uint8_t sub_lvl;            /* 0..100 -1 octave sub warmth */
    uint8_t detune;             /* 0..100 rank 2 detune spread (cents) */
    uint8_t pwm_depth;          /* 0..100 pulse-width modulation depth */
    uint8_t pwm_rate;           /* 0..100 PWM LFO speed */
    uint8_t drift;              /* 0..100 per-voice Polymoog analog card drift */
    /* Per-Voice 24 dB/oct Moog Ladder VCF + Direct Mix */
    uint8_t vcf_cut;            /* 0..100 cutoff frequency */
    uint8_t vcf_emp;            /* 0..100 Moog Emphasis (resonance) */
    uint8_t vcf_env;            /* 0..100 filter envelope depth */
    uint8_t vcf_mix;            /* 0..100 0=Direct/Resonator only, 100=Full Moog Ladder VCF */
    uint8_t vcf_kbd;            /* 0..100 filter key tracking */
    uint8_t vcf_vel;            /* 0..100 velocity -> filter brightness */
    /* Iconic 3-Band Polymoog Resonator Filter Bank */
    uint8_t res_mode;           /* PM_RES_* (0..3) */
    uint8_t res_mix;            /* 0..100 Resonator wet amount */
    uint8_t res_lo;             /* 0..100 Low band frequency/emphasis (warm cello/body) */
    uint8_t res_mid;            /* 0..100 Mid band frequency/emphasis (Vox Humana formant!) */
    uint8_t res_hi;             /* 0..100 High band frequency/emphasis (bow/air/sparkle) */
    /* Amplitude Envelope */
    uint8_t amp_atk;            /* 0..100 */
    uint8_t amp_dec;            /* 0..100 */
    uint8_t amp_sus;            /* 0..100 */
    uint8_t amp_rel;            /* 0..100 */
    /* Filter Envelope */
    uint8_t flt_atk;            /* 0..100 */
    uint8_t flt_dec;            /* 0..100 */
    uint8_t flt_sus;            /* 0..100 */
    /* Pitch Vibrato & Voice */
    uint8_t vib_rate;           /* 0..100 */
    uint8_t vib_depth;          /* 0..100 */
    uint8_t vib_delay;          /* 0..100 */
    uint8_t voice_mode;         /* PM_VMODE_* (0..2) */
    uint8_t glide;              /* 0..100 */
    /* Lushness FX Rack: Ensemble + 6-Stage Phaser + Stereo Echo + Velvet Shimmer Reverb */
    uint8_t ensemble;           /* PM_ENS_* (0..3) */
    uint8_t phs_depth;          /* 0..100 6-stage stereo analog phaser mix/depth */
    uint8_t phs_rate;           /* 0..100 phaser sweep speed */
    uint8_t dly_mix;            /* 0..100 stereo tape echo mix */
    uint8_t dly_time;           /* 0..100 echo time */
    uint8_t rev_mix;            /* 0..100 velvet cathedral reverb mix */
    uint8_t rev_size;           /* 0..100 room -> endless cathedral size */
    uint8_t rev_shim;           /* 0..100 lush angelic octave shimmer halo inside reverb! */
    uint8_t spread;             /* 0..100 stereo voice spread */
} pm_preset_t;

_Static_assert(sizeof(pm_preset_t) == 52u, "pm_preset_t size check");

/* Live telemetry for Polymoog UI filter/resonator & voice display */
typedef struct {
    uint8_t active_count;       /* 0..8 sounding voices */
    uint8_t voice_lvl[PM_VOICES];
    float   live_cut;           /* 0..1 live animated VCF cutoff */
    float   phs_lfo;            /* -1..+1 live phaser sweep position */
} pm_meter_t;

/* DSP Engine API (dsp/pm_dsp.c, compiled at -O2) */
void pm_dsp_init(void);
void pm_dsp_set_preset(const pm_preset_t *p);
void pm_dsp_set_global(uint8_t bend_range, uint8_t vel_curve, uint8_t prs_dest);
void pm_dsp_note_on(int32_t note, uint8_t vel);
void pm_dsp_note_off(int32_t note);
void pm_dsp_poly_pressure(int32_t note, uint8_t prs);
void pm_dsp_channel_pressure(uint8_t prs);
void pm_dsp_pitch_bend(int32_t bend14);
void pm_dsp_mod_wheel(uint8_t val);
void pm_dsp_sustain(uint8_t down);
void pm_dsp_all_notes_off(void);
void pm_dsp_panic(void);
void pm_dsp_demo_toggle(int on);
int  pm_dsp_demo_running(void);
void pm_dsp_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void pm_dsp_get_meter(pm_meter_t *m);
