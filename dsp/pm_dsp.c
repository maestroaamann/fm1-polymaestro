/* SPDX-License-Identifier: MPL-2.0 */
/* PolyMaestro DSP engine:
 *   - 8-voice Polymoog 203a / 280a emulation with per-voice analog card drift
 *   - Dual-rank PolyBLEP Sawtooth + PWM Pulse + Warm Sub-Octave per voice
 *   - Per-voice 24 dB/oct Moog Transistor Ladder VCF + 203a Direct/VCF blend
 *   - Stereo 3-Band Polymoog Resonator Filter Bank (LOW / MID / HIGH, LP/BP/HP)
 *   - 6-Stage Stereo Analog Phaser (quadrature LFO + warm feedback)
 *   - Dual-LFO 3-Phase Solina / Polymoog BBD String Ensemble Chorus (DUO / ENSEM / SYMPH)
 *   - Warm Stereo Ping-Pong Tape Echo
 *   - Velvet Cathedral Modulated Reverb with Dual-Window Angelic Octave Shimmer Halo
 *
 * Compiled at -O2 (fm1.toml: o2 = ["dsp/pm_dsp.c"]).
 * Hot per-sample inner loop runs from SRAM (PLAT_RAM_CODE) with zero XIP calls.
 * Single-precision float only; no doubles, no libm, no 64-bit divisions. */

#include <stdint.h>
#include "plat.h"
#include "fastmath.h"
#include "pm_dsp.h"

#define PM_SR       44117.6f
#define PM_INV_SR   (1.0f / PM_SR)

#define ENS_LEN     2048u               /* Dual-LFO 3-phase BBD Ensemble buffer */
#define ENS_MASK    (ENS_LEN - 1u)
#define DLY_LEN     16384u              /* Stereo Tape Echo (~371 ms per tap), 64 KB int16 */
#define DLY_MASK    (DLY_LEN - 1u)
#define SHIM_LEN    2048u               /* Dual-window octave-up Shimmer buffer */
#define SHIM_MASK   (SHIM_LEN - 1u)

/* Lush Cathedral Dattorro Reverb prime delay lengths (~34 KB float) */
#define RV_AP1 149u
#define RV_AP2 113u
#define RV_AP3 379u
#define RV_AP4 277u
#define RV_LA1 673u
#define RV_LD1 1699u
#define RV_LA2 823u
#define RV_LD2 1289u
#define RV_RA1 719u
#define RV_RD1 1571u
#define RV_RA2 887u
#define RV_RD2 1213u

static float   ens_l[ENS_LEN]  PLAT_POOL;
static float   ens_r[ENS_LEN]  PLAT_POOL;
static int16_t dly_l[DLY_LEN]  PLAT_POOL;
static int16_t dly_r[DLY_LEN]  PLAT_POOL;
static float   shim_buf[SHIM_LEN] PLAT_POOL;

static float rv_ap1[RV_AP1] PLAT_POOL;
static float rv_ap2[RV_AP2] PLAT_POOL;
static float rv_ap3[RV_AP3] PLAT_POOL;
static float rv_ap4[RV_AP4] PLAT_POOL;
static float rv_la1[RV_LA1] PLAT_POOL;
static float rv_ld1[RV_LD1] PLAT_POOL;
static float rv_la2[RV_LA2] PLAT_POOL;
static float rv_ld2[RV_LD2] PLAT_POOL;
static float rv_ra1[RV_RA1] PLAT_POOL;
static float rv_rd1[RV_RD1] PLAT_POOL;
static float rv_ra2[RV_RA2] PLAT_POOL;
static float rv_rd2[RV_RD2] PLAT_POOL;

enum {
    ENV_IDLE = 0,
    ENV_ATK,
    ENV_DEC,
    ENV_SUS,
    ENV_REL
};

typedef struct {
    int32_t  note;
    uint32_t age;
    uint8_t  active;
    uint8_t  gate;
    uint8_t  held;
    uint8_t  vel;
    uint8_t  prs;
    uint8_t  amp_st;
    uint8_t  flt_st;
    float    vel_f;
    float    pitch_cur;
    float    pitch_tgt;
    float    ph1;                       /* Rank 1 Sawtooth phase */
    float    ph2;                       /* Rank 2 Pulse/PWM phase */
    float    ph_sub;                    /* -1 Oct Sub phase */
    float    amp_env;                   /* Amplitude envelope 0..1 */
    float    flt_env;                   /* Filter envelope 0..1 */
    float    vib_env;                   /* Vibrato delay ramp 0..1 */
    /* Per-voice 24 dB/oct Moog Transistor Ladder VCF state */
    float    l1, l2, l3, l4;
    /* Block-rate computed values */
    float    inc1;
    float    inc2;
    float    inc_sub;
    float    vcf_g;                     /* Ladder cutoff coeff */
    float    vcf_k;                     /* Ladder feedback resonance */
    float    amp_scale;
    float    pan_l, pan_r;
} pm_voice_t;

typedef struct {
    /* Stereo 3-Band Polymoog Resonator SVF states (L/R x Lo/Mid/Hi) */
    float r_lo_l1, r_lo_l2, r_lo_r1, r_lo_r2;
    float r_md_l1, r_md_l2, r_md_r1, r_md_r2;
    float r_hi_l1, r_hi_l2, r_hi_r1, r_hi_r2;
    /* 6-Stage Stereo Analog Phaser states */
    float phs_l[6], phs_r[6];
    float phs_fbl, phs_fbr;
    float phs_ph;
    /* Dual-LFO 3-Phase Solina Ensemble Chorus states */
    uint32_t ens_wr;
    float    ens_ph_lo;                 /* slow sweep LFO (~0.52 Hz) */
    float    ens_ph_hi;                 /* fast vibrato LFO (~5.6 Hz) */
    float    ens_lp_l, ens_lp_r;
    /* Stereo Tape Echo */
    uint32_t dly_wr;
    float    dly_lp_l, dly_lp_r;
    float    dly_time_sm;
    /* Shimmer Octave Pitch-Shifter */
    uint32_t shim_wr;
    float    shim_ph;                   /* 0..1 dual-window phase */
    float    shim_lp;
    /* Velvet Cathedral Dattorro Reverb */
    uint32_t p_ap1, p_ap2, p_ap3, p_ap4;
    uint32_t p_la1, p_ld1, p_la2, p_ld2;
    uint32_t p_ra1, p_rd1, p_ra2, p_rd2;
    float    rv_lp_l, rv_lp_r;
    float    rv_tank_l, rv_tank_r;
    float    rv_lfo;
    /* Master stereo DC blocker */
    float    dc_xl, dc_yl, dc_xr, dc_yr;
} pm_fx_t;

