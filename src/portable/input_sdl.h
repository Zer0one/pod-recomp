#pragma once
/* SDL scancode adapter used only by the standalone frontend. */
void pod_keyboard_key(int scancode, int down);
/* POD samples the mouse buttons once per menu frame, so a trackpad tap, whose
 * release follows within milliseconds, was usually lost. A release is held back
 * until the press has lasted POD_CLICK_MS. */
enum { POD_CLICK_MS=50 };
void pod_mouse_init(void);
void pod_mouse_pump(void);
