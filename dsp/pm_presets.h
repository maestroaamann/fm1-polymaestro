/* SPDX-License-Identifier: MPL-2.0 */
/* PolyMaestro 56 Factory Presets (P00 .. P55):
 *   P00 - P15 : 16 Authentic Original Polymoog 203a & 280a Classic Presets
 *   P16 - P23 : 8 Lush Cinematic Choirs & Orchestral Strings
 *   P24 - P31 : 8 Classic 70s/80s Synth-Pop, Prog & Krautrock
 *   P32 - P39 : 8 Dreamy Ambient, Cosmic & Cathedral Shimmer Textures
 *   P40 - P47 : 8 Keys, Plucks, Mallets & World Instruments
 *   P48 - P55 : 8 Fat Moog Basses, Leads, Funk & Init */
#pragma once
#include "pm_dsp.h"

/* Compact readable macro matching pm_preset_t field order */
#define PMP(nm, cat, \
            saw, pls, sub, det, pwmd, pwmr, drf, \
            cut, emp, fenv, vmix, kbd, fvel, \
            rmod, rmix, rlo, rmid, rhi, \
            aa, ad, as, ar, \
            fa, fd, fs, \
            vr, vd, vdl, vm, gl, \
            ens, phsd, phsr, dm, dt, rm, rs, rsh, sp) \
    { nm, cat, \
      saw, pls, sub, det, pwmd, pwmr, drf, \
      cut, emp, fenv, vmix, kbd, fvel, \
      rmod, rmix, rlo, rmid, rhi, \
      aa, ad, as, ar, \
      fa, fd, fs, \
      vr, vd, vdl, vm, gl, \
      ens, phsd, phsr, dm, dt, rm, rs, rsh, sp }