typedef struct {
    uint32_t n;
    uint8_t  res_mode;
    uint8_t  ensemble;
    float    saw_lvl, pls_lvl, sub_lvl;
    float    pw;                        /* current modulated pulse width 0.12..0.88 */
    float    vcf_mix;
    float    amp_atk, amp_dec, amp_sus, amp_rel;
    float    flt_atk, flt_dec, flt_sus;
    /* 3-Band Resonator coeffs */
    float    res_mix;
    float    g_lo_l, g_lo_r, g_md_l, g_md_r, g_hi_l, g_hi_r;
    float    q_lo, q_md, q_hi;
    /* 6-Stage Phaser */
    float    phs_mix, phs_inc, phs_fb;
    /* 3-Phase Solina Ensemble */
    float    ens_inc_lo, ens_inc_hi, ens_dep_lo, ens_dep_hi, ens_wet;
    /* Stereo Tape Echo */
    float    dly_tgt, dly_fb, dly_mix;
    /* Cathedral Shimmer Reverb */
    float    rev_decay, rev_damp, rev_mix, rev_shim;
    float    master_tgt;
} pm_block_t;

/* Per-voice stereo spread & subtle Polymoog 71-card analog drift tables */
static const float VOICE_PAN[PM_VOICES]    = { -0.85f, 0.85f, -0.58f, 0.58f, -0.34f, 0.34f, -0.14f, 0.14f };
static const float CARD_PITCH[PM_VOICES]   = { -0.07f, 0.05f, 0.09f, -0.04f, 0.03f, -0.08f, 0.06f, -0.02f };
static const float CARD_CUT[PM_VOICES]     = { 0.96f, 1.04f, 0.98f, 1.03f, 0.95f, 1.05f, 1.01f, 0.97f };
static const float UNI4_DET[4]             = { -0.24f, 0.24f, -0.09f, 0.09f };

static pm_preset_t cur_p;
static pm_voice_t  voices[PM_VOICES];
static pm_fx_t     fx;
static uint32_t    voice_clock = 1u;
static float       gain_now = 0.0f;
static float       vib_ph = 0.0f;
static float       pwm_ph = 0.0f;
static float       drift_ph = 0.0f;

static float       ctrl_bend = 0.0f;
static float       ctrl_mod = 0.0f;
static float       ctrl_cprs = 0.0f;
static uint8_t     ctrl_sustain = 0u;
static uint8_t     cfg_bend_range = 2u;
static uint8_t     cfg_vel_curve = 1u;
static uint8_t     cfg_prs_dest = 1u;   /* 0=OFF, 1=CUTOFF, 2=VIB, 3=BOTH */
static int32_t     mono_last_note = -1;

/* Built-in lush 1978 Polymoog audition demo (PLAY button) */
static volatile uint8_t demo_on = 0u;
static uint32_t demo_samples = 0u;
static uint32_t demo_step = 0u;
static int8_t   demo_held[5] = { -1, -1, -1, -1, -1 };

static pm_meter_t meter;

/* ----------------------------------------------------- inline SRAM helpers --- */

static inline __attribute__((always_inline)) float pm_tanh(float x)
{
    float x2;
    if (x > 3.0f) return 1.0f;
    if (x < -3.0f) return -1.0f;
    x2 = x * x;
    return x * (27.0f + x2) / (27.0f + 9.0f * x2);
}

/* Smooth fast sine on phase [0, 1) -> [-1, +1] (zero XIP trig calls in SRAM) */
static inline __attribute__((always_inline)) float pm_sin01(float ph)
{
    float x = ph - (float)((int32_t)ph);
    float t, y;
    if (x < 0.0f) x += 1.0f;
    t = x * 2.0f - 1.0f;
    y = 4.0f * t * (1.0f - (t < 0.0f ? -t : t));
    return 0.225f * (y * (y < 0.0f ? -y : y) - y) + y;
}

/* PolyBLEP residual for clean, velvety analog sawtooth & PWM pulse */
static inline __attribute__((always_inline)) float pm_blep(float t, float dt)
{
    if (t < dt) {
        float x = t / dt;
        return x + x - x * x - 1.0f;
    }
    if (t > 1.0f - dt) {
        float x = (t - 1.0f) / dt;
        return x * x + x + x + 1.0f;
    }
    return 0.0f;
}

/* Linear interpolation from power-of-2 ring buffer */
static inline __attribute__((always_inline)) float pm_read_ring(const float *buf, uint32_t mask,
                                                                uint32_t wr, float delay)
{
    int32_t di = (int32_t)delay;
    float frac = delay - (float)di;
    uint32_t i0 = (wr - (uint32_t)di) & mask;
    uint32_t i1 = (i0 - 1u) & mask;
    return buf[i0] + (buf[i1] - buf[i0]) * frac;
}

/* 1-pole unitary all-pass stage for 6-stage stereo analog phaser (0 -> -180 deg) */
static inline __attribute__((always_inline)) float pm_ap1(float x, float a, float *z)
{
    float y = -a * x + *z;
    *z = x + a * y;
    return y;
}

/* Chamberlin / TPT-stable State Variable Filter band for Polymoog 3-Band Resonator */
static inline __attribute__((always_inline)) float pm_svf_band(float x, float g, float k,
                                                               uint8_t mode, float *ic1, float *ic2)
{
    float v3 = x - *ic2;
    float a1 = 1.0f / (1.0f + g * (g + k));
    float v1 = a1 * (*ic1 + g * v3);
    float v2 = *ic2 + g * v1;
    *ic1 = 2.0f * v1 - *ic1;
    *ic2 = 2.0f * v2 - *ic2;
    if (mode == PM_RES_LP) return v2;
    if (mode == PM_RES_HP) return x - k * v1 - v2;
    return v1 * (1.15f + 0.55f * (1.2f - k));  /* BP with musical vocal gain */
}

/* Dattorro reverb allpass helper */
static inline __attribute__((always_inline)) float pm_rv_ap(float *buf, uint32_t len, uint32_t *pos,
                                                            float x, float g)
{
    uint32_t p = *pos;
    float d = buf[p];
    float v = x - g * d;
    buf[p] = v;
    if (++p >= len) p = 0u;
    *pos = p;
    return d + g * v;
}

/* ----------------------------------------------------- SRAM hot render loop --- */

