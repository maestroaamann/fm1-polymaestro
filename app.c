/* SPDX-License-Identifier: MPL-2.0 */
/* PolyMaestro: Lush 8-voice Polymoog 203a / 280a Emulation for M-VAVE FM-1.
 *
 * Intuitive Vintage 1975 Polymoog Interface:
 *   - Matte black Moog anodized panel with walnut wood end-cheeks & backlit rocker accents
 *   - Live 3-Band Resonator + 24 dB/oct Moog Ladder Filter visualizer on HOME & Filter pages
 *   - 56 built-in Factory Presets (P00..P15 Original Polymoog + P16..P55 40 New Varied) in ROM
 *   - 64 saveable User Internal slots (U00..U63) in flash with 2-step Save & naming
 *   - Full USB-MIDI, TRS MIDI IN, BLE-MIDI (own stack), USB Audio, velocity + poly aftertouch */

#include "fastmath.h"
#include "pm_dsp.h"
#include "pm_presets.h"

/* ------------------------------------------- 1975 Moog Polymoog panel palette */
#define PM_BG       RGB(16, 14, 13)      /* matte charcoal-black Moog chassis */
#define PM_WALNUT   RGB(98, 56, 28)      /* classic Moog walnut wood trim */
#define PM_WAL_HI   RGB(142, 86, 44)     /* walnut wood highlight bevel */
#define PM_CARD     RGB(28, 25, 24)      /* dark panel module card */
#define PM_CARD_HI  RGB(48, 41, 34)      /* highlighted active card */
#define PM_BORDER   RGB(68, 59, 52)      /* brushed bronze-grey hairline */
#define PM_VIZ_BG   RGB(18, 17, 21)      /* dark studio filter analyzer inset */
#define PM_VIZ_GRD  RGB(36, 33, 40)      /* subtle analyzer grid */

/* Signature Polymoog backlit rocker switch colors */
#define PM_AMBER    RGB(246, 174, 58)    /* glowing Moog gold-amber (HOME / VCF / ORIG) */
#define PM_ORANGE   RGB(242, 106, 52)    /* warm coral-orange (OSC / RESONATOR / SAVE) */
#define PM_EMERALD  RGB(76, 224, 152)    /* Solina/Polymoog Ensemble silk emerald (LUSH) */
#define PM_SKY      RGB(92, 192, 248)    /* crisp envelope & phaser sky blue (ENV) */
#define PM_VIOLET   RGB(186, 134, 252)   /* cathedral shimmer halo violet (REVERB) */
#define PM_IVORY    RGB(244, 238, 226)   /* crisp vintage faceplate white */
#define PM_MUTED    RGB(148, 136, 124)   /* warm secondary legend */
#define PM_DIM      RGB(78, 70, 64)      /* subtle inactive text */

/* -------------------------------------------------------- flash persistence --- */
#define PM_SET_MAGIC   0x504D3031u       /* "PM01" */
#define PM_USER_MAGIC  0x504D5531u       /* "PMU1" */
#define PM_USER_HALF   32u               /* U00..U31 in OBJ_USER_A, U32..U63 in OBJ_USER_B */
#define PM_TOTAL_SLOTS (PM_NFACTORY + PM_NUSER) /* 120 total (0..55=P00..P55, 56..119=U00..U63) */

typedef struct {
    uint32_t magic;
    int8_t   octave;                     /* -2 .. +2 */
    uint8_t  slot;                       /* 0..55 = P00..P55, 56..119 = U00..U63 */
    uint8_t  midi_ch;                    /* 0 = OMNI, 1..16 */
    uint8_t  vel_curve;                  /* 0=SOFT, 1=NORM, 2=HARD */
    uint8_t  bend_range;                 /* 1..12 */
    uint8_t  prs_dest;                   /* 0=OFF, 1=CUTOFF, 2=VIB, 3=BOTH */
    uint8_t  ble_off;                    /* 0=ON, 1=OFF */
    uint8_t  rsv;
} pm_settings_t;

typedef struct {
    uint32_t magic;
    uint32_t version;
    uint32_t count;
    uint32_t rsv;
    pm_preset_t p[PM_USER_HALF];
} pm_user_bank_t;

_Static_assert(sizeof(pm_user_bank_t) <= PLAT_STORE_MAX, "pm_user_bank_t fits in store object");

static pm_settings_t set;
static pm_user_bank_t user_a PLAT_POOL;
static pm_user_bank_t user_b PLAT_POOL;

static pm_preset_t edit_p;               /* active working preset */
static pm_preset_t saved_copy;           /* for A/B compare */
static uint8_t dirty;
static uint8_t comparing;
static uint8_t save_mode;                /* 1 while choosing user slot U00..U63 & name */
static uint8_t save_slot;                /* 0..63 -> U00..U63 */
static uint8_t save_name_idx;            /* 0 = keep current name, 1..12 templates */

/* -------------------------------------------------------------- UI pages --- */
enum {
    PG_HOME = 0,
    PG_OSC1,                             /* EDIT 1/2: Saw, Pulse, Sub, Detune */
    PG_OSC2,                             /* EDIT 2/2: PWM Depth, PWM Rate, Voice, Drift */
    PG_VCF,                              /* SEL  1/3: Cutoff, Emphasis, Env Depth, VCF/Dir */
    PG_RES1,                             /* SEL  2/3: Res Mode, Res Mix, Lo Band, Mid Band */
    PG_RES2,                             /* SEL  3/3: Hi Band, Kbd Trk, Vel->Flt, Drift */
    PG_ENV1,                             /* ENV  1/2: Amp Attack, Decay, Sustain, Release */
    PG_ENV2,                             /* ENV  2/2: Flt Attack, Flt Decay, Flt Sustain, Glide */
    PG_FX1,                              /* FX   1/2: Ensemble, Phaser Depth, Phs Rate, Reverb */
    PG_FX2,                              /* FX   2/2: Rev Size, Shimmer, Echo Mix, Echo Time */
    PG_VIB,                              /* LFO     : Vib Rate, Vib Depth, Vib Delay, Spread */
    PG_GLO,                              /* GLO     : MIDI Ch, Vel Curve, Bend, Pressure Dest */
    PG_COUNT
};

static const char *const PG_NAME[PG_COUNT] = {
    "HOME", "OSC 1/2", "OSC 2/2", "VCF 1/3", "RESO 2/3", "RESO 3/3",
    "AMP ENV", "FLT ENV", "LUSH 1/2", "LUSH 2/2", "VIBRATO", "GLOBAL"
};

static const char *const CAT_STR[6]    = { "ORIG", "CHOIR", "SYNTH", "SPACE", "KEYS", "BASS" };
static const char *const RES_STR[4]    = { "OFF", "LP 3B", "BP VOX", "HP 3B" };
static const char *const ENS_STR[4]    = { "OFF", "DUO", "ENSEM", "SYMPH" };
static const char *const ENS_SHORT[4]  = { "OFF", "DUO", "ENS", "SYM" };
static const char *const VMODE_STR[3]  = { "POLY 8", "UNI 4", "MONO" };
static const char *const VCURVE_STR[3] = { "SOFT", "NORM", "HARD" };
static const char *const PRS_STR[4]    = { "OFF", "CUTOFF", "VIB", "BOTH" };

static const char *const USER_NAMES[13] = {
    "(KEEP)", "USER VOX", "USER STRNG", "USER CHOIR", "USER PAD",
    "USER BRASS", "USER ORGAN", "USER KEYS", "USER SPACE", "USER PHASR",
    "USER BASS", "USER LEAD", "USER DREAM"
};

static struct {
    uint8_t  page;
    uint8_t  redraw;
    uint32_t keys, btn;
    uint8_t  vel[NKEYS], prs[NKEYS];
    int32_t  key_note[NKEYS];
    uint32_t rec_t;
    uint32_t turned_at[4];
    char     msg[2][24];
    uint32_t msg_until;
    uint32_t cpu_pct;
    uint32_t anim_tick;
} ui;

static volatile uint32_t midi_rx_cnt;
static volatile uint8_t  midi_pc_pending;
static volatile uint8_t  midi_pc_val;
static volatile uint8_t  midi_cc_dirty;

/* --------------------------------------------------------- string helpers --- */
static void s_cat(char *d, const char *s)
{
    while (*d) d++;
    while (*s) *d++ = *s++;
    *d = 0;
}

static void s_copy(char *d, const char *s, uint32_t max)
{
    uint32_t i;
    for (i = 0; i + 1u < max && s && s[i]; i++)
        d[i] = s[i];
    d[i] = 0;
}

static void s_int(int32_t v, char *b)
{
    char t[12];
    int n = 0;
    uint32_t u = (uint32_t)(v < 0 ? -v : v);
    do t[n++] = (char)('0' + u % 10u);
    while ((u /= 10u) && n < 11);
    if (v < 0) *b++ = '-';
    while (n) *b++ = t[--n];
    *b = 0;
}

static void s_signed(int32_t v, char *b)
{
    if (v > 0) { *b++ = '+'; s_int(v, b); }
    else s_int(v, b);
}