static const pm_preset_t PM_FACTORY[PM_NFACTORY] = {
    /* ========= P00 - P15: 16 AUTHENTIC ORIGINAL POLYMOOG 203a & 280a PRESETS ========= */

    /* P00: THE LEGENDARY VOX HUMANA (Polymoog 280a — Gary Numan "Cars") */
    PMP("VOX HUMANA",  PM_CAT_ORIG,
        84, 72, 18, 36, 74, 34, 48,
        56, 22, 16, 46, 45, 35,
        PM_RES_BP, 76, 36, 54, 62,
        24, 36, 92, 54,
        28, 42, 72,
        44, 12, 46, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 18, 22, 14, 54, 52, 78, 12, 74),

    /* P01: STRINGS 1 (Original Polymoog 203a / 280a lush orchestral strings) */
    PMP("STRINGS 1",   PM_CAT_ORIG,
        92, 54, 24, 28, 62, 28, 42,
        62, 16, 22, 58, 52, 40,
        PM_RES_BP, 62, 42, 48, 72,
        36, 40, 90, 58,
        40, 44, 76,
        46, 10, 52, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 0, 20, 0, 50, 48, 74, 0, 72),

    /* P02: STRINGS 2 (Original Polymoog 280a bright bowed violins) */
    PMP("STRINGS 2",   PM_CAT_ORIG,
        88, 68, 8, 24, 54, 38, 36,
        74, 20, 26, 48, 60, 45,
        PM_RES_HP, 56, 38, 58, 78,
        28, 36, 88, 52,
        30, 40, 78,
        48, 12, 44, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 24, 10, 52, 46, 70, 8, 68),

    /* P03: STRINGS 3 (Original Polymoog 280a dark cello & viola ensemble) */
    PMP("STRINGS 3",   PM_CAT_ORIG,
        90, 38, 58, 30, 44, 22, 50,
        44, 18, 24, 74, 40, 35,
        PM_RES_LP, 68, 32, 40, 46,
        46, 44, 92, 64,
        48, 46, 68,
        38, 8, 60, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 0, 18, 0, 48, 54, 80, 0, 76),

    /* P04: BRASS (Original Polymoog 203a / 280a polyphonic Moog brass) */
    PMP("BRASS",       PM_CAT_ORIG,
        96, 44, 14, 24, 22, 26, 34,
        34, 34, 62, 88, 48, 70,
        PM_RES_LP, 36, 46, 56, 62,
        14, 38, 84, 34,
        18, 42, 56,
        42, 8, 50, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 20, 0, 44, 34, 58, 0, 52),

    /* P05: PIANO (Original Polymoog 203a / 280a resonant acoustic piano) */
    PMP("PIANO",       PM_CAT_ORIG,
        82, 56, 22, 12, 8, 20, 20,
        42, 14, 58, 78, 56, 86,
        PM_RES_BP, 48, 38, 50, 68,
        0, 64, 14, 34,
        0, 48, 22,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_OFF, 0, 20, 0, 40, 32, 56, 0, 42),

    /* P06: HONKY TONK (Original Polymoog 280a detuned saloon piano) */
    PMP("HONKY TONK",  PM_CAT_ORIG,
        78, 82, 12, 48, 12, 22, 56,
        52, 24, 56, 62, 62, 82,
        PM_RES_BP, 58, 44, 64, 80,
        0, 58, 12, 28,
        0, 42, 24,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 20, 0, 38, 28, 48, 0, 46),

    /* P07: ELEC PIANO (Original Polymoog 280a silky electric piano) */
    PMP("ELEC PIANO",  PM_CAT_ORIG,
        36, 86, 24, 16, 28, 32, 26,
        38, 18, 46, 84, 48, 84,
        PM_RES_LP, 42, 42, 54, 66,
        0, 68, 18, 38,
        0, 44, 24,
        44, 8, 30, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 22, 26, 12, 52, 38, 62, 0, 56),

    /* P08: CLAV (Original Polymoog 203a / 280a funky Clavinet) */
    PMP("CLAV",        PM_CAT_ORIG,
        48, 94, 0, 10, 18, 24, 18,
        48, 36, 68, 66, 64, 92,
        PM_RES_HP, 52, 48, 66, 82,
        0, 38, 8, 16,
        0, 28, 16,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_OFF, 14, 34, 0, 36, 18, 38, 0, 32),

    /* P09: HARPSICHORD (Original Polymoog 203a / 280a baroque harpsichord) */
    PMP("HARPSICHORD", PM_CAT_ORIG,
        66, 88, 0, 14, 10, 18, 22,
        72, 22, 44, 42, 68, 40,
        PM_RES_HP, 64, 44, 66, 86,
        0, 52, 8, 20,
        0, 34, 28,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_OFF, 0, 20, 0, 40, 38, 66, 0, 48),

    /* P10: PIPE ORGAN (Original Polymoog 203a / 280a cathedral organ) */
    PMP("PIPE ORGAN",  PM_CAT_ORIG,
        76, 80, 68, 16, 14, 18, 32,
        66, 14, 14, 62, 52, 15,
        PM_RES_BP, 52, 34, 52, 74,
        8, 24, 96, 30,
        10, 24, 86,
        34, 4, 55, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 18, 0, 46, 64, 88, 10, 62),

    /* P11: ROCK ORGAN (Original Polymoog 280a combo rock organ) */
    PMP("ROCK ORGAN",  PM_CAT_ORIG,
        62, 92, 54, 20, 24, 46, 30,
        70, 28, 24, 54, 56, 25,
        PM_RES_BP, 56, 46, 62, 74,
        2, 20, 94, 18,
        2, 18, 82,
        68, 14, 16, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 34, 62, 0, 40, 30, 54, 0, 54),

    /* P12: VIBES (Original Polymoog 203a / 280a silky vibraphone) */
    PMP("VIBES",       PM_CAT_ORIG,
        18, 84, 22, 10, 16, 48, 18,
        36, 20, 34, 92, 52, 78,
        PM_RES_LP, 44, 40, 58, 70,
        0, 68, 12, 48,
        0, 40, 20,
        52, 18, 12, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 24, 16, 54, 44, 68, 8, 52),

    /* P13: FUNK (Original Polymoog 203a / 280a resonant Ladder funk) */
    PMP("FUNK",        PM_CAT_ORIG,
        86, 78, 28, 18, 36, 38, 24,
        24, 68, 78, 92, 54, 92,
        PM_RES_BP, 42, 48, 62, 72,
        0, 36, 32, 18,
        2, 26, 18,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 28, 42, 0, 38, 18, 40, 0, 38),

    /* P14: VAR MODE (Original Polymoog 203a Variable warm Moog polysynth) */
    PMP("VAR MODE",    PM_CAT_ORIG,
        88, 64, 30, 24, 48, 30, 38,
        46, 32, 48, 88, 50, 62,
        PM_RES_OFF, 0, 40, 50, 60,
        10, 42, 78, 40,
        12, 46, 52,
        44, 8, 45, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 22, 14, 52, 38, 64, 0, 60),

    /* P15: REED / FLUT (Classic Polymoog 203a orchestral woodwind reed) */
    PMP("REED / FLUT", PM_CAT_ORIG,
        32, 90, 14, 18, 32, 28, 34,
        48, 24, 30, 74, 50, 64,
        PM_RES_BP, 68, 44, 60, 56,
        20, 30, 88, 36,
        22, 34, 70,
        48, 14, 48, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 20, 12, 50, 46, 70, 0, 48),

    /* ========= P16 - P23: 8 LUSH CINEMATIC CHOIRS & ORCHESTRAL STRINGS ========= */

    /* P16: ANGEL CHOIR (Celestial shimmer cathedral choir!) */
    PMP("ANGEL CHOIR", PM_CAT_CHOIR,
        74, 76, 26, 38, 72, 26, 54,
        54, 24, 24, 54, 48, 40,
        PM_RES_BP, 84, 34, 52, 68,
        44, 44, 92, 72,
        48, 48, 78,
        40, 12, 54, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 16, 16, 24, 64, 68, 90, 58, 86),

    /* P17: MELLOVOX (Haunting Mellotron-meets-Polymoog tape choir) */
    PMP("MELLOVOX",    PM_CAT_CHOIR,
        82, 58, 22, 34, 40, 22, 76,
        48, 28, 16, 62, 42, 30,
        PM_RES_BP, 82, 30, 48, 56,
        32, 38, 90, 48,
        34, 40, 74,
        48, 18, 30, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 18, 18, 58, 56, 80, 12, 66),

    /* P18: SYMPHONY (Massive full-range string orchestra in concert hall) */
    PMP("SYMPHONY",    PM_CAT_CHOIR,
        96, 66, 62, 40, 68, 24, 52,
        62, 18, 30, 62, 52, 48,
        PM_RES_BP, 64, 32, 50, 76,
        42, 44, 92, 66,
        46, 48, 78,
        42, 10, 52, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 0, 18, 16, 60, 62, 86, 22, 88),

    /* P19: CELLO SECT (Rich woody resonant orchestral cello section) */
    PMP("CELLO SECT",  PM_CAT_CHOIR,
        94, 36, 54, 32, 44, 24, 48,
        46, 26, 30, 76, 44, 52,
        PM_RES_BP, 72, 26, 42, 52,
        36, 40, 90, 54,
        38, 42, 70,
        44, 14, 50, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 20, 0, 48, 48, 74, 0, 64),

    /* P20: VIOLA MIST (Smoky chamber violas floating in slow stereo phaser) */
    PMP("VIOLA MIST",  PM_CAT_CHOIR,
        84, 62, 28, 36, 64, 20, 56,
        52, 22, 26, 64, 46, 42,
        PM_RES_LP, 60, 38, 50, 64,
        48, 48, 88, 68,
        50, 50, 74,
        38, 10, 56, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 54, 18, 22, 62, 58, 82, 18, 80),

    /* P21: GLASS CHOIR (Crystalline high-formant soprano shimmer) */
    PMP("GLASS CHOIR", PM_CAT_CHOIR,
        58, 84, 10, 32, 76, 30, 44,
        70, 26, 24, 48, 58, 44,
        PM_RES_HP, 74, 46, 68, 84,
        38, 44, 88, 70,
        42, 48, 76,
        42, 10, 48, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 22, 20, 28, 66, 66, 88, 68, 86),

    /* P22: VELVET SEA (Ultra-lush butter-warm Ladder + Symphony ocean pad) */
    PMP("VELVET SEA",  PM_CAT_CHOIR,
        88, 72, 48, 42, 78, 18, 56,
        42, 24, 34, 84, 42, 44,
        PM_RES_LP, 58, 30, 44, 52,
        56, 52, 92, 76,
        60, 56, 72,
        34, 10, 62, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 32, 14, 24, 68, 64, 88, 30, 90),

    /* P23: GOTHIC VOX (Dark brooding cathedral resonant choir) */
    PMP("GOTHIC VOX",  PM_CAT_CHOIR,
        90, 52, 66, 38, 54, 20, 62,
        38, 30, 26, 70, 38, 38,
        PM_RES_BP, 80, 22, 38, 48,
        50, 48, 92, 74,
        52, 50, 66,
        32, 10, 64, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 24, 12, 20, 72, 72, 94, 16, 84),

    /* ========= P24 - P31: 8 CLASSIC 70s/80s SYNTH-POP, PROG & KRAUTROCK ========= */

    /* P24: OXYGENE PAD (Jean-Michel Jarre 6-Stage Phased String Machine!) */
    PMP("OXYGENE PAD", PM_CAT_SYNTH,
        92, 64, 22, 34, 68, 28, 44,
        66, 22, 20, 48, 54, 36,
        PM_RES_BP, 66, 40, 56, 76,
        34, 42, 92, 64,
        38, 46, 78,
        42, 8, 50, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 88, 24, 26, 62, 58, 84, 20, 88),

    /* P25: BERLIN SEQ (Klaus Schulze / Tangerine Dream hypnotic Ladder pulse) */
    PMP("BERLIN SEQ",  PM_CAT_SYNTH,
        88, 76, 34, 22, 62, 46, 36,
        28, 56, 70, 92, 52, 76,
        PM_RES_LP, 34, 44, 58, 68,
        0, 38, 42, 28,
        0, 32, 26,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 46, 32, 42, 48, 40, 68, 0, 68),

    /* P26: GENESIS PAD (Tony Banks warm prog Moog brass-string hybrid) */
    PMP("GENESIS PAD", PM_CAT_SYNTH,
        92, 58, 32, 32, 56, 26, 46,
        44, 34, 52, 80, 48, 62,
        PM_RES_BP, 54, 38, 52, 66,
        26, 44, 88, 58,
        32, 48, 66,
        44, 10, 52, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 38, 20, 18, 58, 54, 80, 14, 76),

    /* P27: CARS LEAD (Punchy Gary Numan 1979 Polymoog poly lead) */
    PMP("CARS LEAD",   PM_CAT_SYNTH,
        86, 82, 16, 30, 58, 40, 38,
        58, 36, 42, 68, 54, 62,
        PM_RES_BP, 68, 42, 60, 72,
        4, 34, 88, 36,
        8, 38, 68,
        48, 12, 38, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 42, 36, 22, 50, 42, 68, 0, 68),

    /* P28: BLADE BRASS (Cinematic sweeping detuned poly-brass in giant hall) */
    PMP("BLADE BRASS", PM_CAT_SYNTH,
        98, 62, 36, 46, 52, 22, 60,
        30, 38, 68, 88, 48, 76,
        PM_RES_LP, 44, 34, 48, 62,
        28, 48, 86, 66,
        36, 54, 60,
        38, 12, 56, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 18, 14, 24, 66, 68, 92, 26, 86),

    /* P29: SOLINA SILK (Pure 1974 Dutch string-machine triple-BBD shimmer) */
    PMP("SOLINA SILK", PM_CAT_SYNTH,
        94, 52, 20, 26, 48, 30, 36,
        70, 14, 16, 44, 58, 32,
        PM_RES_BP, 58, 40, 54, 78,
        28, 38, 92, 56,
        30, 40, 80,
        44, 8, 50, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 0, 22, 14, 56, 50, 76, 10, 82),

    /* P30: PROG ORGAN (Huge stereo-phased resonant prog rock organ) */
    PMP("PROG ORGAN",  PM_CAT_SYNTH,
        74, 88, 60, 24, 30, 40, 38,
        68, 30, 24, 58, 56, 24,
        PM_RES_BP, 62, 42, 58, 76,
        4, 24, 94, 24,
        4, 24, 84,
        54, 10, 28, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 78, 38, 16, 46, 44, 72, 0, 72),

    /* P31: ANALOG HORN (Expressive velocity-swelled Moog French horns) */
    PMP("ANALOG HORN", PM_CAT_SYNTH,
        90, 46, 24, 22, 32, 24, 38,
        32, 28, 54, 90, 46, 78,
        PM_RES_LP, 48, 36, 48, 56,
        26, 40, 86, 46,
        34, 44, 64,
        40, 12, 58, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 18, 10, 50, 48, 76, 0, 62),

    /* ========= P32 - P39: 8 DREAMY AMBIENT, COSMIC & CATHEDRAL TEXTURES ========= */

    /* P32: NEBULA DRFT (Cosmic phaser + high-Q Resonator starlight drift) */
    PMP("NEBULA DRFT", PM_CAT_SPACE,
        72, 82, 36, 44, 84, 16, 62,
        48, 36, 36, 68, 46, 42,
        PM_RES_BP, 78, 32, 58, 78,
        58, 56, 90, 80,
        64, 58, 74,
        30, 12, 56, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 82, 14, 34, 72, 72, 94, 62, 92),

    /* P33: AURORA BORE (Shimmering Northern Lights glowing harmonic cloud) */
    PMP("AURORA BORE", PM_CAT_SPACE,
        64, 86, 20, 40, 88, 22, 54,
        62, 26, 34, 56, 58, 48,
        PM_RES_HP, 72, 42, 64, 86,
        54, 52, 88, 82,
        58, 56, 78,
        34, 10, 52, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 46, 16, 38, 76, 74, 94, 86, 94),

    /* P34: DEEP ABYSS (Sub-octave brooding Ladder cavern drone) */
    PMP("DEEP ABYSS",  PM_CAT_SPACE,
        86, 42, 88, 42, 60, 12, 68,
        24, 42, 34, 92, 32, 38,
        PM_RES_LP, 64, 18, 32, 40,
        64, 58, 92, 82,
        68, 60, 62,
        24, 10, 64, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 44, 10, 26, 80, 70, 94, 18, 86),

    /* P35: STARDUST (Sparkling bell-attack pad blooming into shimmer halo) */
    PMP("STARDUST",    PM_CAT_SPACE,
        44, 84, 16, 32, 74, 34, 44,
        46, 34, 62, 74, 58, 76,
        PM_RES_BP, 68, 44, 66, 86,
        4, 66, 54, 78,
        2, 48, 44,
        40, 10, 42, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 32, 24, 42, 68, 72, 92, 78, 88),

    /* P36: CLOUD NINE (Butter-smooth pure warm low-passed float pad) */
    PMP("CLOUD NINE",  PM_CAT_SPACE,
        78, 76, 44, 34, 70, 18, 48,
        38, 16, 26, 90, 44, 40,
        PM_RES_LP, 48, 34, 46, 54,
        52, 50, 92, 74,
        56, 54, 72,
        32, 8, 58, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 22, 12, 28, 70, 68, 90, 44, 90),

    /* P37: SOLAR WIND (Sweeping high-resonance 3-band formant wind pad) */
    PMP("SOLAR WIND",  PM_CAT_SPACE,
        82, 72, 28, 48, 86, 24, 66,
        52, 54, 44, 62, 50, 44,
        PM_RES_BP, 88, 36, 62, 82,
        62, 58, 88, 82,
        66, 60, 74,
        36, 16, 48, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 76, 20, 36, 74, 72, 94, 48, 92),

    /* P38: TAPE MEMORY (Warm boards-style warbly nostalgic analog pad) */
    PMP("TAPE MEMORY", PM_CAT_SPACE,
        80, 68, 34, 40, 66, 18, 92,
        42, 28, 32, 82, 42, 46,
        PM_RES_LP, 56, 36, 48, 52,
        36, 48, 84, 66,
        40, 52, 62,
        38, 22, 24, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 26, 14, 34, 64, 58, 82, 16, 76),

    /* P39: CATHEDRAL (Endless liturgical organ-string-choir shimmer) */
    PMP("CATHEDRAL",   PM_CAT_SPACE,
        86, 82, 72, 34, 60, 20, 52,
        58, 20, 22, 64, 50, 28,
        PM_RES_BP, 68, 32, 52, 74,
        38, 46, 94, 80,
        42, 48, 80,
        34, 8, 58, PM_VMODE_POLY8, 0,
        PM_ENS_SYMPH, 18, 12, 26, 74, 78, 96, 66, 90),

    /* ========= P40 - P47: 8 KEYS, PLUCKS, MALLETS & WORLD INSTRUMENTS ========= */

    /* P40: MOOG WURLI (Warm barky velocity-sensitive reed EP) */
    PMP("MOOG WURLI",  PM_CAT_KEYS,
        42, 88, 18, 14, 24, 34, 26,
        36, 28, 54, 82, 52, 90,
        PM_RES_BP, 52, 42, 58, 68,
        0, 62, 18, 32,
        0, 38, 24,
        56, 12, 20, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 30, 26, 14, 48, 34, 58, 0, 52),

    /* P41: CELESTA BOX (Delicate sparkling music-box celesta) */
    PMP("CELESTA BOX", PM_CAT_KEYS,
        24, 84, 0, 12, 22, 38, 20,
        58, 26, 48, 72, 64, 80,
        PM_RES_HP, 62, 50, 72, 88,
        0, 56, 6, 46,
        0, 34, 26,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 22, 28, 56, 54, 78, 46, 68),

    /* P42: MARIMBA WOD (Woody resonant 3-band tuned marimba) */
    PMP("MARIMBA WOD", PM_CAT_KEYS,
        28, 82, 20, 8, 10, 20, 18,
        34, 32, 50, 86, 56, 86,
        PM_RES_BP, 74, 34, 54, 62,
        0, 36, 0, 24,
        0, 22, 10,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_OFF, 0, 20, 18, 46, 36, 60, 0, 48),

    /* P43: HARP GLISS (Lush concert harp with Ensemble & stereo echo) */
    PMP("HARP GLISS",  PM_CAT_KEYS,
        74, 62, 16, 18, 36, 26, 26,
        48, 20, 56, 76, 56, 84,
        PM_RES_BP, 52, 40, 56, 76,
        0, 64, 6, 56,
        0, 42, 24,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 22, 32, 58, 56, 80, 28, 76),

    /* P44: LUTE PLUCK (Warm medieval resonant nylon-body pluck) */
    PMP("LUTE PLUCK",  PM_CAT_KEYS,
        82, 44, 12, 14, 18, 22, 28,
        42, 24, 54, 78, 54, 82,
        PM_RES_BP, 68, 36, 54, 66,
        0, 50, 4, 28,
        0, 32, 18,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 20, 16, 48, 42, 66, 0, 52),

    /* P45: ACCORDION (Detuned European musette reed accordion) */
    PMP("ACCORDION",   PM_CAT_KEYS,
        78, 76, 20, 44, 32, 24, 46,
        62, 22, 24, 58, 54, 52,
        PM_RES_BP, 64, 44, 62, 74,
        12, 28, 92, 24,
        14, 30, 78,
        46, 10, 40, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 20, 0, 44, 34, 58, 0, 56),

    /* P46: PIPE FLUTE (Sweet hollow wooden recorder/flute in hall) */
    PMP("PIPE FLUTE",  PM_CAT_KEYS,
        14, 88, 0, 10, 20, 26, 30,
        44, 20, 28, 88, 56, 72,
        PM_RES_LP, 50, 46, 62, 66,
        18, 28, 88, 34,
        20, 30, 72,
        50, 16, 48, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 20, 22, 54, 52, 76, 14, 44),

    /* P47: GLASS BELL (Resonant high-Q crystalline cathedral chime) */
    PMP("GLASS BELL",  PM_CAT_KEYS,
        36, 86, 12, 28, 62, 42, 32,
        62, 58, 52, 66, 62, 78,
        PM_RES_HP, 76, 48, 74, 92,
        0, 72, 10, 68,
        0, 48, 32,
        42, 6, 42, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 24, 28, 30, 62, 64, 88, 64, 78),

    /* ========= P48 - P55: 8 FAT MOOG BASSES, LEADS, FUNK & INIT ========= */

    /* P48: MOOG BASS (Iconic fat 24 dB Ladder resonant analog bass) */
    PMP("MOOG BASS",   PM_CAT_BASS,
        96, 68, 62, 22, 24, 24, 24,
        20, 48, 74, 98, 42, 76,
        PM_RES_OFF, 0, 36, 48, 56,
        0, 44, 58, 22,
        0, 32, 24,
        40, 0, 40, PM_VMODE_MONO, 12,
        PM_ENS_OFF, 0, 20, 0, 40, 10, 34, 0, 16),

    /* P49: TAURUS PEDL (Earth-shaking sub-octave Moog bass pedals!) */
    PMP("TAURUS PEDL", PM_CAT_BASS,
        98, 54, 94, 34, 28, 18, 36,
        26, 38, 62, 96, 34, 62,
        PM_RES_LP, 42, 18, 34, 42,
        6, 52, 78, 42,
        8, 46, 38,
        36, 4, 52, PM_VMODE_UNI4, 18,
        PM_ENS_DUO, 0, 16, 0, 42, 26, 58, 0, 48),

    /* P50: RESO CLAV (Ultra-funky sweeping Resonator clavinet) */
    PMP("RESO CLAV",   PM_CAT_BASS,
        56, 94, 10, 16, 48, 42, 24,
        34, 54, 72, 70, 58, 92,
        PM_RES_BP, 82, 46, 68, 82,
        0, 36, 12, 18,
        0, 26, 18,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 46, 46, 12, 38, 22, 44, 0, 44),

    /* P51: PHASER FUNK (Deep 6-stage stereo-phased rhythmic funk chords) */
    PMP("PHASER FUNK", PM_CAT_BASS,
        84, 84, 18, 24, 56, 36, 32,
        52, 42, 58, 64, 56, 86,
        PM_RES_BP, 56, 44, 60, 74,
        0, 42, 44, 22,
        2, 30, 30,
        40, 0, 40, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 92, 48, 16, 44, 28, 52, 0, 66),

    /* P52: SILK LEAD (Singing velvety legato Ladder synth lead with glide) */
    PMP("SILK LEAD",   PM_CAT_BASS,
        88, 66, 26, 20, 58, 34, 30,
        44, 42, 52, 92, 58, 72,
        PM_RES_LP, 36, 42, 56, 66,
        6, 32, 90, 34,
        10, 36, 66,
        48, 16, 42, PM_VMODE_MONO, 30,
        PM_ENS_ENSEM, 18, 24, 30, 54, 44, 70, 10, 44),

    /* P53: BRASS STAB (Punchy 80s stadium poly-brass hit) */
    PMP("BRASS STAB",  PM_CAT_BASS,
        98, 78, 28, 38, 36, 30, 42,
        36, 40, 74, 84, 54, 84,
        PM_RES_LP, 40, 44, 58, 70,
        0, 34, 78, 30,
        2, 32, 48,
        42, 6, 46, PM_VMODE_POLY8, 0,
        PM_ENS_ENSEM, 0, 22, 16, 46, 42, 66, 0, 68),

    /* P54: FORMANT WAH (Talking vocal-filter Resonator groove synth) */
    PMP("FORMANT WAH", PM_CAT_BASS,
        92, 74, 22, 26, 66, 38, 36,
        32, 66, 74, 74, 52, 88,
        PM_RES_BP, 90, 36, 64, 76,
        4, 40, 64, 28,
        12, 34, 42,
        44, 8, 42, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 68, 40, 18, 48, 36, 60, 0, 62),

    /* P55: INIT MAESTR (Clean warm PolyMaestro starting patch!) */
    PMP("INIT MAESTR", PM_CAT_SYNTH,
        85, 50, 0, 18, 30, 28, 25,
        68, 18, 35, 85, 50, 55,
        PM_RES_OFF, 0, 40, 52, 68,
        4, 34, 86, 32,
        4, 36, 56,
        44, 0, 44, PM_VMODE_POLY8, 0,
        PM_ENS_DUO, 0, 24, 0, 48, 26, 56, 0, 42)
};

#undef PMP