static PLAT_RAM_CODE __attribute__((noinline)) void pm_dsp_loop(int32_t *lr, const pm_block_t *b)
{
    uint32_t i, v;
    uint32_t n = b->n;
    float gnow = gain_now;
    float gtgt = b->master_tgt;
    float pw = b->pw;
    float vcf_mix = b->vcf_mix;
    float dir_mix = 1.0f - vcf_mix * 0.85f;

    for (i = 0; i < n; i++) {
        float mix_l = 0.0f;
        float mix_r = 0.0f;

        /* ========== 1. 8-VOICE POLYMOOG SYNTH + PER-VOICE 24dB MOOG LADDER ========== */
        for (v = 0; v < PM_VOICES; v++) {
            pm_voice_t *vc = &voices[v];
            float amp, flt, ph1, ph2, phs, inc1, inc2, saw, pls, sub, osc, filt, out;

            if (!vc->active) continue;

            /* Amplitude ADSR */
            amp = vc->amp_env;
            if (vc->amp_st == ENV_ATK) {
                amp += (1.03f - amp) * b->amp_atk;
                if (amp >= 1.0f) { amp = 1.0f; vc->amp_st = ENV_DEC; }
            } else if (vc->amp_st == ENV_DEC) {
                amp += (b->amp_sus - amp) * b->amp_dec;
                if (amp <= b->amp_sus + 0.002f) { amp = b->amp_sus; vc->amp_st = ENV_SUS; }
            } else if (vc->amp_st == ENV_SUS) {
                amp += (b->amp_sus - amp) * 0.003f;
            } else {
                amp -= amp * b->amp_rel;
                if (amp < 0.00025f) {
                    vc->amp_env = 0.0f;
                    vc->active = 0u;
                    vc->amp_st = ENV_IDLE;
                    continue;
                }
            }
            vc->amp_env = amp;

            /* Filter ADSR */
            flt = vc->flt_env;
            if (vc->flt_st == ENV_ATK) {
                flt += (1.03f - flt) * b->flt_atk;
                if (flt >= 1.0f) { flt = 1.0f; vc->flt_st = ENV_DEC; }
            } else if (vc->flt_st == ENV_DEC) {
                flt += (b->flt_sus - flt) * b->flt_dec;
            } else if (vc->flt_st == ENV_SUS) {
                flt += (b->flt_sus - flt) * 0.003f;
            } else {
                flt -= flt * b->amp_rel;
                if (flt < 0.0002f) flt = 0.0f;
            }
            vc->flt_env = flt;

            /* Rank 1: PolyBLEP Sawtooth */
            inc1 = vc->inc1;
            ph1 = vc->ph1 + inc1;
            if (ph1 >= 1.0f) ph1 -= 1.0f;
            vc->ph1 = ph1;
            saw = (2.0f * ph1 - 1.0f) - pm_blep(ph1, inc1);

            /* Rank 2: Detuned PolyBLEP PWM Pulse */
            inc2 = vc->inc2;
            ph2 = vc->ph2 + inc2;
            if (ph2 >= 1.0f) ph2 -= 1.0f;
            vc->ph2 = ph2;
            {
                float ph2b = ph2 - pw;
                if (ph2b < 0.0f) ph2b += 1.0f;
                pls = (ph2 < pw ? 1.0f : -1.0f) + pm_blep(ph2, inc2) - pm_blep(ph2b, inc2);
            }

            /* Sub-Octave Warm Rank (-1 Oct rounded pulse/tri hybrid) */
            phs = vc->ph_sub + vc->inc_sub;
            if (phs >= 1.0f) phs -= 1.0f;
            vc->ph_sub = phs;
            sub = (phs < 0.5f) ? (4.0f * phs - 1.0f) : (3.0f - 4.0f * phs);

            osc = saw * b->saw_lvl + pls * b->pls_lvl + sub * b->sub_lvl;

            /* Per-Voice 24 dB/oct Moog Transistor Ladder VCF (with warm saturation & bass comp) */
            {
                float g = vc->vcf_g;
                float k = vc->vcf_k;
                float u = pm_tanh(osc * 0.92f - k * (vc->l4 - 0.18f * osc));
                float s1 = vc->l1 + g * (u  - vc->l1);
                float s2 = vc->l2 + g * (s1 - vc->l2);
                float s3 = vc->l3 + g * (s2 - vc->l3);
                float s4 = vc->l4 + g * (s3 - vc->l4);
                vc->l1 = s1; vc->l2 = s2; vc->l3 = s3; vc->l4 = s4;
                filt = s4 * (1.0f + k * 0.22f);
            }

            /* Authentic Polymoog 203a Direct/VCF blend */
            out = (osc * 0.58f * dir_mix + filt * vcf_mix) * amp * vc->amp_scale;
            mix_l += out * vc->pan_l;
            mix_r += out * vc->pan_r;
        }

        /* ========== 2. STEREO 3-BAND POLYMOOG RESONATOR FILTER BANK ========== */
        if (b->res_mode != PM_RES_OFF && b->res_mix > 0.002f) {
            float rl = pm_svf_band(mix_l, b->g_lo_l, b->q_lo, b->res_mode, &fx.r_lo_l1, &fx.r_lo_l2) * 0.52f
                     + pm_svf_band(mix_l, b->g_md_l, b->q_md, b->res_mode, &fx.r_md_l1, &fx.r_md_l2) * 0.62f
                     + pm_svf_band(mix_l, b->g_hi_l, b->q_hi, b->res_mode, &fx.r_hi_l1, &fx.r_hi_l2) * 0.52f;
            float rr = pm_svf_band(mix_r, b->g_lo_r, b->q_lo, b->res_mode, &fx.r_lo_r1, &fx.r_lo_r2) * 0.52f
                     + pm_svf_band(mix_r, b->g_md_r, b->q_md, b->res_mode, &fx.r_md_r1, &fx.r_md_r2) * 0.62f
                     + pm_svf_band(mix_r, b->g_hi_r, b->q_hi, b->res_mode, &fx.r_hi_r1, &fx.r_hi_r2) * 0.52f;
            mix_l = mix_l * (1.0f - b->res_mix * 0.65f) + pm_tanh(rl * 0.95f) * b->res_mix;
            mix_r = mix_r * (1.0f - b->res_mix * 0.65f) + pm_tanh(rr * 0.95f) * b->res_mix;
        }

        /* ========== 3. 6-STAGE STEREO ANALOG PHASER (Oxygene / Cars vibe!) ========== */
        if (b->phs_mix > 0.002f) {
            float p_ph = fx.phs_ph + b->phs_inc;
            float sl, sr, al, ar, xl, xr;
            if (p_ph >= 1.0f) p_ph -= 1.0f;
            fx.phs_ph = p_ph;

            /* Quadrature stereo sweep (90 deg L/R offset) */
            sl = 0.5f + 0.5f * pm_sin01(p_ph);
            sr = 0.5f + 0.5f * pm_sin01(p_ph + 0.25f);
            al = 0.06f + sl * sl * 0.72f;
            ar = 0.06f + sr * sr * 0.72f;
            /* Convert normalized cutoff to all-pass coefficient a = (1 - c)/(1 + c) */
            al = (1.0f - al) / (1.0f + al);
            ar = (1.0f - ar) / (1.0f + ar);

            xl = mix_l + fx.phs_fbl * b->phs_fb;
            xl = pm_ap1(xl, al, &fx.phs_l[0]);
            xl = pm_ap1(xl, al, &fx.phs_l[1]);
            xl = pm_ap1(xl, al, &fx.phs_l[2]);
            xl = pm_ap1(xl, al, &fx.phs_l[3]);
            xl = pm_ap1(xl, al, &fx.phs_l[4]);
            xl = pm_ap1(xl, al, &fx.phs_l[5]);
            fx.phs_fbl = pm_tanh(xl);

            xr = mix_r + fx.phs_fbr * b->phs_fb;
            xr = pm_ap1(xr, ar, &fx.phs_r[0]);
            xr = pm_ap1(xr, ar, &fx.phs_r[1]);
            xr = pm_ap1(xr, ar, &fx.phs_r[2]);
            xr = pm_ap1(xr, ar, &fx.phs_r[3]);
            xr = pm_ap1(xr, ar, &fx.phs_r[4]);
            xr = pm_ap1(xr, ar, &fx.phs_r[5]);
            fx.phs_fbr = pm_tanh(xr);

            mix_l = mix_l * (1.0f - b->phs_mix * 0.35f) + xl * b->phs_mix * 0.72f;
            mix_r = mix_r * (1.0f - b->phs_mix * 0.35f) + xr * b->phs_mix * 0.72f;
        }

        /* ========== 4. DUAL-LFO 3-PHASE SOLINA / POLYMOOG ENSEMBLE CHORUS ========== */
        {
            uint32_t wr = fx.ens_wr;
            ens_l[wr] = mix_l;
            ens_r[wr] = mix_r;
            if (b->ensemble != PM_ENS_OFF) {
                float plo = fx.ens_ph_lo + b->ens_inc_lo;
                float phi = fx.ens_ph_hi + b->ens_inc_hi;
                float d1, d2, d3, t1, t2, t3, wl, wr_out;
                if (plo >= 1.0f) plo -= 1.0f;
                if (phi >= 1.0f) phi -= 1.0f;
                fx.ens_ph_lo = plo;
                fx.ens_ph_hi = phi;

                /* 3-phase (0, 120, 240 deg) dual-LFO Solina/Polymoog string modulation! */
                d1 = 290.0f + pm_sin01(plo) * b->ens_dep_lo + pm_sin01(phi) * b->ens_dep_hi;
                d2 = 340.0f + pm_sin01(plo + 0.3333f) * b->ens_dep_lo + pm_sin01(phi + 0.3333f) * b->ens_dep_hi;
                d3 = 390.0f + pm_sin01(plo + 0.6667f) * b->ens_dep_lo + pm_sin01(phi + 0.6667f) * b->ens_dep_hi;

                t1 = pm_read_ring(ens_l, ENS_MASK, wr, d1);
                t2 = 0.5f * (pm_read_ring(ens_l, ENS_MASK, wr, d2) + pm_read_ring(ens_r, ENS_MASK, wr, d2));
                t3 = pm_read_ring(ens_r, ENS_MASK, wr, d3);

                if (b->ensemble == PM_ENS_SYMPH) {
                    /* 4th deep slow-drifting symphonic halo tap */
                    float d4 = 580.0f + pm_sin01(plo + 0.50f) * (b->ens_dep_lo * 1.45f);
                    float t4l = pm_read_ring(ens_r, ENS_MASK, wr, d4);
                    float t4r = pm_read_ring(ens_l, ENS_MASK, wr, d4 + 64.0f);
                    wl     = t1 * 0.44f + t2 * 0.34f + t4l * 0.34f;
                    wr_out = t3 * 0.44f + t2 * 0.34f + t4r * 0.34f;
                } else {
                    wl     = t1 * 0.58f + t2 * 0.48f;
                    wr_out = t3 * 0.58f + t2 * 0.48f;
                }

                /* Warm BBD clock low-pass */
                fx.ens_lp_l += (wl - fx.ens_lp_l) * 0.44f;
                fx.ens_lp_r += (wr_out - fx.ens_lp_r) * 0.44f;

                mix_l = mix_l * (1.0f - b->ens_wet * 0.46f) + fx.ens_lp_l * b->ens_wet;
                mix_r = mix_r * (1.0f - b->ens_wet * 0.46f) + fx.ens_lp_r * b->ens_wet;
            }
            fx.ens_wr = (wr + 1u) & ENS_MASK;
        }

        /* ========== 5. WARM STEREO PING-PONG TAPE ECHO ========== */
        if (b->dly_mix > 0.002f) {
            uint32_t wr = fx.dly_wr;
            uint32_t dt_l, dt_r;
            float tap_l, tap_r;
            fx.dly_time_sm += (b->dly_tgt - fx.dly_time_sm) * 0.0012f;
            dt_l = (uint32_t)fx.dly_time_sm;
            dt_r = (dt_l * 3u) >> 2;    /* golden 3:4 stereo offset */
            if (dt_l < 64u) dt_l = 64u;
            if (dt_l > DLY_LEN - 64u) dt_l = DLY_LEN - 64u;
            if (dt_r < 48u) dt_r = 48u;

            tap_l = (float)dly_l[(wr - dt_l) & DLY_MASK] * (1.0f / 20000.0f);
            tap_r = (float)dly_r[(wr - dt_r) & DLY_MASK] * (1.0f / 20000.0f);

            fx.dly_lp_l += (tap_l - fx.dly_lp_l) * 0.34f;
            fx.dly_lp_r += (tap_r - fx.dly_lp_r) * 0.34f;

            dly_l[wr] = (int16_t)(pm_tanh(mix_l * 0.65f + fx.dly_lp_r * b->dly_fb) * 20000.0f);
            dly_r[wr] = (int16_t)(pm_tanh(mix_r * 0.65f + fx.dly_lp_l * b->dly_fb) * 20000.0f);
            fx.dly_wr = (wr + 1u) & DLY_MASK;

            mix_l += fx.dly_lp_l * b->dly_mix;
            mix_r += fx.dly_lp_r * b->dly_mix;
        }

        /* ========== 6. VELVET CATHEDRAL REVERB + ANGELIC OCTAVE SHIMMER HALO ========== */
        if (b->rev_mix > 0.002f) {
            float mono = (mix_l + mix_r) * 0.34f;
            float shim = 0.0f;
            float diff, mod_s, tl, tr, rl, rr;

            /* Dual-windowed octave-up (+12st) shimmer tap fed into cathedral diffuser! */
            {
                uint32_t swr = fx.shim_wr;
                shim_buf[swr] = mono + (fx.rv_tank_l + fx.rv_tank_r) * 0.22f;
                if (b->rev_shim > 0.005f) {
                    float sp = fx.shim_ph - (1.0f / (float)SHIM_LEN);
                    float sp2, d1, d2, w1, w2, raw;
                    if (sp < 0.0f) sp += 1.0f;
                    fx.shim_ph = sp;
                    sp2 = sp + 0.5f;
                    if (sp2 >= 1.0f) sp2 -= 1.0f;

                    /* Reading at 2x speed (delay shrinks by 1 sample/sample -> +1 octave!) */
                    d1 = 16.0f + sp  * (float)(SHIM_LEN - 64u);
                    d2 = 16.0f + sp2 * (float)(SHIM_LEN - 64u);
                    w1 = 1.0f - (sp  < 0.5f ? (1.0f - 2.0f * sp)  : (2.0f * sp  - 1.0f));
                    w2 = 1.0f - (sp2 < 0.5f ? (1.0f - 2.0f * sp2) : (2.0f * sp2 - 1.0f));
                    raw = pm_read_ring(shim_buf, SHIM_MASK, swr, d1) * w1
                        + pm_read_ring(shim_buf, SHIM_MASK, swr, d2) * w2;
                    /* Silky warmth filter on shimmer so it glows like angels, never harsh! */
                    fx.shim_lp += (raw - fx.shim_lp) * 0.26f;
                    shim = fx.shim_lp * b->rev_shim;
                }
                fx.shim_wr = (swr + 1u) & SHIM_MASK;
            }

            diff = pm_rv_ap(rv_ap1, RV_AP1, &fx.p_ap1, mono + shim * 0.65f, 0.72f);
            diff = pm_rv_ap(rv_ap2, RV_AP2, &fx.p_ap2, diff, 0.72f);
            diff = pm_rv_ap(rv_ap3, RV_AP3, &fx.p_ap3, diff, 0.62f);
            diff = pm_rv_ap(rv_ap4, RV_AP4, &fx.p_ap4, diff, 0.62f);

            fx.rv_lfo += 0.58f * PM_INV_SR;
            if (fx.rv_lfo >= 1.0f) fx.rv_lfo -= 1.0f;
            mod_s = pm_sin01(fx.rv_lfo) * 10.0f;

            /* Left Cathedral Tank */
            {
                float x = diff + fx.rv_tank_r * b->rev_decay;
                uint32_t p = fx.p_la1;
                uint32_t rp = p + RV_LA1 - (uint32_t)(14 + (int32_t)mod_s);
                if (rp >= RV_LA1) rp -= RV_LA1;
                float d = rv_la1[rp];
                float v1 = x + 0.64f * d;
                float y1 = d - 0.64f * v1;
                rv_la1[p] = v1;
                if (++p >= RV_LA1) p = 0u;
                fx.p_la1 = p;

                p = fx.p_ld1; d = rv_ld1[p]; rv_ld1[p] = y1;
                if (++p >= RV_LD1) p = 0u;
                fx.p_ld1 = p;

                fx.rv_lp_l += (d - fx.rv_lp_l) * b->rev_damp;
                y1 = pm_rv_ap(rv_la2, RV_LA2, &fx.p_la2, fx.rv_lp_l * b->rev_decay, 0.50f);

                p = fx.p_ld2; tl = rv_ld2[p]; rv_ld2[p] = y1;
                if (++p >= RV_LD2) p = 0u;
                fx.p_ld2 = p;
                fx.rv_tank_l = tl;
            }
            /* Right Cathedral Tank */
            {
                float x = diff + fx.rv_tank_l * b->rev_decay;
                uint32_t p = fx.p_ra1;
                uint32_t rp = p + RV_RA1 - (uint32_t)(14 - (int32_t)mod_s);
                if (rp >= RV_RA1) rp -= RV_RA1;
                float d = rv_ra1[rp];
                float v1 = x + 0.64f * d;
                float y1 = d - 0.64f * v1;
                rv_ra1[p] = v1;
                if (++p >= RV_RA1) p = 0u;
                fx.p_ra1 = p;

                p = fx.p_rd1; d = rv_rd1[p]; rv_rd1[p] = y1;
                if (++p >= RV_RD1) p = 0u;
                fx.p_rd1 = p;

                fx.rv_lp_r += (d - fx.rv_lp_r) * b->rev_damp;
                y1 = pm_rv_ap(rv_ra2, RV_RA2, &fx.p_ra2, fx.rv_lp_r * b->rev_decay, 0.50f);

                p = fx.p_rd2; tr = rv_rd2[p]; rv_rd2[p] = y1;
                if (++p >= RV_RD2) p = 0u;
                fx.p_rd2 = p;
                fx.rv_tank_r = tr;
            }

            rl = fx.rv_lp_l * 0.56f + tr * 0.44f - fx.rv_lp_r * 0.22f;
            rr = fx.rv_lp_r * 0.56f + tl * 0.44f - fx.rv_lp_l * 0.22f;
            mix_l = mix_l * (1.0f - b->rev_mix * 0.34f) + rl * b->rev_mix * 1.15f;
            mix_r = mix_r * (1.0f - b->rev_mix * 0.34f) + rr * b->rev_mix * 1.15f;
        }

        /* Master stereo AC-coupling DC blocker (~10 Hz) */
        {
            float yl = mix_l - fx.dc_xl + 0.9985f * fx.dc_yl;
            float yr = mix_r - fx.dc_xr + 0.9985f * fx.dc_yr;
            fx.dc_xl = mix_l; fx.dc_yl = yl;
            fx.dc_xr = mix_r; fx.dc_yr = yr;
            mix_l = yl; mix_r = yr;
        }

        gnow += (gtgt - gnow) * 0.004f;
        mix_l = pm_tanh(mix_l * 0.82f) * gnow;
        mix_r = pm_tanh(mix_r * 0.82f) * gnow;

        lr[2u * i]      = (int32_t)mix_l;
        lr[2u * i + 1u] = (int32_t)mix_r;
    }

    gain_now = gnow;
}