static void s_slot_tag(uint32_t slot, char *b)
{
    uint32_t n = (slot < PM_NFACTORY) ? slot : (slot - PM_NFACTORY);
    b[0] = (slot < PM_NFACTORY) ? 'P' : 'U';
    b[1] = (char)('0' + (n / 10u) % 10u);
    b[2] = (char)('0' + n % 10u);
    b[3] = 0;
}

/* ------------------------------------------------------ preset persistence --- */
static pm_preset_t *user_ptr(uint32_t uidx)
{
    uidx &= 63u;
    if (uidx < PM_USER_HALF)
        return &user_a.p[uidx];
    return &user_b.p[uidx - PM_USER_HALF];
}

static const pm_preset_t *slot_ptr(uint32_t slot)
{
    if (slot < PM_NFACTORY)
        return &PM_FACTORY[slot];
    return user_ptr(slot - PM_NFACTORY);
}

static void init_user_slot(pm_preset_t *dst, uint32_t uidx)
{
    *dst = PM_FACTORY[PM_NFACTORY - 1u];
    dst->name[0] = 'U'; dst->name[1] = 'S'; dst->name[2] = 'E'; dst->name[3] = 'R';
    dst->name[4] = ' ';
    dst->name[5] = (char)('0' + (uidx / 10u) % 10u);
    dst->name[6] = (char)('0' + uidx % 10u);
    dst->name[7] = 0;
}

static void user_banks_default(void)
{
    uint32_t i;
    user_a.magic = PM_USER_MAGIC; user_a.version = 1u; user_a.count = PM_USER_HALF; user_a.rsv = 0u;
    user_b.magic = PM_USER_MAGIC; user_b.version = 1u; user_b.count = PM_USER_HALF; user_b.rsv = 0u;
    for (i = 0; i < PM_NUSER; i++)
        init_user_slot(user_ptr(i), i);
}

static void settings_defaults(void)
{
    set.magic = PM_SET_MAGIC;
    set.octave = 0;
    set.slot = 0u;                       /* Boot straight into P00 VOX HUMANA! */
    set.midi_ch = 0u;
    set.vel_curve = 1u;
    set.bend_range = 2u;
    set.prs_dest = 1u;                   /* Aftertouch -> Moog Ladder Cutoff bloom */
    set.ble_off = 0u;
    set.rsv = 0u;
}

static void sanitize_preset(pm_preset_t *p)
{
    p->name[11] = 0;
    if (p->cat > 5u) p->cat = PM_CAT_SYNTH;
    if (p->saw_lvl > 100u) p->saw_lvl = 85u;
    if (p->pls_lvl > 100u) p->pls_lvl = 60u;
    if (p->sub_lvl > 100u) p->sub_lvl = 20u;
    if (p->detune > 100u)  p->detune = 28u;
    if (p->pwm_depth > 100u) p->pwm_depth = 50u;
    if (p->pwm_rate > 100u)  p->pwm_rate = 30u;
    if (p->drift > 100u)   p->drift = 40u;
    if (p->vcf_cut > 100u) p->vcf_cut = 55u;
    if (p->vcf_emp > 100u) p->vcf_emp = 20u;
    if (p->vcf_env > 100u) p->vcf_env = 30u;
    if (p->vcf_mix > 100u) p->vcf_mix = 70u;
    if (p->vcf_kbd > 100u) p->vcf_kbd = 50u;
    if (p->vcf_vel > 100u) p->vcf_vel = 50u;
    if (p->res_mode > 3u)  p->res_mode = PM_RES_BP;
    if (p->res_mix > 100u) p->res_mix = 50u;
    if (p->res_lo > 100u)  p->res_lo = 38u;
    if (p->res_mid > 100u) p->res_mid = 54u;
    if (p->res_hi > 100u)  p->res_hi = 68u;
    if (p->amp_atk > 100u) p->amp_atk = 20u;
    if (p->amp_dec > 100u) p->amp_dec = 38u;
    if (p->amp_sus > 100u) p->amp_sus = 90u;
    if (p->amp_rel > 100u) p->amp_rel = 52u;
    if (p->flt_atk > 100u) p->flt_atk = 24u;
    if (p->flt_dec > 100u) p->flt_dec = 42u;
    if (p->flt_sus > 100u) p->flt_sus = 70u;
    if (p->vib_rate > 100u)  p->vib_rate = 44u;
    if (p->vib_depth > 100u) p->vib_depth = 10u;
    if (p->vib_delay > 100u) p->vib_delay = 45u;
    if (p->voice_mode > 2u)  p->voice_mode = PM_VMODE_POLY8;
    if (p->glide > 100u)   p->glide = 0u;
    if (p->ensemble > 3u)  p->ensemble = PM_ENS_ENSEM;
    if (p->phs_depth > 100u) p->phs_depth = 0u;
    if (p->phs_rate > 100u)  p->phs_rate = 24u;
    if (p->dly_mix > 100u) p->dly_mix = 0u;
    if (p->dly_time > 100u) p->dly_time = 52u;
    if (p->rev_mix > 100u) p->rev_mix = 48u;
    if (p->rev_size > 100u) p->rev_size = 74u;
    if (p->rev_shim > 100u) p->rev_shim = 0u;
    if (p->spread > 100u)  p->spread = 68u;
}

static void load_slot(uint32_t slot)
{
    if (slot >= PM_TOTAL_SLOTS) slot = 0u;
    set.slot = (uint8_t)slot;
    edit_p = *slot_ptr(slot);
    sanitize_preset(&edit_p);
    saved_copy = edit_p;
    dirty = 0u;
    comparing = 0u;
    save_mode = 0u;
    pm_dsp_set_preset(&edit_p);
    ui.redraw = 1u;
}

static void store_load_all(void)
{
    uint32_t i;
    if (plat_store_load(OBJ_SETTINGS, &set, sizeof set) != (int)sizeof set || set.magic != PM_SET_MAGIC
        || set.octave < -2 || set.octave > 2 || set.slot >= PM_TOTAL_SLOTS || set.midi_ch > 16u
        || set.vel_curve > 2u || set.bend_range < 1u || set.bend_range > 12u
        || set.prs_dest > 3u || set.ble_off > 1u) {
        settings_defaults();
    }
    user_banks_default();
    if (plat_store_load(OBJ_USER_A, &user_a, sizeof user_a) != (int)sizeof user_a
        || user_a.magic != PM_USER_MAGIC || user_a.count != PM_USER_HALF) {
        user_a.magic = PM_USER_MAGIC; user_a.version = 1u; user_a.count = PM_USER_HALF; user_a.rsv = 0u;
        for (i = 0; i < PM_USER_HALF; i++)
            init_user_slot(&user_a.p[i], i);
    }
    if (plat_store_load(OBJ_USER_B, &user_b, sizeof user_b) != (int)sizeof user_b
        || user_b.magic != PM_USER_MAGIC || user_b.count != PM_USER_HALF) {
        user_b.magic = PM_USER_MAGIC; user_b.version = 1u; user_b.count = PM_USER_HALF; user_b.rsv = 0u;
        for (i = 0; i < PM_USER_HALF; i++)
            init_user_slot(&user_b.p[i], PM_USER_HALF + i);
    }
}

int pm_ble_off(void) { return set.ble_off; }

/* ------------------------------------------------------------- MIDI input --- */
static void midi_in_poll(void)
{
    uint32_t pkt;
    int port;
    while (plat_midi_in(&pkt, &port)) {
        uint32_t st = (pkt >> 8) & 0xFFu;
        uint32_t d1 = (pkt >> 16) & 0x7Fu;
        uint32_t d2 = (pkt >> 24) & 0x7Fu;
        uint32_t cmd = st & 0xF0u;
        uint32_t ch = (st & 0x0Fu) + 1u;
        (void)port;

        if (st >= 0xF8u) continue;
        if (set.midi_ch != 0u && ch != set.midi_ch) continue;
        midi_rx_cnt++;

        if (cmd == 0x90u && d2 > 0u) {
            pm_dsp_note_on((int32_t)d1, (uint8_t)d2);
        } else if (cmd == 0x80u || (cmd == 0x90u && d2 == 0u)) {
            pm_dsp_note_off((int32_t)d1);
        } else if (cmd == 0xA0u) {
            pm_dsp_poly_pressure((int32_t)d1, (uint8_t)d2);
        } else if (cmd == 0xD0u) {
            pm_dsp_channel_pressure((uint8_t)d1);
        } else if (cmd == 0xE0u) {
            pm_dsp_pitch_bend(((int32_t)d1 | ((int32_t)d2 << 7)) - 8192);
        } else if (cmd == 0xC0u) {
            if (d1 < PM_TOTAL_SLOTS) {
                midi_pc_val = (uint8_t)d1;
                midi_pc_pending = 1u;
            }
        } else if (cmd == 0xB0u) {
            uint8_t pct = (uint8_t)((d2 * 100u + 63u) / 127u);
            if (d1 == 1u)       pm_dsp_mod_wheel((uint8_t)d2);
            else if (d1 == 64u) pm_dsp_sustain(d2 >= 64u ? 1u : 0u);
            else if (d1 == 120u || d1 == 123u) pm_dsp_all_notes_off();
            else if (d1 == 74u) { edit_p.vcf_cut  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 71u) { edit_p.vcf_emp  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 73u) { edit_p.amp_atk  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 72u) { edit_p.amp_rel  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 93u) { edit_p.ensemble = (uint8_t)(d2 >> 5); midi_cc_dirty = 1u; }
            else if (d1 == 94u) { edit_p.phs_depth = pct; midi_cc_dirty = 1u; }
            else if (d1 == 91u) { edit_p.rev_mix  = pct; midi_cc_dirty = 1u; }
            else if (d1 == 92u) { edit_p.rev_shim = pct; midi_cc_dirty = 1u; }
            if (midi_cc_dirty)
                pm_dsp_set_preset(&edit_p);
        }
    }
}

