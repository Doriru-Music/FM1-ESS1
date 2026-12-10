#pragma once
#include <stdint.h>
#include "plat.h"

#define APP_NAME "ESS-1"
#define APP_SPLASH_RGB RGB(24, 255, 200)
#define APP_BLOCK 256u
#define APP_TOUCH
#define APP_BTDEV
#define APP_BLE_AT_BOOT (!template_ble_off())
int template_ble_off(void);

enum { OBJ_SETTINGS, OBJ_PANEL, OBJ_BLE, OBJ_NOBJ };
#define APP_STORE_MAP {0xFC000u, 0xDC000u, 0xDE000u}

#define APP_FILE_OBJS {{OBJ_SETTINGS, PLAT_FK_SETTINGS, PLAT_FF_READ | PLAT_FF_WRITE, "ESS-1"}}
int app_file_busy(void);
void app_file_changed(uint32_t obj);

void app_init(void);
void app_render(int32_t *lr, uint32_t n, uint32_t master_q12);
void app_panic(void);
void app_ui_init(void);
void app_frame(void);
void app_input_only(void);
void app_say(const char *a, const char *b);

#define APP_HOST_EXPECT
int app_expect(const char *what, int *got);