/* ----------------------------------------------------- control-rate helpers --- */

static float pm_env_c(uint8_t val)
{
    float sec = (val == 0u) ? 0.0020f : (0.0028f * fm_exp2f((float)val * 0.114f));
    return 1.0f - fm_expf(-1.0f / (sec * PM_SR));
}

static float pm_curve_vel(uint8_t vel)
{
    float v = (float)vel * (1.0f / 127.0f);
    if (cfg_vel_curve == 0u) return fm_sqrtf(v);
    if (cfg_vel_curve == 2u) return v * v;
    return v;
}

static uint32_t pm_find_voice(int32_t note)
{
    uint32_t i, best = 0u, oldest = 0xFFFFFFFFu;
    for (i = 0; i < PM_VOICES; i++)
        if (voices[i].active && voices[i].note == note)
            return i;
    for (i = 0; i < PM_VOICES; i++)
        if (!voices[i].active)
            return i;
    for (i = 0; i < PM_VOICES; i++) {
        if (!voices[i].gate && voices[i].age < oldest) {
            oldest = voices[i].age;
            best = i;
        }
    }
    if (oldest != 0xFFFFFFFFu) return best;
    for (i = 0; i < PM_VOICES; i++) {
        if (voices[i].age < oldest) {
            oldest = voices[i].age;
            best = i;
        }
    }
    return best;
}