/* ------------------------------------------------------- platform audio --- */
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12)
{
    midi_in_poll();
    pm_dsp_render(lr, n, master_q12);
}

void app_panic(void) { pm_dsp_panic(); }

void app_init(void)
{
    uint32_t i;
    for (i = 0; i < NKEYS; i++)
        ui.key_note[i] = -1;
    pm_dsp_init();
    store_load_all();
    pm_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
    load_slot(set.slot);
}

/* ----------------------------------------------------------- app_say / TTS --- */
void app_say(const char *a, const char *b)
{
    char t[48];
    s_copy(ui.msg[0], a, 24u);
    s_copy(ui.msg[1], b, 24u);
    ui.msg_until = plat_ms() + 1150u;
    ui.redraw = 1u;
    if (ann_on()) {
        t[0] = 0;
        s_cat(t, ui.msg[0]);
        if (ui.msg[1][0]) { s_cat(t, " "); s_cat(t, ui.msg[1]); }
        ann_say(t, 0, ANN_NOW);
    }
}

static void speak(void)
{
    if (ann_on() && ann_where()) {
        char t[96], tag[6];
        s_slot_tag(set.slot, tag);
        t[0] = 0;
        s_cat(t, "POLYMAESTRO ");
        s_cat(t, tag);
        s_cat(t, " ");
        s_cat(t, edit_p.name);
        s_cat(t, ". ");
        s_cat(t, PG_NAME[ui.page]);
        ann_say(t, 0, ANN_NOW);
    }
    ann_tick(plat_ms());
}

/* --------------------------------------------------- parameter adjustment --- */
static void apply_edit(const char *lbl, const char *val)
{
    if (comparing) {
        comparing = 0u;
        saved_copy = *slot_ptr(set.slot);
    }
    dirty = 1u;
    pm_dsp_set_preset(&edit_p);
    app_say(lbl, val);
}

static int32_t adj_u8(uint8_t *p, int32_t d, int32_t lo, int32_t hi)
{
    int32_t v = clamp((int32_t)*p + d, lo, hi);
    *p = (uint8_t)v;
    return v;
}

