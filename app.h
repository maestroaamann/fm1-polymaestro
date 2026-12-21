/* SPDX-License-Identifier: MPL-2.0 */
/* PolyMaestro: Lush 8-voice Polymoog 203a / 280a emulation for M-VAVE FM-1. */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "PolyMaestro"
#define APP_SPLASH_RGB RGB(238, 168, 62)   /* warm Polymoog walnut & amber glow */
#define APP_BLOCK 256u                     /* 5.8 ms audio block at 44.1 kHz */
#define APP_TOUCH                          /* velocity + polyphonic aftertouch */
#define APP_BLE_AT_BOOT (!pm_ble_off())
int pm_ble_off(void);

/* Flash store layout (A/B sector pairs):
 *   OBJ_SETTINGS : global config (octave, slot, MIDI ch, vel curve, bend, prs dest, ble_off)
 *   OBJ_PANEL    : FM-1 key velocity/pressure calibration
 *   OBJ_BLE      : own BLE stack address & pairing bonds
 *   OBJ_USER_A   : User Internal Bank U00..U31 (32 x 48 B + 16 B header = 1552 B)
 *   OBJ_USER_B   : User Internal Bank U32..U63 (32 x 48 B + 16 B header = 1552 B) */
enum {
    OBJ_SETTINGS,
    OBJ_PANEL,
    OBJ_BLE,
    OBJ_USER_A,
    OBJ_USER_B,
    OBJ_NOBJ
};
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u, 0xD8000u, 0xDA000u}

/* Companion service objects (backup/restore settings & 64 user patches over USB) */
#define APP_FILE_OBJS { \
    {OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"}, \
    {OBJ_USER_A,   PLAT_FK_BANK,     PLAT_FF_READ | PLAT_FF_WRITE, "user_a"}, \
    {OBJ_USER_B,   PLAT_FK_BANK,     PLAT_FF_READ | PLAT_FF_WRITE, "user_b"} \
}
int app_file_busy(void);
void app_file_changed(uint32_t obj);

/* Platform contract callbacks */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

/* Host simulator assertions */
#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