static void pm_trigger_voice(uint32_t idx, int32_t note, uint8_t vel, int legato)
{
    pm_voice_t *vc = &voices[idx];
    vc->note = note;
    vc->age = voice_clock++;
    vc->gate = 1u;
    vc->held = 1u;
    vc->vel = vel ? vel : 1u;
    vc->vel_f = pm_curve_vel(vc->vel);
    vc->prs = 0u;
    vc->pitch_tgt = (float)note;
    if (!vc->active || !legato) {
        vc->pitch_cur = (float)note;
        vc->amp_st = ENV_ATK;
        vc->flt_st = ENV_ATK;
        vc->vib_env = (cur_p.vib_delay == 0u) ? 1.0f : 0.0f;
        if (!vc->active) {
            vc->amp_env = 0.0f;
            vc->flt_env = 0.0f;
            vc->l1 = vc->l2 = vc->l3 = vc->l4 = 0.0f;
            /* Slight phase offset per voice card prevents sterile phase-locked clicks */
            vc->ph1 = (float)idx * 0.137f;
            vc->ph2 = (float)idx * 0.271f;
            vc->ph_sub = (float)idx * 0.091f;
        }
    }
    vc->active = 1u;
}

static void pm_demo_release(void)
{
    uint32_t i;
    for (i = 0; i < 5u; i++) {
        if (demo_held[i] >= 0) {
            pm_dsp_note_off(demo_held[i]);
            demo_held[i] = -1;
        }
    }
}