static void turn_knob(uint32_t k, int32_t d)
{
    char b[16];
    int32_t v;
    int32_t step = (d > 1 || d < -1) ? d * 2 : d;

    ui.turned_at[k] = plat_ms();

    /* On Save overlay, K1 selects user patch name template */
    if (save_mode) {
        if (k == 0u) {
            int32_t ni = (int32_t)save_name_idx + d;
            while (ni < 0) ni += 13;
            while (ni >= 13) ni -= 13;
            save_name_idx = (uint8_t)ni;
            ui.redraw = 1u;
        }
        return;
    }

    switch (ui.page) {
    case PG_HOME:
        if (k == 0u) {
            v = adj_u8(&edit_p.vcf_cut, step * 2, 0, 100);
            s_int(v, b); apply_edit("CUTOFF", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.res_mix, step * 2, 0, 100);
            if (v > 0 && edit_p.res_mode == PM_RES_OFF) edit_p.res_mode = PM_RES_BP;
            s_int(v, b); apply_edit("RESONATOR", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.ensemble, d, 0, 3);
            apply_edit("ENSEMBLE", ENS_STR[v]);
        } else {
            v = adj_u8(&edit_p.rev_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("REVERB", b);
        }
        break;

    case PG_OSC1:
        if (k == 0u) {
            v = adj_u8(&edit_p.saw_lvl, step * 2, 0, 100);
            s_int(v, b); apply_edit("SAW LVL", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.pls_lvl, step * 2, 0, 100);
            s_int(v, b); apply_edit("PULSE LVL", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.sub_lvl, step * 2, 0, 100);
            s_int(v, b); apply_edit("SUB OCT", b);
        } else {
            v = adj_u8(&edit_p.detune, step * 2, 0, 100);
            s_int(v, b); apply_edit("DETUNE", b);
        }
        break;

    case PG_OSC2:
        if (k == 0u) {
            v = adj_u8(&edit_p.pwm_depth, step * 2, 0, 100);
            s_int(v, b); apply_edit("PWM DPTH", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.pwm_rate, step * 2, 0, 100);
            s_int(v, b); apply_edit("PWM RATE", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.voice_mode, d, 0, 2);
            pm_dsp_all_notes_off();
            apply_edit("VOICE", VMODE_STR[v]);
        } else {
            v = adj_u8(&edit_p.drift, step * 2, 0, 100);
            s_int(v, b); apply_edit("DRIFT", b);
        }
        break;

    case PG_VCF:
        if (k == 0u) {
            v = adj_u8(&edit_p.vcf_cut, step * 2, 0, 100);
            s_int(v, b); apply_edit("CUTOFF", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.vcf_emp, step * 2, 0, 100);
            s_int(v, b); apply_edit("EMPHASIS", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.vcf_env, step * 2, 0, 100);
            s_int(v, b); apply_edit("FLT ENV", b);
        } else {
            v = adj_u8(&edit_p.vcf_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("VCF MIX", b);
        }
        break;

    case PG_RES1:
        if (k == 0u) {
            v = adj_u8(&edit_p.res_mode, d, 0, 3);
            apply_edit("RESO MODE", RES_STR[v]);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.res_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("RESO MIX", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.res_lo, step * 2, 0, 100);
            s_int(v, b); apply_edit("LO BAND", b);
        } else {
            v = adj_u8(&edit_p.res_mid, step * 2, 0, 100);
            s_int(v, b); apply_edit("MID BAND", b);
        }
        break;

    case PG_RES2:
        if (k == 0u) {
            v = adj_u8(&edit_p.res_hi, step * 2, 0, 100);
            s_int(v, b); apply_edit("HI BAND", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.vcf_kbd, step * 2, 0, 100);
            s_int(v, b); apply_edit("KBD TRK", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.vcf_vel, step * 2, 0, 100);
            s_int(v, b); apply_edit("VEL->FLT", b);
        } else {
            v = adj_u8(&edit_p.drift, step * 2, 0, 100);
            s_int(v, b); apply_edit("DRIFT", b);
        }
        break;

    case PG_ENV1:
        if (k == 0u) {
            v = adj_u8(&edit_p.amp_atk, step * 2, 0, 100);
            s_int(v, b); apply_edit("AMP ATK", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.amp_dec, step * 2, 0, 100);
            s_int(v, b); apply_edit("AMP DEC", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.amp_sus, step * 2, 0, 100);
            s_int(v, b); apply_edit("AMP SUS", b);
        } else {
            v = adj_u8(&edit_p.amp_rel, step * 2, 0, 100);
            s_int(v, b); apply_edit("AMP REL", b);
        }
        break;

    case PG_ENV2:
        if (k == 0u) {
            v = adj_u8(&edit_p.flt_atk, step * 2, 0, 100);
            s_int(v, b); apply_edit("FLT ATK", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.flt_dec, step * 2, 0, 100);
            s_int(v, b); apply_edit("FLT DEC", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.flt_sus, step * 2, 0, 100);
            s_int(v, b); apply_edit("FLT SUS", b);
        } else {
            v = adj_u8(&edit_p.glide, step * 2, 0, 100);
            s_int(v, b); apply_edit("GLIDE", b);
        }
        break;

    case PG_FX1:
        if (k == 0u) {
            v = adj_u8(&edit_p.ensemble, d, 0, 3);
            apply_edit("ENSEMBLE", ENS_STR[v]);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.phs_depth, step * 2, 0, 100);
            s_int(v, b); apply_edit("PHASER", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.phs_rate, step * 2, 0, 100);
            s_int(v, b); apply_edit("PHS RATE", b);
        } else {
            v = adj_u8(&edit_p.rev_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("REVERB", b);
        }
        break;

    case PG_FX2:
        if (k == 0u) {
            v = adj_u8(&edit_p.rev_size, step * 2, 0, 100);
            s_int(v, b); apply_edit("REV SIZE", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.rev_shim, step * 2, 0, 100);
            s_int(v, b); apply_edit("SHIMMER", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.dly_mix, step * 2, 0, 100);
            s_int(v, b); apply_edit("ECHO MIX", b);
        } else {
            v = adj_u8(&edit_p.dly_time, step * 2, 0, 100);
            s_int(55 + (v * 303) / 100, b); s_cat(b, "ms");
            apply_edit("ECHO TM", b);
        }
        break;

    case PG_VIB:
        if (k == 0u) {
            v = adj_u8(&edit_p.vib_rate, step * 2, 0, 100);
            s_int(v, b); apply_edit("VIB RATE", b);
        } else if (k == 1u) {
            v = adj_u8(&edit_p.vib_depth, step * 2, 0, 100);
            s_int(v, b); apply_edit("VIB DPTH", b);
        } else if (k == 2u) {
            v = adj_u8(&edit_p.vib_delay, step * 2, 0, 100);
            s_int(v, b); apply_edit("VIB DLY", b);
        } else {
            v = adj_u8(&edit_p.spread, step * 2, 0, 100);
            s_int(v, b); apply_edit("SPREAD", b);
        }
        break;

    case PG_GLO:
        if (k == 0u) {
            v = adj_u8(&set.midi_ch, d, 0, 16);
            if (v == 0) app_say("MIDI CH", "OMNI");
            else { s_int(v, b); app_say("MIDI CH", b); }
        } else if (k == 1u) {
            v = adj_u8(&set.vel_curve, d, 0, 2);
            pm_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
            app_say("VEL CRV", VCURVE_STR[v]);
        } else if (k == 2u) {
            v = adj_u8(&set.bend_range, d, 1, 12);
            pm_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
            s_int(v, b); s_cat(b, " ST");
            app_say("BEND", b);
        } else {
            v = adj_u8(&set.prs_dest, d, 0, 3);
            pm_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
            app_say("PRESSURE", PRS_STR[v]);
        }
        break;

    default:
        break;
    }
}

static void save_confirm_write(void)
{
    int rc_p, rc_s;
    char tag[6];
    if (save_name_idx > 0u && save_name_idx < 13u)
        s_copy(edit_p.name, USER_NAMES[save_name_idx], 12u);

    *user_ptr(save_slot) = edit_p;
    set.slot = (uint8_t)(PM_NFACTORY + save_slot);
    saved_copy = edit_p;
    comparing = 0u;
    save_mode = 0u;

    pm_dsp_all_notes_off();
    if (save_slot < PM_USER_HALF)
        rc_p = plat_store_save(OBJ_USER_A, &user_a, sizeof user_a);
    else
        rc_p = plat_store_save(OBJ_USER_B, &user_b, sizeof user_b);
    rc_s = plat_store_save(OBJ_SETTINGS, &set, sizeof set);

    s_slot_tag(set.slot, tag);
    if (rc_p == 0 && rc_s == 0) {
        dirty = 0u;
        app_say("STORED", tag);
    } else {
        app_say("SAVE", "FAILED");
    }
}

/* ----------------------------------------------------------- input handler --- */
static void input(void)
{
    uint32_t keys, btn = plat_buttons(), k;
    int32_t e;

    if (midi_pc_pending) {
        uint8_t pc = midi_pc_val;
        midi_pc_pending = 0u;
        load_slot(pc);
        {
            char tag[6];
            s_slot_tag(pc, tag);
            app_say(tag, edit_p.name);
        }
    }
    if (midi_cc_dirty) {
        midi_cc_dirty = 0u;
        dirty = 1u;
        ui.redraw = 1u;
    }

    touch_poll();
    keys = touch_keys();
    for (k = 0; k < NKEYS; k++) {
        uint32_t bit = 1u << k;
        if ((keys & bit) && !(ui.keys & bit)) {
            uint32_t v = touch_vel(k);
            int32_t note = 53 + (int32_t)k + 12 * set.octave;
            ui.vel[k] = (uint8_t)v;
            ui.prs[k] = 0u;
            ui.key_note[k] = note;
            pm_dsp_note_on(note, (uint8_t)v);
            plat_midi_send(0x09u | (0x90u << 8) | ((uint32_t)note << 16) | (v << 24), TO_USB | TO_BLE);
        } else if (!(keys & bit) && (ui.keys & bit)) {
            int32_t note = ui.key_note[k];
            ui.prs[k] = 0u;
            ui.key_note[k] = -1;
            if (note >= 0) {
                pm_dsp_note_off(note);
                plat_midi_send(0x08u | (0x80u << 8) | ((uint32_t)note << 16), TO_USB | TO_BLE);
            }
        } else if ((keys & bit) && touch_pressure(k) != ui.prs[k]) {
            int32_t note = ui.key_note[k];
            ui.prs[k] = touch_pressure(k);
            if (note >= 0) {
                pm_dsp_poly_pressure(note, ui.prs[k]);
                plat_midi_send(0x0Au | (0xA0u << 8) | ((uint32_t)note << 16) | ((uint32_t)ui.prs[k] << 24),
                               TO_USB | TO_BLE);
            }
            ui.redraw = 1u;
        }
    }

    for (k = 0; k < NB; k++) {
        uint32_t bit = 1u << k;
        if (!(btn & bit) || (ui.btn & bit))
            continue;

        if (save_mode && k != B_SAVE) {
            save_mode = 0u;
            app_say("SAVE", "CANCEL");
            continue;
        }

        if (k == B_HOME) {
            ui.page = PG_HOME; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_EDIT) {
            ui.page = (ui.page == PG_OSC1) ? PG_OSC2 : PG_OSC1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_SEL) {
            ui.page = (ui.page == PG_VCF) ? PG_RES1 : (ui.page == PG_RES1) ? PG_RES2 : PG_VCF;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_ENV) {
            ui.page = (ui.page == PG_ENV1) ? PG_ENV2 : PG_ENV1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_FX) {
            ui.page = (ui.page == PG_FX1) ? PG_FX2 : PG_FX1;
            ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_LFO) {
            ui.page = PG_VIB; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_GLO) {
            ui.page = PG_GLO; ui.msg_until = 0u; ui.redraw = 1u;
        } else if (k == B_OCTDN || k == B_OCTUP) {
            int32_t o = clamp(set.octave + (k == B_OCTUP ? 1 : -1), -2, 2);
            if (o != set.octave) {
                char b[6];
                set.octave = (int8_t)o;
                s_signed(o, b);
                app_say("OCTAVE", b);
            }
        } else if (k == B_PLAY) {
            int on = !pm_dsp_demo_running();
            pm_dsp_demo_toggle(on);
            app_say("DEMO", on ? "PLAY" : "STOP");
        } else if (k == B_ARP) {
            pm_preset_t tmp = edit_p;
            edit_p = saved_copy;
            saved_copy = tmp;
            comparing = (uint8_t)!comparing;
            pm_dsp_set_preset(&edit_p);
            app_say("COMPARE", comparing ? "ORIG" : "EDIT");
        } else if (k == B_SEQ) {
            /* Toggle Factory Preset Bank (P00..P55) <-> User Bank (U00..U63) */
            uint32_t next = (set.slot < PM_NFACTORY)
                          ? (PM_NFACTORY + (set.slot % PM_NUSER))
                          : ((set.slot - PM_NFACTORY) % PM_NFACTORY);
            char tag[6];
            load_slot(next);
            s_slot_tag(next, tag);
            app_say(next < PM_NFACTORY ? "PRESET" : "USER", tag);
        } else if (k == B_SAVE) {
            if (!save_mode) {
                save_mode = 1u;
                save_slot = (set.slot >= PM_NFACTORY) ? (uint8_t)(set.slot - PM_NFACTORY) : 0u;
                save_name_idx = 0u;
                ui.msg_until = 0u;
                ui.redraw = 1u;
            } else {
                save_confirm_write();
            }
        } else if (k == B_REC && FM1B_BLE) {
            ui.rec_t = plat_ms();
        }
    }

    if (FM1B_BLE && ui.rec_t) {
        if ((btn >> B_REC) & 1u) {
            if (plat_ms() - ui.rec_t >= 1000u) {
                ui.rec_t = 0u;
                set.ble_off = (uint8_t)!set.ble_off;
                plat_ble_enable(!set.ble_off);
                plat_store_save(OBJ_SETTINGS, &set, sizeof set);
                app_say("BLUETOOTH", set.ble_off ? "OFF" : "ON");
            }
        } else {
            ui.rec_t = 0u;
            pm_dsp_all_notes_off();
            app_say("VOICES", "MUTED");
        }
    }

    if ((e = plat_enc(EN_PRESET)) != 0) {
        if (save_mode) {
            int32_t s = (int32_t)save_slot + e;
            while (s < 0) s += (int32_t)PM_NUSER;
            while (s >= (int32_t)PM_NUSER) s -= (int32_t)PM_NUSER;
            save_slot = (uint8_t)s;
            ui.redraw = 1u;
        } else {
            int32_t idx = (int32_t)set.slot + e;
            while (idx < 0) idx += (int32_t)PM_TOTAL_SLOTS;
            while (idx >= (int32_t)PM_TOTAL_SLOTS) idx -= (int32_t)PM_TOTAL_SLOTS;
            load_slot((uint32_t)idx);
            {
                char tag[6];
                s_slot_tag((uint32_t)idx, tag);
                app_say(tag, edit_p.name);
            }
        }
    }

    if ((e = plat_enc(EN_SELECT)) != 0) {
        if (!save_mode) {
            int32_t pg = (int32_t)ui.page + e;
            while (pg < 0) pg += PG_COUNT;
            while (pg >= PG_COUNT) pg -= PG_COUNT;
            ui.page = (uint8_t)pg;
            ui.msg_until = 0u;
            ui.redraw = 1u;
        }
    }

    if ((e = plat_enc(EN_ALGO)) != 0) {
        if (!save_mode) {
            int32_t v = adj_u8(&edit_p.ensemble, e, 0, 3);
            apply_edit("ENSEMBLE", ENS_STR[v]);
        }
    }

    for (k = 0; k < 4u; k++) {
        if ((e = plat_enc((int)(EN_K1 + k))) != 0)
            turn_knob(k, e);
    }

    if (keys != ui.keys || btn != ui.btn)
        ui.redraw = 1u;
    ui.keys = keys;
    ui.btn = btn;

    /* Illuminated rocker LEDs mirror active section */
    {
        uint32_t bleds = 0u;
        if (ui.page == PG_HOME) bleds |= 1u << B_HOME;
        else if (ui.page == PG_OSC1 || ui.page == PG_OSC2) bleds |= 1u << B_EDIT;
        else if (ui.page == PG_VCF || ui.page == PG_RES1 || ui.page == PG_RES2) bleds |= 1u << B_SEL;
        else if (ui.page == PG_ENV1 || ui.page == PG_ENV2) bleds |= 1u << B_ENV;
        else if (ui.page == PG_FX1  || ui.page == PG_FX2)  bleds |= 1u << B_FX;
        else if (ui.page == PG_VIB) bleds |= 1u << B_LFO;
        else if (ui.page == PG_GLO) bleds |= 1u << B_GLO;
        if (dirty || save_mode) bleds |= 1u << B_SAVE;
        if (comparing) bleds |= 1u << B_ARP;
        if (set.slot >= PM_NFACTORY) bleds |= 1u << B_SEQ;
        if (pm_dsp_demo_running()) bleds |= 1u << B_PLAY;
        plat_play_red(0);
        plat_glow(1);
        plat_leds(bleds | btn, keys);
    }
}

void app_input_only(void) { input(); }

/* ----------------------------------------------------------- UI drawing --- */

static void draw_card(int32_t x, int32_t y, int32_t w, int32_t h,
                      const char *ktag, const char *label, const char *val,
                      int32_t pct, int lit, uint16_t accent)
{
    uint16_t bg = lit ? PM_CARD_HI : PM_CARD;
    uint16_t br = lit ? accent : PM_BORDER;
    int32_t bw = w - 10;
    int32_t fill = (clamp(pct, 0, 100) * bw) / 100;
    int compact = (w < 80);

    cv_rect(x, y, w, h, br);
    cv_rect(x + 1, y + 1, w - 2, h - 2, bg);
    cv_rect(x + 1, y + 1, w - 2, compact ? 14 : 15, lit ? accent : RGB(38, 33, 30));

    if (compact) {
        cv_text(x + 3, y + 2, &FONT_T, ktag, lit ? C_BLACK : accent);
        cv_text(x + 14, y + 2, &FONT_T, label, lit ? C_BLACK : PM_IVORY);
        cv_text(x + (w - text_w(&FONT_B, val)) / 2, y + 21, &FONT_B, val, C_WHITE);
    } else {
        cv_text(x + 5, y + 2, &FONT_XS, ktag, lit ? C_BLACK : accent);
        cv_text(x + 25, y + 2, &FONT_XS, label, lit ? C_BLACK : PM_IVORY);
        cv_text(x + (w - text_w(&FONT_B, val)) / 2, y + 20, &FONT_B, val, C_WHITE);
    }

    cv_rect(x + 5, y + h - 8, bw, 4, PM_BG);
    if (fill > 0)
        cv_rect(x + 5, y + h - 8, fill, 4, accent);
}

/* Live 3-Band Polymoog Resonator + 24 dB Moog Ladder Filter Visualizer */
static void draw_filter_viz(int32_t x, int32_t y, int32_t w, int32_t h,
                            const pm_meter_t *m, int show_badges)
{
    int32_t base = y + h - 5;
    int32_t span = h - (show_badges ? 20 : 10);
    int32_t px, py_vcf = base, py_res = base;
    int32_t plot_x0 = x + 4;
    int32_t plot_w = w - 8;
    float cut_x = 0.08f + m->live_cut * 0.84f;
    float emp_pk = (float)edit_p.vcf_emp * 0.0042f;
    float rmix = (edit_p.res_mode == PM_RES_OFF) ? 0.0f : ((float)edit_p.res_mix * 0.01f);
    float c_lo = 0.08f + (float)edit_p.res_lo  * 0.0022f;
    float c_md = 0.34f + (float)edit_p.res_mid * 0.0028f;
    float c_hi = 0.64f + (float)edit_p.res_hi  * 0.0028f;
    uint32_t i;

    if (span < 12) span = 12;

    cv_rect(x, y, w, h, PM_BORDER);
    cv_rect(x + 1, y + 1, w - 2, h - 2, PM_VIZ_BG);
    cv_rect(plot_x0, base, plot_w, 1, PM_VIZ_GRD);
    cv_rect(x + w / 3, y + 2, 1, h - 4, PM_VIZ_GRD);
    cv_rect(x + (w * 2) / 3, y + 2, 1, h - 4, PM_VIZ_GRD);

    /* Plot 3-band Resonator response (Orange/Violet glow) + 24 dB Ladder (Gold) */
    for (px = 0; px <= plot_w; px += 3) {
        float u = (float)px / (float)plot_w;
        float vcf_h, res_h;
        int32_t ny_vcf, ny_res;

        /* Moog 24 dB/oct Ladder curve */
        if (u <= cut_x) {
            float d = (cut_x - u) * 10.0f;
            float bump = emp_pk / (1.0f + d * d);
            vcf_h = 0.54f + bump;
        } else {
            float d = (u - cut_x) * 6.5f;
            vcf_h = 0.54f / (1.0f + d * d * d * 2.2f);
        }
        if (vcf_h > 0.96f) vcf_h = 0.96f;

        /* 3-Band Resonator formant peaks */
        if (rmix > 0.01f) {
            float d1 = (u - c_lo) * 11.5f;
            float d2 = (u - c_md) * 11.5f;
            float d3 = (u - c_hi) * 11.5f;
            float b1 = 1.0f / (1.0f + d1 * d1);
            float b2 = 1.0f / (1.0f + d2 * d2);
            float b3 = 1.0f / (1.0f + d3 * d3);
            res_h = (b1 * 0.72f + b2 * 0.92f + b3 * 0.76f) * rmix;
            if (edit_p.res_mode == PM_RES_LP) res_h *= (1.0f - u * 0.45f);
            else if (edit_p.res_mode == PM_RES_HP) res_h *= (0.45f + u * 0.55f);
            if (res_h > 0.96f) res_h = 0.96f;
        } else {
            res_h = 0.0f;
        }

        ny_vcf = base - (int32_t)(vcf_h * (float)span);
        ny_res = base - (int32_t)(res_h * (float)span);

        if (px > 0) {
            if (rmix > 0.01f)
                cv_line(plot_x0 + px - 3, py_res, plot_x0 + px, ny_res, PM_ORANGE);
            cv_line(plot_x0 + px - 3, py_vcf, plot_x0 + px, ny_vcf, PM_AMBER);
        }
        py_vcf = ny_vcf;
        py_res = ny_res;
    }

    if (show_badges) {
        /* Top-left active Lush FX pills */
        cv_text(x + 5, y + 3, &FONT_T, edit_p.ensemble ? ENS_SHORT[edit_p.ensemble] : "DRY",
                edit_p.ensemble ? PM_EMERALD : PM_DIM);
        cv_text(x + 34, y + 3, &FONT_T, "PHS", edit_p.phs_depth > 0u ? PM_SKY : PM_DIM);
        cv_text(x + 60, y + 3, &FONT_T, "SHM", edit_p.rev_shim > 0u ? PM_VIOLET : PM_DIM);
        cv_text(x + 88, y + 3, &FONT_T, "ECH", edit_p.dly_mix > 0u ? PM_AMBER : PM_DIM);
        cv_text(x + 116, y + 3, &FONT_T, RES_STR[edit_p.res_mode],
                edit_p.res_mode != PM_RES_OFF ? PM_ORANGE : PM_DIM);

        /* 8 Polymoog Voice Card glowing LEDs along top-right */
        for (i = 0; i < PM_VOICES; i++) {
            int32_t lx = x + w - 52 + (int32_t)i * 6;
            uint16_t lc = (m->voice_lvl[i] > 16u) ? PM_AMBER : RGB(42, 38, 36);
            cv_rect(lx, y + 4, 4, 4, lc);
        }
    }
}

/* Live ADSR Envelope Curve Visualizer */
static void draw_env_viz(int32_t x, int32_t y, int32_t w, int32_t h,
                         uint8_t atk, uint8_t dec, uint8_t sus, uint8_t rel,
                         uint16_t col, const char *tag)
{
    int32_t base = y + h - 4;
    int32_t top  = y + 5;
    int32_t span = base - top;
    int32_t x0 = x + 6;
    int32_t x1 = x0 + 8 + ((int32_t)atk * 44) / 100;
    int32_t x2 = x1 + 10 + ((int32_t)dec * 50) / 100;
    int32_t x3 = x2 + 42;
    int32_t x4 = x3 + 10 + ((int32_t)rel * 50) / 100;
    int32_t sy = base - ((int32_t)sus * span) / 100;

    if (x4 > x + w - 6) x4 = x + w - 6;
    if (x3 > x4 - 8) x3 = x4 - 8;
    if (x2 > x3 - 8) x2 = x3 - 8;

    cv_rect(x, y, w, h, PM_BORDER);
    cv_rect(x + 1, y + 1, w - 2, h - 2, PM_VIZ_BG);
    cv_rect(x + 4, base, w - 8, 1, PM_VIZ_GRD);

    cv_line(x0, base, x1, top, col);
    cv_line(x1, top,  x2, sy,  col);
    cv_line(x2, sy,   x3, sy,  col);
    cv_line(x3, sy,   x4, base, col);

    cv_rect(x1 - 1, top - 1, 3, 3, C_WHITE);
    cv_rect(x2 - 1, sy - 1,  3, 3, C_WHITE);
    cv_rect(x3 - 1, sy - 1,  3, 3, C_WHITE);
    cv_text(x + w - text_w(&FONT_T, tag) - 5, y + 3, &FONT_T, tag, col);
}

/* Live Dual-LFO Ensemble & Phaser Sweep Visualizer for LUSH pages */
static void draw_lush_viz(int32_t x, int32_t y, int32_t w, int32_t h)
{
    int32_t mid = y + h / 2;
    int32_t px, py1 = mid, py2 = mid, py3 = mid;
    int32_t amp = h / 2 - 4;
    float t0 = (float)(ui.anim_tick & 127u) * 0.08f;

    cv_rect(x, y, w, h, PM_BORDER);
    cv_rect(x + 1, y + 1, w - 2, h - 2, PM_VIZ_BG);
    cv_rect(x + 4, mid, w - 8, 1, PM_VIZ_GRD);

    for (px = 4; px < w - 4; px += 4) {
        float u = (float)px * 0.032f + t0;
        int32_t ny1 = mid + (int32_t)(fm_sinf(u) * (float)amp);
        int32_t ny2 = mid + (int32_t)(fm_sinf(u + 2.094f) * (float)amp);
        int32_t ny3 = mid + (int32_t)(fm_sinf(u + 4.188f) * (float)amp);
        if (px > 4) {
            cv_line(x + px - 4, py1, x + px, ny1, PM_EMERALD);
            cv_line(x + px - 4, py2, x + px, ny2, PM_SKY);
            cv_line(x + px - 4, py3, x + px, ny3, PM_VIOLET);
        }
        py1 = ny1; py2 = ny2; py3 = ny3;
    }
    cv_text(x + w - 42, y + 3, &FONT_T, "3-PHASE", PM_EMERALD);
}

static void draw(void)
{
    pm_meter_t m;
    uint32_t i, now = plat_ms();
    char b0[16], b1[16], b2[16], b3[16];
    char tag[6];
    int lit[4];

    pm_dsp_get_meter(&m);
    for (i = 0; i < 4u; i++)
        lit[i] = (ui.turned_at[i] && now - ui.turned_at[i] < 450u) ? 1 : 0;

    /* ===== TOP HEADER (240 x 52) WITH WALNUT END-CHEEKS & PRESET BANNER ===== */
    cv_begin(240, 52, PM_BG);

    /* Classic Moog walnut wood trim cheeks on left & right */
    cv_rect(0, 0, 3, 52, PM_WALNUT);
    cv_rect(3, 0, 1, 52, PM_WAL_HI);
    cv_rect(236, 0, 1, 52, PM_WAL_HI);
    cv_rect(237, 0, 3, 52, PM_WALNUT);

    /* Top brand bar */
    cv_text(8, 2, &FONT_XS, "PolyMaestro", PM_AMBER);
    if (pm_dsp_demo_running())
        cv_text(88, 2, &FONT_T, "DEMO", PM_EMERALD);
    else if (comparing)
        cv_text(88, 2, &FONT_T, "CMP", PM_ORANGE);
    else if (FM1B_BLE)
        cv_text(88, 2, &FONT_T, "BLE", plat_ble_connected() ? PM_SKY : PM_DIM);

    /* Active section badge on top right */
    {
        const char *pt = save_mode ? "SAVE PATCH" : PG_NAME[ui.page];
        int32_t pw = text_w(&FONT_T, pt) + 8;
        uint16_t pc = save_mode ? PM_ORANGE
                    : (ui.page == PG_HOME) ? PM_AMBER
                    : (ui.page == PG_OSC1 || ui.page == PG_OSC2) ? PM_ORANGE
                    : (ui.page == PG_VCF || ui.page == PG_RES1 || ui.page == PG_RES2) ? PM_AMBER
                    : (ui.page == PG_ENV1 || ui.page == PG_ENV2) ? PM_SKY
                    : (ui.page == PG_FX1  || ui.page == PG_FX2)  ? PM_EMERALD : PM_IVORY;
        cv_rect(233 - pw, 2, pw, 13, pc);
        cv_text(233 - pw + 4, 3, &FONT_T, pt, C_BLACK);
    }

    cv_rect(6, 18, 228, 1, PM_WALNUT);

    /* Preset Banner OR Live Parameter Toast (y=21..50) */
    cv_rect(6, 21, 228, 29, PM_CARD);
    cv_rect(6, 21, 228, 1, PM_BORDER);
    cv_rect(6, 49, 228, 1, PM_BORDER);

    if (now < ui.msg_until) {
        int32_t x = cv_text(12, 27, &FONT_B, ui.msg[0], PM_IVORY);
        cv_text(x + 8, 27, &FONT_B, ui.msg[1], PM_AMBER);
    } else {
        uint16_t bcol = (set.slot < PM_NFACTORY) ? PM_AMBER : PM_EMERALD;
        s_slot_tag(set.slot, tag);
        cv_rect(9, 24, 34, 22, bcol);
        cv_text(13, 28, &FONT_XS, tag, C_BLACK);

        {
            int32_t x = cv_text(49, 27, &FONT_B, edit_p.name, C_WHITE);
            if (dirty)
                cv_text(x + 3, 27, &FONT_B, "*", PM_ORANGE);
        }

        /* Category / Original Polymoog Pill on right */
        {
            const char *ct = (set.slot >= PM_NFACTORY) ? "USER" : CAT_STR[edit_p.cat];
            uint16_t cc = (set.slot >= PM_NFACTORY) ? PM_EMERALD
                        : (edit_p.cat == PM_CAT_ORIG) ? PM_AMBER
                        : (edit_p.cat == PM_CAT_CHOIR) ? PM_VIOLET
                        : (edit_p.cat == PM_CAT_SYNTH) ? PM_ORANGE
                        : (edit_p.cat == PM_CAT_SPACE) ? PM_SKY
                        : (edit_p.cat == PM_CAT_KEYS) ? PM_EMERALD : PM_ORANGE;
            int32_t cw = text_w(&FONT_T, ct) + 8;
            cv_rect(230 - cw, 28, cw, 14, PM_BG);
            cv_rect(230 - cw, 28, cw, 1, cc);
            cv_rect(230 - cw, 41, cw, 1, cc);
            cv_text(230 - cw + 4, 29, &FONT_T, ct, cc);
        }
    }
    cv_blit(0, 0);

    /* ===== MAIN WORKSPACE (240 x 134, blitted at y=52) ===== */
    cv_begin(240, 134, PM_BG);

    if (save_mode) {
        /* 2-step Save User Patch overlay (protects all 56 factory ROM presets!) */
        char utag[6];
        s_slot_tag(PM_NFACTORY + save_slot, utag);
        cv_rect(8, 4, 224, 126, PM_AMBER);
        cv_rect(9, 5, 222, 124, PM_CARD);
        cv_text(18, 12, &FONT_B, "SAVE USER PATCH", PM_AMBER);

        cv_text(18, 36, &FONT_XS, "SLOT (PRESET KNOB):", PM_MUTED);
        cv_rect(18, 52, 46, 22, PM_EMERALD);
        cv_text(27, 56, &FONT_B, utag, C_BLACK);
        cv_text(72, 56, &FONT_B, user_ptr(save_slot)->name, PM_IVORY);

        cv_text(18, 82, &FONT_XS, "NAME (K1):", PM_MUTED);
        cv_text(90, 82, &FONT_XS, save_name_idx == 0u ? edit_p.name : USER_NAMES[save_name_idx], PM_AMBER);

        cv_rect(18, 102, 204, 22, PM_EMERALD);
        cv_text(18 + (204 - text_w(&FONT_XS, "PRESS SAVE TO STORE")) / 2, 106,
                &FONT_XS, "PRESS SAVE TO STORE", C_BLACK);
    } else if (ui.page == PG_HOME) {
        /* Live 3-Band Resonator + 24 dB Moog Ladder Analyzer */
        draw_filter_viz(6, 3, 228, 66, &m, 1);

        /* 4 Instant Lushness Performance Knobs */
        s_int(edit_p.vcf_cut, b0);
        s_int(edit_p.res_mix, b1);
        s_int(edit_p.rev_mix, b3);
        draw_card(6,   73, 54, 57, "1", "CUT", b0, edit_p.vcf_cut, lit[0], PM_AMBER);
        draw_card(64,  73, 54, 57, "2", "RES", b1, edit_p.res_mix, lit[1], PM_ORANGE);
        draw_card(122, 73, 54, 57, "3", "ENS", ENS_SHORT[edit_p.ensemble], (int32_t)edit_p.ensemble * 33, lit[2], PM_EMERALD);
        draw_card(180, 73, 54, 57, "4", "REV", b3, edit_p.rev_mix, lit[3], PM_VIOLET);
    } else if (ui.page == PG_OSC1) {
        s_int(edit_p.saw_lvl, b0);
        s_int(edit_p.pls_lvl, b1);
        s_int(edit_p.sub_lvl, b2);
        s_int(edit_p.detune,  b3);
        draw_card(6,   6, 112, 58, "K1", "SAW RANK", b0, edit_p.saw_lvl, lit[0], PM_ORANGE);
        draw_card(122, 6, 112, 58, "K2", "PLS RANK", b1, edit_p.pls_lvl, lit[1], PM_ORANGE);
        draw_card(6,  69, 112, 58, "K3", "SUB OCT",  b2, edit_p.sub_lvl, lit[2], PM_AMBER);
        draw_card(122,69, 112, 58, "K4", "DETUNE",   b3, edit_p.detune,  lit[3], PM_EMERALD);
    } else if (ui.page == PG_OSC2) {
        s_int(edit_p.pwm_depth, b0);
        s_int(edit_p.pwm_rate,  b1);
        s_int(edit_p.drift,     b3);
        draw_card(6,   6, 112, 58, "K1", "PWM DPTH", b0, edit_p.pwm_depth, lit[0], PM_ORANGE);
        draw_card(122, 6, 112, 58, "K2", "PWM RATE", b1, edit_p.pwm_rate,  lit[1], PM_SKY);
        draw_card(6,  69, 112, 58, "K3", "VOICE",    VMODE_STR[edit_p.voice_mode], (int32_t)edit_p.voice_mode * 50, lit[2], PM_AMBER);
        draw_card(122,69, 112, 58, "K4", "DRIFT",    b3, edit_p.drift,     lit[3], PM_VIOLET);
    } else if (ui.page == PG_VCF) {
        draw_filter_viz(6, 2, 228, 30, &m, 0);
        s_int(edit_p.vcf_cut, b0);
        s_int(edit_p.vcf_emp, b1);
        s_int(edit_p.vcf_env, b2);
        s_int(edit_p.vcf_mix, b3);
        draw_card(6,   36, 112, 46, "K1", "CUTOFF",   b0, edit_p.vcf_cut, lit[0], PM_AMBER);
        draw_card(122, 36, 112, 46, "K2", "EMPHASIS", b1, edit_p.vcf_emp, lit[1], PM_ORANGE);
        draw_card(6,   86, 112, 46, "K3", "FLT ENV",  b2, edit_p.vcf_env, lit[2], PM_SKY);
        draw_card(122, 86, 112, 46, "K4", "VCF/DIR",  b3, edit_p.vcf_mix, lit[3], PM_AMBER);
    } else if (ui.page == PG_RES1) {
        draw_filter_viz(6, 2, 228, 30, &m, 0);
        s_int(edit_p.res_mix, b1);
        s_int(edit_p.res_lo,  b2);
        s_int(edit_p.res_mid, b3);
        draw_card(6,   36, 112, 46, "K1", "RES MODE", RES_STR[edit_p.res_mode], (int32_t)edit_p.res_mode * 33, lit[0], PM_ORANGE);
        draw_card(122, 36, 112, 46, "K2", "RES MIX",  b1, edit_p.res_mix, lit[1], PM_ORANGE);
        draw_card(6,   86, 112, 46, "K3", "LO BAND",  b2, edit_p.res_lo,  lit[2], PM_AMBER);
        draw_card(122, 86, 112, 46, "K4", "MID BAND", b3, edit_p.res_mid, lit[3], PM_ORANGE);
    } else if (ui.page == PG_RES2) {
        draw_filter_viz(6, 2, 228, 30, &m, 0);
        s_int(edit_p.res_hi,  b0);
        s_int(edit_p.vcf_kbd, b1);
        s_int(edit_p.vcf_vel, b2);
        s_int(edit_p.drift,   b3);
        draw_card(6,   36, 112, 46, "K1", "HI BAND",  b0, edit_p.res_hi,  lit[0], PM_VIOLET);
        draw_card(122, 36, 112, 46, "K2", "KBD TRK",  b1, edit_p.vcf_kbd, lit[1], PM_AMBER);
        draw_card(6,   86, 112, 46, "K3", "VEL->FLT", b2, edit_p.vcf_vel, lit[2], PM_SKY);
        draw_card(122, 86, 112, 46, "K4", "DRIFT",    b3, edit_p.drift,   lit[3], PM_EMERALD);
    } else if (ui.page == PG_ENV1) {
        draw_env_viz(6, 2, 228, 30, edit_p.amp_atk, edit_p.amp_dec, edit_p.amp_sus, edit_p.amp_rel, PM_SKY, "AMP ENV");
        s_int(edit_p.amp_atk, b0);
        s_int(edit_p.amp_dec, b1);
        s_int(edit_p.amp_sus, b2);
        s_int(edit_p.amp_rel, b3);
        draw_card(6,   36, 112, 46, "K1", "ATTACK",  b0, edit_p.amp_atk, lit[0], PM_SKY);
        draw_card(122, 36, 112, 46, "K2", "DECAY",   b1, edit_p.amp_dec, lit[1], PM_SKY);
        draw_card(6,   86, 112, 46, "K3", "SUSTAIN", b2, edit_p.amp_sus, lit[2], PM_SKY);
        draw_card(122, 86, 112, 46, "K4", "RELEASE", b3, edit_p.amp_rel, lit[3], PM_SKY);
    } else if (ui.page == PG_ENV2) {
        draw_env_viz(6, 2, 228, 30, edit_p.flt_atk, edit_p.flt_dec, edit_p.flt_sus, edit_p.amp_rel, PM_AMBER, "FLT ENV");
        s_int(edit_p.flt_atk, b0);
        s_int(edit_p.flt_dec, b1);
        s_int(edit_p.flt_sus, b2);
        s_int(edit_p.glide,   b3);
        draw_card(6,   36, 112, 46, "K1", "FLT ATK", b0, edit_p.flt_atk, lit[0], PM_AMBER);
        draw_card(122, 36, 112, 46, "K2", "FLT DEC", b1, edit_p.flt_dec, lit[1], PM_AMBER);
        draw_card(6,   86, 112, 46, "K3", "FLT SUS", b2, edit_p.flt_sus, lit[2], PM_AMBER);
        draw_card(122, 86, 112, 46, "K4", "GLIDE",   b3, edit_p.glide,   lit[3], PM_EMERALD);
    } else if (ui.page == PG_FX1) {
        draw_lush_viz(6, 2, 228, 30);
        s_int(edit_p.phs_depth, b1);
        s_int(edit_p.phs_rate,  b2);
        s_int(edit_p.rev_mix,   b3);
        draw_card(6,   36, 112, 46, "K1", "ENSEMBLE", ENS_STR[edit_p.ensemble], (int32_t)edit_p.ensemble * 33, lit[0], PM_EMERALD);
        draw_card(122, 36, 112, 46, "K2", "PHASER",   b1, edit_p.phs_depth, lit[1], PM_SKY);
        draw_card(6,   86, 112, 46, "K3", "PHS RATE", b2, edit_p.phs_rate,  lit[2], PM_SKY);
        draw_card(122, 86, 112, 46, "K4", "REVERB",   b3, edit_p.rev_mix,   lit[3], PM_VIOLET);
    } else if (ui.page == PG_FX2) {
        draw_lush_viz(6, 2, 228, 30);
        s_int(edit_p.rev_size, b0);
        s_int(edit_p.rev_shim, b1);
        s_int(edit_p.dly_mix,  b2);
        s_int(55 + ((int32_t)edit_p.dly_time * 303) / 100, b3); s_cat(b3, "ms");
        draw_card(6,   36, 112, 46, "K1", "REV SIZE", b0, edit_p.rev_size, lit[0], PM_VIOLET);
        draw_card(122, 36, 112, 46, "K2", "SHIMMER",  b1, edit_p.rev_shim, lit[1], PM_VIOLET);
        draw_card(6,   86, 112, 46, "K3", "ECHO MIX", b2, edit_p.dly_mix,  lit[2], PM_AMBER);
        draw_card(122, 86, 112, 46, "K4", "ECHO TM",  b3, edit_p.dly_time, lit[3], PM_SKY);
    } else if (ui.page == PG_VIB) {
        s_int(edit_p.vib_rate,  b0);
        s_int(edit_p.vib_depth, b1);
        s_int(edit_p.vib_delay, b2);
        s_int(edit_p.spread,    b3);
        draw_card(6,   6, 112, 58, "K1", "VIB RATE", b0, edit_p.vib_rate,  lit[0], PM_AMBER);
        draw_card(122, 6, 112, 58, "K2", "VIB DPTH", b1, edit_p.vib_depth, lit[1], PM_ORANGE);
        draw_card(6,  69, 112, 58, "K3", "VIB DLY",  b2, edit_p.vib_delay, lit[2], PM_SKY);
        draw_card(122,69, 112, 58, "K4", "SPREAD",   b3, edit_p.spread,    lit[3], PM_EMERALD);
    } else {
        if (set.midi_ch == 0u) s_copy(b0, "OMNI", 8u); else s_int(set.midi_ch, b0);
        s_int(set.bend_range, b2); s_cat(b2, " ST");
        draw_card(6,   6, 112, 58, "K1", "MIDI CH",  b0, (int32_t)set.midi_ch * 6, lit[0], PM_AMBER);
        draw_card(122, 6, 112, 58, "K2", "VEL CRV",  VCURVE_STR[set.vel_curve], (int32_t)set.vel_curve * 50, lit[1], PM_ORANGE);
        draw_card(6,  69, 112, 58, "K3", "BEND RNG", b2, (int32_t)set.bend_range * 8, lit[2], PM_SKY);
        draw_card(122,69, 112, 58, "K4", "PRESSURE", PRS_STR[set.prs_dest], (int32_t)set.prs_dest * 33, lit[3], PM_EMERALD);
    }
    cv_blit(0, 52);

    /* ===== BOTTOM ROCKER TAB BAR + KEYBOARD + TELEMETRY (240 x 54, y=186) ===== */
    cv_begin(240, 54, PM_BG);
    cv_rect(0, 0, 240, 1, PM_WALNUT);

    /* Intuitive 5-Tab Polymoog Backlit Rocker Strip */
    {
        static const char *const TABS[5] = { "HOME", "EDIT:OSC", "SEL:FILT", "ENV:ADSR", "FX:LUSH" };
        static const uint16_t TCOL[5]    = { PM_AMBER, PM_ORANGE, PM_AMBER, PM_SKY, PM_EMERALD };
        int active_tab = (ui.page == PG_HOME) ? 0
                       : (ui.page == PG_OSC1 || ui.page == PG_OSC2) ? 1
                       : (ui.page == PG_VCF || ui.page == PG_RES1 || ui.page == PG_RES2) ? 2
                       : (ui.page == PG_ENV1 || ui.page == PG_ENV2) ? 3
                       : (ui.page == PG_FX1  || ui.page == PG_FX2)  ? 4 : -1;
        for (i = 0; i < 5u; i++) {
            int32_t tx = 4 + (int32_t)i * 47;
            int on = ((int)i == active_tab);
            cv_rect(tx, 3, 44, 16, on ? TCOL[i] : PM_CARD);
            cv_rect(tx, 3, 44, 2,  TCOL[i]);
            cv_text(tx + (44 - text_w(&FONT_T, TABS[i])) / 2, 6, &FONT_T, TABS[i], on ? C_BLACK : PM_IVORY);
        }
    }

    /* Compact live 27-key keyboard strip */
    {
        static const uint8_t WK[16] = PLAT_WHITE_KEYS;
        static const uint8_t BK[11] = PLAT_BLACK_KEYS;
        static const uint8_t AT[11] = { 0, 1, 2, 4, 5, 7, 8, 9, 11, 12, 14 };
        for (i = 0; i < 16u; i++) {
            int on = (ui.keys >> WK[i]) & 1u;
            cv_rect(8 + (int32_t)i * 14, 27, 12, 9, on ? PM_AMBER : PM_CARD);
        }
        for (i = 0; i < 11u; i++) {
            int on = (ui.keys >> BK[i]) & 1u;
            cv_rect(8 + (int32_t)AT[i] * 14 + 8, 22, 10, 6, on ? PM_ORANGE : PM_BORDER);
        }
    }

    /* Telemetry row: OCT, VOICE, CPU%, VOL% */
    cv_text(6, 40, &FONT_XS, "OCT", PM_MUTED);
    s_signed(set.octave, b0);
    cv_text(30, 40, &FONT_XS, b0, PM_AMBER);

    cv_text(58, 40, &FONT_XS, VMODE_STR[edit_p.voice_mode], PM_EMERALD);

    cv_text(116, 40, &FONT_XS, "CPU", PM_MUTED);
    s_int((int32_t)ui.cpu_pct, b1); s_cat(b1, "%");
    cv_text(140, 40, &FONT_XS, b1, ui.cpu_pct > 75u ? PM_ORANGE : PM_EMERALD);

    cv_text(178, 40, &FONT_XS, "VOL", PM_MUTED);
    s_int((int32_t)(plat_master() * 100u / 4096u), b2); s_cat(b2, "%");
    cv_text(204, 40, &FONT_XS, b2, PM_IVORY);
    cv_blit(0, 186);
}

void app_ui_init(void)
{
    touch_on(1);
    lcd_fill(0, 0, 240, 240, PM_BG);
    ui.redraw = 1u;
}

void app_frame(void)
{
    static uint32_t last_pct, last_ble, last_midi, last_anim_t;
    uint32_t i, now = plat_ms(), pct = plat_master() * 100u / 4096u;
    uint32_t ble_st = (uint32_t)plat_ble_connected();

    input();
    speak();

    for (i = 0; i < 4u; i++) {
        if (ui.turned_at[i] && now - ui.turned_at[i] >= 450u) {
            ui.turned_at[i] = 0u;
            ui.redraw = 1u;
        }
    }

    if (now - last_anim_t >= 66u) {
        pm_meter_t m;
        last_anim_t = now;
        ui.anim_tick++;
        ui.cpu_pct = plat_cpu_pct();
        pm_dsp_get_meter(&m);
        if (m.active_count > 0u || pm_dsp_demo_running() || ui.page == PG_FX1 || ui.page == PG_FX2)
            ui.redraw = 1u;
    }

    if (midi_rx_cnt != last_midi || pct != last_pct || ble_st != last_ble
        || (ui.msg_until && now >= ui.msg_until)) {
        last_midi = midi_rx_cnt;
        last_pct = pct;
        last_ble = ble_st;
        if (now >= ui.msg_until)
            ui.msg_until = 0u;
        ui.redraw = 1u;
    }

    if (ui.redraw) {
        ui.redraw = 0u;
        draw();
    }
}

/* ----------------------------------------------------------- companion --- */
int app_file_busy(void) { return pm_dsp_demo_running(); }

void app_file_changed(uint32_t obj)
{
    if (obj == OBJ_SETTINGS || obj == OBJ_USER_A || obj == OBJ_USER_B) {
        store_load_all();
        pm_dsp_set_global(set.bend_range, set.vel_curve, set.prs_dest);
        load_slot(set.slot);
    }
}

#ifdef PLAT_HOST
int app_expect(const char *what, int *got)
{
    pm_meter_t m;
    pm_dsp_get_meter(&m);
    if (!strcmp(what, "slot"))         *got = (int)set.slot;
    else if (!strcmp(what, "page"))    *got = (int)ui.page;
    else if (!strcmp(what, "voices"))  *got = (int)m.active_count;
    else if (!strcmp(what, "cutoff"))  *got = (int)edit_p.vcf_cut;
    else if (!strcmp(what, "resmode")) *got = (int)edit_p.res_mode;
    else if (!strcmp(what, "ens"))     *got = (int)edit_p.ensemble;
    else if (!strcmp(what, "phaser"))  *got = (int)edit_p.phs_depth;
    else if (!strcmp(what, "reverb"))  *got = (int)edit_p.rev_mix;
    else if (!strcmp(what, "shimmer")) *got = (int)edit_p.rev_shim;
    else if (!strcmp(what, "dirty"))   *got = (int)dirty;
    else if (!strcmp(what, "demo"))    *got = pm_dsp_demo_running();
    else if (!strcmp(what, "savemode"))*got = (int)save_mode;
    else return 0;
    return 1;
}
#endif
