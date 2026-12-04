/* SPDX-License-Identifier: MPL-2.0
 * Copyright (C) 2026 Kai Laigo Productions */
/* KLP Darkvave: an EBM / darkwave box for the FM-1. Six keys fire beats, the rest play a lead over them, and each beat
 * carries its own drum pattern and 16th-note bassline. This header is the app's half of the contract with the
 * platform (device/unity.c, host/plat_host.c). */
#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "Music Bank"
#define APP_SPLASH_RGB RGB(255, 45, 149)
#define APP_OVERLOAD                     /* the render ran long: shed a voice (app.c) */
void app_overload(void);
#define APP_SPLASH                       /* the boot screen is the app's own (app.c) */
void app_splash(void);
#define APP_BLOCK 256u                   /* frames per audio block: 5.8 ms at 44.1 kHz */
#define APP_TOUCH                        /* velocity and pressure from the keys (lib/touch.h) */
#define APP_BLE_AT_BOOT (!klpebm_ble_off())
int klpebm_ble_off(void);

/* the store: the app's objects, the panel calibration and Bluetooth's pairing among them, and their flash offsets */
enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}

/* the objects a computer may keep as files (fm1.toml companion = true) */
#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "settings"}}
int app_file_busy(void);
void app_file_changed(uint32_t obj);

/* the contract: the platform calls these */
void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);

#define APP_USB_CAPTURE                  /* the four parts go to the computer as their own channels */