/* Spine-tingling 1978 Polymoog Vox Humana / Oxygene lush chord progression */
static void pm_demo_step(uint32_t n)
{
    static const int8_t CHORDS[4][5] = {
        { 45, 57, 64, 67, 71 },         /* Am9 (classic Cars / Vox Humana!) */
        { 41, 53, 60, 64, 69 },         /* Fmaj7 */
        { 48, 60, 64, 67, 74 },         /* Cadd9 */
        { 43, 55, 62, 67, 71 },         /* G6/9 */
    };
    static const uint8_t VELS[4] = { 98, 92, 102, 96 };
    const uint32_t step_len = (uint32_t)(PM_SR * 1.45f);
    const uint32_t gate_len = (uint32_t)(PM_SR * 1.25f);
    uint32_t i;

    if (!demo_on) return;

    if (demo_samples == 0u) {
        uint32_t s = demo_step & 3u;
        if (cur_p.voice_mode == PM_VMODE_POLY8) {
            for (i = 0; i < 5u; i++) {
                demo_held[i] = CHORDS[s][i];
                pm_dsp_note_on(demo_held[i], VELS[s]);
            }
        } else {
            int8_t nt = CHORDS[s][demo_step % 5u];
            demo_held[0] = nt;
            pm_dsp_note_on(nt, VELS[s]);
        }
    }
    demo_samples += n;
    if (demo_samples >= gate_len && demo_held[0] >= 0)
        pm_demo_release();
    if (demo_samples >= step_len) {
        demo_samples = 0u;
        demo_step++;
    }
}

/* --------------------------------------------------------------- public API --- */

void pm_dsp_init(void)
{
    uint32_t i;
    for (i = 0; i < PM_VOICES; i++) {
        voices[i] = (pm_voice_t){0};
        voices[i].note = -1;
    }
    fx = (pm_fx_t){0};
    fx.dly_time_sm = 7500.0f;
    for (i = 0; i < ENS_LEN; i++)  { ens_l[i] = 0.0f; ens_r[i] = 0.0f; }
    for (i = 0; i < DLY_LEN; i++)  { dly_l[i] = 0; dly_r[i] = 0; }
    for (i = 0; i < SHIM_LEN; i++) shim_buf[i] = 0.0f;
    for (i = 0; i < RV_AP1; i++) rv_ap1[i] = 0.0f;
    for (i = 0; i < RV_AP2; i++) rv_ap2[i] = 0.0f;
    for (i = 0; i < RV_AP3; i++) rv_ap3[i] = 0.0f;
    for (i = 0; i < RV_AP4; i++) rv_ap4[i] = 0.0f;
    for (i = 0; i < RV_LA1; i++) rv_la1[i] = 0.0f;
    for (i = 0; i < RV_LD1; i++) rv_ld1[i] = 0.0f;
    for (i = 0; i < RV_LA2; i++) rv_la2[i] = 0.0f;
    for (i = 0; i < RV_LD2; i++) rv_ld2[i] = 0.0f;
    for (i = 0; i < RV_RA1; i++) rv_ra1[i] = 0.0f;
    for (i = 0; i < RV_RD1; i++) rv_rd1[i] = 0.0f;
    for (i = 0; i < RV_RA2; i++) rv_ra2[i] = 0.0f;
    for (i = 0; i < RV_RD2; i++) rv_rd2[i] = 0.0f;
    meter = (pm_meter_t){0};
    gain_now = 0.0f;
}

void pm_dsp_set_preset(const pm_preset_t *p)
{
    cur_p = *p;
}

void pm_dsp_set_global(uint8_t bend_range, uint8_t vel_curve, uint8_t prs_dest)
{
    cfg_bend_range = bend_range ? bend_range : 2u;
    cfg_vel_curve = vel_curve;
    cfg_prs_dest = prs_dest;
}

void pm_dsp_note_on(int32_t note, uint8_t vel)
{
    uint32_t i;
    if (vel == 0u) { pm_dsp_note_off(note); return; }
    if (cur_p.voice_mode == PM_VMODE_MONO) {
        int legato = (voices[0].active && voices[0].gate && cur_p.glide > 0u);
        mono_last_note = note;
        pm_trigger_voice(0u, note, vel, legato);
    } else if (cur_p.voice_mode == PM_VMODE_UNI4) {
        for (i = 0; i < 4u; i++)
            pm_trigger_voice(i, note, vel, 0);
    } else {
        pm_trigger_voice(pm_find_voice(note), note, vel, 0);
    }
}

void pm_dsp_note_off(int32_t note)
{
    uint32_t i;
    if (cur_p.voice_mode == PM_VMODE_MONO) {
        if (note == mono_last_note) {
            voices[0].held = 0u;
            if (!ctrl_sustain) {
                voices[0].gate = 0u;
                if (voices[0].active) { voices[0].amp_st = ENV_REL; voices[0].flt_st = ENV_REL; }
            }
        }
        return;
    }
    for (i = 0; i < PM_VOICES; i++) {
        if (voices[i].active && voices[i].note == note) {
            voices[i].held = 0u;
            if (!ctrl_sustain) {
                voices[i].gate = 0u;
                voices[i].amp_st = ENV_REL;
                voices[i].flt_st = ENV_REL;
            }
        }
    }
}

void pm_dsp_poly_pressure(int32_t note, uint8_t prs)
{
    uint32_t i;
    for (i = 0; i < PM_VOICES; i++)
        if (voices[i].active && voices[i].note == note)
            voices[i].prs = prs;
}

void pm_dsp_channel_pressure(uint8_t prs) { ctrl_cprs = (float)prs * (1.0f / 127.0f); }
void pm_dsp_pitch_bend(int32_t bend14)    { ctrl_bend = fm_clampf((float)bend14 * (1.0f / 8192.0f), -1.0f, 1.0f); }
void pm_dsp_mod_wheel(uint8_t val)        { ctrl_mod = (float)val * (1.0f / 127.0f); }

void pm_dsp_sustain(uint8_t down)
{
    uint32_t i;
    ctrl_sustain = down ? 1u : 0u;
    if (!ctrl_sustain) {
        for (i = 0; i < PM_VOICES; i++) {
            if (voices[i].active && !voices[i].held) {
                voices[i].gate = 0u;
                voices[i].amp_st = ENV_REL;
                voices[i].flt_st = ENV_REL;
            }
        }
    }
}

void pm_dsp_all_notes_off(void)
{
    uint32_t i;
    ctrl_sustain = 0u;
    mono_last_note = -1;
    for (i = 0; i < PM_VOICES; i++) {
        voices[i].gate = 0u;
        voices[i].held = 0u;
        if (voices[i].active) { voices[i].amp_st = ENV_REL; voices[i].flt_st = ENV_REL; }
    }
}

