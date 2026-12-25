#pragma once
#include "win32hle.h"
/* WINMM joysticks in the guest ABI. POD reads two: Joy 1 and Joy 2. */
enum { POD_JOYSTICKS=2, POD_JOYSTICK_BUTTONS=32 };
typedef struct {
    int present;
    uint16_t x,y;                  /* 0..65535, 32768 at rest, y grows downwards */
    uint32_t buttons;              /* bit 0 is Button 1 */
    unsigned button_count;
    uint16_t vendor,product;
    char name[32];
} pod_joystick;
extern const win32hle_shim pod_joystick_shims[];
/* Invoke with the guest-machine lock held. NULL unplugs the joystick. */
void pod_joystick_set(unsigned index,const pod_joystick *state);
