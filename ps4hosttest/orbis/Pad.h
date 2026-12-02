/* host test stand-in for the OpenOrbis pad header */
#pragma once
#include <stdint.h>
enum { ORBIS_PAD_BUTTON_L3 = 0x2, ORBIS_PAD_BUTTON_R3 = 0x4, ORBIS_PAD_BUTTON_OPTIONS = 0x8, ORBIS_PAD_BUTTON_UP = 0x10,
       ORBIS_PAD_BUTTON_RIGHT = 0x20, ORBIS_PAD_BUTTON_DOWN = 0x40, ORBIS_PAD_BUTTON_LEFT = 0x80, ORBIS_PAD_BUTTON_L2 = 0x100,
       ORBIS_PAD_BUTTON_R2 = 0x200, ORBIS_PAD_BUTTON_L1 = 0x400, ORBIS_PAD_BUTTON_R1 = 0x800, ORBIS_PAD_BUTTON_TRIANGLE = 0x1000,
       ORBIS_PAD_BUTTON_CIRCLE = 0x2000, ORBIS_PAD_BUTTON_CROSS = 0x4000, ORBIS_PAD_BUTTON_SQUARE = 0x8000,
       ORBIS_PAD_BUTTON_TOUCH_PAD = 0x100000 };
typedef struct { uint8_t x, y; } stick;
typedef struct { uint8_t fingers; } OrbisPadTouchData;
typedef struct { uint32_t buttons; stick leftStick, rightStick; OrbisPadTouchData touch; uint8_t connected; } OrbisPadData;
int32_t scePadInit(void);
int32_t scePadOpen(int32_t userID, int32_t type, int32_t index, void *param);
int32_t scePadReadState(int32_t handle, OrbisPadData *data);