void pm_dsp_panic(void)
{
    uint32_t i;
    demo_on = 0u;
    ctrl_sustain = 0u;
    mono_last_note = -1;
    for (i = 0; i < PM_VOICES; i++) {
        voices[i].active = 0u;
        voices[i].gate = 0u;
        voices[i].held = 0u;
        voices[i].amp_env = 0.0f;
        voices[i].flt_env = 0.0f;
        voices[i].amp_st = ENV_IDLE;
        voices[i].flt_st = ENV_IDLE;
    }
    gain_now = 0.0f;
}

void pm_dsp_demo_toggle(int on)
{
    if (on && !demo_on) { demo_on = 1u; demo_samples = 0u; demo_step = 0u; }
    else if (!on && demo_on) { demo_on = 0u; pm_demo_release(); }
}

int  pm_dsp_demo_running(void)     { return (int)demo_on; }
void pm_dsp_get_meter(pm_meter_t *m) { *m = meter; }

static float pm_svf_g(float hz)
{
    float x = 3.14159265f * fm_clampf(hz, 40.0f, 12500.0f) * PM_INV_SR;
    /* Accurate tan(x) approximation on [0, 0.9] */
    float x2 = x * x;
    return x * (1.0f + x2 * (0.3333f + 0.1333f * x2));
}

void pm_dsp_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    pm_block_t blk;
    float dt_blk = (float)n * PM_INV_SR;
    float vib_hz = 0.45f * fm_exp2f((float)cur_p.vib_rate * 0.052f);
    float pwm_hz = 0.14f * fm_exp2f((float)cur_p.pwm_rate * 0.055f);
    float vib_val, pwm_val, drift_val;
    float bend_semi = ctrl_bend * (float)cfg_bend_range;
    float spread_amt = (float)cur_p.spread * 0.01f;
    float det_semi = (float)cur_p.detune * 0.0045f;     /* 0..45 cents rank-2 detune */
    float drift_amt = (float)cur_p.drift * 0.01f;
    float vib_ramp = (cur_p.vib_delay == 0u) ? 1.0f : (dt_blk / (0.05f + (float)cur_p.vib_delay * 0.024f));
    float glide_c = (cur_p.voice_mode == PM_VMODE_POLY8 || cur_p.glide == 0u)
                  ? 1.0f : (1.0f - fm_expf(-dt_blk / (0.008f + (float)cur_p.glide * 0.005f)));
    float base_cut_norm = (float)cur_p.vcf_cut * 0.01f;
    float live_cut = base_cut_norm;
    float max_amp = 0.0f;
    uint32_t v, active_cnt = 0u;

    if (demo_on)
        pm_demo_step(n);

    /* Vibrato, PWM, and subtle thermal drift LFOs */
    vib_ph += vib_hz * dt_blk;
    if (vib_ph >= 1.0f) vib_ph -= fm_floorf(vib_ph);
    vib_val = fm_sin_turns(vib_ph);

    pwm_ph += pwm_hz * dt_blk;
    if (pwm_ph >= 1.0f) pwm_ph -= fm_floorf(pwm_ph);
    pwm_val = fm_sin_turns(pwm_ph);

    drift_ph += 0.17f * dt_blk;
    if (drift_ph >= 1.0f) drift_ph -= fm_floorf(drift_ph);
    drift_val = fm_sin_turns(drift_ph);

    /* Flush denormals across FX states */
    fx.r_lo_l1 = fm_flush(fx.r_lo_l1); fx.r_lo_l2 = fm_flush(fx.r_lo_l2);
    fx.r_lo_r1 = fm_flush(fx.r_lo_r1); fx.r_lo_r2 = fm_flush(fx.r_lo_r2);
    fx.r_md_l1 = fm_flush(fx.r_md_l1); fx.r_md_l2 = fm_flush(fx.r_md_l2);
    fx.r_md_r1 = fm_flush(fx.r_md_r1); fx.r_md_r2 = fm_flush(fx.r_md_r2);
    fx.r_hi_l1 = fm_flush(fx.r_hi_l1); fx.r_hi_l2 = fm_flush(fx.r_hi_l2);
    fx.r_hi_r1 = fm_flush(fx.r_hi_r1); fx.r_hi_r2 = fm_flush(fx.r_hi_r2);
    fx.phs_fbl = fm_flush(fx.phs_fbl); fx.phs_fbr = fm_flush(fx.phs_fbr);
    fx.ens_lp_l = fm_flush(fx.ens_lp_l); fx.ens_lp_r = fm_flush(fx.ens_lp_r);
    fx.dly_lp_l = fm_flush(fx.dly_lp_l); fx.dly_lp_r = fm_flush(fx.dly_lp_r);
    fx.shim_lp = fm_flush(fx.shim_lp);
    fx.rv_lp_l = fm_flush(fx.rv_lp_l); fx.rv_lp_r = fm_flush(fx.rv_lp_r);
    fx.rv_tank_l = fm_flush(fx.rv_tank_l); fx.rv_tank_r = fm_flush(fx.rv_tank_r);
    fx.dc_yl = fm_flush(fx.dc_yl); fx.dc_yr = fm_flush(fx.dc_yr);

    for (v = 0; v < PM_VOICES; v++) {
        pm_voice_t *vc = &voices[v];
        float prs_f, vib_amt, card_p, note_f, f1, f2, cut_n, cut_hz, g, emp, pan;

        if (!vc->active) {
            meter.voice_lvl[v] = 0u;
            continue;
        }
        active_cnt++;

        vc->pitch_cur += (vc->pitch_tgt - vc->pitch_cur) * glide_c;
        vc->vib_env += vib_ramp;
        if (vc->vib_env > 1.0f) vc->vib_env = 1.0f;

        prs_f = fm_maxf((float)vc->prs * (1.0f / 127.0f), ctrl_cprs);
        vib_amt = ((float)cur_p.vib_depth * 0.011f) * vc->vib_env + ctrl_mod * 0.45f
                + ((cfg_prs_dest == 2u || cfg_prs_dest == 3u) ? prs_f * 0.36f : 0.0f);

        card_p = (CARD_PITCH[v] + 0.03f * drift_val * ((v & 1u) ? 1.0f : -1.0f)) * drift_amt;
        note_f = vc->pitch_cur + bend_semi + vib_val * vib_amt + card_p;
        if (cur_p.voice_mode == PM_VMODE_UNI4 && v < 4u)
            note_f += UNI4_DET[v] * (0.45f + (float)cur_p.detune * 0.018f);

        f1 = 440.0f * fm_exp2f((note_f - 69.0f) * (1.0f / 12.0f));
        f2 = 440.0f * fm_exp2f((note_f + det_semi - 69.0f) * (1.0f / 12.0f));
        vc->inc1 = fm_clampf(f1 * PM_INV_SR, 0.0001f, 0.44f);
        vc->inc2 = fm_clampf(f2 * PM_INV_SR, 0.0001f, 0.44f);
        vc->inc_sub = vc->inc1 * 0.5f;

        /* Per-voice 24 dB/oct Moog Ladder Cutoff (Base + Env + Keytrack + Vel + Pressure + Card Drift) */
        {
            float kbd = ((note_f - 60.0f) * (1.0f / 60.0f)) * ((float)cur_p.vcf_kbd * 0.0065f);
            float vel_b = (vc->vel_f - 0.55f) * ((float)cur_p.vcf_vel * 0.0055f);
            float env_b = vc->flt_env * ((float)cur_p.vcf_env * 0.0090f);
            float prs_b = (cfg_prs_dest == 1u || cfg_prs_dest == 3u) ? (prs_f * 0.35f) : 0.0f;
            cut_n = fm_clampf(base_cut_norm + env_b + kbd + vel_b + prs_b, 0.02f, 1.0f);
        }
        cut_hz = 65.0f * fm_exp2f(cut_n * 7.65f) * (1.0f + (CARD_CUT[v] - 1.0f) * drift_amt);
        cut_hz = fm_clampf(cut_hz, 55.0f, 15500.0f);
        g = 1.0f - fm_expf(-6.2831853f * cut_hz * PM_INV_SR);
        vc->vcf_g = fm_clampf(g, 0.005f, 0.82f);

        emp = (float)cur_p.vcf_emp * 0.01f;
        vc->vcf_k = emp * emp * 3.55f;  /* musical Moog Ladder emphasis, warm & self-singing */

        vc->amp_scale = (0.38f + 0.62f * vc->vel_f) * (cur_p.voice_mode == PM_VMODE_UNI4 ? 0.34f : 0.42f);

        pan = VOICE_PAN[v] * spread_amt;
        vc->pan_l = 0.7071f * (1.0f - pan * 0.58f);
        vc->pan_r = 0.7071f * (1.0f + pan * 0.58f);

        {
            int32_t lv = (int32_t)(vc->amp_env * 255.0f);
            meter.voice_lvl[v] = (uint8_t)(lv > 255 ? 255 : lv);
            if (vc->amp_env > max_amp) {
                max_amp = vc->amp_env;
                live_cut = cut_n;
            }
        }
    }
    meter.active_count = (uint8_t)active_cnt;
    meter.live_cut = fm_clampf(live_cut, 0.0f, 1.0f);
    meter.phs_lfo = fm_sin_turns(fx.phs_ph);

    /* Pack block struct for SRAM hot loop */
    blk.n = n;
    blk.res_mode = cur_p.res_mode;
    blk.ensemble = cur_p.ensemble;

    {
        float sl = (float)cur_p.saw_lvl * 0.01f;
        float pl = (float)cur_p.pls_lvl * 0.01f;
        float sb = (float)cur_p.sub_lvl * 0.01f;
        float norm = 1.0f / fm_maxf(sl + pl + sb * 0.8f, 0.85f);
        blk.saw_lvl = sl * norm;
        blk.pls_lvl = pl * norm;
        blk.sub_lvl = sb * norm * 0.85f;
    }

    blk.pw = fm_clampf(0.50f + pwm_val * ((float)cur_p.pwm_depth * 0.0038f), 0.12f, 0.88f);
    blk.vcf_mix = (float)cur_p.vcf_mix * 0.01f;

    blk.amp_atk = pm_env_c(cur_p.amp_atk);
    blk.amp_dec = pm_env_c(cur_p.amp_dec);
    blk.amp_sus = (float)cur_p.amp_sus * 0.01f;
    blk.amp_rel = pm_env_c(cur_p.amp_rel);
    blk.flt_atk = pm_env_c(cur_p.flt_atk);
    blk.flt_dec = pm_env_c(cur_p.flt_dec);
    blk.flt_sus = (float)cur_p.flt_sus * 0.01f;

    /* 3-Band Polymoog Resonator frequencies (slight stereo spread for lush width!) */
    {
        float flo = 95.0f  * fm_exp2f((float)cur_p.res_lo  * 0.021f);   /* 95 Hz .. 405 Hz */
        float fmd = 340.0f * fm_exp2f((float)cur_p.res_mid * 0.026f);   /* 340 Hz .. 2.06 kHz */
        float fhi = 1400.0f * fm_exp2f((float)cur_p.res_hi * 0.023f);   /* 1.4 kHz .. 6.9 kHz */
        blk.res_mix = (float)cur_p.res_mix * 0.01f;
        blk.g_lo_l = pm_svf_g(flo * 0.96f); blk.g_lo_r = pm_svf_g(flo * 1.04f);
        blk.g_md_l = pm_svf_g(fmd * 0.95f); blk.g_md_r = pm_svf_g(fmd * 1.05f);
        blk.g_hi_l = pm_svf_g(fhi * 0.96f); blk.g_hi_r = pm_svf_g(fhi * 1.04f);
        blk.q_lo = 0.58f;
        blk.q_md = 0.42f;   /* Iconic Vox Humana vocal formant Q */
        blk.q_hi = 0.55f;
    }

    /* 6-Stage Stereo Analog Phaser */
    blk.phs_mix = (float)cur_p.phs_depth * 0.01f;
    blk.phs_inc = (0.06f * fm_exp2f((float)cur_p.phs_rate * 0.062f)) * PM_INV_SR;
    blk.phs_fb  = 0.46f + (float)cur_p.phs_depth * 0.0022f;

    /* Dual-LFO 3-Phase Solina / Polymoog BBD Ensemble Chorus */
    if (cur_p.ensemble == PM_ENS_DUO) {
        blk.ens_inc_lo = 0.36f * PM_INV_SR; blk.ens_inc_hi = 0.72f * PM_INV_SR;
        blk.ens_dep_lo = 65.0f; blk.ens_dep_hi = 10.0f; blk.ens_wet = 0.48f;
    } else if (cur_p.ensemble == PM_ENS_ENSEM) {
        blk.ens_inc_lo = 0.54f * PM_INV_SR; blk.ens_inc_hi = 5.65f * PM_INV_SR;
        blk.ens_dep_lo = 115.0f; blk.ens_dep_hi = 18.0f; blk.ens_wet = 0.72f;
    } else {
        /* SYMPH: ultra-wide orchestral 4-tap dual-LFO ensemble */
        blk.ens_inc_lo = 0.44f * PM_INV_SR; blk.ens_inc_hi = 5.95f * PM_INV_SR;
        blk.ens_dep_lo = 148.0f; blk.ens_dep_hi = 22.0f; blk.ens_wet = 0.84f;
    }

    /* Stereo Tape Echo */
    blk.dly_tgt = 2400.0f + (float)cur_p.dly_time * 134.0f;  /* 55 ms .. 358 ms */
    blk.dly_fb  = 0.42f + (float)cur_p.dly_mix * 0.0028f;
    blk.dly_mix = (float)cur_p.dly_mix * 0.0072f;

    /* Velvet Cathedral Modulated Reverb + Shimmer */
    blk.rev_decay = 0.42f + (float)cur_p.rev_size * 0.0054f; /* up to 0.96 endless cathedral! */
    blk.rev_damp  = 0.24f + (100.0f - (float)cur_p.rev_size) * 0.0032f; /* larger = silkier */
    blk.rev_mix   = (float)cur_p.rev_mix * 0.0088f;
    blk.rev_shim  = (float)cur_p.rev_shim * 0.0072f;

    blk.master_tgt = (float)master_q12 * (1.0f / 4096.0f) * 8150000.0f;

    PLAT_FAR(pm_dsp_loop)(lr, &blk);
}
